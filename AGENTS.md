# AGENTS.md — TsuruPDF · Blood

Source of truth for agent instructions in this repository. Update this file instead of duplicating rules elsewhere.

New to Blood or to this codebase? Read [`docs/team-guide.md`](docs/team-guide.md) first: how a page gets from file to screen, Blood 0.0.22 basics and the traps that matter here.

## Mission gate

TsuruPDF is a fast, lean PDF reader: **read, annotate, mark, print. Nothing else.**

Before proposing or implementing a change, ask: does this make reading, annotating, marking or printing faster, lighter or clearer? If not, reject or defer it. No forms, cloud sync, collaboration, or suite features.

## Stack and layout

- **Language:** Blood 0.0.22 (`github.com/anomalyco/blood`), pre-alpha. Put the toolchain on `PATH` before every command:

  ```sh
  export PATH=$HOME/.blood/bin:$PATH
  ```

- **Workspace:** `workspace.blood` with members `app`, `sumi`, `probe` and `native`:
  - `app/` — package `tsuro`, entry `tsuro.main`. Desktop UI built on the Blood `ui`, `ui.app` and `svg` packages. Chrome and UI state live here; no PDF parsing.
  - `sumi/` — package `sumi` (墨, ink). Our pure-Blood PDF engine, built on the Blood `pdf` and `image` packages. Parsing, geometry, paths, content, raster, text extraction/search, detached signature extraction and `/Sig` field detection (`sumi/sign.blood`) and print selection PDF assembly (`sumi/print.blood`) live here; no I/O. DCTDecode grayscale/RGB JPEGs use Blood's `image` package; baseline sequential CMYK JPEGs use `sumi/cmyk_jpeg.blood` to produce raw CMYK samples (Adobe YCCK converted), honoring `/Decode` before `cmyk_rgba`. Progressive CMYK and mismatched `/ColorTransform` fail as unsupported.
  - `native/` — package `tsuro.native`. FFI boundary and per-platform C shims: on Linux/macOS `dlopen` CUPS for printer listing/spooling and OpenSSL `libcrypto` for CMS verification (including certificate clock checks); on Windows list printers with winspool, rasterize the print PDF with `Windows.Data.Pdf` and print it with GDI, and verify CMS with CryptoAPI (`crypt32`), all OS components (C tests in `native/tests/windows_test.c`, run by the `windows-native` CI job); `tsuro_native_prefers_dark` for System theme detection (macOS `defaults`, Linux gsettings/GTK_THEME, `TSURO_OS_THEME` override), and `tsuro_native_set_default_reader` (Linux checks `tsurupdf.desktop` in XDG dirs and runs `xdg-mime` with a bounded wait; macOS reports manual Finder instructions; Windows opens `ms-settings:defaultapps`), `parse_release` for the `/releases/latest` redirect and `tsuro_native_sha256`/`tsuro_native_sha256_file` for downloaded updates (the file variant streams 64 KiB chunks and returns the hex digest without buffering the whole file; Linux/macOS use `libcrypto`, Windows uses CNG/BCrypt from the system `bcrypt` library). On macOS, `src/macos_open.c` adds `application:openURLs:` and `application:openFiles:` to the Blood `UiAppDelegate` through the Objective-C runtime before the window opens and queues the paths for `tsuro_native_take_open_path`; `src/open_stub.c` provides no-op implementations on Linux and Windows. The update processes (`curl`, `tar`) run from `app/update_io.blood`. Windows also probes the registry AppsUseLightTheme and uses `shell32` for Settings. No crypto is hand-rolled and no CUPS/OpenSSL headers are required at build time.
  - `probe/` — package `probe`. Headless CLI for render/text/find/outline/save plus `--printers`, `--verify`, `--spool <printer>` and `--default-reader` checks.
  - `scripts/install-linux-desktop.sh` — POC Linux user desktop entry installer for default-reader registration (repo-root `Path`, escaped `Exec`, foreign-entry guard with `--force`). `scripts/test-install-linux-desktop.sh` tests it.
  - `scripts/bundle-linux.sh` — Linux x86_64 build (Blood `app`) packaged as `dist/TsuruPDF-blood-{version}-x86_64-unknown-linux-gnu.tar.xz`; `scripts/test-bundle-linux.sh` tests the tarball and launcher.
  - `scripts/bundle-macos.sh` — macOS arm64 build (`app` plus `probe`) packaged as `dist/TsuruPDF Blood.app` and `dist/TsuruPDF-blood-{version}-aarch64-apple-darwin.dmg`, with a compiled C launcher as `CFBundleExecutable`, `libwgpu_native.dylib`, assets, samples, third-party notices and version. `scripts/test-bundle-macos.sh` tests the DMG, codesign, launcher and bundled probe.
  - `scripts/bundle-windows.ps1` — builds `blood build app` and a CurrentUser NSIS installer `dist/TsuruPDF-blood-{version}-x86_64-pc-windows-msvc-setup.exe` (`tsuro-app.exe`, `VERSION`, `assets/`, `samples/`, `THIRD_PARTY_NOTICES.md`, `licenses/`; `scripts/windows/tsuro.nsi`). The Windows UI links the native D3D12/DirectWrite shell, so no external DLL is bundled. `scripts/test-bundle-windows.ps1` silently installs/uninstalls the installer, checks the installed window opens and runs `probe.exe`.
- `assets/fonts/` — Inter faces (`Inter-Regular.ttf`, `Inter-Medium.ttf`, `Inter-SemiBold.ttf`, `Inter-Bold.ttf`) and `OFL.txt`.
- `assets/icons/ori/` — Ori icon set (`*.svg`) and `catalog.tsv`.
- `assets/brand/` — TsuruPDF · Blood logos (`tsuru-blood-horizontal.png`, `tsuru-blood-icon-1024.png`, Windows `tsuru-blood-icon.ico`).
- `THIRD_PARTY_NOTICES.md` and `licenses/` — third-party component index and full license texts shipped in every official package.
- `samples/` — sample PDFs (`guia-folio.pdf`, `sumario-folio.pdf`, `contrato-assinado.pdf`). Read-only fixtures.
- `.blood/` and `package.lock` — vendored and locked dependencies. Never edit by hand.

## Commands (exact)

Run from the repository root:

```sh
export PATH=$HOME/.blood/bin:$PATH

blood check                        # typecheck and ownership
blood test                         # tests in app, sumi, native and probe
blood build app -o tsuro-app      # build tsuro.main -> ./tsuro-app
./tsuro-app                        # run the app
blood build probe -o probe         # headless probe CLI -> ./probe
./scripts/bundle-linux.sh          # Linux tarball in dist/
./scripts/test-bundle-linux.sh     # test the Linux tarball with ./tsuro-app
./scripts/bundle-macos.sh          # macOS .app and DMG in dist/ (macOS arm64, Xcode CLT)
./scripts/test-bundle-macos.sh     # test the macOS DMG with ./tsuro-app and ./probe
```

On Windows (PowerShell; needs Visual Studio C++ Build Tools, LLVM `clang.exe`/`lld-link.exe` and NSIS):

```powershell
blood pkg fetch
blood check
blood test
powershell -ExecutionPolicy Bypass -File scripts/bundle-windows.ps1
powershell -ExecutionPolicy Bypass -File scripts/test-bundle-windows.ps1
```

- **Run from the repository root during development.** `app/` loads `assets/fonts/Inter-*.ttf` and `assets/icons/ori/<name>.svg` relative to the working directory; on Windows `asset_root()` in `app/asset_path.blood` resolves them from the executable directory instead, so file associations work from any working directory. Same for `samples/`. Packaged launchers set this up: the Linux `tsuro-app` launcher runs from the extracted directory, the macOS launcher changes into `Contents/Resources`, and the Windows installer starts `tsuro-app.exe` from its install directory.
- `blood check` and `blood test` auto-sync dependencies from disk. Run both before handing work off.
- Toolchain references: `blood guide`, `blood guide language`, `blood guide traps`, `blood guide std`, `blood guide list`, `blood map`, `blood show <symbol> --sig`.

## Code style

- **Pure functions, side effects at the edges.** Computation lives in pure functions with unit tests. Window, filesystem, fonts, icon upload and the event loop stay at the edge (`app/main.blood` and the modules that declare `needs { std.sys.Fs | ui.WindowHost }`). `sumi/` has no side effects at all.
- **No duplicated code.** If a rule or helper is needed twice, move it to the package that owns the concept and call it from both places.
- **Small, reviewable diffs.** Make the smallest complete change; no speculative abstractions, dead options or boilerplate.
- **Tests next to the code.** Tests are `test "..." { ... }` blocks, usually in `*_tests.blood` files in the package namespace. Assert observable behavior, not implementation details.
- **Data conventions:** `PageNo` is 0-based; the UI displays 1-based positions. `sumi` takes and returns plain bytes and values.
- **Documentation and new comments in English.** Existing Portuguese comments predate the rewrite; leave them alone unless you are already editing that code.

## Blood 0.0.22 notes and traps

- **No `let mut`.** Local `let` bindings are mutable by default. `let mut x = 1` is rejected with `old_syntax`. Write `let x = 1`.
- **No `as` casts.** Use conversion methods: `x.to_u64()`, `x.to_u32()`, `x.to_i64()`, `x.to_f32()`, `x.to_f64()`.
- **No imports.** There is no `use` or `import`. All files of a package share one `namespace` (`namespace tsuro` in every `app/*.blood`, `namespace sumi` in every `sumi/*.blood`). Call stdlib and dependencies by full path (`std.text.trim(s)`, `ui.Window`, `svg.render`, `pdf.parse_doc`); declare dependencies in `package.blood`.
- **Loops.** Use `for` for iteration and stateful `loop (state) { ... continue(...) }` for carried state. Do not use `while` in this codebase: Blood 0.0.22 still accepts it, but the codebase idiom is `loop` / `for`.
- **Core laws.** Parameters borrow by default; `mut` / `move` are written at the call site (`f(mut x)`, `f(move x)`). Length is `.len()` (method, not field). Failures use `fails { E }`, `?`, `??`, `try { ... } catch { ... }`. Tests omit `fails` and may use `?`.
- **Syntax.** `//` and `///` comments only (no `/* */`); dot paths, never `::`; methods are `T.f`; struct/enum construction uses braces or positional variants.
- When in doubt, read `blood guide`, `blood guide language` and `blood guide traps` for the installed toolchain.

## Boundaries

- **Never modify `samples/` by hand.** They are read-only test inputs.
- **Never reintroduce a web frontend.** The UI is native Blood (`app/` on the `ui` package): no HTML/CSS/JS frontend, no webview.
- **Ask before adding dependencies** (a new `Dep` in `package.blood`) or changing `package.lock`.
- **Never edit `.blood/`** (vendored packages) or `package.lock` by hand.
- **Keep layers apart:** PDF parsing, geometry, rasterization and raw `/ByteRange` signature extraction belong in `sumi/`; UI chrome and UI state belong in `app/`; all FFI/C lives in `native/`. `app/` never calls `pdf.*` directly, and signatures verify through `tsuro.native` (OpenSSL, or CryptoAPI on Windows), never hand-rolled crypto.
- **Never commit secrets, keys or tokens.**
- **Never run destructive git commands** (`push --force`, `reset --hard`) without explicit approval.

## Commits and PRs

- Follow [Conventional Commits](https://www.conventionalcommits.org/en/v1.0.0/): `type(scope): description (#issue) (#PR)`, always in English (for example `feat(app): add page counter`, `fix(sumi): handle empty xref`).
- Breaking changes use `!` after the type/scope and a `BREAKING CHANGE:` footer.
- Keep commits focused and PR titles in the same Conventional Commits format.
- Write PR titles and descriptions in English only, with no translated section. Say what changed, how it was verified and what is out of scope.
