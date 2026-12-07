#!/usr/bin/env bash
# Regenerates the committed brand images from the SVGs in brand/.
# Needs rsvg-convert, ImageMagick and the Fredoka font installed.
# Run after changing anything in brand/ and commit the result.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
brand=$root/brand
out=$root/synfig-studio/images/lullaby
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
mkdir -p "$out"

fc-list | grep -qi fredoka || { echo "Install the Fredoka font first" >&2; exit 1; }
magick=$(command -v magick || command -v convert)

# App icon. 32 px and below use the moon only (brand/BRAND.md).
for size in 16 24 32 48 64 128 256 512 1024; do
	src=$brand/lullaby-app-icon.svg
	[ "$size" -le 32 ] && src=$brand/lullaby-app-icon-small.svg
	rsvg-convert -w "$size" -h "$size" "$src" -o "$out/icon-$size.png"
done
"$magick" "$out"/icon-{16,24,32,48,64,128,256}.png "$out/lullaby.ico"

symbol() { # <x> <y> <scale>
	cat <<SVG
<g transform="translate($1 $2) scale($3)">
<path d="M38 6a26 26 0 1 0 20 42A22 22 0 1 1 38 6z" fill="#FFF7EE"/>
<path d="M14 40c5-6 9-6 14 0s9 6 14 0" fill="none" stroke="#E596C4" stroke-width="5" stroke-linecap="round"/>
</g>
SVG
}
word() { # <x> <y> <size> <fill>
	echo "<text x=\"$1\" y=\"$2\" text-anchor=\"middle\" font-family=\"Fredoka\" font-weight=\"700\" font-size=\"$3\" fill=\"$4\">lullaby</text>"
}
svg() { # <width> <height> <background> <body> <output>
	cat > "$tmp/image.svg" <<SVG
<svg xmlns="http://www.w3.org/2000/svg" width="$1" height="$2"><rect width="$1" height="$2" fill="$3"/>$4</svg>
SVG
	rsvg-convert "$tmp/image.svg" -o "$5"
}

# Splash screen: same 300x400 as Synfig's; the version label sits near the bottom.
svg 300 400 "#73A7B3" "$(symbol 54 60 3)$(word 150 315 72 '#FFF7EE')" "$out/splash_screen.png"

# Installer bitmaps (NSIS needs 24-bit BMP).
svg 164 314 "#73A7B3" "$(symbol 34 60 1.5)$(word 82 210 40 '#FFF7EE')" "$tmp/welcome.png"
"$magick" "$tmp/welcome.png" -alpha off "BMP3:$root/packaging/nsis/lullaby-welcomefinish.bmp"
svg 150 57 "#73A7B3" "$(symbol 6 8 0.65)$(word 96 40 30 '#FFF7EE')" "$tmp/header.png"
"$magick" "$tmp/header.png" -alpha off "BMP3:$root/packaging/nsis/lullaby-header.bmp"
