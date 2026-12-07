#!/usr/bin/env bash
# Turn a Linux benchmark bundle (the AppImage plus lullaby-bench, as stored by CI)
# into a folder that bench/run.py accepts as a build.
#
# Usage: bench/unpack.sh <bundle-dir>
set -euo pipefail
cd "$1"
chmod +x ./*.AppImage lullaby-bench.bin
./*.AppImage --appimage-extract >/dev/null
mv lullaby-bench.bin squashfs-root/usr/bin/lullaby-bench
for program in lullaby-render lullaby-bench; do
	cat > "$program" <<LAUNCHER
#!/bin/bash
export APPDIR="$PWD/squashfs-root"
for hook in "\$APPDIR"/apprun-hooks/*.sh; do . "\$hook"; done
export LD_LIBRARY_PATH="\$APPDIR/usr/lib:\${LD_LIBRARY_PATH:-}"
exec "\$APPDIR/usr/bin/$program" "\$@"
LAUNCHER
	chmod +x "$program"
done
