#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
version="$(sed -n 's/^[[:space:]]*version:[[:space:]]*"\([^"]*\)".*/\1/p' "$root/app/package.blood" | head -1)"
if [[ -z "$version" ]]; then
  echo "error: could not read version from app/package.blood" >&2
  exit 1
fi
if [[ "$(uname -s)" != Darwin || "$(uname -m)" != arm64 ]]; then
  echo "error: macOS arm64 required (got $(uname -s) $(uname -m))" >&2
  exit 1
fi

wgpu="/usr/local/lib/libwgpu_native.dylib"
if [[ ! -f "$wgpu" ]]; then
  echo "error: missing $wgpu (install wgpu-native v29)" >&2
  exit 1
fi
if ! command -v blood >/dev/null 2>&1; then
  echo "error: blood 0.0.22 not found on PATH" >&2
  exit 1
fi
for tool in cc codesign hdiutil iconutil sips; do
  if ! command -v "$tool" >/dev/null 2>&1; then
    echo "error: missing $tool" >&2
    exit 1
  fi
done

triple="aarch64-apple-darwin"
name="TsuruPDF-blood-$version"
dist="$root/dist"
app="$dist/TsuruPDF Blood.app"
out="$dist/$name-$triple.dmg"

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

(cd "$root" && blood build app -o "$tmp/tsuro-app" && blood build probe -o "$tmp/probe")

stage="$tmp/TsuruPDF Blood.app"
mkdir -p "$stage/Contents/MacOS" "$stage/Contents/Frameworks" "$stage/Contents/Resources"
mv "$tmp/tsuro-app" "$stage/Contents/MacOS/tsuro-app.bin"
mv "$tmp/probe" "$stage/Contents/MacOS/probe"
printf '%s\n' "$version" > "$stage/Contents/Resources/VERSION"
cp "$wgpu" "$stage/Contents/Frameworks/libwgpu_native.dylib"
cp -R "$root/assets" "$stage/Contents/Resources/assets"
cp -R "$root/samples" "$stage/Contents/Resources/samples"
cp "$root/LICENSE" "$stage/Contents/Resources/LICENSE"
cp "$root/THIRD_PARTY_NOTICES.md" "$stage/Contents/Resources/THIRD_PARTY_NOTICES.md"
cp -R "$root/licenses" "$stage/Contents/Resources/licenses"

iconset="$tmp/TsuruPDF.iconset"
mkdir -p "$iconset"
for spec in \
  16:icon_16x16 32:icon_16x16@2x \
  32:icon_32x32 64:icon_32x32@2x \
  128:icon_128x128 256:icon_128x128@2x \
  256:icon_256x256 512:icon_256x256@2x \
  512:icon_512x512 1024:icon_512x512@2x; do
  size="${spec%%:*}"
  file="${spec##*:}"
  sips -z "$size" "$size" "$root/assets/brand/tsuru-blood-icon-1024.png" --out "$iconset/$file.png" >/dev/null
done
iconutil -c icns "$iconset" -o "$stage/Contents/Resources/TsuruPDF.icns"

cat > "$tmp/launcher.c" <<'LAUNCHER_C_EOF'
#include <limits.h>
#include <mach-o/dyld.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv) {
    (void)argc;
    char exe[PATH_MAX];
    uint32_t size = sizeof(exe);
    if (_NSGetExecutablePath(exe, &size) != 0) {
        fprintf(stderr, "tsuro-app: executable path too long\n");
        return 1;
    }
    char resolved[PATH_MAX];
    if (realpath(exe, resolved) == NULL) {
        fprintf(stderr, "tsuro-app: could not resolve executable path\n");
        return 1;
    }
    char *slash = strrchr(resolved, '/');
    if (slash == NULL) {
        fprintf(stderr, "tsuro-app: invalid executable path\n");
        return 1;
    }
    *slash = '\0';
    char bin[PATH_MAX];
    char resources_raw[PATH_MAX];
    char frameworks_raw[PATH_MAX];
    if (snprintf(bin, sizeof(bin), "%s/tsuro-app.bin", resolved) >= (int)sizeof(bin) ||
        snprintf(resources_raw, sizeof(resources_raw), "%s/../Resources", resolved) >= (int)sizeof(resources_raw) ||
        snprintf(frameworks_raw, sizeof(frameworks_raw), "%s/../Frameworks", resolved) >= (int)sizeof(frameworks_raw)) {
        fprintf(stderr, "tsuro-app: path too long\n");
        return 1;
    }
    char resources[PATH_MAX];
    char frameworks[PATH_MAX];
    if (realpath(resources_raw, resources) == NULL || realpath(frameworks_raw, frameworks) == NULL) {
        fprintf(stderr, "tsuro-app: missing bundle resources\n");
        return 1;
    }
    char cwd[PATH_MAX];
    if (getcwd(cwd, sizeof(cwd)) == NULL) {
        perror("tsuro-app: getcwd");
        return 1;
    }
    char **args = calloc((size_t)argc + 1u, sizeof(char *));
    if (args == NULL) {
        fprintf(stderr, "tsuro-app: out of memory\n");
        return 1;
    }
    args[0] = bin;
    int passthrough = 0;
    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        if (!passthrough && strcmp(arg, "--") == 0) {
            passthrough = 1;
            args[i] = argv[i];
            continue;
        }
        if (!passthrough && (arg[0] == '-' || strncmp(arg, "file://", 7) == 0)) {
            args[i] = argv[i];
            continue;
        }
        if (arg[0] == '/' || arg[0] == '\0') {
            args[i] = argv[i];
            continue;
        }
        size_t len = strlen(cwd) + strlen(arg) + 2u;
        char *absolute = malloc(len);
        if (absolute == NULL) {
            fprintf(stderr, "tsuro-app: out of memory\n");
            return 1;
        }
        snprintf(absolute, len, "%s/%s", cwd, arg);
        args[i] = absolute;
    }
    args[argc] = NULL;
    const char *existing = getenv("DYLD_LIBRARY_PATH");
    if (existing != NULL && existing[0] != '\0') {
        size_t len = strlen(frameworks) + strlen(existing) + 2;
        char *joined = malloc(len);
        if (joined == NULL) {
            fprintf(stderr, "tsuro-app: out of memory\n");
            return 1;
        }
        snprintf(joined, len, "%s:%s", frameworks, existing);
        setenv("DYLD_LIBRARY_PATH", joined, 1);
        free(joined);
    } else {
        setenv("DYLD_LIBRARY_PATH", frameworks, 1);
    }
    if (chdir(resources) != 0) {
        perror("tsuro-app: chdir");
        return 1;
    }
    execv(bin, args);
    perror("tsuro-app: exec tsuro-app.bin");
    return 1;
}
LAUNCHER_C_EOF
cc -O2 -Wall -Wextra -Werror -o "$stage/Contents/MacOS/tsuro-app" "$tmp/launcher.c"

cat > "$stage/Contents/Info.plist" <<PLIST_EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>CFBundleExecutable</key>
  <string>tsuro-app</string>
  <key>CFBundleIdentifier</key>
  <string>dev.tsuru.reader.blood</string>
  <key>CFBundleName</key>
  <string>TsuruPDF Blood</string>
  <key>CFBundleDisplayName</key>
  <string>TsuruPDF Blood</string>
  <key>CFBundleIconFile</key>
  <string>TsuruPDF</string>
  <key>CFBundleVersion</key>
  <string>${version}</string>
  <key>CFBundleShortVersionString</key>
  <string>${version}</string>
  <key>CFBundlePackageType</key>
  <string>APPL</string>
  <key>LSMinimumSystemVersion</key>
  <string>13.0</string>
  <key>NSHighResolutionCapable</key>
  <true/>
  <key>CFBundleDocumentTypes</key>
  <array>
    <dict>
      <key>CFBundleTypeName</key>
      <string>PDF</string>
      <key>CFBundleTypeRole</key>
      <string>Viewer</string>
      <key>LSHandlerRank</key>
      <string>Alternate</string>
      <key>LSItemContentTypes</key>
      <array>
        <string>com.adobe.pdf</string>
      </array>
      <key>CFBundleTypeExtensions</key>
      <array>
        <string>pdf</string>
      </array>
    </dict>
  </array>
</dict>
</plist>
PLIST_EOF

chmod +x "$stage/Contents/MacOS/tsuro-app" "$stage/Contents/MacOS/tsuro-app.bin" "$stage/Contents/MacOS/probe"
codesign --force --sign - "$stage/Contents/Frameworks/libwgpu_native.dylib"
codesign --force --sign - "$stage/Contents/MacOS/tsuro-app.bin"
codesign --force --sign - "$stage/Contents/MacOS/probe"
codesign --force --sign - "$stage/Contents/MacOS/tsuro-app"
codesign --force --sign - "$stage"

mkdir -p "$dist"
rm -rf "$app"
mv "$stage" "$app"

dmg_stage="$tmp/dmg"
mkdir -p "$dmg_stage"
cp -R "$app" "$dmg_stage/"
ln -s /Applications "$dmg_stage/Applications"
rm -f "$out"
hdiutil create -volname "TsuruPDF Blood" -srcfolder "$dmg_stage" -ov -format UDZO "$out" >/dev/null

echo "Pronto: $app"
echo "Pronto: $out"
