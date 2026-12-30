#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
version="$(sed -n 's/^[[:space:]]*version:[[:space:]]*"\([^"]*\)".*/\1/p' "$root/app/package.blood" | head -1)"
if [[ -z "$version" ]]; then
  echo "error: could not read version from app/package.blood" >&2
  exit 1
fi
if [[ "$(uname -s)" != Linux || "$(uname -m)" != x86_64 ]]; then
  echo "error: Linux x86_64 required (got $(uname -s) $(uname -m))" >&2
  exit 1
fi

wgpu="/usr/local/lib/libwgpu_native.so"
if [[ ! -f "$wgpu" ]]; then
  echo "error: missing $wgpu (install wgpu-native v29)" >&2
  exit 1
fi
if ! command -v blood >/dev/null 2>&1; then
  echo "error: blood 0.0.22 not found on PATH" >&2
  exit 1
fi

triple="x86_64-unknown-linux-gnu"
name="TsuruPDF-blood-$version"
dist="$root/dist"
stage="$dist/$name"
out="$dist/$name-$triple.tar.xz"

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

(cd "$root" && blood build app -o "$tmp/tsuro-app")

rm -rf "$stage"
mkdir -p "$stage"
cp "$tmp/tsuro-app" "$stage/tsuro-app.bin"
printf '%s\n' "$version" > "$stage/VERSION"
cp "$wgpu" "$stage/libwgpu_native.so"
cp -R "$root/assets" "$stage/assets"
cp -R "$root/samples" "$stage/samples"
cp "$root/LICENSE" "$stage/LICENSE"
cp "$root/THIRD_PARTY_NOTICES.md" "$stage/THIRD_PARTY_NOTICES.md"
cp -R "$root/licenses" "$stage/licenses"
mkdir -p "$stage/scripts"
cp "$root/scripts/install-linux-desktop.sh" "$stage/scripts/"
cat > "$stage/tsuro-app" <<'LAUNCHER_EOF'
#!/bin/sh
here="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
LD_LIBRARY_PATH="$here${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export LD_LIBRARY_PATH
exec "$here/tsuro-app.bin" "$@"
LAUNCHER_EOF
chmod +x "$stage/tsuro-app"

rm -f "$out"
tar -cJf "$out" -C "$dist" "$name"
echo "Pronto: $out"
tar -tJf "$out"
