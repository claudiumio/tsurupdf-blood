#!/usr/bin/env bash
# Synthetic-PDF memory harness for the TsuruPDF engine (probe).
#
# Generates synthetic PDFs (1k/10k text pages, a big multi-image file, one
# giant skewed image) and measures the peak RSS of open, render, text, find,
# unlock, print, multi-tab and repeated work. Each measurement runs in its own
# probe process, which reports VmHWM/VmRSS from /proc/self/status (Linux).
# Nothing here touches samples/.
#
# Usage: bash scripts/mem-harness.sh [probe-bin] [work-dir]
# Env overrides: TEXT_SMALL_PAGES, TEXT_BIG_PAGES, BIG_PAGES, BIG_IMG_W,
# BIG_IMG_H, BIG_IMG_PAGES, GIANT_W, GIANT_H, TABS (img|big), TAB_COUNT,
# REPEAT, FIND_PAGES.
set -euo pipefail

PROBE=${1:-./probe}
WORK=${2:-$PWD/.mem-harness}
TEXT_SMALL_PAGES=${TEXT_SMALL_PAGES:-1000}
TEXT_BIG_PAGES=${TEXT_BIG_PAGES:-10000}
BIG_PAGES=${BIG_PAGES:-1000}
BIG_IMG_W=${BIG_IMG_W:-1200}
BIG_IMG_H=${BIG_IMG_H:-1200}
BIG_IMG_PAGES=${BIG_IMG_PAGES:-50}
GIANT_W=${GIANT_W:-6000}
GIANT_H=${GIANT_H:-5500}
TABS=${TABS:-img}
TAB_COUNT=${TAB_COUNT:-3}
REPEAT=${REPEAT:-30}
FIND_PAGES=${FIND_PAGES:-1000}

if [ ! -x "$PROBE" ]; then
  echo "probe binary not found or not executable: $PROBE" >&2
  exit 1
fi
mkdir -p "$WORK"
RESULTS="$WORK/results.txt"
: > "$RESULTS"

measure() {
  local name=$1
  shift
  local log="$WORK/$name.log"
  if ! "$@" > "$log" 2>&1; then
    echo "FAIL $name (see $log)" >&2
    cat "$log" >&2
    return 1
  fi
  local mem
  mem=$(grep -E 'peak_rss_kb=' "$log" | tail -n 1 || true)
  printf '%-28s %s\n' "$name" "${mem:-no-memory-line}" | tee -a "$RESULTS"
}

echo "# work dir: $WORK"
echo "# synthetic PDFs"
measure gen-tiny "$PROBE" --gen "$WORK/tiny.pdf" 1 0 0 0
measure gen-text-1k "$PROBE" --gen "$WORK/text-1k.pdf" "$TEXT_SMALL_PAGES" 0 0 0
measure gen-text-10k "$PROBE" --gen "$WORK/text-10k.pdf" "$TEXT_BIG_PAGES" 0 0 0
measure gen-giant-image "$PROBE" --gen "$WORK/giant-image.pdf" 1 "$GIANT_W" "$GIANT_H" 1
measure gen-big "$PROBE" --gen "$WORK/big.pdf" "$BIG_PAGES" "$BIG_IMG_W" "$BIG_IMG_H" "$BIG_IMG_PAGES"
ls -lh "$WORK"/*.pdf | awk '{print "# " $5, $9}'

echo "# open / info"
measure baseline-open "$PROBE" "$WORK/tiny.pdf" --info
measure open-text-10k "$PROBE" "$WORK/text-10k.pdf" --info
measure open-big "$PROBE" "$WORK/big.pdf" --info

echo "# outline"
measure outline-text-10k "$PROBE" "$WORK/text-10k.pdf" --outline

echo "# render"
measure render-text-10k-p0 "$PROBE" "$WORK/text-10k.pdf" "$WORK/p0.png" 0 1.0
measure render-text-10k-p0-z2 "$PROBE" "$WORK/text-10k.pdf" "$WORK/p0z2.png" 0 2.0
measure render-giant-image "$PROBE" "$WORK/giant-image.pdf" "$WORK/giant.png" 0 1.0
measure render-big-img-p0 "$PROBE" "$WORK/big.pdf" "$WORK/big0.png" 0 1.0

echo "# text / search"
measure text-text-10k-p0 "$PROBE" "$WORK/text-10k.pdf" --text 0
if [ "$FIND_PAGES" -le 1000 ]; then
  measure find-text-1k "$PROBE" "$WORK/text-1k.pdf" --find "brown fox"
fi

echo "# unlock (unencrypted copy path)"
measure unlock-big "$PROBE" "$WORK/big.pdf" --unlock

echo "# print"
measure print-1page "$PROBE" "$WORK/text-10k.pdf" --print "$WORK/print1.pdf" 0 1 1 auto
measure print-10pages "$PROBE" "$WORK/text-10k.pdf" --print "$WORK/print10.pdf" 0 10 1 auto
measure print-giant-image "$PROBE" "$WORK/giant-image.pdf" --print "$WORK/printgiant.pdf" 0 1 1 auto

echo "# multiple resident tabs while each renders page 0"
if [ "$TABS" = "big" ]; then
  measure tabs-big "$PROBE" "$WORK/big.pdf" --tabs "$TAB_COUNT" 0
else
  measure tabs-giant-image "$PROBE" "$WORK/giant-image.pdf" --tabs "$TAB_COUNT" 0
fi

echo "# repeated render/text/find on one document (accumulation check)"
measure repeat-text-1k "$PROBE" "$WORK/text-1k.pdf" --repeat "$REPEAT" 0

echo "# results written to $RESULTS"
