<p align="center">
  <img src="assets/brand/tsuru-blood-horizontal.png" alt="TsuruPDF · Blood" width="100%">
</p>

# TsuruPDF · Blood

TsuruPDF rewritten in [Blood](https://github.com/anomalyco/blood) (0.0.19, pre-alpha).

**A fast, lean PDF reader: read, annotate, mark, print. Nothing else.**

If a feature does not make reading, annotating, marking or printing faster, lighter or clearer, it does not belong here. No forms, no cloud, no collaboration, no suite.

## Status

Early rewrite — not a usable PDF reader yet.

- **UI shell** (`app/`, package `tsuro`): a 960×600 window in the dark kiri theme, built on Blood's `ui` and `svg` packages. It has a toolbar with the brand label and five icon buttons (Open, Find, Print, Sign, More) and an empty-state stage. Inter fonts and Ori SVG icons load from the repository root at startup. The toolbar buttons are not wired to actions yet; `Screen.on` is a no-op.
- **PDF engine** (`sumi/`, package `sumi`, 墨, ink): pure-Blood engine built on Blood's `pdf` package. The public API starts with `page_count`; geometry, path flattening, content tokens and raster fill/stroke are landing alongside it, and the document renderer is in progress.

## Repository layout

| Path | What it is |
| --- | --- |
| `app/` | Blood package `tsuro`, entry `tsuro.main`. Desktop UI: window, chrome, theme tokens, icon loading, page labels, zoom. |
| `sumi/` | Blood package `sumi` (墨, ink). Pure-Blood PDF engine: page count, geometry, paths, content tokens, raster. No I/O. |
| `assets/fonts/` | Inter Regular, Medium, SemiBold and Bold, with `OFL.txt`. |
| `assets/icons/ori/` | Ori icon set (`*.svg`) and `catalog.tsv`. |
| `assets/brand/` | TsuruPDF · Blood logos and `README.md`. |
| `samples/` | Sample PDFs for manual checks: `guia-folio.pdf`, `sumario-folio.pdf`, `contrato-assinado.pdf`. Read-only fixtures. |
| `workspace.blood` | Blood workspace with members `app` and `sumi`. |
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
