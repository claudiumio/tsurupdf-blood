# sumi/AGENTS.md — sumi (墨, ink)

Blood package `sumi` (墨, ink): our pure-Blood PDF engine. It wraps Blood's `pdf` and `image` packages and owns PDF parsing, geometry, paths, content tokens and rasterization. Read the root `AGENTS.md` first.

## Rules

- **Pure functions, no I/O.** `sumi` never reads files, touches the environment, logs, opens a window or declares `needs`. Inputs are `[u8]` and plain values; outputs are plain values. Side effects live in `app/`.
- **No UI or renderer plumbing.** This package does not depend on `ui` or `svg`; it returns geometry, tokens, pixels and data for `app/` to draw.
- **One shared namespace.** Every file starts with `namespace sumi`; there are no imports. Other packages are called by full path (`pdf.parse_doc`, `pdf.collect_pages`, `std.bytes.Bytes`).
- **Tests in `*_tests.blood`.** Test blocks live in `<module>_tests.blood` files in the same `namespace sumi`; tests omit `fails` and use `?` inside. Run `blood check` and `blood test` from the repository root.
- **Zero-based indices.** `PageNo` is 0-based and lives in `app/`; counts are `u64`.
- **Keep `pdf` types out of the public API** unless the failure type needs them (`page_count` exposes `fails { pdf.Error }`).

## Files

- `lib.blood` — package entry; `page_count(data: [u8]) -> u64 fails { pdf.Error }` parses the document and counts the collected pages. `open_page_count(data)` is the same count for opening a file and fails with `OpenError.Encrypted` (trailer has `/Encrypt`; no decryption) or `OpenError.Invalid { error }`.
- `outline.blood` — `/Outlines` parsing: `OutlineItem { title, page, depth }` and `outline(data, page_count)`, resolving `/Dest`, `/GoTo` actions and named destinations (`/Dests`, `/Names` name trees).
- `links.blood` — page link annotations (`/Subtype /Link`, including annotations inherited from ancestor `/Pages` nodes and nested under `/Kids`): `PageLink { rect, target }` with a normalised `Rect` in PDF user space and `LinkTarget { Page(u64), Uri(str) }`; `page_links(data, page_index)` resolves `/Dest` and `/A /GoTo /D` (direct arrays and named destinations through the same `/Dests` and `/Names` tree as the outline) to a 0-based page index and `/A /URI` to its string only for the `http`, `https`, `mailto` and `tel` schemes (other schemes such as `javascript:` and `file:` are dropped). An annotation inherits `/Rect`, `/Subtype`, `/Dest` and `/A` only for fields it omits; a malformed own field is not replaced by the parent value, and an own `/Dest` or `/A` replaces both inherited target fields. `/GoToR`, `/Launch`, `/Named` and other actions are ignored; malformed rectangles or targets are skipped without dropping the page. A per-page budget bounds total annotation visits (`LK_MAX_VISITS = 4096`, skipped entries, failed visits and `/Kids` included) and emitted links (`LK_MAX_LINKS = 4096`), with `/Kids` depth 4. `page_links_display(data, page_index)` returns the same links and budget with `rect` mapped to display space (top-left origin, y down, zoom 1) through `page_matrix` with the page's MediaBox, CropBox and inherited `/Rotate`, matching `extract_text` char rects; `page_links` keeps user-space rects. Tests live in `links_tests.blood`.
- `sign.blood` — detached signature extraction: `PdfSignature { b0, b1, b2, b3, der }`, `extract_signatures(data)` scanning `/ByteRange` arrays and matching hex `/Contents` CMS blobs (with PDF whitespace/padding handling), `has_signature_field(data)` detecting `/Type /Sig` dictionaries or `/FT /Sig` fields even when their range is missing, and `signed_content(data, sig)` rebuilding the covered byte ranges. Cryptographic verification is outside `sumi`.
- `save.blood` — incremental-update writer: `SaveKind`, `SaveMark { page, kind, color, contents, rects }` (rects in display space) and `save_marks(data, marks)` append annotation objects plus rewritten page dicts and a new xref section, converting display rects back to user space through the inverse page matrix; `contents` goes out as a UTF-16BE `/Contents` text string and value serialization keeps original object numbers.
- `pdftext.blood` — `pdf_span_text`: PDF text strings as PDFDocEncoding, UTF-16BE with BOM or UTF-8, shared by annotations and the outline.
- `page_labels.blood` — `/PageLabels` number tree: style, prefix and start number per physical page.
- `annot.blood`, `annot_draw.blood` — page annotations: parsing (highlight, underline, strikeout, ink, shapes, text) and painting, with `/AP` appearance streams.
- `extract.blood`, `text.blood`, `font.blood`, `cff.blood` — text extraction, hit testing and search matchers; fonts, encodings and ToUnicode. `text.blood` handles simple fonts and Type0 composite fonts with `/Identity-H` or `/Identity-V` (CIDFontType2 TrueType and CIDFontType0 CFF, `/CIDToGIDMap` Identity or stream, `/W` and `/DW2` metrics, 16-bit ToUnicode including multi-code-point destinations). `cff.blood` parses CFF 1 (Index/DICT/charset/FDSelect) and interprets Type 2 charstrings; embedded CJK CMaps and the CFF Expert charsets are not supported. `font.blood` parses TrueType and OpenType CFF (`OTTO`) outlines.
- `stream.blood`, `image.blood`, `cmyk_jpeg.blood`, `ccitt.blood` — stream filters (Flate, ASCII85, ASCIIHex, RunLength, LZW, predictors, DCTDecode/JPEG, CCITTFaxDecode Group 3 and 4) and image XObjects. DCTDecode grayscale/RGB JPEGs use Blood's `image` package; baseline sequential 4-component CMYK JPEGs use `cmyk_jpeg.blood` to produce raw CMYK samples (Adobe YCCK converted), honoring `/Decode` before `cmyk_rgba`. Progressive CMYK and mismatched `/ColorTransform` fail as unsupported. `ccitt.blood` decodes T.4/T.6 1-bit samples for `/K < 0`, `/K = 0` and `/K > 0`, honoring `/Columns`, `/Rows`, `/BlackIs1`, `/EncodedByteAlign`, `/EndOfLine` and `/EndOfBlock`. JBIG2Decode and JPXDecode images are skipped so they do not abort the page.
- `inline.blood` — inline images (ISO 32000-1 8.9.7): `Token.InlineImage(InlineImage { entries, data, end })` parses the `BI ... ID ... EI` dictionary, normalises Table 93/94 abbreviations (keys, filters, colour spaces), finds data end from filter terminators where available (ASCIIHex `>`, ASCII85 `~>`, DCT `FF D9`) and otherwise uses a bounded EI-candidate probe budget (16 attempts, each capped by the expected decoded size — three bytes per pixel for DCT output — with the 128 MiB stream limit as ceiling); trims at most one separator byte and requires a valid EI after fixed-length raw data. A malformed BI dictionary stops at its first non-name key, so repeated BI markers stay linear. `inline_decode(entries, raw, limit)` rejects unsupported filters before copying and runs the same stream filters, predictors and CCITT decoder with limits. Inline images resolve device colour spaces, direct `Indexed` arrays and colour space names through `/Resources /ColorSpace`.
- `render.blood` — page renderer: content tokens, graphics state, paths, text, forms, images, clipping.
- `geometry.blood` — `Point`, `Rect`, `Matrix` and the page matrix.
- `path.blood` — `Pt`, `PathSeg`, `Bounds`, `Path`, `Subpath`; bounds and adaptive cubic flattening.
- `content.blood` — `Token` and the pure content-stream tokenizer (`parse_tokens`), which turns `BI ... ID ... EI` into `Token.InlineImage`; a malformed `BI` emits `Token.Op("BI")` and parsing continues.
- `raster.blood` — `Rgba`, `Canvas`, `FillRule`, `fill`, `stroke` and `rotate_canvas` (clockwise quarter-turn RGBA rotation shared with the app).
- `render.blood` — page rasterizer, font bank, text/graphics/annotation drawing entry points; `PageSize` and `page_sizes(data)` report every page's rotated media/crop dimensions from one document parse alongside `page_size`.
- `print.blood` — standalone print selection PDF builder: `PRINT_DPI = 200.0`, `MAX_PRINT_COPIES = 99`, `PrintOrientation { Auto, Portrait, Landscape }`, `print_scale`, `print_clamp_copies`, `print_orientation_turns` and `print_pdf(data, pages, copies, orientation, fallback_regular, fallback_bold)`; renders each unique selected page once at 200 DPI, applies orientation, flattens RGBA over white to RGB, deflates it and writes a PDF 1.4 with one image XObject per unique page and repeated page/content slots for copies. Tests live in `print_tests.blood`.
- `text.blood`, `font.blood` — TrueType parsing, encodings/ToUnicode and shared font helpers.
- `extract.blood` — page text extraction (`extract_text`, `TextChar`), search counts (`find_text`), visible match spans with char ranges and union boxes (`TextMatch`, `match_spans`), highlight rectangles (`match_rects`, `find_matches`) and windowed excerpts (`match_excerpt`); folding covers ASCII and Latin-1 case and diacritics.
- `annot.blood`, `annot_draw.blood` — page annotation parsing and drawing.
- `*_tests.blood` — one test file per module, same namespace (including `sign_tests.blood`).

## Commands

From the repository root:

```sh
export PATH=$HOME/.blood/bin:$PATH
blood check
blood test
blood check sumi
blood test sumi
```
