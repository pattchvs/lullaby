#!/usr/bin/env bash
# Build the Linux AppImage from a finished CMake build tree.
#
# Usage: packaging/linux/build-appimage.sh <build-dir> <output-file>
# The build must be configured with -DCMAKE_INSTALL_PREFIX=/usr.
# Written for Ubuntu 24.04; the AppImage needs a glibc at least as new as the
# build machine's.
set -euo pipefail

LINUXDEPLOY_TAG=1-alpha-20251107-1
GTK_PLUGIN_COMMIT=7a3fbc31a9e5075073ff8790f26effbac5f84453

build_dir=$(realpath "$1")
output=$(realpath -m "$2")
work=$build_dir/appimage
appdir=$work/AppDir
multiarch=$(gcc -print-multiarch)
libdir=/usr/lib/$multiarch

rm -rf "$work"
mkdir -p "$appdir"
DESTDIR=$appdir cmake --install "$build_dir" >/dev/null

wget -q -O "$work/linuxdeploy-x86_64.AppImage" \
	"https://github.com/linuxdeploy/linuxdeploy/releases/download/$LINUXDEPLOY_TAG/linuxdeploy-x86_64.AppImage"
wget -q -O "$work/linuxdeploy-plugin-gtk.sh" \
	"https://raw.githubusercontent.com/linuxdeploy/linuxdeploy-plugin-gtk/$GTK_PLUGIN_COMMIT/linuxdeploy-plugin-gtk.sh"
chmod +x "$work"/linuxdeploy*

desktop=$appdir/usr/share/applications/io.github.pattchvs.Lullaby.desktop
# CMake writes an absolute icon path; appimagetool needs the icon name.
sed -i 's/^Icon=.*/Icon=io.github.pattchvs.Lullaby/' "$desktop"

# Libraries loaded at runtime, which dependency scanning cannot see.
# MLT: only the modules sound playback and import need (the rest pull in Qt etc.).
mkdir -p "$appdir/usr/lib/mlt-7" "$appdir/usr/share"
for module in core avformat sdl2 xml resample; do
	cp "$libdir/mlt-7/libmlt$module.so" "$appdir/usr/lib/mlt-7/"
done
cp -r /usr/share/mlt-7 "$appdir/usr/share/"

magick=$(basename "$(ls -d $libdir/ImageMagick-*)")
mkdir -p "$appdir/usr/lib/$magick" "$appdir/usr/etc"
cp -r "$libdir/$magick"/modules-*/coders "$appdir/usr/lib/$magick/"
cp -rL /etc/ImageMagick-* "$appdir/usr/etc/ImageMagick"

# linuxdeploy leaves libjack to the host, but the studio cannot start without it
# and not every desktop has it. Ship a copy that is only used when it is missing.
mkdir -p "$appdir/usr/optional"
cp -L "$libdir/libjack.so.0" "$appdir/usr/optional/"

# Bundle Python stdlib for the embedded interpreter (T2.4), excluding test/GUI bloat.
pyver=$(python3 -c 'import sys; print(f"{sys.version_info.major}.{sys.version_info.minor}")')
pystdlib=$(python3 -c 'import sysconfig; print(sysconfig.get_path("stdlib"))')
pyplatlib=$(python3 -c 'import sysconfig; print(sysconfig.get_path("platstdlib"))')
mkdir -p "$appdir/usr/lib/python$pyver"
cp -a "$pystdlib/." "$appdir/usr/lib/python$pyver/"
if [ "$pyplatlib" != "$pystdlib" ] && [ -d "$pyplatlib" ]; then
	cp -a "$pyplatlib/." "$appdir/usr/lib/python$pyver/"
fi
rm -rf "$appdir/usr/lib/python$pyver"/{test,tests,idlelib,tkinter,turtledemo,ensurepip,distutils,venv}
find "$appdir/usr/lib/python$pyver" -type d -name "__pycache__" -exec rm -rf {} +

mkdir -p "$appdir/apprun-hooks"
cat > "$appdir/apprun-hooks/lullaby.sh" <<HOOK
# Set by the GTK hook; it would override the light/dark preference.
unset GTK_THEME
export PATH="\$APPDIR/usr/bin:\$PATH"
# Do not export PYTHONHOME here: PythonEngine sets PyConfig.home internally for the
# embedded interpreter, whereas exporting PYTHONHOME breaks external python3 plugins
# whenever host python3 has a different minor version.
export PYTHONDONTWRITEBYTECODE=1
export SYNFIG_ROOT="\$APPDIR/usr"
export SYNFIG_MODULE_LIST="\$APPDIR/usr/etc/synfig_modules.cfg"
export MLT_REPOSITORY="\$APPDIR/usr/lib/mlt-7"
export MLT_DATA="\$APPDIR/usr/share/mlt-7"
export MLT_PROFILES_PATH="\$APPDIR/usr/share/mlt-7/profiles"
export MAGICK_CONFIGURE_PATH="\$APPDIR/usr/etc/ImageMagick"
export MAGICK_CODER_MODULE_PATH="\$APPDIR/usr/lib/$magick/coders"
if ! PATH="\$PATH:/sbin:/usr/sbin" ldconfig -p | grep -q 'libjack\\.so\\.0 '; then
	export LD_LIBRARY_PATH="\${LD_LIBRARY_PATH:+\$LD_LIBRARY_PATH:}\$APPDIR/usr/optional"
fi
HOOK

deploy_only=()
for dir in "$appdir/usr/lib/synfig/modules" "$appdir/usr/lib/mlt-7" "$appdir/usr/lib/$magick/coders" "$appdir/usr/lib/python$pyver/lib-dynload"; do
	deploy_only+=(--deploy-deps-only "$dir")
done

export APPIMAGE_EXTRACT_AND_RUN=1 # CI and containers have no FUSE
export DEPLOY_GTK_VERSION=3
export LD_LIBRARY_PATH=$appdir/usr/lib
export LDAI_OUTPUT=$output
cd "$work"
./linuxdeploy-x86_64.AppImage \
	--appdir "$appdir" \
	--executable "$appdir/usr/bin/lullaby" \
	--executable "$appdir/usr/bin/lullaby-render" \
	--executable /usr/bin/ffmpeg \
	--executable /usr/bin/ffprobe \
	"${deploy_only[@]}" \
	--desktop-file "$desktop" \
	--icon-file "$appdir/usr/share/icons/hicolor/scalable/apps/io.github.pattchvs.Lullaby.svg" \
	--plugin gtk \
	--output appimage
