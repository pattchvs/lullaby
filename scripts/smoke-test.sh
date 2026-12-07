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
repo=$(cd "$(dirname "$0")/.." && pwd)
sample=$repo/synfig-core/examples/candy.sif
# The studio shows a modal warning for scenes in an older format (as the Synfig
# samples are), which would stop the load; the UI check uses a current one.
scene=$repo/tests/scenes/smoke.sif
mkdir -p "$out"

for file in "$sample" "$scene"; do
	png=$out/$(basename "$file" .sif).png
	echo "Rendering $file"
	"$renderer" -i "$file" -o "$png" --time 0
	test -s "$png"
done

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
