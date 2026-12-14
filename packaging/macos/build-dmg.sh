#!/usr/bin/env bash
# Build the (unsigned) macOS .dmg from a finished CMake build tree.
#
# Usage: packaging/macos/build-dmg.sh <build-dir> <output-file>
set -euo pipefail

here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../.." && pwd)
build_dir=$(cd "$1" && pwd)
output=$2
brew_prefix=$(brew --prefix)

stage=$build_dir/dmg
app=$stage/Lullaby.app
res=$app/Contents/Resources
rm -rf "$stage"
mkdir -p "$app/Contents/MacOS" "$res/bin" "$res/lib" "$res/share" "$res/etc"

cmake --install "$build_dir" --prefix "$res" >/dev/null

cp "$here/launcher.sh" "$app/Contents/MacOS/Lullaby"
chmod +x "$app/Contents/MacOS/Lullaby"
cp "$here/Info.plist" "$app/Contents/Info.plist"
iconset=$build_dir/Lullaby.iconset
mkdir -p "$iconset"
for size in 16 32 128 256 512; do
	cp "$repo/synfig-studio/images/lullaby/icon-$size.png" "$iconset/icon_${size}x${size}.png"
	cp "$repo/synfig-studio/images/lullaby/icon-$((size * 2)).png" "$iconset/icon_${size}x${size}@2x.png"
done
iconutil -c icns -o "$res/Lullaby.icns" "$iconset"

# Programs and plugins that dependency scanning cannot discover on its own.
for tool in ffmpeg ffprobe gdk-pixbuf-query-loaders; do
	cp -L "$brew_prefix/bin/$tool" "$res/bin/"
done

mkdir -p "$res/lib/pixbuf-loaders"
for loader in "$brew_prefix"/lib/gdk-pixbuf-2.0/*/loaders/*.so; do
	cp -L "$loader" "$res/lib/pixbuf-loaders/"
done

mlt=$(brew --prefix mlt)
mkdir -p "$res/lib/mlt"
for module in core avformat sdl2 xml resample; do
	cp -L "$mlt"/lib/mlt*/libmlt$module.* "$res/lib/mlt/"
done
cp -RL "$mlt"/share/mlt* "$res/share/mlt"
# Homebrew's SDL2 is sdl2-compat, which loads libSDL3.dylib at startup from its own folder
# and shows a blocking error dialog when it is missing.
cp -L "$(brew --prefix sdl3)/lib/libSDL3.dylib" "$res/lib/libSDL3.dylib"

magick=$(brew --prefix imagemagick)
mkdir -p "$res/lib/magick-coders" "$res/etc/ImageMagick"
find -L "$magick/lib/ImageMagick" -path '*/coders/*' -type f -exec cp {} "$res/lib/magick-coders/" \;
find -L "$magick/etc" "$magick/share" "$magick/lib" -name '*.xml' -exec cp {} "$res/etc/ImageMagick/" \;

cp -RL "$brew_prefix/etc/fonts" "$res/etc/"
mkdir -p "$res/share/glib-2.0/schemas" "$res/share/icons"
cp "$brew_prefix/share/glib-2.0/schemas/gschemas.compiled" "$res/share/glib-2.0/schemas/"
cp -RL "$brew_prefix/share/icons/Adwaita" "$res/share/icons/"
# Merge with the application icons installed by CMake.
mkdir -p "$res/share/icons/hicolor"
cp -L "$brew_prefix/share/icons/hicolor/index.theme" "$res/share/icons/hicolor/"

# Bundle Homebrew Python stdlib for the embedded interpreter (T2.4).
pybin="$brew_prefix/bin/python3"
[ -x "$pybin" ] || pybin=python3
pyver=$("$pybin" -c 'import sys; print(f"{sys.version_info.major}.{sys.version_info.minor}")')
pystdlib=$("$pybin" -c 'import sysconfig; print(sysconfig.get_path("stdlib"))')
pyplatlib=$("$pybin" -c 'import sysconfig; print(sysconfig.get_path("platstdlib"))')
mkdir -p "$res/lib/python$pyver"
cp -RL "$pystdlib/." "$res/lib/python$pyver/"
if [ "$pyplatlib" != "$pystdlib" ] && [ -d "$pyplatlib" ]; then
	cp -RL "$pyplatlib/." "$res/lib/python$pyver/"
fi
rm -rf "$res/lib/python$pyver"/{test,tests,idlelib,tkinter,turtledemo,ensurepip,venv,site-packages}
rm -f "$res/lib/python$pyver/lib-dynload"/_tkinter*.so
find "$res/lib/python$pyver" -type d -name "__pycache__" -exec rm -rf {} +

python3 "$here/bundle.py" "$res" "$brew_prefix"
codesign --force --sign - "$app"

ln -s /Applications "$stage/Applications"
rm -f "$output"
# macOS GitHub runners occasionally return transient EBUSY ("Resource busy") from hdiutil.
for attempt in 1 2 3; do
	if hdiutil create -volname Lullaby -srcfolder "$stage" -format UDZO "$output"; then
		break
	fi
	if [ "$attempt" -eq 3 ]; then
		exit 1
	fi
	rm -f "$output"
	sleep 5
done
