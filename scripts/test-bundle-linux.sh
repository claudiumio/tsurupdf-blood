#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
binary="${1:-${TSURO_APP_BIN:-$root/tsuro-app}}"
if [[ ! -x "$binary" ]]; then
  echo "usage: $0 [path-to-compiled-tsuro-app]" >&2
  exit 1
fi
binary="$(cd "$(dirname "$binary")" && pwd)/$(basename "$binary")"

tmp="$(mktemp -d)"
app_pid=""
cleanup() {
  if [[ -n "$app_pid" ]]; then
    kill "$app_pid" 2>/dev/null || true
    wait "$app_pid" 2>/dev/null || true
  fi
  rm -rf "$tmp"
}
trap cleanup EXIT

fake="$tmp/repo"
mkdir -p "$fake/scripts" "$fake/app" "$tmp/bin"
cp "$root/scripts/bundle-linux.sh" "$root/scripts/install-linux-desktop.sh" "$fake/scripts/"
cp "$root/LICENSE" "$root/THIRD_PARTY_NOTICES.md" "$fake/"
cp -R "$root/licenses" "$fake/licenses"
cp -R "$root/assets" "$root/samples" "$fake/"
cp "$root/app/package.blood" "$fake/app/"

cat > "$tmp/bin/blood" <<'STUB_EOF'
#!/bin/sh
set -eu
out=""
while [ $# -gt 0 ]; do
  case "$1" in
    -o) out="$2"; shift 2 ;;
    *) shift ;;
  esac
done
[ -n "$out" ] || { echo "stub blood: missing -o" >&2; exit 1; }
cp "$TEST_APP_BIN" "$out"
STUB_EOF
chmod +x "$tmp/bin/blood"

PATH="$tmp/bin:$PATH" TEST_APP_BIN="$binary" "$fake/scripts/bundle-linux.sh" > "$tmp/bundle.log"

version="$(sed -n 's/^[[:space:]]*version:[[:space:]]*"\([^"]*\)".*/\1/p' "$root/app/package.blood" | head -1)"
tarball="$fake/dist/TsuruPDF-blood-$version-x86_64-unknown-linux-gnu.tar.xz"
[[ -f "$tarball" ]]

mkdir -p "$tmp/out"
tar -xJf "$tarball" -C "$tmp/out"
extracted="$tmp/out/TsuruPDF-blood-$version"
[[ -x "$extracted/tsuro-app" ]]
[[ -x "$extracted/tsuro-app.bin" ]]
[[ "$(cat "$extracted/VERSION")" == "$version" ]]
[[ -f "$extracted/libwgpu_native.so" ]]
[[ -f "$extracted/assets/fonts/Inter-Regular.ttf" ]]
[[ -f "$extracted/assets/icons/ori/catalog.tsv" ]]
[[ -f "$extracted/samples/guia-folio.pdf" ]]
[[ -f "$extracted/LICENSE" ]]
[[ -f "$extracted/THIRD_PARTY_NOTICES.md" ]]
[[ -f "$extracted/licenses/BLOOD-MIT.txt" ]]
[[ -f "$extracted/licenses/WGPU-NATIVE-MIT.txt" ]]
[[ -f "$extracted/licenses/WGPU-NATIVE-APACHE.txt" ]]

XDG_DATA_HOME="$tmp/xdg" "$extracted/scripts/install-linux-desktop.sh" >/dev/null
desktop="$tmp/xdg/applications/tsurupdf.desktop"
grep -qFx "Exec=$extracted/tsuro-app %F" "$desktop"
grep -qFx "Path=$extracted" "$desktop"
grep -qFx "Icon=$extracted/assets/brand/tsuru-blood-icon-1024.png" "$desktop"
grep -qFx "MimeType=application/pdf;" "$desktop"

mkdir -p "$tmp/elsewhere"
launcher_log="$tmp/launcher.log"
(
  cd "$tmp/elsewhere" || exit 1
  LD_DEBUG=libs timeout 5 "$extracted/tsuro-app" >/dev/null 2>"$launcher_log"
) || true
grep -qF "search path=$extracted" "$launcher_log"
grep -qF "calling init: $extracted/libwgpu_native.so" "$launcher_log"

if [[ -n "${DISPLAY:-}" ]] && command -v xdotool >/dev/null 2>&1; then
  home="$tmp/home"
  xauthority="${XAUTHORITY:-$HOME/.Xauthority}"
  mkdir -p "$home"
  (
    cd "$extracted" || exit 1
    exec env HOME="$home" XAUTHORITY="$xauthority" "$extracted/tsuro-app" samples/guia-folio.pdf
  ) > "$tmp/app.log" 2>&1 &
  app_pid=$!
  window=""
  for _ in $(seq 1 50); do
    if ! kill -0 "$app_pid" 2>/dev/null; then
      echo "app exited before opening a window:" >&2
      cat "$tmp/app.log" >&2
      exit 1
    fi
    window="$(xdotool search --onlyvisible --pid "$app_pid" 2>/dev/null | head -1 || true)"
    if [[ -n "$window" ]]; then
      break
    fi
    sleep 0.2
  done
  if [[ -z "$window" ]]; then
    echo "app did not open an X11 window within 10s" >&2
    cat "$tmp/app.log" >&2
    exit 1
  fi
  title="$(xdotool getwindowname "$window" 2>/dev/null || true)"
  case "$title" in
    *TsuruPDF*) ;;
    *)
      echo "unexpected window title: $title" >&2
      exit 1
      ;;
  esac
  kill "$app_pid" 2>/dev/null || true
  wait "$app_pid" 2>/dev/null || true
  app_pid=""
else
  echo "skip: X11 window check needs DISPLAY and xdotool"
fi

echo "ok bundle-linux.sh"
