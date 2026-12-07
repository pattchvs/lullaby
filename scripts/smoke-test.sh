#!/usr/bin/env bash
# Check an installed package: render a sample scene, then open it in the UI.
#
# Usage: scripts/smoke-test.sh <renderer-command> <studio-command> <out-dir>
# Commands are single paths. LULLABY_SCREENSHOT may hold a command that takes
# the screenshot file name as its last argument.
set -euo pipefail

renderer=$1
studio=$2
out=$3
scene=$(cd "$(dirname "$0")/.." && pwd)/synfig-core/examples/candy.sif
mkdir -p "$out"

echo "Rendering $scene"
"$renderer" -i "$scene" -o "$out/render.png" --time 0
test -s "$out/render.png"

echo "Opening the scene in the studio"
"$studio" "$scene" > "$out/studio.log" 2>&1 &
pid=$!
sleep "${LULLABY_SMOKE_WAIT:-60}"
if ! kill -0 "$pid" 2>/dev/null; then
	echo "The studio exited early:" >&2
	cat "$out/studio.log" >&2
	exit 1
fi
if [ -n "${LULLABY_SCREENSHOT:-}" ]; then
	$LULLABY_SCREENSHOT "$out/screen.png" || echo "Screenshot failed"
fi
kill "$pid" 2>/dev/null || true
tail -n 40 "$out/studio.log"
