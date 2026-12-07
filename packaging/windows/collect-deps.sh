#!/usr/bin/env bash
# Usage: collect-deps.sh <staged-install-dir>   (run inside MSYS2)
set -euo pipefail

stage=$(cygpath -u "$1")
synfig=$(find "$stage" -name synfig.exe -print -quit)
bin=$(dirname "$synfig")
mlt=/opt/mlt-7.28.0

cp "$MINGW_PREFIX/bin/ffmpeg.exe" "$MINGW_PREFIX/bin/ffprobe.exe" "$bin/"

# ldd already reports indirect dependencies, so one pass over everything is enough.
export PATH="$bin:$MINGW_PREFIX/bin:$mlt:$PATH"
find "$(dirname "$bin")" \( -iname '*.exe' -o -iname '*.dll' \) -print0 |
	xargs -0 -n1 ldd 2>/dev/null |
	awk '$2 == "=>" { print $3 }' |
	grep -i -E "^($MINGW_PREFIX|$mlt)/" |
	sort -u |
	while read -r dll; do
		cp -n "$dll" "$bin/" || true
	done
