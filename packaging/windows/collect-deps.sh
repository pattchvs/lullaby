#!/usr/bin/env bash
# Usage: collect-deps.sh <staged-install-dir>   (run inside MSYS2)
set -euo pipefail
trap 'echo "collect-deps.sh: failed at line $LINENO: $BASH_COMMAND" >&2' ERR

stage=$(cygpath -u "$1")
# CPack is a native program, so it passes MINGW_PREFIX on as D:/..., while ldd
# prints /ucrt64/...
MINGW_PREFIX=$(cygpath -u "$MINGW_PREFIX")
lullaby=$(find "$stage" -name lullaby.exe -print -quit)
bin=$(dirname "$lullaby")

echo "Staged install: $stage (bin: $bin, prefix: $MINGW_PREFIX)"
cp "$MINGW_PREFIX/bin/ffmpeg.exe" "$MINGW_PREFIX/bin/ffprobe.exe" "$bin/"

# ldd already reports indirect dependencies, so one pass over everything is enough.
export PATH="$bin:$MINGW_PREFIX/bin:$PATH"
# It fails on some files; that must not abort the whole packaging.
deps=$(
	{
		find "$(dirname "$bin")" \( -iname '*.exe' -o -iname '*.dll' \) -print0 |
			xargs -0 -n1 ldd 2>/dev/null || true
	} |
		awk '$2 == "=>" { print $3 }' |
		{ grep -i -E "^$MINGW_PREFIX/" || true; } |
		sort -u
)
# ffmpeg.exe alone needs dozens of DLLs that CMake does not install.
if [ -z "$deps" ]; then
	echo "collect-deps.sh: ldd found no DLL under $MINGW_PREFIX" >&2
	exit 1
fi
echo "Adding $(wc -l <<< "$deps") DLLs"
while read -r dll; do
	[ -e "$bin/$(basename "$dll")" ] || cp "$dll" "$bin/"
done <<< "$deps"
