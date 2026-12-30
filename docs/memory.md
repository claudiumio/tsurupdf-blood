# Memory map: sumi engine, print and the probe harness

Reference: `main` at `fe9a0c1` (line numbers approximate; function names are exact). Everything labelled **calc** below is a formula/estimate from reading the code; the harness in `scripts/mem-harness.sh` turns it into **measured** Linux VmHWM numbers when run on the VM.

## Notation

- `F` = PDF file bytes resident in `[u8]` (`data.len()`).
- `P` = page count.
- Per page: `C` = decoded content-stream bytes; `T` = token count; `V` = visible code points.
- Canvas: `W × H` device pixels; RGBA is 4 bytes/pixel (`4WH`).
- Image: `I` = decoded samples bytes (`w × h × components/8`), `I4 = 4 × w × h`.

## Where memory goes (calc)

| Component | Where (file:line) | Live allocation | Size formula |
|---|---|---|---|
| File bytes | app owns `[u8]`, passed to every `sumi` call | whole file | `F` |
| `unlock` fast path | `sumi/encrypt.blood:unlock` (`return data.to_vec()` when no `/Encrypt`) | full copy | `+F` per open while the app keeps the unlocked bytes |
| `unlock` encrypted path | `sumi/encrypt.blood:unlock`, `enc_scan` | rewritten plaintext PDF + scan arena | peak ~`2F–3F` (calc) |
| Document parse | `sumi/lib.blood:page_count_plain` (~3–12), per render/text call `pdf.parse_doc` | object arena + objstm pool + page list | ~`objects × entry` + decompressed objstm bytes + `P × PageInfo`; freed after call |
| Page sizes | `sumi/render.blood:page_sizes` (~150) | `P × PageSize` (8–16 B) + one parse | one parse; `print_pdf` used to call `page_size` per page |
| Content stream | `sumi/render.blood:append_contents` (~165), called by render and `sumi/extract.blood:extract_text` (~335) | decoded `/Contents` bytes in one `Bytes` | `C`; each stream ≤ `pdf.MAX_STREAM_DECODE` (128 MiB), **total across a `/Contents` array is not capped today** |
| Token stream | `sumi/content.blood:parse_tokens` (~25), `sumi/extract.blood:ex_run` (~170) | `Vec<Token>` built for the entire stream + string/hex/inline-image copies | ~`T × sizeof(Token)` (~24–40 B each) + payload `S` |
| Page canvas | `sumi/raster.blood:Canvas.new` (~15), render entry `sumi/render.blood:render_page_with_fonts` (~3290) | RGBA plane | `4WH` (A4 at zoom 1 ≈ 1.94 MB; zoom 2 ≈ 7.75 MB; 200 DPI print ≈ 14.96 MB) |
| Transient layers | `sumi/render.blood:paint_clipped` (~350), `paint_text` (~380), `build_soft_mask` (~430) | extra canvas per active blend / soft mask / clip+fill+stroke group | `+4WH` each; clip mask `+WH` (`clip_mask`, ~270); soft mask `+4WH+WH` |
| Glyph cache | `sumi/glyphs.blood:MAX_CACHED_COVERAGE` (~15), `glyph_place` (~95) | coverage `f32` masks per render call | ≤ `1,048,576 × 4` = **4 MiB** + 64 B/mask; reset per `FontBank`, i.e. per page |
| Glyph string buffer | `sumi/glyphs.blood:paint_glyphs` (~150) | coverage `f32` over the string bbox | `4 × bbox_px` per shown string (up to `4WH` when a string spans the page) |
| Fonts | `sumi/text.blood:FontBank` (~80), `Face.parse` in `sumi/font.blood` (`data.to_vec()`) | decoded font program copy + face tables | 2× program bytes while loading (decoded stream + `Face.data` copy); Type0 widths / CMap tables up to 2×256 KiB per font |
| Image samples | `sumi/stream.blood:copy_raw` (~10), `decode_stream` (~600), `dct_decode` (~480), `sumi/image.blood` (`MAX_IMAGE_BYTES`, ~4) | `ImageData.samples` | ≤ **128 MiB**; DCT temp RGBA (4 B/px) + RGB out (3 B/px) → peak ~7 B/px + JPEG bytes |
| Image RGBA plane | `sumi/image.blood:rgba_plane` (~220), used by `render.blood` when the image is not opaque axis-aligned | RGBA plane | ≤ **128 MiB** (`4 × w × h`); skipped for opaque axis-aligned Gray/RGB via `opaque_direct` |
| Soft mask image | `sumi/stream.blood` + `render.blood` (`/SMask`) | alpha plane | `+w × h` bytes per image |
| Extracted text | `sumi/extract.blood:extract_text` (~335), `TextChar` (~10) | `Vec<TextChar>` + UTF-8 `text` | `20 B × V` (`u32 cp` + `Rect` 4×f32) + up to 4 B/char; per page, freed on return |
| Search across pages | `sumi/extract.blood:find_matches` (~540), probe `--find` | one page at a time | peak = one page; cost = `P` full `parse_doc` + `extract_text` calls |
| Save marks | `sumi/save.blood:save_marks` (~430) | output `Bytes` begins with a full copy of the file | `2F` + doc parse + appended objects |
| Print per page | `sumi/print.blood:print_pdf` (~85), `render_page_with_fonts` (~133), `page_size` (~134), `rotate_canvas` (~140), `pr_rgb` (~143), `deflate_zlib` (~144) | canvas `4WH` + rotated copy if turns ≠ 0 `4WH` + RGB `3WH` + deflate output + `Bytes` growth | peak ≈ `F + Doc + (7–11)WH + deflate_tmp`; A4 at 200 DPI `4WH` ≈ 14.96 MB, `3WH` ≈ 11.2 MB |
| Print output | `sumi/print.blood:print_pdf` (`out` ~111, `offsets` ~108) | all compressed page images + xref offsets | `Σ compressed_i` (~0.05–0.5 B/px text, up to ~3 B/px noise) + `8 × max_obj`; grows by realloc while pages are added |
| Print copies | `sumi/print.blood:print_pdf` (~103) | page/content objects only; images are shared per unique page | no extra rendering per copy |

### Opening, rendering, extracting, unlocking: formulas

- **Open / `open_page_count`** (`sumi/lib.blood:23` → `page_count` → `enc_prepare`): calc `Doc_arena + objstm_pool + P×PageInfo` for unencrypted files (no copy from `enc_prepare`); freed after. Encrypted with empty user password copies to plaintext (~`2F` peak calc).
- **Render one page**: calc `Doc + C + Tokens + 4WH × (1 + layers) + WH × clip masks + Fonts + 4 MiB glyphs + 4×bbox_string + Image(samples ≤128 MiB + plane ≤128 MiB + SMask)`.
- **Extract / find one page**: calc `Doc + C + Tokens + Fonts + 20V + UTF-8 text`; no canvas or glyph cache.
- **Unlock**: calc `F` (unencrypted copy) or `~2–3F` (encrypted rewrite + scan arena).
- **Print a job**: calc `F + max(per-page print peak) + Σ compressed images + offsets`; with PR `perf/sumi-print-memory` the `3WH` RGB buffer is gone (in-place flatten) and there is one `page_sizes` parse instead of one per unique page.

## What is measured

Nothing measured yet by me: this agent has no shell and does not run builds/tests on the Mac. All numbers above are **calc**. The harness produces **measured** `peak_rss_kb` (VmHWM) and `current_rss_kb` (VmRSS) per process.

Run on the Linux VM (quaticode) from the repo root:

```sh
export PATH=$HOME/.blood/bin:$PATH
blood build probe -o probe
bash scripts/mem-harness.sh ./probe /tmp/tsurupdf-mem
```

The script generates synthetic PDFs outside `samples/` (defaults: 1,000 and 10,000 text pages; a 1,000-page file with 50 raw 1200×1200 RGB images ≈ 216 MB; a single 6000×5500 skewed RGB image ≈ 99 MB) and runs separate probe processes for open/info, outline, render (zoom 1 and 2), giant image render, text extraction, find, unlock, print 1 and 10 pages, print of the giant image, 3 resident tabs, and 30 repeated render+text+find calls. Every run prints `peak_rss_kb=` and `current_rss_kb=` from `/proc/self/status`. Override sizes with env vars (`TEXT_BIG_PAGES`, `BIG_IMG_PAGES`, `GIANT_W`, `TAB_COUNT`, `REPEAT`, ...). `TABS=big` runs the resident-tab scenario on the multi-image file.

What to read from the results:

- `open-text-10k` vs `open-big` isolates document-parse cost vs file bytes.
- `unlock-big` should be ≈ `2 × file + baseline` on an unencrypted file (copy path).
- `render-giant-image` shows the samples + RGBA plane peak (calc ~99 + 132 MB + canvas + F).
- `tabs-giant-image` shows `TAB_COUNT × file bytes + one render`.
- `repeat-text-1k` should end with `current_rss_kb` flat across iterations (no accumulation in sumi, which has no globals; the glyph/font caches live per call).
- `print-*` before/after PR `perf/sumi-print-memory` should drop by roughly `3WH` per printed page (≈ 11.2 MB for A4 at 200 DPI).

## Optimizations, ordered by gain/risk

1. **Done in PR `perf/sumi-print-memory` (small, low risk):** print flattens RGBA→RGB in place (drops one `3WH` buffer, ≈11.2 MB per A4 page at 200 DPI) and reads dimensions with one `page_sizes` parse instead of `page_size` per selected page.
2. **Small, low risk — cap total page content (next):** `append_contents` caps each decoded stream at 128 MiB but concatenates an unbounded `/Contents` array into one `Bytes` (`sumi/render.blood:append_contents`). Add a total limit (128 MiB) with `LimitExceeded`. Protects against multi-hundred-MB pages; needs a small-limit parameter for the unit test.
3. **Small, needs API + app agreement — avoid the full-file copy in `unlock` for unencrypted files:** today the app calls `unlock(data, "")` on open and stores a copy (`sumi/encrypt.blood:unlock`), so each unencrypted tab can cost `2F`. Either the app skips `unlock` when `open_page_count` already succeeded without `Encrypted`, or `sumi` exposes a check/is-encrypted helper (public API addition → ask Leo/Lia before).
4. **Medium — streaming tokenizer for render/extract:** `parse_tokens` materializes `Vec<Token>` and copies strings/inline-image bytes for the whole page (`sumi/content.blood:parse_tokens`). A `TokenCursor` over `[u8]` removes `T×sizeof(Token) + S` and halves content copies; changes render loop and extract loop.
5. **Medium — stop copying font programs:** `Face.parse` stores `data.to_vec()` while the decoded stream `Vec<u8>` is still alive (`sumi/font.blood`). Parsing from an owned `Vec<u8>` removes one program-sized copy per embedded font (CJK fonts can be 10–30 MB).
6. **Medium — image pipeline peak:** DCT decode holds RGBA temp (4 B/px) and RGB output (3 B/px), then `rgba_plane` allocates up to 128 MiB next to `samples`. Free the source before the plane, decode/scale to drawn size for big downscales, and extend the direct sampling path to rotated/transparency cases that now force the plane.
7. **Medium/architecture — per-document model shared across calls:** `render_page_with_fonts`, `extract_text`, `find_matches`, `page_sizes` each call `pdf.parse_doc` (`sumi/render.blood`, `sumi/extract.blood`, `sumi/lib.blood`). An opaque `Document` handle holding `pdf.Doc` + page table (and bounded shared caches) would make a 10k-page find one parse instead of 10k. This is an API change → plan with Leo.
8. **Architecture — stream print output and reuse the canvas:** `print_pdf` returns a `Vec<u8>` containing every compressed image and allocates a fresh canvas per page. A writer-based print (or spool to temp file) plus one reusable canvas removes the accumulated output buffer and one `4WH` transient; enables a configurable DPI. Needs API change.
9. **Architecture — lazy file access / mmap:** `sumi` accepts `[u8]`, so every tab keeps the whole file and `unlock` keeps a second copy. A read-on-demand byte source (mmap or file spans in `app`/`native`) with slice/range objects would make resident RAM proportional to the working set instead of `F` per tab. Needs Leo's design and `sumi` API change.

## Multiple tabs (motor view)

`sumi` has no module-level state and no caches across calls; every allocation belongs to one call and is released when it returns. The per-tab resident cost is therefore dominated by the document bytes the app keeps (×1 if unencrypted and `unlock` is skipped, ×2 if the unlocked copy is also retained, ~×3 transiently while unlocking) plus whatever page/text caches the app keeps. `--tabs` in the harness verifies the motor side: `TAB_COUNT × file bytes + one render`.
