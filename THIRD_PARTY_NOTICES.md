# Third-party notices — TsuruPDF · Blood

This file ships in every official package (Linux tarball, macOS `.app`/DMG and Windows installer) alongside `licenses/`. It lists the third-party components distributed with the application. TsuruPDF Blood itself is licensed under the MIT License; its text ships alongside this file as `LICENSE`.

## Inter fonts (bundled)

Files: `assets/fonts/Inter-Regular.ttf`, `assets/fonts/Inter-Medium.ttf`, `assets/fonts/Inter-SemiBold.ttf`, `assets/fonts/Inter-Bold.ttf`, `assets/fonts/OFL.txt`.
Copyright (c) 2016 The Inter Project Authors (https://github.com/rsms/inter).
Licensed under the SIL Open Font License, Version 1.1; full text in `assets/fonts/OFL.txt`.

## wgpu-native v29.0.0.0 (bundled on Linux and macOS)

Files: `libwgpu_native.so` (Linux tarball), `Contents/Frameworks/libwgpu_native.dylib` (macOS `.app` and DMG).
Upstream: https://github.com/gfx-rs/wgpu-native
Copyright (c) 2021 The gfx-rs developers.
Dual-licensed under MIT (`licenses/WGPU-NATIVE-MIT.txt`) or Apache License 2.0 (`licenses/WGPU-NATIVE-APACHE.txt`), at your option.

## Blood 0.0.22 (compiled into the application binary)

Files: `tsuro-app.bin` (Linux and macOS), `tsuro-app.exe` (Windows), including the Blood `ui`, `ui.app`, `svg` and `pdf` packages.
Upstream: https://github.com/anomalyco/blood
Copyright (c) 2026 Anomaly.
Licensed under the MIT License; full text in `licenses/BLOOD-MIT.txt`, also published at https://github.com/anomalyco/blood/blob/main/LICENSE and https://github.com/anomalyco/blood/blob/main/THIRD-PARTY-NOTICES.md.

## OS-provided components (not bundled)

Printing, CMS verification, hashing and windowing use system libraries loaded at runtime: CUPS (`libcups`) and OpenSSL `libcrypto` on Linux/macOS; winspool, GDI, `Windows.Data.Pdf`, CryptoAPI (`crypt32`), CNG (`bcrypt`) and `shell32` on Windows. Wayland, XCB, xkbcommon, dbus, FreeType, HarfBuzz and Fontconfig come from the Linux system. These components are supplied by the operating system and are not redistributed in the packages.

## Build-time tools (not bundled)

NSIS (Windows installer), `hdiutil`/`codesign`/`iconutil`/`sips` (macOS DMG), `tar`/`xz` (Linux tarball) and `clang`/`lld-link` are used to build the packages and are not distributed with the application.
