#!/usr/bin/env python3
"""Regenerate the committed brand images from the SVGs in brand/.

Needs PyGObject with GdkPixbuf (and its SVG loader) and ImageMagick for the
.ico and the installer bitmaps. Run after changing anything in brand/ and
commit the result.
"""
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

import gi

gi.require_version("GdkPixbuf", "2.0")
from gi.repository import GdkPixbuf  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
BRAND = ROOT / "brand"
OUT = ROOT / "synfig-studio" / "images" / "lullaby"
NSIS = ROOT / "packaging" / "nsis"
BLUE = 0x73A7B3


def svg(name, width, height=-1):
    return GdkPixbuf.Pixbuf.new_from_file_at_scale(str(BRAND / name), width, height, True)


def canvas(width, height, rgb):
    pb = GdkPixbuf.Pixbuf.new(GdkPixbuf.Colorspace.RGB, True, 8, width, height)
    pb.fill((rgb << 8) | 0xFF)
    return pb


def paste(dest, src, x, y):
    src.composite(dest, x, y, src.get_width(), src.get_height(), x, y, 1, 1,
                  GdkPixbuf.InterpType.BILINEAR, 255)


def centered(dest, src, y):
    paste(dest, src, (dest.get_width() - src.get_width()) // 2, y)


def main():
    magick = shutil.which("magick") or shutil.which("convert")
    if not magick:
        sys.exit("Install ImageMagick first")
    OUT.mkdir(parents=True, exist_ok=True)

    # App icon: the same art at every size, as on the logo sheet (screen 13)
    sizes = (16, 24, 32, 48, 64, 128, 256, 512, 1024)
    for size in sizes:
        svg("lullaby-app-icon.svg", size, size).savev(str(OUT / f"icon-{size}.png"), "png", [], [])
    subprocess.run([magick] + [str(OUT / f"icon-{s}.png") for s in sizes if s <= 256]
                   + [str(OUT / "lullaby.ico")], check=True)

    # Splash art, drawn at 2x: the window paints it at 480 x 300 and adds the
    # version, the task and the progress bar on top (splash.cpp)
    splash = canvas(960, 600, BLUE)
    centered(splash, svg("lullaby-logo-on-blue.svg", 560), 150)
    splash.savev(str(OUT / "splash_screen.png"), "png", [], [])

    # Installer bitmaps (NSIS needs 24-bit BMP)
    with tempfile.TemporaryDirectory() as tmp:
        welcome = canvas(164, 314, BLUE)
        centered(welcome, svg("lullaby-symbol-on-blue.svg", 96, 96), 70)
        centered(welcome, svg("lullaby-logo-on-blue.svg", 136), 190)
        header = canvas(150, 57, BLUE)
        paste(header, svg("lullaby-logo-on-blue.svg", 126), 12, 7)
        for pb, name in ((welcome, "lullaby-welcomefinish.bmp"), (header, "lullaby-header.bmp")):
            png = Path(tmp) / (name + ".png")
            pb.savev(str(png), "png", [], [])
            subprocess.run([magick, str(png), "-alpha", "off", "BMP3:" + str(NSIS / name)], check=True)


if __name__ == "__main__":
    main()
