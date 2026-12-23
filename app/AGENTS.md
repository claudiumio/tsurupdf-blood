# app/AGENTS.md — tsuro UI package

Blood package `tsuro` (see `package.blood`), entry `tsuro.main`. Built on the `ui`, `ui.app` and `svg` packages and on the workspace `sumi` engine. Read the root `AGENTS.md` first.

## Files

- `main.blood` — entry `main`, wrapped in `provide { std.sys.Host, ui.WindowHost }`. Opens the 1120×720 `"TsuruPDF"` window with `ui.tokens.Theme.Dark`, registers the Inter faces, uploads the tinted Ori icons (`folder-open`, `search`, `print`, `signature`, `more-vertical`, `chevron-left/right`, `zoom-out/in`, `fit-page`, `fit-width`, `pages`, `highlighter`, `underline`, `strike`), builds `Screen`, calls `load_doc` and runs the `poll_inputs` loop. The loop services clipboard requests, the Open picker filesystem requests and lazy sidebar thumbnails (`service_thumbs`, one page per pass while the sidebar is visible), refreshes the page render when dirty/resized and presents the scene. All side effects live here.
- `app.blood` — `Msg`, `Icons`, `Screen` (`ui.App<Msg>`), layout constants and `Screen.draw`. Two-band chrome: `topbar` (open button, document pill with filename, search pill with `find_input`, More), `command_row` (pager pill, zoom pill, H/U/S mark tools, Print, Pages toggle, Sign), `body` (sidebar card + stage) and `status_bar` (page/zoom/size left, selection/marks right). `Screen` holds `pages_open`/`side_tab`/`thumbs` plus the picker fields (`open_dialog`, `open_dir`, `open_entries`, `open_selected`, `open_error`, `open_list_request`, `open_file_request`); `app_on` routes page/zoom, find, selection/marks, sidebar (`TogglePages`, `SideTab`, `OpenPage`) and picker messages; `adopt_document` resets per-document state. Pure sidebar/thumb geometry lives in `viewer.blood` and `thumbs.blood`; picker transitions live in `open.blood`.
- `kiri.blood` — kiri colour roles (`Roles.dark()`, `Roles.light()`) and resolved `Tokens` (`ui.Color`). Expanded palette: legacy tokens (`bg`, `chrome`, `ink`, `muted`, `faint`, `line`, `accent`, `accent_bg`, `hover`, `elevated`, `danger`, `page`, `on_ink`) plus Variant B surfaces (`deep`, `rail`, `panel`, `pop`, `hairline`, `hairline_soft`, `sheet_border`, `washi`, `fill_1`, `fill_3`, `line_elevated`, `accent_contrast`, `danger_ink`, `green`, `orange`). Single source for theme colors and icon tint.
- `icons.blood` — Ori SVG loading: `tint` replaces `currentColor` with a role hex; `upload_icon` reads the SVG, rasterizes it with `svg.render` and uploads it to the GPU.
- `prefs.blood` — pure theme preference: `ThemePref` (`Dark`, `Light`), `parse_prefs` (`theme=dark|light`, anything else falls back to dark), `prefs_text` and `theme_pref(bool)`. `main.blood` reads `$TSURO_PREFS` or `~/.local/share/tsurupdf/prefs.txt` at startup, applies it with `Screen.apply_theme` plus `ui.Window.set_theme`, and `service_theme` writes the file after `Msg.ToggleTheme`.
- `recents.blood` — pure recent-document list: `RECENTS_CAP`, `push_recent` (newest first, no duplicates), `parse_recents`/`recents_text` (one path per line) and `split_path` (name + folder for display). `main.blood` reads `$TSURO_RECENTS` or `~/.local/share/tsurupdf/recents.txt`, records a recent on every successful load (`Screen.note_recent` → `service_recents` writes it) and drops stale entries when a recent fails to open.
- `thumbs.blood` — `Thumb` (image id + displayed size), `THUMB_FIT_W`/`THUMB_FIT_H`, `thumb_scale` and `thumb_display_size` for the sidebar page thumbnails.
- `page.blood` — `PageNo` (0-based), `MediaBox`, `Viewport`, `Scale` (thousandths, exact cache key).
- `labels.blood` — `PageLabels` and `PageQuery`: `/PageLabels` metadata, display text and query resolution (1-based on screen, 0-based internally).
- `zoom.blood` — `Zoom` (`Width`, `Page`, `Open`, `Manual`), `ZoomFactor` (clamped 0.25–8.0) and `Zoom.scale`.
- `find.blood` — `FindHit`, hit collection across pages (`collect_hits`), hit navigation/status and highlight painting on rendered canvases.
- `select.blood` — pure text selection model: `Selection` (page, anchor, focus), `hit_char`, `selection_text`, `range_rects`/`selection_rects` (merged per line), `word_range` (double-click word) and `line_range` (triple-click visual line), shared `scaled_rect_path` and `paint_selection`.
- `marks.blood` — `MarkKind` (`Highlight`, `Underline`, `StrikeOut`), `Mark` (page, kind, colour, marked text, merged rects), `mark_snippet` (one-line, capped) for the sidebar, the five-swatch palette (`mark_swatch_count`, `mark_swatch_color`, `mark_ink`: translucent fill for highlights, solid hue for lines), `make_mark(page, kind, swatch, text, rects)` and `paint_marks` (fills or strokes on rendered canvases).
- `open.blood` — pure Open picker model and `Screen` transitions: `OpenKind` (`Parent`, `Dir`, `File`), `OpenEntry`, `is_pdf_name`, `is_hidden_name`, `parent_path`, `open_entries` (parent row, directories, PDF-only files, case-insensitive sort), `move_open_selection`, and the picker actions (`open_picker`, `close_picker`, `finish_open_listing`, `fail_open_listing`, `move_open`, `choose_open_entry`, `enter_open_selected`, `take_open_list_request`, `take_open_file_request`, `confirm_pending_open`, `cancel_pending_open`).
- `kiri_tests.blood`, `prefs_tests.blood`, `recents_tests.blood`, `thumbs_tests.blood`, `labels_tests.blood`, `zoom_tests.blood`, `viewer_tests.blood`, `find_tests.blood`, `open_tests.blood`, `select_tests.blood`, `marks_tests.blood`, `app_tests.blood` — unit and headless UI tests for the pure modules and chrome wiring (there is also a test in `main.blood`).

## Chrome and state split

- `app.blood` draws chrome only: it reads `Screen.tokens` and `Screen.icons` and emits `ui.View` items. It does not hold domain state or parse PDFs.
- Domain logic lives in pure modules (`page.blood`, `labels.blood`, `zoom.blood`, `kiri.blood`), testable without a window.
- New actions become variants of `Msg` handled in `Screen.on`; new pure logic goes in its own module with tests, not inside `draw`. `Msg` is not `Copy`: field edits carry `ui.FieldChange`.
- Layout constants: `TOPBAR_H=44`, `COMMAND_H=36`, `RULE_H=1`, `STATUS_H=24`, `SIDEBAR_W=236`, `SIDEBAR_GAP=10`, `BODY_PAD_X=8`, `BODY_PAD_TOP=6`, `BODY_PAD_BOTTOM=8`. `viewer.blood` (`stage_size`, `fit_viewport`, `viewer_factor`, `viewer_scale`) owns all stage math and takes `sidebar_open: bool`; keep new chrome math there, not in `app.blood`.
- Find opens with `Cmd/Ctrl+F`, focuses `window.content.topbar.search_pill.find_input`, recomputes hits across pages on change and invalidates the render cache so highlights paint before upload. The search pill is always visible in the topbar while a document is loaded; typing in it or any `FindChanged` sets `find_open = true`. While find is open, plain character and navigation shortcuts are unbound so the field keeps typing and caret keys.
- Sidebar: opens by default (`pages_open = true`) whenever a document has pages; `Screen.sidebar_visible()` gates both layout and `main.blood` `service_thumbs`. Tabs are Páginas (`side_tab == 0`), Sumário (`1`) and Marcações (`2`); `SideTab` ignores tabs >= 3. Thumbnail rows click to `OpenPage` (clamped by `go_page`), outline rows open `item.page` and indent by `OUTLINE_INDENT * depth`, and mark rows click to the mark's page. Thumbnails render lazily one per loop pass via `sumi.page_size` + `sumi.render_page_with_fonts` at `thumb_scale`. `adopt_document` refills `Screen.outline` from `sumi.outline` (empty on failure) and clears the thumbnails.
- Open opens with the toolbar button or `Cmd/Ctrl+O` as a modal overlay. `Screen` never touches the filesystem: `open_picker` sets `open_list_request` to `"."`, entering a directory sets it to that path, and choosing a file sets `open_file_request`. `main.blood` services both in its loop with `std.sys.Fs` (`resolve`/`list`/`read`), then calls the pure `Screen` methods. The initial directory resolves to the process working directory; listings show `..` (except at a root), directories, and `.pdf` files only (case-insensitive), skipping hidden entries and non-file/dir kinds. Keyboard: Up/Down move, Enter activates the selected row, Escape/Cancel closes. Choosing a file while the session holds marks closes the picker and shows a confirmation overlay instead (`pending_open`, `ConfirmOpen`/`CancelOpen`, `confirm_pending_open`/`cancel_pending_open` in `open.blood`): Escape/Cancelar keeps the document and marks, Enter/Descartar e abrir queues the file request, and marks are dropped only when the new document is adopted.
- A successful load goes through `Screen.adopt_document`, which replaces `filename`/`data`/`pages`/`labels`, resets `page` to 0, `rendered_page` to `.None`, closes find and clears hits, clears the selection/cached chars/clipboard request, all marks and thumbnails, clears `error`, closes the picker and sets `dirty = true`. Load failures keep the existing error messages and leave the picker open with the error shown.
- Text selection: the rendered `page` image node binds `on_input` (`page_input` in `app.blood`): left Down captures the pointer and starts a selection from `sumi.extract_text` chars on the current page (single click starts a char drag, double-click selects the word via `word_range`, triple-click the visual line via `line_range`), Shift-click extends the existing same-page selection to the hit char, Move extends the focus, Up ends it (a single click without drag clears it), and Wheel passes through to scroll. The selection tint and marks are painted into the page canvas in `main.blood` `refresh`, scaled by the render factor; every selection or mark change calls `Screen.invalidate_render`. Escape clears the selection when find is closed; `Cmd/Ctrl+C` records `clipboard_request` (serviced at the top of the main loop with `sh.clipboard_write`); plain `H`/`U`/`S` create a highlight/underline/strikeout from the selection and clear it, using the ink picked in the command-row swatches (`Screen.mark_swatch`, `Msg.MarkColor`). The command row mirrors H/U/S as buttons enabled only while a selection exists, and the status bar reports selection length / mark count. Mark rows show the kind and a snippet of the marked text, and carry a `×` button (`Msg.DeleteMark` → `Screen.remove_mark`, which preserves creation order). The command-row save button (`Msg.SaveCopy` → `Screen.request_save_copy`) sets `save_request` to `save_target(s.path)` (`<dir>/<stem>-marcado.pdf`); `main.blood` `service_save` runs `sumi.save_marks` over `save_marks_of(s.marks)` and writes the copy, then reports through `Screen.finish_save`/`fail_save` into `status_note`, which the status bar shows. `unique_save_target` numbers repeated saves (`-2`, `-3`…) instead of overwriting an existing copy. `Screen.path` holds the opened document path (reset by `adopt_document`, set by `load_doc`); marks never modify the original file. These keys are unbound while find or the picker is open, and marks persist across pages and zoom.

## Kiri tokens

- `Roles` stores `#rrggbb` hex strings (the kiri palette); `Tokens.from_roles` converts them to `ui.Color` with `rgb()`.
- `Cmd/Ctrl+S` (or the save button) requests a marked copy; `adopt_document` also queues `title_request`, which `main.blood` `service_title` applies with `ui.Window.set_title` (`<file> — TsuruPDF`).
- Theme: `Screen.light` picks `Tokens.dark()`/`Tokens.light()` and the matching tinted icon set (`icons_dark`/`icons_light`, uploaded by `upload_icons`); `Screen.apply_theme` swaps both and `Screen.toggle_theme` also queues the prefs write. Never upload icons outside `upload_icons`.
- In `draw`, use `Tokens` fields (`bg`, `chrome`, `ink`, `muted`, `faint`, `fill_1`, `fill_3`, `line`, `line_elevated`, `accent`, `accent_bg`, `accent_contrast`, `hover`, `elevated`, `danger`, `danger_ink`, `green`, `orange`, `page`, `on_ink`, `deep`, `rail`, `panel`, `pop`, `hairline`, `hairline_soft`, `sheet_border`, `washi`). Do not hardcode colors.
- `Tokens.dark()` is the active theme; `Tokens.light()` and `Roles.light()` are kept and tested.

## Ori icons

- Sources live in `assets/icons/ori/<name>.svg`: 16×16 SVGs using `fill="currentColor"` (opacity encodes layers). The SVG artwork and its colors are fixed; the only color applied is the role hex substituted for `currentColor` by `tint`.
- `upload_icon(mut sh, name, hex, px)` uses `ORI_DIR = "assets/icons/ori"` and `ICON_PX = 32u64` (16 pt at 2×). A missing or unparsable SVG yields `ui.ImageId.none()`.
- `assets/icons/ori/catalog.tsv` is the icon taxonomy: name (kebab-case, same as the file), category and state (`drawn` or `pending`).
- Two icon sets are uploaded tinted in `main.blood` (`upload_icons`, dark and light roles, with `sun`/`moon` as the theme glyph): `folder-open` (accent), `search`/`print`/`signature`/`more-vertical`/`fit-page`/`fit-width`/`pages` (label_2), `chevron-left/right` and `zoom-out/in` (accent), `pages_active` (same `pages` glyph in accent), `highlighter`/`underline`/`strike` (label).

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
