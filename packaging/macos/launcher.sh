#!/bin/sh
# Entry point of the app bundle: point every library at the bundled data.
RES=$(cd "$(dirname "$0")/../Resources" && pwd)
CACHE="$HOME/Library/Caches/Lullaby"
mkdir -p "$CACHE"

export PATH="$RES/bin:$PATH"
# Do not export PYTHONHOME here: PythonEngine sets PyConfig.home internally for the
# embedded interpreter, whereas exporting PYTHONHOME breaks external python3 plugins
# (e.g. .xstage import) whenever system python3 has a different minor version.
export PYTHONDONTWRITEBYTECODE=1
export SYNFIG_ROOT="$RES"
export SYNFIG_MODULE_LIST="$RES/etc/synfig_modules.cfg"
export XDG_DATA_DIRS="$RES/share"
export GTK_EXE_PREFIX="$RES"
export GTK_DATA_PREFIX="$RES"
export GSETTINGS_SCHEMA_DIR="$RES/share/glib-2.0/schemas"
export FONTCONFIG_PATH="$RES/etc/fonts"
export MLT_REPOSITORY="$RES/lib/mlt"
export MLT_DATA="$RES/share/mlt"
export MLT_PROFILES_PATH="$RES/share/mlt/profiles"
export MAGICK_CONFIGURE_PATH="$RES/etc/ImageMagick"
export MAGICK_CODER_MODULE_PATH="$RES/lib/magick-coders"
export GDK_PIXBUF_MODULEDIR="$RES/lib/pixbuf-loaders"
export GDK_PIXBUF_MODULE_FILE="$CACHE/gdk-pixbuf-loaders.cache"
"$RES/bin/gdk-pixbuf-query-loaders" > "$GDK_PIXBUF_MODULE_FILE"

# LULLABY_TOOL runs another bundled program (e.g. lullaby-render).
exec "$RES/bin/${LULLABY_TOOL:-lullaby}" "$@"
