"""Synthetic benchmark scenes, always generated the same way.

They are written to a temporary folder by run.py instead of being committed.
"""
import math
import struct
import zlib
from pathlib import Path

HEAD = (
    '<?xml version="1.0" encoding="UTF-8"?>\n'
    '<canvas version="1.2" width="1920" height="1080" xres="2834.645752" yres="2834.645752"'
    ' view-box="-8 4.5 8 -4.5" antialias="1" fps="24.000" begin-time="0f" end-time="2s"'
    ' bgcolor="1 1 1 1">\n'
)


def real(value):
    return f'<real value="{value:.6f}"/>'


def vector(x, y):
    return f"<vector><x>{x:.6f}</x><y>{y:.6f}</y></vector>"


def color(index):
    r, g, b = (0.5 + 0.5 * math.sin(index * k) for k in (1.1, 1.7, 2.3))
    return f"<color><r>{r:.6f}</r><g>{g:.6f}</g><b>{b:.6f}</b><a>1.000000</a></color>"


def param(name, value):
    return f'<param name="{name}">{value}</param>'


def layer(kind, version, *params):
    return f'<layer type="{kind}" active="true" version="{version}">{"".join(params)}</layer>\n'


def animated(kind, values):
    """Waypoints at 0s, 1s and 2s."""
    points = "".join(
        f'<waypoint time="{second}s" before="clamped" after="clamped">{value}</waypoint>'
        for second, value in enumerate(values))
    return f'<animated type="{kind}">{points}</animated>'


def polygon(index, size, sides=12):
    points = "".join(
        "<entry>" + vector(size * (1 + 0.3 * (i % 2)) * math.cos(2 * math.pi * i / sides),
                           size * (1 + 0.3 * (i % 2)) * math.sin(2 * math.pi * i / sides)) + "</entry>"
        for i in range(sides))
    return layer("polygon", "0.1", param("color", color(index)),
                 param("vector_list", f'<dynamic_list type="vector">{points}</dynamic_list>'))


def cutout(folder):
    """200 layers: 40 moving parts, each a group with four shapes."""
    body = []
    for part in range(40):
        x, y = (part % 8 - 3.5) * 1.8, (part // 8 - 2) * 1.6
        shapes = "".join(polygon(part * 4 + i, 0.8 - 0.18 * i) for i in range(4))
        angle = [f'<angle value="{a:.6f}"/>' for a in (0, 40 + part, 0)]
        transformation = (
            '<composite type="transformation">'
            f"<offset>{animated('vector', [vector(x, y), vector(x + 0.5, y), vector(x, y)])}</offset>"
            f"<angle>{animated('angle', angle)}</angle>"
            '<skew_angle><angle value="0.000000"/></skew_angle>'
            f"<scale>{vector(1, 1)}</scale></composite>")
        body.append(layer("group", "0.3", param("origin", vector(0, 0)),
                          param("transformation", transformation),
                          param("canvas", f"<canvas>{shapes}</canvas>")))
    return "".join(body)


def write_png(path, width, height, seed):
    """A detailed RGB image without needing an imaging library."""
    base = bytes((x * (seed + 3) + (x >> 4) * 7) & 255 for x in range(width * 3 + 256))
    rows = b"".join(b"\0" + base[y % 256:y % 256 + width * 3] for y in range(height))

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    path.write_bytes(
        b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
        + chunk(b"IDAT", zlib.compress(rows, 1)) + chunk(b"IEND", b""))


def images(folder):
    """Three 4K bitmaps sliding over each other."""
    body = []
    for i in range(3):
        name = f"image-{i}.png"
        write_png(folder / name, 3840, 2160, i)
        x, y = (i - 1) * 4, i - 1
        corners = [(x - 4, y + 2.25), (x + 4, y - 2.25)]
        body.append(layer(
            "import", "0.1", param("amount", real(0.7)), param("filename", f"<string>{name}</string>"),
            *(param(key, animated("vector", [vector(cx, cy), vector(cx + 1, cy), vector(cx, cy)]))
              for key, (cx, cy) in zip(("tl", "br"), corners))))
    return "".join(body)


def blurs(folder):
    """Twelve groups, each with its own animated blur.

    Grouped on purpose: blurs stacked directly on each other make the renderer
    run out of memory (see bench/README.md).
    """
    body = []
    for i in range(12):
        shape = layer("circle", "0.2", param("color", color(i)), param("radius", real(1.2)),
                      param("origin", vector((i % 6 - 2.5) * 2, i // 6 * 3 - 1.5)))
        size = [vector(s, s) for s in (0.05, 0.3 + 0.02 * i, 0.05)]
        blur = layer("blur", "0.3", param("size", animated("vector", size)),
                     param("type", f'<integer value="{i % 2}"/>'))
        body.append(layer("group", "0.3", param("canvas", f"<canvas>{shape}{blur}</canvas>")))
    return "".join(body)


def make(folder):
    """Write every synthetic scene to folder."""
    folder = Path(folder)
    for name, build in (("cutout-200", cutout), ("images-4k", images), ("blurs", blurs)):
        (folder / f"{name}.sif").write_text(HEAD + build(folder) + "</canvas>\n", encoding="utf-8")
