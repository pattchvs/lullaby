import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import zlib

import pytest
from lullaby_sif import Scene, Waypoint, animated

PLUGIN_DIR = Path(__file__).resolve().parent
sys.path.insert(0, str(PLUGIN_DIR))

import breakdown  # noqa: E402

PLUGIN = PLUGIN_DIR / "breakdown.py"


def _run_plugin(scene_path, dialog, tmp_path, current_time="00:00:00.500", selected=()):
    extra = tmp_path / "extra.json"
    extra.write_text(json.dumps({
        "canvas_state": {"current_time": current_time, "selected_layers": list(selected)},
        "dialog": dialog,
    }), encoding="utf-8")
    return subprocess.run([sys.executable, PLUGIN, scene_path, extra], capture_output=True, text=True)


def test_blend_value_linear_shortest_angle_overshoot_and_anticipation():
    # Scalar and vector
    assert breakdown.blend_value("real", 1.0, 5.0, 50.0) == pytest.approx(3.0)
    assert breakdown.blend_value("real", 1.0, 5.0, 120.0) == pytest.approx(5.8)
    assert breakdown.blend_value("real", 1.0, 5.0, -25.0) == pytest.approx(0.0)
    assert breakdown.blend_value("vector", (0.0, 0.0), (2.0, -1.0), 50.0) == pytest.approx((1.0, -0.5))
    assert breakdown.blend_value("vector", (0.0, 0.0), (2.0, -1.0), 120.0) == pytest.approx((2.4, -1.2))

    # Shortest-path angle: 350 deg -> 10 deg is +20 deg, NOT -340 deg!
    assert breakdown.blend_value("angle", 350.0, 10.0, 50.0) == pytest.approx(360.0)
    assert breakdown.blend_value("angle", 350.0, 10.0, 120.0) == pytest.approx(374.0)
    assert breakdown.blend_value("angle", 10.0, 350.0, 50.0) == pytest.approx(0.0)

    # Linear-light color with clamping on overshoot/anticipation.
    assert breakdown.blend_value("color", (0.2, 0.4, 0.6, 1.0), (0.8, 0.8, 0.2, 1.0), 50.0) == pytest.approx(
        (0.5, 0.6, 0.4, 1.0)
    )
    assert breakdown.blend_value("color", (0.2, 0.4, 0.6, 1.0), (0.8, 0.8, 0.2, 1.0), 150.0) == pytest.approx(
        (1.0, 1.0, 0.0, 1.0)
    )


def test_breakdown_plugin_50_120_and_anticipation_replaces_existing(tmp_path):
    scene_path = tmp_path / "anim.sif"
    scene = Scene.new(width=320, height=180, fps=24, frames=25)
    group = scene.add_group("Arm")
    dot = group.canvas.add_layer("circle", "Ball", {"color": (0.2, 0.4, 0.6, 1.0), "radius": 0.4, "origin": (-2.0, 0.0)})
    dot.param("origin").set_waypoints([
        Waypoint(scene.seconds(0), (-2.0, 0.0), "linear", "linear"),
        Waypoint(scene.seconds(24), (2.0, 0.0), "linear", "linear"),
    ])
    dot.param("color").set_waypoints([
        Waypoint(scene.seconds(0), (0.0, 0.0, 1.0, 1.0), "linear", "linear"),
        Waypoint(scene.seconds(24), (1.0, 0.0, 0.0, 1.0), "linear", "linear"),
    ])
    scene.save(scene_path)

    # p = 50% at frame 12 -> exact midpoint (0, 0) and (0.5, 0, 0.5, 1).
    res = _run_plugin(scene_path, {"percent": "50", "frame": "12", "group": "Arm"}, tmp_path)
    assert res.returncode == 0, res.stderr
    loaded = Scene.open(scene_path)
    wps = loaded.find("Arm/Ball").param("origin").waypoints()
    assert len(wps) == 3
    assert loaded.frame(wps[1].time) == 12
    assert wps[1].value == pytest.approx((0.0, 0.0))
    assert loaded.find("Arm/Ball").param("color").waypoints()[1].value == pytest.approx((0.5, 0.0, 0.5, 1.0))

    # Re-run at the SAME frame 12 with p = 120% -> replaces frame 12 using neighbors 0 and 24 -> (+2.8, 0)!
    res2 = _run_plugin(scene_path, {"percent": "120", "frame": "12", "group": "Arm"}, tmp_path)
    assert res2.returncode == 0, res2.stderr
    over = Scene.open(scene_path)
    wps2 = over.find("Arm/Ball").param("origin").waypoints()
    assert len(wps2) == 3
    assert wps2[1].value == pytest.approx((2.8, 0.0))

    # Anticipation p = -20% at frame 12 -> (-2.8, 0)!
    res3 = _run_plugin(scene_path, {"percent": "-20", "frame": "12", "group": "Arm"}, tmp_path)
    assert res3.returncode == 0, res3.stderr
    anti = Scene.open(scene_path)
    assert anti.find("Arm/Ball").param("origin").waypoints()[1].value == pytest.approx((-2.8, 0.0))


def test_breakdown_on_bones_and_error_when_no_neighbors(rig_scene, tmp_path):
    scene_path = tmp_path / "bone_bd.sif"
    scene = Scene.open(rig_scene)
    arm = scene.element.find("bones/bone")
    angle_holder = arm.find("angle")
    for child in list(angle_holder):
        angle_holder.remove(child)
    angle_holder.append(animated("angle", [
        Waypoint(scene.seconds(0), 350.0, "linear", "linear"),
        Waypoint(scene.seconds(24), 10.0, "linear", "linear"),
    ]))
    scene.save(scene_path)

    res = _run_plugin(scene_path, {"percent": "50", "frame": "12"}, tmp_path)
    assert res.returncode == 0, res.stderr
    after = Scene.open(scene_path)
    bone_wps = [float(wp.find("angle").get("value")) for wp in after.element.findall("bones/bone/angle/animated/waypoint")]
    assert bone_wps == pytest.approx([350.0, 360.0, 10.0])

    # Frame 0 has no previous waypoint -> fails cleanly without modifying the scene.
    before = scene_path.read_bytes()
    fail = _run_plugin(scene_path, {"percent": "50", "frame": "0"}, tmp_path)
    assert fail.returncode != 0
    assert scene_path.read_bytes() == before


def _decode_png_rgb(data):
    assert data[:8] == b"\x89PNG\r\n\x1a\n"
    pos = 8
    width = height = color_type = 0
    idat = bytearray()
    while pos < len(data):
        length = struct.unpack(">I", data[pos:pos + 4])[0]
        kind = data[pos + 4:pos + 8]
        chunk = data[pos + 8:pos + 8 + length]
        pos += 12 + length
        if kind == b"IHDR":
            width, height, _, color_type = struct.unpack(">IIBB", chunk[:10])
        elif kind == b"IDAT":
            idat.extend(chunk)
        elif kind == b"IEND":
            break
    bpp = 3 if color_type == 2 else 4
    raw = zlib.decompress(bytes(idat))
    stride = width * bpp
    rows, prev, offset = [], bytearray(stride), 0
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
    assert xs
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
def test_engine_renders_50_equals_linear_and_120_overshoots(tmp_path):
    scene_path = tmp_path / "bd_render.sif"
    scene = Scene.new(width=320, height=180, fps=24, frames=25)
    scene.add_layer("solid_color", "Bg", {"color": (0.0, 0.0, 0.0, 1.0)})
    dot = scene.add_layer("circle", "Dot", {"color": (0.0, 1.0, 0.0, 1.0), "radius": 0.35, "origin": (-2.0, 0.0)})
    dot.param("origin").set_waypoints([
        Waypoint(scene.seconds(0), (-2.0, 0.0), "linear", "linear"),
        Waypoint(scene.seconds(24), (1.0, 0.0), "linear", "linear"),
    ])
    scene.save(scene_path)

    # Render pure linear midpoint at frame 12 and end pose at frame 24 BEFORE breakdown.
    linear_f12 = _render_frame(scene_path, 12, tmp_path / "lin12.png")
    end_f24 = _render_frame(scene_path, 24, tmp_path / "end24.png")

    # Apply p = 50% at frame 12: rendered pixels must match pure linear interpolation!
    assert _run_plugin(scene_path, {"percent": "50", "frame": "12", "interpolation": "linear"}, tmp_path).returncode == 0
    bd50_f12 = _render_frame(scene_path, 12, tmp_path / "bd50.png")
    assert bd50_f12 == linear_f12

    # Apply p = 120% at frame 12: rendered dot must pass BEYOND frame 24 to the right!
    assert _run_plugin(scene_path, {"percent": "120", "frame": "12", "interpolation": "linear"}, tmp_path).returncode == 0
    bd120_f12 = _render_frame(scene_path, 12, tmp_path / "bd120.png")
    is_green = lambda px: px[1] > 180 and px[0] < 40 and px[2] < 40
    x_end = _centroid_x(_decode_png_rgb(end_f24)[2], is_green)
    x_120 = _centroid_x(_decode_png_rgb(bd120_f12)[2], is_green)
    assert x_120 > x_end + 10
