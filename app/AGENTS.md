# app/AGENTS.md — tsuro UI package

Blood package `tsuro` (see `package.blood`), entry `tsuro.main`. Built on the `ui`, `ui.app` and `svg` packages and on the workspace `sumi` engine. Read the root `AGENTS.md` first.

## Files

- `main.blood` — entry `main`, wrapped in `provide { std.sys.Host, ui.WindowHost }`. Opens the 960×600 `"TsuruPDF"` window with `ui.tokens.Theme.Dark`, registers the Inter faces, uploads the Ori icons, builds `Screen` and runs `ui.Window.run_app`. All side effects live here.
- `app.blood` — `Msg`, `Icons`, `Screen` (`ui.App<Msg>`), layout constants and `Screen.draw`. Renders chrome only; `Screen.on` is currently a no-op.
- `kiri.blood` — kiri colour roles (`Roles.dark()`, `Roles.light()`) and resolved `Tokens` (`ui.Color`). Single source for theme colors and icon tint.
- `icons.blood` — Ori SVG loading: `tint` replaces `currentColor` with a role hex; `upload_icon` reads the SVG, rasterizes it with `svg.render` and uploads it to the GPU.
- `page.blood` — `PageNo` (0-based), `MediaBox`, `Viewport`, `Scale` (thousandths, exact cache key).
- `labels.blood` — `PageLabels` and `PageQuery`: `/PageLabels` metadata, display text and query resolution (1-based on screen, 0-based internally).
- `zoom.blood` — `Zoom` (`Width`, `Page`, `Open`, `Manual`), `ZoomFactor` (clamped 0.25–8.0) and `Zoom.scale`.
- `kiri_tests.blood`, `labels_tests.blood`, `zoom_tests.blood` — unit tests for the pure modules (there is also a test in `main.blood`).

## Chrome and state split

- `app.blood` draws chrome only: it reads `Screen.tokens` and `Screen.icons` and emits `ui.View` items. It does not hold domain state or parse PDFs.
- Domain logic lives in pure modules (`page.blood`, `labels.blood`, `zoom.blood`, `kiri.blood`), testable without a window.
- New actions become variants of `Msg` handled in `Screen.on`; new pure logic goes in its own module with tests, not inside `draw`.

## Kiri tokens

- `Roles` stores `#rrggbb` hex strings (the kiri palette); `Tokens.from_roles` converts them to `ui.Color` with `rgb()`.
- In `draw`, use `Tokens` fields (`bg`, `chrome`, `ink`, `muted`, `faint`, `line`, `accent`, `accent_bg`, `hover`, `elevated`, `danger`, `page`, `on_ink`). Do not hardcode colors.
- `Tokens.dark()` is the active theme; `Tokens.light()` and `Roles.light()` are kept and tested.

## Ori icons

- Sources live in `assets/icons/ori/<name>.svg`: 16×16 SVGs using `fill="currentColor"` (opacity encodes layers). The SVG artwork and its colors are fixed; the only color applied is the role hex substituted for `currentColor` by `tint`.
- `upload_icon(mut sh, name, hex, px)` uses `ORI_DIR = "assets/icons/ori"` and `ICON_PX = 32u64` (16 pt at 2×). A missing or unparsable SVG yields `ui.ImageId.none()`.
- `assets/icons/ori/catalog.tsv` is the icon taxonomy: name (kebab-case, same as the file), category and state (`drawn` or `pending`).
- Toolbar icons are uploaded in `main.blood`: `folder-open`, `search`, `print`, `signature`, `more-vertical`.

## Fonts

- Inter lives in `assets/fonts/`: `Inter-Regular.ttf`, `Inter-Medium.ttf`, `Inter-SemiBold.ttf`, `Inter-Bold.ttf`; license in `OFL.txt`.
- `main.blood` registers them at `ui.FACE_USER + 0..3`; the face constants are in `app.blood`: `FACE_REGULAR`, `FACE_MEDIUM`, `FACE_SEMIBOLD`, `FACE_BOLD`.
- Use `ui.Font.sized(size, FACE_*)`; do not pass raw face numbers.

## Asset paths

- Asset paths are relative to the repository root: `assets/fonts/...` and `assets/icons/ori/...`. Run `./tsuro-app` from the repository root; never resolve paths relative to `app/` or to the binary.

## Commands

Run from the repository root:

```sh
export PATH=$HOME/.blood/bin:$PATH
blood check
blood test
blood build app -o tsuro-app
./tsuro-app
```
