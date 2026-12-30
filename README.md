<p align="center">
  <img src="assets/brand/tsuru-blood-horizontal.png" alt="TsuruPDF · Blood" width="100%">
</p>

# TsuruPDF · Blood

TsuruPDF rewritten in [Blood](https://github.com/anomalyco/blood) (0.0.22, pre-alpha).

**A fast, lean PDF reader: read, annotate, mark, print. Nothing else.**

If a feature does not make reading, annotating, marking or printing faster, lighter or clearer, it does not belong here. No forms, no cloud, no collaboration, no suite.

## Status

Clean-room rewrite covering reading, selection/search, marks and notes, saved copies, tabs/settings, printing and signature verification.

- **UI** (`app/`, package `tsuro`): a 1120×720 window in the kiri theme built on Blood's `ui` and `svg` packages. Two-band chrome: a topbar with the Open button, document pill/tab strip, search pill and settings button, a command row with pager, zoom/fit, mark tools (H/U/S), Print, Pages toggle and Sign, a 236 px navigation sidebar, and a 24 px status bar showing page/zoom/size and selection/marks. The empty state lists recently opened documents (`~/.local/share/tsurupdf/recents.txt`, override with `TSURO_RECENTS`). It opens a PDF passed on the command line or `samples/guia-folio.pdf`, renders the current page with `sumi`, and supports page navigation, zoom and fit modes via toolbar, keyboard shortcuts and window resize. The sidebar has Páginas (lazy page thumbnails, click to open), Sumário (`/Outlines`, nested, click to jump) and Marcações (session marks, click to jump) tabs. A topbar button switches between the kiri dark and light themes, while Settings offers System (follows the OS appearance through the native probe, defaulting to dark when unknown), Dark and Light; the choice, interface language and optional mark color are remembered in `~/.local/share/tsurupdf/prefs.txt` (`TSURO_PREFS` overrides) as `theme=system|dark|light`, `lang=pt|en` and `annot_color=` when set. Find is wired through the search pill and `Cmd/Ctrl+F`: queries run across all pages ignoring case and Latin-1 accents, `Enter`/`F3` and `Shift+Enter`/`Shift+F3` walk hits, `Esc` closes, and matches are highlighted on the rendered page. Drag selection copies with `Cmd/Ctrl+C`; `Cmd/Ctrl+A` selects the whole page text and `Shift+C` copies the paragraph around the selection (expanding across single line breaks, stopping at blank lines); `H`/`U`/`S` or the command-row buttons create highlight/underline/strikeout marks in five named colors (digits `1`–`5`, `0` returns to the per-kind default; the choice persists in prefs), listed and removable in the Marcações tab. `N` attaches a note to the selection: a modal editor saves the note text, paints a marker on the page, lists it in the sidebar (click the note text to edit it) and writes it to PDF copies as a `/Text` annotation carrying `/Contents`; Markdown export includes `— Nota: "…"`. `R` or the command-row rotate button turns the page 90° clockwise for display (fit/scale follow the rotated dimensions, pointer selection maps back through the rotation, marks and PDF saving keep unrotated coordinates; status shows the angle). `Cmd/Ctrl+K` opens a command palette that filters reader actions, page jumps (number or PDF page label), outline entries, document bookmarks, session marks (matching note or quoted text) and document text hits (windowed excerpts ranked substring before subsequence across pages); choosing a text hit transfers the query to Find, selects the exact occurrence and jumps to its page, choosing a mark hit jumps and selects the marked text, and other entries run the picked action on Enter or click. Mark changes are undoable: `Z`/`Shift+Z` (or `Cmd/Ctrl+Z` / `Cmd/Ctrl+Shift+Z`) walk the mark history for creating, editing, deleting and notes. Unsaved marks are journaled per tab to `~/.local/share/tsurupdf/recovery.txt` (`TSURO_RECOVERY` overrides) and restored on the next open; saving a copy clears that document's journal entries, while deleting all marks or opening another document clears the active entries and keeps inactive tabs' entries. `Cmd/Ctrl+S` or the save button writes `<name>-marcado.pdf` next to the document (numbered `-2`, `-3`… instead of overwriting) with the marks as real PDF annotations carrying the marked text (incremental update, original untouched); `M` copies the marks as Markdown and `Cmd/Ctrl+E` writes `<name>-marcacoes.md` next to it. Reading positions are remembered per document in `~/.local/share/tsurupdf/positions.txt` (`TSURO_POSITIONS` overrides) and restored on open; page/zoom history walks with `Alt+Left/Right` or `Cmd/Ctrl+[`/`]`. `B` or the bookmark button toggles a personal bookmark on the current page, remembered in `~/.local/share/tsurupdf/bookmarks.txt` (`TSURO_BOOKMARKS` overrides) and listed at the top of the Páginas tab for jumping and removal. Multiple documents can stay open in tabs: `Cmd/Ctrl+T` adds a tab and opens the picker, `Cmd/Ctrl+W` closes the active tab (or clears the last one), `Ctrl+Tab`/`Ctrl+Shift+Tab` (also `Ctrl+PageDown/PageUp` and `Cmd/Ctrl+Shift+]`/`[`) switch tabs; with two or more tabs the topbar shows a clickable tab strip with a dirty dot and a close button on the active tab, and each tab keeps its own page, zoom, rotation, find hits, selection, marks and undo/redo history. The Open picker opens from the topbar or `Cmd/Ctrl+O`, lists directories and PDF files from the working directory, navigates folders, and replaces the current document; choosing a file while the session has marks asks for confirmation before discarding them. `,` or the topbar More button opens Settings: appearance (System follows the OS probe, plus Dark and Light), interface language (Português or English), default mark color (automatic or one of the five named colors), reading mode and a shortcut reference; changes persist immediately. Print (`Cmd/Ctrl+P` or the toolbar button) opens a full dialog with the paper preview, CUPS destinations through the native bridge, page range (all, current or from–to with inline validation), copies (1–99), orientation (automatic, portrait or landscape) and session-marks policy (include an annotated copy or omit session marks); the preview re-renders on every range, orientation, mark policy or page-pager change, and submitting builds a 200 DPI standalone selection PDF (pages, copies and orientation baked in, standard annotations and included session marks flattened into RGB page images) and spools it, reporting job IDs or CUPS errors. The chosen range, copies, orientation and marks policy are remembered when the dialog reopens on the same document and reset for a newly adopted file; Sign opens a local OpenSSL CMS verification modal for detached `/ByteRange`/`/Contents` signatures, showing signer, integrity verdict, byte coverage and technical errors; `/Sig` form fields or dictionaries without a verifiable range are reported as unsupported instead of "no signature". The verdict marks certificates expired or not yet valid on the local clock, and explicitly treats intact signatures as not publicly trusted. The verification checks cryptographic integrity and the local certificate validity window only: it does not validate certificate chains, public trust or revocation, and it does not create new digital signatures. The command-row view-mode button (or the palette's page-mode action) toggles between single-page view and continuous scrolling: continuous mode lays out all pages per-page with shared zoom/rotation, virtualizes rendering and painting to visible pages (find highlights, selection and marks included), supports drag selection and wheel scrolling on any page, re-anchors on page jumps, and keeps its mode and scroll position per tab. All visible UI strings, palette entries, modals, status and error messages are localized in Portuguese and English.
- **System integration (POC):** Settings → Leitura and the command palette offer "Definir como leitor padrão…" / "Set as default reader…". On Linux the native helper checks for an installed `tsurupdf.desktop` entry and runs `xdg-mime default tsurupdf.desktop application/pdf` (`scripts/install-linux-desktop.sh [--force] [path-to-tsuro-app]` writes the per-user entry with `Path` set to the repo root and refuses to replace a foreign entry without `--force`); on macOS it returns the Finder instructions; on Windows it opens `ms-settings:defaultapps`. Startup arguments skip launcher flags and decode `file://` URLs before opening the first PDF (`probe <pdf> --default-reader` exercises the native registration path). Drag and drop and the macOS app menu and TCC shortcuts remain outside this MVP (Blood's file-drop capability is still reserved).
- **Updates:** Settings → Updates picks the Stable or Nightly channel and checks it on click; a Linux tarball install also checks once at startup and shows the update pill in the topbar through the offer, download/verification and ready-on-close states. A Linux tarball install can update itself; see [Updates](#updates).
- **Windows package (POC):** `scripts/bundle-windows.ps1` builds the app with `blood build app` and produces a CurrentUser NSIS installer under `dist/` with `tsuro-app.exe`, `VERSION`, `assets/`, `samples/`, `THIRD_PARTY_NOTICES.md` and `licenses/`. The Blood Windows UI targets native D3D12/DirectWrite, so the bundle has no external DLL; printing uses winspool/GDI with `Windows.Data.Pdf`, signature verification uses CryptoAPI, and SHA-256 for update verification uses Windows CNG (`bcrypt`, no external dependency). Update checks run on Windows as well; installing updates from the app remains Linux-only.
- **PDF engine** (`sumi/`, package `sumi`, 墨, ink): pure-Blood engine built on Blood's `pdf` and `image` packages. The engine can unlock RC4, AES-128, and V5 AES-256 encrypted PDFs with revisions R5 and R6 (`sumi.unlock`); the app accepts an empty user password, asks for the user password when one is required, and shows a localized message for unsupported encryption. Explicit `/Crypt` stream filters, `/Identity` or `/None` crypt filters, non-Standard security handlers, and `/EncryptMetadata false` remain unsupported. It parses page geometry, content tokens, streams (Flate, ASCII85, ASCIIHex, RunLength, LZW, predictors, DCTDecode JPEG, CCITTFaxDecode Group 3 and 4), paths, fills, strokes, colors, text (TrueType subsets, WinAnsi/ToUnicode, standard 14 fallback), Form XObjects, image XObjects (DeviceGray/RGB/CMYK, ICCBased by channel count, CalGray/CalRGB, Indexed palettes and SMask opacity), clipping and page labels. DCTDecode grayscale/RGB JPEGs are decoded through Blood's `image` package, while baseline sequential 4-component CMYK JPEGs are decoded by `sumi/cmyk_jpeg.blood` to raw CMYK samples (Adobe YCCK converted); both apply `/Decode` before color conversion. Progressive CMYK and a `/ColorTransform` that disagrees with the JPEG markers fail as unsupported instead of rendering wrong colors. `sumi/ccitt.blood` decodes T.4/T.6 1-bit images for `/K < 0`, `/K = 0` and `/K > 0`, honoring `/Columns`, `/Rows`, `/BlackIs1`, `/EncodedByteAlign`, `/EndOfLine` and `/EndOfBlock`; scans with `/BlackIs1 true` or `false` render with the standard `/Decode` inversion. JBIG2Decode and JPXDecode images are skipped so an unsupported image filter does not abort the page. Page annotations (highlight, underline, strikeout, ink, shapes, lines, text/stamp markers) are parsed and painted on top of rendered pages, using `/AP` normal appearance streams when present and falling back to synthetic drawing. Text extraction feeds Find and the palette: `extract_text`, `find_text`, `match_spans`, `match_rects`, `find_matches` and `match_excerpt` return page text, hit counts, match ranges/boxes, highlight rectangles and excerpt windows; folding covers ASCII and Latin-1 case and diacritics. Signature extraction (`sumi/sign.blood`) reads detached `/ByteRange`/`/Contents` entries and detects `/Type /Sig` dictionaries or `/FT /Sig` fields even when their ranges cannot be verified. The print builder (`sumi/print.blood`) renders selected pages at 200 DPI, rotates for portrait/landscape, flattens RGBA onto white RGB and assembles a standalone PDF 1.4 with shared image XObjects per unique page and repeated page slots for copies.
- **Probe** (`probe/`): headless CLI that renders a page to PNG (`probe <pdf> <png> [page] [zoom] [--fonts]`) and inspects extracted text, matches, outlines, marks or the native bridges (`probe <pdf> --text <page>`, `probe <pdf> --find <query>`, `probe <pdf> --outline`, `probe <pdf> --save <out.pdf> <page> <x> <y> <w> <h>`, `--printers`, `--verify`, `--spool <printer>`, `--default-reader`), used to check engine and native output without the window; `scripts/install-linux-desktop.sh [--force] [path-to-tsuro-app]` installs the per-user Linux desktop entry for default-reader registration, and `scripts/test-install-linux-desktop.sh` checks its escaping, `Path` and overwrite guard.
- **Native bridge** (`native/`, package `tsuro.native`): FFI C shims compiled per platform; on Linux/macOS they `dlopen` CUPS (`libcups`) for printer listing/spooling and OpenSSL `libcrypto` for detached CMS verification (including certificate clock checks), so no CUPS/OpenSSL headers are needed at build time. Linux also checks installed desktop entries and invokes `xdg-mime` to set the default PDF reader; Windows opens the default-apps settings page via ShellExecute. On Windows, printing lists printers through winspool, rasterizes the print PDF with the OS renderer (`Windows.Data.Pdf`) and sends it with GDI, and CMS verification uses CryptoAPI (`crypt32`); no extra DLLs are needed. The signer subject there uses Windows attribute names (`S=`, `E=`) where OpenSSL prints `ST=` and `emailAddress=`. The bridge is tested in C on CI (`native/tests/windows_test.c`); the Windows app builds with Blood 0.0.22, and SHA-256 for update verification uses Windows CNG (`bcrypt`).

## Repository layout

| Path | What it is |
| --- | --- |
| `app/` | Blood package `tsuro`, entry `tsuro.main`. Desktop UI: window, chrome, sidebar/thumbnails, theme tokens, i18n, icon loading, page labels, zoom, single/continuous view modes, find, selection/marks, Open picker, settings. |
| `sumi/` | Blood package `sumi` (墨, ink). Pure-Blood PDF engine: page count, geometry, paths, content tokens, raster and canvas rotation, streams, fonts, images, annotations, text extraction/search, labels and print selection PDF assembly. No I/O. |
| `native/` | Blood package `tsuro.native`: FFI bindings and C shims (`src/unix.c`, `src/windows.c`), CUPS or winspool/GDI printing, OpenSSL or CryptoAPI CMS verification, system theme probe and default-reader registration; the update flow runs from `app/` with `curl` and `tar`, using the bridge only for streaming SHA-256 (`tsuro_native_sha256_file`). |
| `probe/` | Headless CLI for rendering (`probe <pdf> <png> [page] [zoom] [--fonts]`), text (`--text <page>`), find (`--find <query>`), outline (`--outline`), saving a highlighted copy (`--save`), and native checks (`--printers`, `--verify`, `--spool <printer>`, `--default-reader`). |
| `scripts/install-linux-desktop.sh` | POC Linux user desktop entry installer (`~/.local/share/applications/tsurupdf.desktop`) with repo-root `Path`, escaped `Exec` and a foreign-entry overwrite guard (`--force` replaces). `scripts/test-install-linux-desktop.sh` covers the installer paths. |
| `scripts/bundle-linux.sh` | Builds `tsuro.main` with `blood build app` and packs `dist/TsuruPDF-blood-{version}-x86_64-unknown-linux-gnu.tar.xz` (`tsuro-app` launcher, `tsuro-app.bin`, `VERSION`, `libwgpu_native.so`, `assets/`, `samples/`, `scripts/install-linux-desktop.sh`, `THIRD_PARTY_NOTICES.md`, `licenses/`). `scripts/test-bundle-linux.sh [path-to-tsuro-app]` checks the tarball and launches the extracted app on X11. |
| `scripts/bundle-macos.sh` | Builds `tsuro.main` and `probe.main` with `blood build` and packs `dist/TsuruPDF Blood.app` plus `dist/TsuruPDF-blood-{version}-aarch64-apple-darwin.dmg` (compiled `tsuro-app` launcher, `tsuro-app.bin`, `probe`, `Info.plist`, `TsuruPDF.icns`, `VERSION`, `libwgpu_native.dylib`, `assets/`, `samples/`, `THIRD_PARTY_NOTICES.md`, `licenses/`). `scripts/test-bundle-macos.sh [path-to-app-bin] [path-to-probe] [path-to-dmg]` checks the DMG, ad-hoc signature, launcher, PDF document type and bundled probe. |
| `scripts/bundle-windows.ps1` | Builds `tsuro.main` with `blood build app` and packs the CurrentUser NSIS installer `dist/TsuruPDF-blood-{version}-x86_64-pc-windows-msvc-setup.exe` (`tsuro-app.exe`, `VERSION`, `assets/`, `samples/`, `THIRD_PARTY_NOTICES.md`, `licenses/`, Start Menu shortcut, per-user uninstaller). The Windows UI links the native D3D12/DirectWrite shell, so no external DLL is bundled. `scripts/test-bundle-windows.ps1 [-Installer path]` silently installs the installer, launches the installed app to check its window opens, verifies uninstall keeps foreign files, and runs the headless `probe.exe`. |
| `scripts/windows/tsuro.nsi` | NSIS script for the CurrentUser installer (`%LOCALAPPDATA%\Programs\TsuruPDF Blood`, no admin, per-user `.pdf` handler registration); `bundle-windows.ps1` passes the version and staging directory. |
| `THIRD_PARTY_NOTICES.md` | Index of third-party components distributed in the official packages, with upstream and license references. |
| `licenses/` | Full license texts shipped with every package: Blood (MIT), wgpu-native (MIT and Apache-2.0); Inter's OFL text is in `assets/fonts/OFL.txt`. |
| `assets/fonts/` | Inter Regular, Medium, SemiBold and Bold, with `OFL.txt`. |
| `assets/icons/ori/` | Ori icon set (`*.svg`) and `catalog.tsv`. |
| `assets/brand/` | TsuruPDF · Blood logos and `README.md`. |
| `samples/` | Sample PDFs for manual checks: `guia-folio.pdf`, `sumario-folio.pdf`, `contrato-assinado.pdf`. Read-only fixtures. |
| `workspace.blood` | Blood workspace with members `app`, `sumi`, `probe` and `native`. |
| `package.lock` | Locked Blood dependencies. |

## Requirements

- [Blood](https://github.com/anomalyco/blood) 0.0.22 (pre-alpha) on `PATH`.
- macOS, Linux or Windows.
- Runtime libraries for print/sign on Linux/macOS: CUPS (`libcups.so.2` / `libcups.2.dylib`) and OpenSSL `libcrypto` (3.x or compatible); both are loaded dynamically and absent libraries produce a graceful error. Windows print/sign uses only components that ship with Windows.
- Blood dependencies `ui`, `ui.app`, `svg` and `pdf` (declared in `app/package.blood` and `sumi/package.blood`, locked in `package.lock`). `blood` fetches them on first use.
- Linux UI builds also need Wayland/XCB/xkbcommon/dbus, FreeType, HarfBuzz and Fontconfig development headers, wgpu-native v29 headers in `/usr/local/include/webgpu` and `libwgpu_native.so` in `/usr/local/lib`; `scripts/bundle-linux.sh` copies that library into the tarball.
- macOS packaging requires macOS arm64 with the Xcode Command Line Tools and wgpu-native v29's `libwgpu_native.dylib` in `/usr/local/lib` (headers in `/usr/local/include/webgpu`); `scripts/bundle-macos.sh` compiles the launcher and copies the dylib into `Contents/Frameworks`.
- Windows UI builds need Visual Studio C++ Build Tools with the Windows SDK and LLVM (`clang.exe` and `lld-link.exe`); the UI uses the native D3D12/DirectWrite shell (no wgpu-native DLL). The NSIS installer build needs `makensis` (for example `choco install nsis`).

## Commands

Run everything from the repository root:

```sh
export PATH=$HOME/.blood/bin:$PATH

blood check                        # typecheck and ownership check
blood test                         # run all tests in app and sumi
blood build app -o tsuro-app      # build app entry tsuro.main -> ./tsuro-app
./tsuro-app                        # start the app
./scripts/bundle-linux.sh          # Linux tarball in dist/TsuruPDF-blood-{version}-x86_64-unknown-linux-gnu.tar.xz
./scripts/test-bundle-linux.sh     # test the tarball with ./tsuro-app (or pass a prebuilt binary)
./scripts/bundle-macos.sh          # macOS .app and DMG in dist/TsuruPDF-blood-{version}-aarch64-apple-darwin.dmg
./scripts/test-bundle-macos.sh     # test the DMG with ./tsuro-app and ./probe (or pass prebuilt binaries)
```

On Windows (PowerShell):

```powershell
powershell -ExecutionPolicy Bypass -File scripts/bundle-windows.ps1                 # NSIS installer in dist/TsuruPDF-blood-{version}-x86_64-pc-windows-msvc-setup.exe
powershell -ExecutionPolicy Bypass -File scripts/test-bundle-windows.ps1            # silent install, launch, uninstall and probe.exe
```

`blood build tsuro.main -o tsuro-app` is equivalent to `blood build app -o tsuro-app`.

The Linux tarball extracts to `TsuruPDF-blood-{version}/` with `tsuro-app`, `tsuro-app.bin`, `VERSION`, `libwgpu_native.so`, `assets/`, `samples/`, `scripts/install-linux-desktop.sh`, `THIRD_PARTY_NOTICES.md` and `licenses/`. To open PDFs with a double click, run `./scripts/install-linux-desktop.sh` from the extracted directory (run it again if you move the directory). Run it from the extracted directory so assets and sample PDFs resolve from the working directory; the `tsuro-app` launcher puts its own directory first on `LD_LIBRARY_PATH` for the bundled `libwgpu_native.so`.

The Windows setup is a CurrentUser NSIS installer (no admin): it installs `tsuro-app.exe`, `VERSION`, `assets/`, `samples/`, `THIRD_PARTY_NOTICES.md` and `licenses/` under `%LOCALAPPDATA%\Programs\TsuruPDF Blood`, adds a Start Menu shortcut and a per-user uninstaller, and registers TsuruPDF Blood as a PDF handler (the person still picks the default in Windows). It also accepts `/S` for silent install and `/D=<path>` for another destination; uninstall deletes only the files the installer laid down (leaving user files and preferences intact).

```sh
tar -xJf dist/TsuruPDF-blood-0.1.0-x86_64-unknown-linux-gnu.tar.xz
cd TsuruPDF-blood-0.1.0
./tsuro-app samples/guia-folio.pdf
```

The macOS DMG opens to `TsuruPDF Blood.app` and an `Applications` symlink; drag the app there. The app bundle ships a compiled `tsuro-app` launcher as `CFBundleExecutable` (LaunchServices rejects script executables), `tsuro-app.bin` in `Contents/MacOS`, `libwgpu_native.dylib` in `Contents/Frameworks`, and `assets/`, `samples/`, `VERSION`, `THIRD_PARTY_NOTICES.md` and `licenses/` in `Contents/Resources`. Its `Info.plist` declares PDF as a supported document type with `LSHandlerRank` `Alternate`, so macOS offers TsuruPDF Blood under "Open with" without taking over the default on install. The launcher resolves relative document arguments against the caller's directory, then changes into `Contents/Resources` before executing the binary so the relative `assets/` and `samples/` paths resolve. `Contents/MacOS/probe` can be run from that directory for headless checks:

```sh
cd "/Applications/TsuruPDF Blood.app/Contents/Resources"
../MacOS/probe samples/guia-folio.pdf /tmp/out.png
```

The DMG is ad-hoc signed, not notarized: on first launch, right-click the app and choose Open. The macOS runner is headless, so packaging checks cover the DMG, signature, launcher path and bundled probe, not an on-screen window.

**Development runs from the repository root.** Fonts are loaded from `assets/fonts/Inter-*.ttf` and icons from `assets/icons/ori/<name>.svg` relative to the working directory, not relative to the binary or to `app/`. Packaged builds resolve assets without that: on Windows `asset_root()` in `app/asset_path.blood` uses the executable's directory, the Linux launcher runs from the extracted tarball directory, and the macOS launcher changes into `Contents/Resources` before executing the binary.

## Updates

Settings → Updates has a Stable/Nightly selector, saved in the prefs file as `channel=stable|nightly`. Without the key, a build whose version contains `-nightly.` follows Nightly and any other follows Stable. "Verificar atualização…" / "Check for updates…" reads `releases/latest` on Stable and the highest published `-nightly.` release on Nightly.

On an install that can update itself (Linux tarball), the app checks the selected channel once at startup and keeps an update pill in the topbar between the theme and Settings buttons through every visible state. For an available offer it reads "Nova versão vX.Y.Z" / "New version vX.Y.Z" (or "Voltar para vX.Y.Z" / "Switch to vX.Y.Z" when a nightly offers the stable version); while downloading or verifying it reads "Baixando vX.Y.Z…" / "Downloading vX.Y.Z…"; when the download is ready but the app must wait for the window to close it becomes the accent pill "Atualiza ao fechar" / "Updates on close" with a restart icon. On a narrow window the offer and progress pills drop the words and keep `vX.Y.Z` (then shrink to the download icon), while the ready-on-close pill keeps its words and shrinks to the restart icon. Clicking it opens Settings scrolled to Updates; the check never downloads or installs anything until you press "Atualizar e reiniciar" / "Update and restart".

In Settings → Updates, the status line on an install that can update itself reads "Versão X.Y.Z disponível." / "Version X.Y.Z is available." without a URL; a build that cannot install updates still points to the releases page. Check and install errors are painted in the danger ink. While a download or verification is running, the channel selector and "Verificar atualização…" / "Check for updates…" are disabled and a "Cancelar download" / "Cancel download" button replaces the install action; cancelling returns to the offer and removes the staging directory (including when the window closes with a cancel pending).

"Atualizar e reiniciar" / "Update and restart" is offered on Linux when the running binary is `tsuro-app.bin` beside the `tsuro-app` launcher, as in the tarball. It:

1. downloads `SHA256SUMS` and the tarball with `curl` into `.update-<pid>/` inside the install directory;
2. checks the SHA-256 with the system `libcrypto` (`tsuro_native_sha256_file`, streaming in 64 KiB chunks instead of loading the file whole) and unpacks with `tar` (needs `xz`);
3. writes a `swap` marker naming every entry it will replace, then renames the new `tsuro-app.bin`, `tsuro-app`, `libwgpu_native.so`, `assets/` and `VERSION` over the old ones (dropping a stale `VERSION` if the new bundle has none), restoring them if a rename fails; swaps are serialized by the non-blocking `.tsurupdf-update.lock` so two windows never mix release files;
4. starts the new launcher on the open document.

An existing `samples/` folder and files the bundle does not ship are left alone. Files you added inside `assets/` are removed with the old `assets/`.

On startup the app recovers the install directory before reading `VERSION`: a leftover `.update-*` directory carrying a `swap` marker is rolled back from the marker, and a markerless stage is removed when its pid is no longer alive (a live pid's stage is left alone). The marker records whether each entry existed before (`=`) or was added by the bundle (`+`), and the restore is idempotent, so a retry after a crash mid-restore keeps entries already restored even if `new/<name>` vanished; a failed rollback keeps the marker, and a new download is refused while a pending marker cannot be recovered. Recovery removes the marker before deleting the stage, and if the marker cannot be removed it keeps the whole stage for the next attempt. Failed downloads, verifications and swaps remove their staging directory; a swap whose rollback failed keeps it for the next startup.

The app does not restart by itself while another tab has unsaved marks, a note is being typed, the print dialog is open or the recovery journal could not be written for the active tab's unsaved marks. In those cases it still downloads and verifies the update, shows "Atualiza ao fechar" / "Updates on close", and installs it when you close the window.

A nightly build also shows "Voltar para a versão estável" / "Return to the stable version", which switches to Stable and installs its latest release. An older release is never installed otherwise.

macOS and Windows also check Stable and Nightly and point to the releases page; they do not install updates from the app.

The check against a checksum from the same release catches a broken or truncated download. It is not a signature.

Release contract:

| Channel | Tag | Assets |
| --- | --- | --- |
| Stable | `vX.Y.Z` | `TsuruPDF-blood-X.Y.Z-x86_64-unknown-linux-gnu.tar.xz`, `TsuruPDF-blood-X.Y.Z-aarch64-apple-darwin.dmg`, `TsuruPDF-blood-X.Y.Z-x86_64-pc-windows-msvc-setup.exe`, `SHA256SUMS` |
| Nightly (prerelease) | `vX.Y.(Z+1)-nightly.<yyyymmdd>.<run>` | `TsuruPDF-blood-X.Y.(Z+1)-nightly.<yyyymmdd>.<run>-x86_64-unknown-linux-gnu.tar.xz`, `TsuruPDF-blood-X.Y.(Z+1)-nightly.<yyyymmdd>.<run>-aarch64-apple-darwin.dmg`, `TsuruPDF-blood-X.Y.(Z+1)-nightly.<yyyymmdd>.<run>-x86_64-pc-windows-msvc-setup.exe`, `SHA256SUMS` |

`scripts/bundle-linux.sh`, `scripts/bundle-macos.sh` and `scripts/bundle-windows.ps1` write `VERSION` from `app/package.blood`; the Linux tarball and the macOS `.app` (`Contents/Resources/VERSION` and `Info.plist`) report that version, and the Windows installer ships `VERSION`. `APP_VERSION` (`app/update.blood`) is the fallback when `VERSION` is missing, and a test keeps it equal to `app/package.blood`. Only a Linux tarball install can download and install updates; checks run on Linux, macOS and Windows.

## Documentation

- [AGENTS.md](AGENTS.md) — repository rules and conventions for contributors and agents.
- [app/AGENTS.md](app/AGENTS.md) — `app/` package notes.
- [sumi/AGENTS.md](sumi/AGENTS.md) — `sumi/` package notes.
- [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) — licenses of third-party components shipped in the official packages.
- [assets/brand/README.md](assets/brand/README.md) — logo files and artwork notes.

## License

MIT, see [LICENSE](LICENSE). Third-party components are listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
