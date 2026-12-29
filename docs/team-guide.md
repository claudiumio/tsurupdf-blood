# Team guide: Blood, sumi and the app

How the pieces of TsuruPDF fit together and what usually goes wrong. Rules live in the root `AGENTS.md`; per-package details live in `sumi/AGENTS.md` and `app/AGENTS.md` (`native/` and `probe/` have no guide of their own yet, so the root `AGENTS.md` applies there). If this guide disagrees with them or with the code, the code wins: fix the guide.

## The four packages

| Package | Owns | Must not do |
|---|---|---|
| `sumi/` | PDF parsing, decoding, text, rasterization, saving marks | I/O, UI, `needs` |
| `app/` | Window, state, input, files, chrome | Call `pdf.*` or parse PDFs |
| `native/` | All FFI and C: printing, signatures, OS theme | Hand-rolled crypto |
| `probe/` | Headless CLI over `sumi` and `native` | Hold engine logic |

Bytes go into `sumi`; pixels, text and geometry come out. A bug visible in `probe` is in the engine or its input; a bug visible only in the window is probably in `app/`.

## From file to screen

1. `load_doc` (`app/main.blood`) reads the file and calls `sumi.open_page_count`. A PDF with `/Encrypt` fails here with `OpenError.Encrypted`.
2. `refresh` (`app/main.blood`) computes the scale and returns early if the same page and scale are already uploaded. Any change painted into the canvas must therefore call `Screen.invalidate_render`.
3. `sumi.render_page_with_fonts` reaches `render_page_impl` (`sumi/render.blood`), which parses the document, finds the page, builds the page matrix and joins the content streams.
4. `run_stream` executes the content operators: graphics state, paths, text, images, forms. Forms call it again with `depth + 1`.
5. The page is painted on a transparent layer, composited over white, and annotations are drawn last.
6. Back in `refresh`, the app paints find hits, selection and marks on the canvas, rotates it and uploads it.

Images inside step 4 go through `decode_stream` (`sumi/stream.blood`), which runs each entry of `/Filter` through `apply_single`, and then `load_image` (`sumi/render.blood`), which applies color space, bit depth and `/Decode`. A new compression format starts in `apply_single`; a new color space does not.

## Blood in five minutes

We use Blood **0.0.22**. Documentation for a newer version may describe different syntax, so ask the installed compiler: `blood guide language`, `blood guide ownership`, `blood guide traps`, `blood show <symbol> --sig`.

```blood
fn add_all(mut out: Vec<u8>, more: [u8]) { ... } // out: may change; more: borrowed
add_all(mut out, extra.view_of())                // `mut` is repeated at the call
```

- **Bindings:** `let x = 1` is already mutable. `let mut` is a syntax error.
- **Ownership:** a plain parameter borrows, `mut` may change it, `move` takes it. `mut` and `move` appear at the call site too.
- **Views and copies:** `v[i]`, `v.get_view(i)` and `v.view_of()[a..b]` borrow. `v.get(i)` and `Vec.slice` clone, which is expensive per pixel or per byte.
- **Failures:** the signature says `fails { pdf.Error }`; the caller uses `?` to pass it up or `try { ... } catch { ... }` to handle it. Fail with a precise variant: `.Unsupported`, `.BadDecompress`, `.LimitExceeded`.
- **Effects:** `needs { std.sys.Fs }` declares access to the outside world. If you want to add `needs` inside `sumi`, the code belongs in another package.
- **No imports and no `as`:** use full paths (`std.num.clamp`) and conversion methods (`x.to_u64()`).

## Traps that matter in a PDF reader

- **Integer conversions wrap silently.** With `let n: i64 = -4`, `n.to_u64()` is 18446744073709551612. Check or clamp every number read from a PDF before converting it.
- **`+`, `-`, `*` and indexing trap.** An out-of-range offset stops the program. Check the remaining length by subtraction (`need > len - pos`, once `pos <= len` holds), not by an addition that may overflow.
- **Every decoder takes a limit.** A small stream can expand to gigabytes. Pass `limit` down and fail with `.LimitExceeded` before allocating.
- **0.0.22 can compile some nested loops wrongly.** The known case ([anomalyco/blood#4872](https://github.com/anomalyco/blood/pull/4872)) is a pair loop whose outer index is carried, not reset, across rounds of an enclosing loop while its bound grows. Results are wrong with no error. Reset the index each round or restructure, and assert exact output in a test.
- **`blood check` is not a test.** It proves types and ownership, not pixels.

## Changing something

1. Find the owner in the table above and read that package's `AGENTS.md`, if it has one; otherwise follow the root `AGENTS.md`.
2. Write the failing test next to the code, in `<module>_tests.blood`. Assert observable results: exact bytes from a decoder, or pixels from `render_page`.
3. For parsers and decoders, also test truncated input, invalid input and the size limit. See `sumi/stream_tests.blood`.
4. Make the smallest change that passes. Do not touch `samples/`, `.blood/` or `package.lock`.
5. Update that package's `AGENTS.md` when supported behavior changes; if the package has no guide of its own, the root `AGENTS.md` still governs it.
6. Open the PR in English with a Conventional Commits title, and say where each test ran.
