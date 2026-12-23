# app/AGENTS.md — tsuro UI package

Blood package `tsuro` (see `package.blood`), entry `tsuro.main`. Built on the `ui`, `ui.app` and `svg` packages and on the workspace `sumi` engine. Read the root `AGENTS.md` first.

## Files

- `main.blood` — entry `main`, wrapped in `provide { std.sys.Host, ui.WindowHost }`. Opens the 960×600 `"TsuruPDF"` window with `ui.tokens.Theme.Dark`, registers the Inter faces, uploads the Ori icons, builds `Screen` and runs `ui.Window.run_app`. All side effects live here.
- `app.blood` — `Msg`, `Icons`, `Screen` (`ui.App<Msg>`), layout constants and `Screen.draw`. Renders chrome only; `Screen.on` (via `app_on`) routes page/zoom messages, the find bar actions, shortcuts and field changes, and the Open picker actions. `Screen` holds the picker fields (`open_dialog`, `open_dir`, `open_entries`, `open_selected`, `open_error`, `open_list_request`, `open_file_request`) and `adopt_document`; the pure picker transitions live in `open.blood`.
- `kiri.blood` — kiri colour roles (`Roles.dark()`, `Roles.light()`) and resolved `Tokens` (`ui.Color`). Single source for theme colors and icon tint.
- `icons.blood` — Ori SVG loading: `tint` replaces `currentColor` with a role hex; `upload_icon` reads the SVG, rasterizes it with `svg.render` and uploads it to the GPU.
- `page.blood` — `PageNo` (0-based), `MediaBox`, `Viewport`, `Scale` (thousandths, exact cache key).
- `labels.blood` — `PageLabels` and `PageQuery`: `/PageLabels` metadata, display text and query resolution (1-based on screen, 0-based internally).
- `zoom.blood` — `Zoom` (`Width`, `Page`, `Open`, `Manual`), `ZoomFactor` (clamped 0.25–8.0) and `Zoom.scale`.
- `find.blood` — `FindHit`, hit collection across pages (`collect_hits`), hit navigation/status and highlight painting on rendered canvases.
- `select.blood` — pure text selection model: `Selection` (page, anchor, focus), `hit_char`, `selection_text`, `range_rects`/`selection_rects` (merged per line), shared `scaled_rect_path` and `paint_selection`.
- `marks.blood` — `MarkKind` (`Highlight`, `Underline`, `StrikeOut`), `Mark` (page, kind, color, merged rects), default colors, `make_mark` and `paint_marks` (fills or strokes on rendered canvases).
- `open.blood` — pure Open picker model and `Screen` transitions: `OpenKind` (`Parent`, `Dir`, `File`), `OpenEntry`, `is_pdf_name`, `is_hidden_name`, `parent_path`, `open_entries` (parent row, directories, PDF-only files, case-insensitive sort), `move_open_selection`, and the picker actions (`open_picker`, `close_picker`, `finish_open_listing`, `fail_open_listing`, `move_open`, `choose_open_entry`, `enter_open_selected`, `take_open_list_request`, `take_open_file_request`).
- `kiri_tests.blood`, `labels_tests.blood`, `zoom_tests.blood`, `viewer_tests.blood`, `find_tests.blood`, `open_tests.blood`, `select_tests.blood`, `marks_tests.blood` — unit and headless UI tests for the pure modules (there is also a test in `main.blood`).

## Chrome and state split

- `app.blood` draws chrome only: it reads `Screen.tokens` and `Screen.icons` and emits `ui.View` items. It does not hold domain state or parse PDFs.
- Domain logic lives in pure modules (`page.blood`, `labels.blood`, `zoom.blood`, `kiri.blood`), testable without a window.
- New actions become variants of `Msg` handled in `Screen.on`; new pure logic goes in its own module with tests, not inside `draw`. `Msg` is not `Copy`: field edits carry `ui.FieldChange`.
- Find opens with `Cmd/Ctrl+F`, focuses `window.content.find_bar.find_row.find_input`, recomputes hits across pages on change and invalidates the render cache so highlights paint before upload. While the bar is open, plain character and navigation shortcuts are unbound so the field keeps typing and caret keys.
- Open opens with the toolbar button or `Cmd/Ctrl+O` as a modal overlay. `Screen` never touches the filesystem: `open_picker` sets `open_list_request` to `"."`, entering a directory sets it to that path, and choosing a file sets `open_file_request`. `main.blood` services both in its loop with `std.sys.Fs` (`resolve`/`list`/`read`), then calls the pure `Screen` methods. The initial directory resolves to the process working directory; listings show `..` (except at a root), directories, and `.pdf` files only (case-insensitive), skipping hidden entries and non-file/dir kinds. Keyboard: Up/Down move, Enter activates the selected row, Escape/Cancel closes.
- A successful load goes through `Screen.adopt_document`, which replaces `filename`/`data`/`pages`/`labels`, resets `page` to 0, `rendered_page` to `.None`, closes find and clears hits, clears the selection/cached chars/clipboard request and all marks, clears `error`, closes the picker and sets `dirty = true`. Load failures keep the existing error messages and leave the picker open with the error shown.
- Text selection: the rendered `page` image node binds `on_input` (`page_input` in `app.blood`): left Down captures the pointer and starts a selection from `sumi.extract_text` chars on the current page, Move extends the focus, Up ends it (a click without drag clears it), and Wheel passes through to scroll. The selection tint and marks are painted into the page canvas in `main.blood` `refresh`, scaled by the render factor; every selection or mark change calls `Screen.invalidate_render`. Escape clears the selection when find is closed; `Cmd/Ctrl+C` records `clipboard_request` (serviced at the top of the main loop with `sh.clipboard_write`); plain `H`/`U`/`S` create a highlight/underline/strikeout from the selection and clear it. These keys are unbound while the find bar or picker is open, and marks persist across pages and zoom.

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
