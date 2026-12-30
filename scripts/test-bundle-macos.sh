#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
if [[ "$(uname -s)" != Darwin || "$(uname -m)" != arm64 ]]; then
  echo "error: macOS arm64 required (got $(uname -s) $(uname -m))" >&2
  exit 1
fi
binary="${1:-${TSURO_APP_BIN:-$root/tsuro-app}}"
probe_binary="${2:-${TSURO_PROBE_BIN:-$root/probe}}"
dmg="${3:-}"
if [[ ! -x "$binary" || ! -x "$probe_binary" ]]; then
  echo "usage: $0 [path-to-compiled-tsuro-app] [path-to-compiled-probe] [path-to-bundle-dmg]" >&2
  exit 1
fi
binary="$(cd "$(dirname "$binary")" && pwd)/$(basename "$binary")"
probe_binary="$(cd "$(dirname "$probe_binary")" && pwd)/$(basename "$probe_binary")"
if [[ -n "$dmg" && ! -f "$dmg" ]]; then
  echo "error: missing DMG: $dmg" >&2
  exit 1
fi

tmp="$(mktemp -d)"
mounted=""
cleanup() {
  if [[ -n "$mounted" ]]; then
    hdiutil detach "$mounted" -quiet 2>/dev/null || hdiutil detach "$mounted" -force -quiet 2>/dev/null || true
    mounted=""
  fi
  rm -rf "$tmp"
}
trap cleanup EXIT

version="$(sed -n 's/^[[:space:]]*version:[[:space:]]*"\([^"]*\)".*/\1/p' "$root/app/package.blood" | head -1)"
if [[ -z "$version" ]]; then
  echo "error: could not read version from app/package.blood" >&2
  exit 1
fi

attach() {
  local image="$1" mountpoint="$2"
  mkdir -p "$mountpoint"
  hdiutil attach -nobrowse -readonly -mountpoint "$mountpoint" "$image" >/dev/null
  mounted="$mountpoint"
}

detach() {
  if [[ -n "$mounted" ]]; then
    hdiutil detach "$mounted" -quiet
    mounted=""
  fi
}

verify_app() {
  local app="$1" png="$2" log="$3"
  local plist="$app/Contents/Info.plist"
  [[ -d "$app" ]]
  [[ -f "$plist" ]]
  plutil -lint "$plist" >/dev/null
  [[ "$(plutil -extract CFBundleExecutable raw -o - "$plist")" == "tsuro-app" ]]
  [[ "$(plutil -extract CFBundleIdentifier raw -o - "$plist")" == "dev.tsuru.reader.blood" ]]
  [[ "$(plutil -extract CFBundleShortVersionString raw -o - "$plist")" == "$version" ]]
  [[ "$(plutil -extract CFBundleVersion raw -o - "$plist")" == "$version" ]]
  grep -qF "<string>com.adobe.pdf</string>" "$plist"
  grep -qF "<string>Alternate</string>" "$plist"
  [[ -x "$app/Contents/MacOS/tsuro-app" ]]
  [[ -x "$app/Contents/MacOS/tsuro-app.bin" ]]
  [[ -x "$app/Contents/MacOS/probe" ]]
  [[ -f "$app/Contents/Frameworks/libwgpu_native.dylib" ]]
  [[ -f "$app/Contents/Resources/TsuruPDF.icns" ]]
  [[ "$(cat "$app/Contents/Resources/VERSION")" == "$version" ]]
  [[ -f "$app/Contents/Resources/assets/fonts/Inter-Regular.ttf" ]]
  [[ -f "$app/Contents/Resources/assets/icons/ori/catalog.tsv" ]]
  [[ -f "$app/Contents/Resources/samples/guia-folio.pdf" ]]
  [[ -f "$app/Contents/Resources/LICENSE" ]]
  [[ -f "$app/Contents/Resources/THIRD_PARTY_NOTICES.md" ]]
  [[ -f "$app/Contents/Resources/licenses/BLOOD-MIT.txt" ]]
  [[ -f "$app/Contents/Resources/licenses/WGPU-NATIVE-MIT.txt" ]]
  [[ -f "$app/Contents/Resources/licenses/WGPU-NATIVE-APACHE.txt" ]]
  codesign --verify --deep --strict "$app"
  (
    cd "$app/Contents/Resources" || exit 1
    "$app/Contents/MacOS/probe" samples/guia-folio.pdf "$png"
  ) > "$log"
  [[ -s "$png" ]]
  grep -qE '^pages=[0-9]+ page=0 ' "$log"
  grep -qF "out=$png" "$log"
}

fake="$tmp/repo"
mkdir -p "$fake/scripts" "$fake/app" "$tmp/bin"
cp "$root/scripts/bundle-macos.sh" "$fake/scripts/"
cp "$root/LICENSE" "$root/THIRD_PARTY_NOTICES.md" "$fake/"
cp -R "$root/licenses" "$fake/licenses"
cp -R "$root/assets" "$root/samples" "$fake/"
cp "$root/app/package.blood" "$fake/app/"

cat > "$tmp/bin/blood" <<'STUB_EOF'
#!/bin/sh
set -eu
verb="$1"; shift
entry="$1"; shift
out=""
while [ $# -gt 0 ]; do
  case "$1" in
    -o) out="$2"; shift 2 ;;
    *) shift ;;
  esac
done
[ "$verb" = "build" ] || { echo "stub blood: unexpected verb $verb" >&2; exit 1; }
[ -n "$out" ] || { echo "stub blood: missing -o" >&2; exit 1; }
case "$entry" in
  app) cp "$TEST_APP_BIN" "$out" ;;
  probe) cp "$TEST_PROBE_BIN" "$out" ;;
  *) echo "stub blood: unexpected entry $entry" >&2; exit 1 ;;
esac
STUB_EOF
chmod +x "$tmp/bin/blood"

PATH="$tmp/bin:$PATH" TEST_APP_BIN="$binary" TEST_PROBE_BIN="$probe_binary" "$fake/scripts/bundle-macos.sh" > "$tmp/bundle.log"

expected_dmg="$fake/dist/TsuruPDF-blood-$version-aarch64-apple-darwin.dmg"
[[ -f "$expected_dmg" ]]

attach "$expected_dmg" "$tmp/mount"
app="$tmp/mount/TsuruPDF Blood.app"
[[ -L "$tmp/mount/Applications" ]]
[[ "$(readlink "$tmp/mount/Applications")" == "/Applications" ]]
verify_app "$app" "$tmp/probe.png" "$tmp/probe.log"

launcher_app="$tmp/launcher-app"
cp -R "$app" "$launcher_app"
cat > "$tmp/stub.c" <<'STUB_C_EOF'
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(int argc, char **argv) {
    char cwd[PATH_MAX];
    if (getcwd(cwd, sizeof(cwd)) == NULL) return 1;
    printf("pwd=%s\n", cwd);
    for (int i = 1; i < argc; i++) {
        printf("arg%d=%s\n", i - 1, argv[i]);
    }
    const char *dyld = getenv("DYLD_LIBRARY_PATH");
    printf("dyld=%s\n", dyld != NULL ? dyld : "");
    return 0;
}
STUB_C_EOF
cc -O2 -Wall -Wextra -Werror -o "$launcher_app/Contents/MacOS/tsuro-app.bin" "$tmp/stub.c"
codesign --force --sign - "$launcher_app/Contents/MacOS/tsuro-app.bin"
mkdir -p "$tmp/elsewhere"
(
  cd "$tmp/elsewhere" || exit 1
  env -u DYLD_LIBRARY_PATH "$launcher_app/Contents/MacOS/tsuro-app" sample.pdf
) > "$tmp/launcher.log"
expected_resources="$(cd "$launcher_app/Contents/Resources" && pwd -P)"
expected_frameworks="$(cd "$launcher_app/Contents/Frameworks" && pwd -P)"
expected_caller="$(cd "$tmp/elsewhere" && pwd -P)"
grep -qF "pwd=$expected_resources" "$tmp/launcher.log"
grep -qF "arg0=$expected_caller/sample.pdf" "$tmp/launcher.log"
grep -qF "dyld=$expected_frameworks" "$tmp/launcher.log"
detach

if [[ -n "$dmg" ]]; then
  dmg="$(cd "$(dirname "$dmg")" && pwd)/$(basename "$dmg")"
  attach "$dmg" "$tmp/real-mount"
  real_app="$tmp/real-mount/TsuruPDF Blood.app"
  [[ -L "$tmp/real-mount/Applications" ]]
  verify_app "$real_app" "$tmp/real.png" "$tmp/real.log"
  probe_log="$tmp/real.log"
  detach
else
  probe_log="$tmp/probe.log"
fi

echo "version=$version"
echo "probe: $(cat "$probe_log")"
echo "ok bundle-macos.sh"
