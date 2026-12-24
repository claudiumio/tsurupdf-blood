#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
app="${1:-$root/tsuro-app}"
if [[ "$app" != /* ]]; then
  app="$PWD/$app"
fi
if [[ ! -x "$app" ]]; then
  echo "error: executable not found or not executable: $app" >&2
  echo "usage: $0 [path-to-tsuro-app]" >&2
  exit 1
fi

data_home="${XDG_DATA_HOME:-$HOME/.local/share}"
dir="$data_home/applications"
mkdir -p "$dir"
icon="$root/assets/brand/tsuru-blood-icon-1024.png"
escaped_app="${app//\\/\\\\}"
escaped_app="${escaped_app//\"/\\\"}"

cat > "$dir/tsurupdf.desktop" <<DESKTOP
[Desktop Entry]
Type=Application
Name=TsuruPDF
Comment=Fast, lean PDF reader
Exec="$escaped_app" %F
Icon=$icon
Terminal=false
Categories=Office;Viewer;
MimeType=application/pdf;
DESKTOP

echo "installed $dir/tsurupdf.desktop -> $app"
