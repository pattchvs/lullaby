import json
import os
from pathlib import Path
import stat
import struct
import subprocess
import sys
import zlib

import pytest
from lullaby_sif import Scene, Waypoint

PLUGIN_DIR = Path(__file__).resolve().parent
sys.path.insert(0, str(PLUGIN_DIR))

import sprite_sheet  # noqa: E402

PLUGIN = PLUGIN_DIR / "sprite_sheet.py"


def _make_png(path, width, height, rgba_pixel, color_type=6, filter_type=0):
    """Write a small valid PNG with configurable color_type (2=RGB, 6=RGBA) and PNG filter."""
    r, g, b, a = rgba_pixel
    bpp = 4 if color_type == 6 else 3
    pixel = bytes((r, g, b, a)) if color_type == 6 else bytes((r, g, b))
    raw_row = pixel * width
    rows = []
    prev = bytes(len(raw_row))
    for _ in range(height):
        if filter_type == 0:
            filtered = raw_row
        elif filter_type == 1:  # Sub
            filtered = bytes(
                (raw_row[i] - (raw_row[i - bpp] if i >= bpp else 0)) & 0xFF
                for i in range(len(raw_row))
            )
        elif filter_type == 2:  # Up
            filtered = bytes((raw_row[i] - prev[i]) & 0xFF for i in range(len(raw_row)))
        else:
            raise ValueError(filter_type)
        rows.append(bytes((filter_type,)) + filtered)
        prev = raw_row

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)

    ihdr = struct.pack(">IIBBBBB", width, height, 8, color_type, 0, 0, 0)
    payload = (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", ihdr)
        + chunk(b"IDAT", zlib.compress(b"".join(rows)))
        + chunk(b"IEND", b"")
    )
    Path(path).write_bytes(payload)
    return Path(path)


def _pixel_at(rgba, width, x, y):
    off = (y * width + x) * 4
    return tuple(rgba[off:off + 4])


def test_pack_sprite_sheet_layout_padding_and_pixels(tmp_path):
    colors = [
        (255, 0, 0, 255),
        (0, 255, 0, 200),
        (0, 0, 255, 255),
        (255, 255, 0, 128),
        (255, 0, 255, 255),
    ]
    files = [
        _make_png(tmp_path / f"f{i}.png", 8, 6, color,
                  color_type=2 if i == 2 else 6,
                  filter_type=i % 3)
        for i, color in enumerate(colors)
    ]

    sheet_path = tmp_path / "sheet.png"
    layout = sprite_sheet.pack_sprite_sheet(files, sheet_path, columns=0, padding=2, use_pillow=False)
    assert layout["columns"] == 3
    assert layout["rows"] == 2
    assert layout["sheet_width"] == 3 * 8 + 2 * 2
    assert layout["sheet_height"] == 2 * 6 + 1 * 2

    w, h, rgba = sprite_sheet._read_png_stdlib(sheet_path)
    assert (w, h) == (28, 14)
    # Check each frame's pixels landed at its exact rectangle.
    for idx, (x, y, fw, fh) in enumerate(layout["positions"]):
        assert (fw, fh) == (8, 6)
        assert _pixel_at(rgba, w, x + 2, y + 2) == colors[idx]
    # Padding pixel between col 0 and col 1 must be transparent.
    assert _pixel_at(rgba, w, 8, 2) == (0, 0, 0, 0)
    # Empty 6th slot at col 2, row 1 must be transparent.
    assert _pixel_at(rgba, w, 22, 10) == (0, 0, 0, 0)

    # Default path (Pillow when installed, stdlib otherwise) produces identical RGBA pixels.
    sheet_default = tmp_path / "sheet_default.png"
    sprite_sheet.pack_sprite_sheet(files, sheet_default, columns=0, padding=2, use_pillow=True)
    assert sprite_sheet._read_png_stdlib(sheet_default) == (w, h, rgba)


def test_resolve_output_paths_and_metadata_schema():
    assert sprite_sheet.resolve_output_paths(Path("/tmp/hero.png")) == (Path("/tmp/hero.png"), Path("/tmp/hero.json"))
    assert sprite_sheet.resolve_output_paths(Path("/tmp/hero.json")) == (Path("/tmp/hero.png"), Path("/tmp/hero.json"))
    assert sprite_sheet.resolve_output_paths(Path("/tmp/hero")) == (Path("/tmp/hero.png"), Path("/tmp/hero.json"))

    opts = sprite_sheet.SheetOptions(start_frame=0, end_frame=5, step=2, columns=2, padding=1)
    layout = {
        "columns": 2,
        "rows": 2,
        "frame_width": 32,
        "frame_height": 32,
        "sheet_width": 65,
        "sheet_height": 65,
        "positions": [(0, 0, 32, 32), (33, 0, 32, 32), (0, 33, 32, 32)],
    }
    meta = sprite_sheet.build_metadata("hero.png", "hero", layout, 24.0, opts)
    assert list(meta["frames"].keys()) == ["hero_0000", "hero_0001", "hero_0002"]
    assert meta["frames"]["hero_0001"]["frame"] == {"x": 33, "y": 0, "w": 32, "h": 32}
    assert meta["frames"]["hero_0000"]["duration"] == 83  # 12 fps effective
    assert meta["meta"]["image"] == "hero.png"
    assert meta["meta"]["fps"] == 12.0
    assert meta["meta"]["columns"] == 2
    assert meta["meta"]["rows"] == 2
    assert meta["meta"]["frameTags"] == [{"name": "hero", "from": 0, "to": 2, "direction": "forward"}]


def test_exporter_subprocess_with_fake_renderer(tmp_path):
    scene = Scene.new(width=16, height=12, fps=24, frames=6)
    scene.add_layer("circle", "Ball", {"color": (1.0, 0.0, 0.0, 1.0), "radius": 0.5})
    scene_path = tmp_path / "walk.sif"
    scene.save(scene_path)

    # Create a cross-platform fake renderer script that writes colored 16x12 PNGs.
    fake_py = tmp_path / "fake_render.py"
    fake_py.write_text(
        "import pathlib, struct, sys, zlib\n"
        "args = sys.argv[1:]\n"
        "out = pathlib.Path(args[args.index('-o') + 1])\n"
        "start = int(args[args.index('--start-time') + 1].rstrip('f')) if '--start-time' in args else 0\n"
        "end = int(args[args.index('--end-time') + 1].rstrip('f')) if '--end-time' in args else start\n"
        "def chunk(k, d): return struct.pack('>I', len(d)) + k + d + struct.pack('>I', zlib.crc32(k + d) & 0xffffffff)\n"
        "for idx in range(start, end + 1):\n"
        "    raw = b''.join(b'\\x00' + bytes((idx * 40 % 256, 80, 160, 255)) * 16 for _ in range(12))\n"
        "    ihdr = struct.pack('>IIBBBBB', 16, 12, 8, 6, 0, 0, 0)\n"
        "    png = b'\\x89PNG\\r\\n\\x1a\\n' + chunk(b'IHDR', ihdr) + chunk(b'IDAT', zlib.compress(raw)) + chunk(b'IEND', b'')\n"
        "    (out.parent / f'{out.stem}.{idx:04d}.png').write_bytes(png)\n",
        encoding="utf-8",
    )
    if sys.platform == "win32":
        wrapper = tmp_path / "fake_render.bat"
        wrapper.write_text(f'@"{sys.executable}" "{fake_py}" %*\r\n', encoding="utf-8")
    else:
        wrapper = tmp_path / "fake_render.sh"
        wrapper.write_text(f'#!/bin/sh\nexec "{sys.executable}" "{fake_py}" "$@"\n', encoding="utf-8")
        wrapper.chmod(wrapper.stat().st_mode | stat.S_IXUSR)

    extra = tmp_path / "extra.json"
    extra.write_text(json.dumps({"dialog": {"start_frame": "0", "end_frame": "5", "step": "2", "columns": "3"}}),
                     encoding="utf-8")
    out_json = tmp_path / "out" / "walk.json"
    env = {**os.environ, "LULLABY_RENDER": str(wrapper)}
    res = subprocess.run([sys.executable, PLUGIN, scene_path, out_json, extra],
                         capture_output=True, text=True, env=env)
    assert res.returncode == 0, res.stderr

    out_png = tmp_path / "out" / "walk.png"
    assert out_png.is_file()
    assert out_json.is_file()
    data = json.loads(out_json.read_text(encoding="utf-8"))
    assert data["meta"]["frameCount"] == 3
    assert data["meta"]["columns"] == 3
    assert data["meta"]["rows"] == 1
    assert data["meta"]["size"] == {"w": 48, "h": 12}

    w, h, rgba = sprite_sheet._read_png_stdlib(out_png)
    assert (w, h) == (48, 12)
    # Frames 0, 2, 4 -> red channels 0, 80, 160
    assert _pixel_at(rgba, w, 1, 1)[0] == 0
    assert _pixel_at(rgba, w, 17, 1)[0] == 80
    assert _pixel_at(rgba, w, 33, 1)[0] == 160

    # Invalid range fails cleanly without traceback.
    bad_extra = tmp_path / "bad.json"
    bad_extra.write_text(json.dumps({"dialog": {"start_frame": "5", "end_frame": "2"}}), encoding="utf-8")
    bad = subprocess.run([sys.executable, PLUGIN, scene_path, out_json, bad_extra],
                         capture_output=True, text=True, env=env)
    assert bad.returncode != 0
    assert "Traceback" not in bad.stderr


@pytest.mark.skipif("LULLABY_RENDER" not in os.environ, reason="LULLABY_RENDER is not set")
def test_engine_renders_and_packs_real_animated_scene(tmp_path):
    scene = Scene.new(width=64, height=48, fps=24, frames=6)
    scene.add_layer("solid_color", "Bg", {"color": (0.1, 0.2, 0.3, 1.0)})
    ball = scene.add_layer("circle", "Ball", {"color": (1.0, 0.3, 0.1, 1.0), "radius": 0.6, "origin": (-2.0, 0.0)})
    ball.param("origin").set_waypoints([
        Waypoint(0.0, (-2.0, 0.0), "linear", "linear"),
        Waypoint(scene.seconds(5), (2.0, 0.0), "linear", "linear"),
    ])
    scene_path = tmp_path / "bounce.sif"
    scene.save(scene_path)

    out_png = tmp_path / "bounce_sheet.png"
    opts = sprite_sheet.SheetOptions(start_frame=0, end_frame=5, step=1, columns=3, padding=2)
    report = sprite_sheet.export_sprite_sheet(Scene.open(scene_path), out_png, options=opts)

    assert report.frame_count == 6
    assert (report.columns, report.rows) == (3, 2)
    assert (report.frame_width, report.frame_height) == (64, 48)
    assert (report.sheet_width, report.sheet_height) == (3 * 64 + 4, 2 * 48 + 2)
    assert report.png_path.is_file()
    assert report.json_path.is_file()

    meta = json.loads(report.json_path.read_text(encoding="utf-8"))
    assert meta["meta"]["frameCount"] == 6
    assert meta["meta"]["fps"] == 24.0

    sheet_w, sheet_h, sheet_rgba = sprite_sheet._read_png_stdlib(report.png_path)
    assert (sheet_w, sheet_h) == (report.sheet_width, report.sheet_height)

    # Render each individual frame with lullaby-render and verify pixel-for-pixel equality with its cell!
    distinct_cells = set()
    for frame_idx, entry in enumerate(meta["frames"].values()):
        solo = tmp_path / f"solo_{frame_idx}.png"
        subprocess.run(
            [os.environ["LULLABY_RENDER"], "-t", "png", "--time", f"{frame_idx}f", str(scene_path), "-o", str(solo)],
            capture_output=True, check=True, env={**os.environ, "LC_ALL": "C"},
        )
        fw, fh, frame_rgba = sprite_sheet._read_png_stdlib(solo)
        rect = entry["frame"]
        assert (fw, fh) == (rect["w"], rect["h"])
        cell = bytearray()
        for y in range(fh):
            start = ((rect["y"] + y) * sheet_w + rect["x"]) * 4
            cell.extend(sheet_rgba[start:start + fw * 4])
        assert bytes(cell) == frame_rgba
        distinct_cells.add(bytes(cell))

    assert len(distinct_cells) == 6
