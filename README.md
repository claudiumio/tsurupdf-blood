<p align="center">
  <img src="assets/brand/tsuru-blood-horizontal.png" alt="TsuruPDF · Blood" width="100%">
</p>

# TsuruPDF · Blood

TsuruPDF rewritten in [Blood](https://github.com/anomalyco/blood) (0.0.19, pre-alpha).

**A fast, lean PDF reader: read, annotate, mark, print. Nothing else.**

If a feature does not make reading, annotating, marking or printing faster, lighter or clearer, it does not belong here. No forms, no cloud, no collaboration, no suite.

## Status

Early rewrite — opens a PDF and renders its pages; not yet a complete PDF reader.

- **UI** (`app/`, package `tsuro`): a 960×600 window in the kiri theme built on Blood's `ui` and `svg` packages. It opens a PDF passed on the command line or `samples/guia-folio.pdf`, renders the current page with `sumi`, and supports page navigation, zoom and fit modes via toolbar, keyboard shortcuts and window resize. A status bar shows the file name, page label and zoom. Find is wired: `Cmd/Ctrl+F` opens a search bar, queries run across all pages ignoring case and Latin-1 accents, `Enter`/`Shift+Enter` walk hits, `Esc` closes, and matches are highlighted on the rendered page. The Open picker opens from the toolbar or `Cmd/Ctrl+O`, lists directories and PDF files from the working directory, navigates folders, and replaces the current document. Print, Sign and More are not wired yet.
- **PDF engine** (`sumi/`, package `sumi`, 墨, ink): pure-Blood engine built on Blood's `pdf` package. It parses page geometry, content tokens, streams (Flate, ASCII85, ASCIIHex, RunLength, predictors), paths, fills, strokes, colors, text (TrueType subsets, WinAnsi/ToUnicode, standard 14 fallback), Form XObjects, image XObjects (DeviceGray/RGB/CMYK, ICCBased by channel count, CalGray/CalRGB, Indexed palettes and SMask opacity), clipping and page labels. Page annotations (highlight, underline, strikeout, ink, shapes, lines, text/stamp markers) are parsed and painted on top of rendered pages, using `/AP` normal appearance streams when present and falling back to synthetic drawing. Text extraction feeds Find: `extract_text`, `find_text`, `match_rects` and `find_matches` return page text, hit counts and highlight rectangles; folding covers ASCII and Latin-1 case and diacritics.
- **Probe** (`probe/`): headless CLI that renders a page to PNG (`probe <pdf> <png> [page] [zoom] [--fonts]`) and inspects extracted text or matches (`probe <pdf> --text <page>`, `probe <pdf> --find <query>`), used to check engine output without the window.

## Repository layout

| Path | What it is |
| --- | --- |
| `app/` | Blood package `tsuro`, entry `tsuro.main`. Desktop UI: window, chrome, theme tokens, icon loading, page labels, zoom, find bar, Open picker. |
| `sumi/` | Blood package `sumi` (墨, ink). Pure-Blood PDF engine: page count, geometry, paths, content tokens, raster, streams, fonts, images, annotations, text extraction/search, labels. No I/O. |
| `probe/` | Headless CLI for rendering (`probe <pdf> <png> [page] [zoom] [--fonts]`), text (`--text <page>`) and find (`--find <query>`). |
| `assets/fonts/` | Inter Regular, Medium, SemiBold and Bold, with `OFL.txt`. |
| `assets/icons/ori/` | Ori icon set (`*.svg`) and `catalog.tsv`. |
| `assets/brand/` | TsuruPDF · Blood logos and `README.md`. |
| `samples/` | Sample PDFs for manual checks: `guia-folio.pdf`, `sumario-folio.pdf`, `contrato-assinado.pdf`. Read-only fixtures. |
| `workspace.blood` | Blood workspace with members `app`, `sumi` and `probe`. |
| `package.lock` | Locked Blood dependencies. |

## Requirements

- [Blood](https://github.com/anomalyco/blood) 0.0.19 (pre-alpha) on `PATH`.
- macOS, Linux or Windows.
- Blood dependencies `ui`, `ui.app`, `svg` and `pdf` (declared in `app/package.blood` and `sumi/package.blood`, locked in `package.lock`). `blood` fetches them on first use.

## Commands

Run everything from the repository root:

```sh
export PATH=$HOME/.blood/bin:$PATH

blood check                        # typecheck and ownership check
blood test                         # run all tests in app and sumi
blood build app -o tsuro-app      # build app entry tsuro.main -> ./tsuro-app
./tsuro-app                        # start the app
```

`blood build tsuro.main -o tsuro-app` is equivalent to `blood build app -o tsuro-app`.

**Run the binary from the repository root.** Fonts are loaded from `assets/fonts/Inter-*.ttf` and icons from `assets/icons/ori/<name>.svg` using paths relative to the repository root, not relative to the binary or to `app/`.

## Documentation

- [AGENTS.md](AGENTS.md) — repository rules and conventions for contributors and agents.
- [app/AGENTS.md](app/AGENTS.md) — `app/` package notes.
- [sumi/AGENTS.md](sumi/AGENTS.md) — `sumi/` package notes.
- [assets/brand/README.md](assets/brand/README.md) — logo files and artwork notes.
