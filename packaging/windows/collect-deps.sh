#!/usr/bin/env bash
# Usage: collect-deps.sh <staged-install-dir>   (run inside MSYS2)
set -euo pipefail
trap 'echo "collect-deps.sh: failed at line $LINENO: $BASH_COMMAND" >&2' ERR

stage=$(cygpath -u "$1")
lullaby=$(find "$stage" -name lullaby.exe -print -quit)
bin=$(dirname "$lullaby")

echo "Staged install: $stage (bin: $bin, prefix: $MINGW_PREFIX)"
cp "$MINGW_PREFIX/bin/ffmpeg.exe" "$MINGW_PREFIX/bin/ffprobe.exe" "$bin/"

# ldd already reports indirect dependencies, so one pass over everything is enough.
export PATH="$bin:$MINGW_PREFIX/bin:$PATH"
# ldd fails on some files; that must not abort the whole packaging.
{
	find "$(dirname "$bin")" \( -iname '*.exe' -o -iname '*.dll' \) -print0 |
		xargs -0 -n1 ldd 2>/dev/null || true
} |
	awk '$2 == "=>" { print $3 }' |
	{ grep -i -E "^$MINGW_PREFIX/" || true; } |
	sort -u |
	while read -r dll; do
		cp -n "$dll" "$bin/" || true
	done
