import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import zlib

import pytest
from lullaby_sif import Ref, Scene

PLUGIN_DIR = Path(__file__).resolve().parent
sys.path.insert(0, str(PLUGIN_DIR))

import camera_rig  # noqa: E402

PLUGIN = PLUGIN_DIR / "camera_rig.py"


def _make_multiplane_scene(path):
    """Three depth planes with colored circles at distinct Y rows so they never overlap."""
    scene = Scene.new(width=320, height=180, fps=24, frames=25)
    scene.add_layer("solid_color", "Backdrop", {"color": (0.0, 0.0, 0.0, 1.0)})

    for name, color, y in (
        ("plane_bg_z20", (1.0, 0.0, 0.0, 1.0), 1.2),
        ("plane_mid_z10", (0.0, 1.0, 0.0, 1.0), 0.0),
        ("plane_fg_z5", (0.0, 0.0, 1.0, 1.0), -1.2),
    ):
        group = scene.add_group(name)
        group.canvas.add_layer("circle", f"{name}_dot", {
            "color": color,
            "radius": 0.35,
            "origin": (0.0, y),
        })
    scene.save(path)
    return path


def _run_plugin(scene_path, dialog, tmp_path):
    extra = tmp_path / "extra.json"
    extra.write_text(json.dumps({"dialog": dialog}), encoding="utf-8")
    return subprocess.run([sys.executable, PLUGIN, scene_path, extra], capture_output=True, text=True)


def test_parse_plane_depth_and_parallax_factor():
    assert camera_rig.parse_plane_depth("plane_bg_z20") == 20.0
    assert camera_rig.parse_plane_depth("plane_sky_far_z12.5") == 12.5
    assert camera_rig.parse_plane_depth("plano_fundo_z30") == 30.0
    assert camera_rig.parse_plane_depth("Character") is None
    assert camera_rig.parallax_factor(20.0, focal_length=10.0, camera_z=0.0) == pytest.approx(0.5)
    assert camera_rig.parallax_factor(5.0, focal_length=10.0, camera_z=0.0) == pytest.approx(2.0)
    with pytest.raises(ValueError, match="greater than camera Z"):
        camera_rig.parallax_factor(0.0, focal_length=10.0, camera_z=0.0)
    with pytest.raises(ValueError, match="Focal length"):
        camera_rig.parallax_factor(10.0, focal_length=0.0, camera_z=0.0)


def test_camera_rig_creates_and_updates_without_duplicating(tmp_path):
    scene_path = _make_multiplane_scene(tmp_path / "multiplane.sif")

    res1 = _run_plugin(scene_path, {"focal_length": "10", "camera_z": "0"}, tmp_path)
    assert res1.returncode == 0, res1.stderr

    scene = Scene.open(scene_path)
    assert [layer.name for layer in scene.children] == ["Camera Scene", "Camera"]
    guide = scene.find("Camera")
    world = scene.find("Camera Scene")
    assert guide.exclude_from_rendering is True
    assert world.exclude_from_rendering is False
    assert world.param("origin").ref == Ref("cam_pos")
    assert set(scene.library()) == {"cam_pos", "cam_angle", "cam_zoom"}

    # Check parallax offset scalars: 1 - f/(z - z_cam) -> 0.5, 0.0, -1.0.
    def offset_scalar(plane_name):
        node = world.canvas.find(plane_name).param("transformation").node
        return float(node.find("offset/scale/scalar/real").get("value"))

    assert offset_scalar("plane_bg_z20") == pytest.approx(0.5)
    assert offset_scalar("plane_mid_z10") == pytest.approx(0.0)
    assert offset_scalar("plane_fg_z5") == pytest.approx(-1.0)

    # Animate camera, add a new plane at root, and re-run with new focal length:
    # animation must stay intact, nothing duplicated, factors updated.
    scene.exported("cam_pos").set_waypoint(0.0, (0.0, 0.0), "linear")
    scene.exported("cam_pos").set_waypoint(1.0, (1.5, 0.0), "linear")
    scene.add_group("plane_extra_z40")
    scene.save()

    res2 = _run_plugin(scene_path, {"focal_length": "20", "camera_z": "0"}, tmp_path)
    assert res2.returncode == 0, res2.stderr

    again = Scene.open(scene_path)
    assert [layer.name for layer in again.children] == ["Camera Scene", "Camera"]
    assert len(again.layers("Camera")) == 1
    assert len(again.layers("Camera Scene")) == 1
    assert len(again.layers("Camera Frame")) == 1
    assert len(again.exported("cam_pos").waypoints()) == 2

    world = again.find("Camera Scene")
    assert float(world.canvas.find("plane_bg_z20").param("transformation").node.find("offset/scale/scalar/real").get("value")) == pytest.approx(0.0)
    assert float(world.canvas.find("plane_mid_z10").param("transformation").node.find("offset/scale/scalar/real").get("value")) == pytest.approx(-1.0)
    assert float(world.canvas.find("plane_fg_z5").param("transformation").node.find("offset/scale/scalar/real").get("value")) == pytest.approx(-3.0)
    assert float(world.canvas.find("plane_extra_z40").param("transformation").node.find("offset/scale/scalar/real").get("value")) == pytest.approx(0.5)


def test_camera_rig_invalid_depth_leaves_scene_untouched(tmp_path):
    scene_path = _make_multiplane_scene(tmp_path / "bad.sif")
    before = scene_path.read_bytes()
    res = _run_plugin(scene_path, {"focal_length": "10", "camera_z": "5"}, tmp_path)
    assert res.returncode != 0
    assert scene_path.read_bytes() == before


def _decode_png_rgb(data):
    """Minimal stdlib PNG reader returning (width, height, list_of_rgb_rows)."""
    assert data[:8] == b"\x89PNG\r\n\x1a\n"
    pos = 8
    width = height = bit_depth = color_type = 0
    idat = bytearray()
    while pos < len(data):
        length = struct.unpack(">I", data[pos:pos + 4])[0]
        kind = data[pos + 4:pos + 8]
        chunk = data[pos + 8:pos + 8 + length]
        pos += 12 + length
        if kind == b"IHDR":
            width, height, bit_depth, color_type = struct.unpack(">IIBB", chunk[:10])
        elif kind == b"IDAT":
            idat.extend(chunk)
        elif kind == b"IEND":
            break
    assert bit_depth == 8 and color_type in (2, 6)
    bpp = 3 if color_type == 2 else 4
    raw = zlib.decompress(bytes(idat))
    stride = width * bpp
    rows = []
    prev = bytearray(stride)
    offset = 0
    for _ in range(height):
        filt = raw[offset]
        offset += 1
        row = bytearray(raw[offset:offset + stride])
        offset += stride
        if filt == 1:
            for i in range(bpp, stride):
                row[i] = (row[i] + row[i - bpp]) & 0xFF
        elif filt == 2:
            for i in range(stride):
                row[i] = (row[i] + prev[i]) & 0xFF
        elif filt == 3:
            for i in range(stride):
                a = row[i - bpp] if i >= bpp else 0
                row[i] = (row[i] + ((a + prev[i]) >> 1)) & 0xFF
        elif filt == 4:
            for i in range(stride):
                a = row[i - bpp] if i >= bpp else 0
                b = prev[i]
                c = prev[i - bpp] if i >= bpp else 0
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                pr = a if (pa <= pb and pa <= pc) else (b if pb <= pc else c)
                row[i] = (row[i] + pr) & 0xFF
        prev = row
        rows.append([(row[i], row[i + 1], row[i + 2]) for i in range(0, stride, bpp)])
    return width, height, rows


def _centroid_x(rows, predicate):
    xs = [x for row in rows for x, px in enumerate(row) if predicate(px)]
    assert xs, "Expected colored pixels were not found in rendered frame"
    return sum(xs) / len(xs)


def _render_frame(scene_path, frame, out_path):
    result = subprocess.run(
        [os.environ["LULLABY_RENDER"], "-t", "png", str(scene_path), "-o", str(out_path), "--time", f"{frame}f"],
        capture_output=True, encoding="utf-8", errors="replace", env={**os.environ, "LC_ALL": "C"}, check=True)
    log = [line for line in (result.stdout + result.stderr).splitlines() if "error" in line.lower()]
    assert not log, "\n".join(log)
    files = sorted(out_path.parent.glob(f"{out_path.stem}*.png"))
    assert files
    return files[0].read_bytes()


@pytest.mark.skipif("LULLABY_RENDER" not in os.environ, reason="LULLABY_RENDER is not set")
def test_engine_renders_proportional_parallax_and_hides_camera_guide(tmp_path):
    scene_path = _make_multiplane_scene(tmp_path / "parallax.sif")
    assert _run_plugin(scene_path, {"focal_length": "10", "camera_z": "0"}, tmp_path).returncode == 0

    scene = Scene.open(scene_path)
    scene.exported("cam_pos").set_waypoint(0.0, (0.0, 0.0), "linear")
    scene.exported("cam_pos").set_waypoint(1.0, (1.0, 0.0), "linear")
    scene.save()

    _, _, rows0 = _decode_png_rgb(_render_frame(scene_path, 0, tmp_path / "f0.png"))
    _, _, rows1 = _decode_png_rgb(_render_frame(scene_path, 24, tmp_path / "f24.png"))

    is_red = lambda px: px[0] > 180 and px[1] < 40 and px[2] < 40
    is_green = lambda px: px[1] > 180 and px[0] < 40 and px[2] < 40
    is_blue = lambda px: px[2] > 180 and px[0] < 40 and px[1] < 40
    # Camera guide is pink (#E596C4 -> ~229, 150, 196); must not appear in rendered output.
    is_pink = lambda px: px[0] > 180 and px[1] > 100 and px[2] > 150
    assert not any(is_pink(px) for row in rows0 for px in row)
    assert not any(is_pink(px) for row in rows1 for px in row)

    dx_bg = _centroid_x(rows1, is_red) - _centroid_x(rows0, is_red)
    dx_mid = _centroid_x(rows1, is_green) - _centroid_x(rows0, is_green)
    dx_fg = _centroid_x(rows1, is_blue) - _centroid_x(rows0, is_blue)

    # Moving camera right (+1.0) shifts planes left (< 0) in exact 0.5 : 1.0 : 2.0 ratio.
    assert dx_bg < 0 and dx_mid < 0 and dx_fg < 0
    assert dx_bg / dx_mid == pytest.approx(0.5, abs=0.05)
    assert dx_fg / dx_mid == pytest.approx(2.0, abs=0.05)
