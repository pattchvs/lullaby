import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import zlib

import pytest
from lullaby_sif import BoneRef, Ref, Scene, Waypoint, animated, bone_link
from lullaby_sif import xml

PLUGIN_DIR = Path(__file__).resolve().parent
sys.path.insert(0, str(PLUGIN_DIR))

import controllers  # noqa: E402

PLUGIN = PLUGIN_DIR / "controllers.py"


def _run_plugin(scene_path, dialog, tmp_path, selected=()):
    extra = tmp_path / "extra.json"
    extra.write_text(json.dumps({
        "canvas_state": {"selected_layers": list(selected)},
        "dialog": dialog,
    }), encoding="utf-8")
    return subprocess.run([sys.executable, PLUGIN, scene_path, extra], capture_output=True, text=True)


def _decode_png_rgb(data):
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


def _centroid(rows, predicate):
    pts = [(x, y) for y, row in enumerate(rows) for x, px in enumerate(row) if predicate(px)]
    assert pts, "Expected colored pixels were not found"
    return sum(x for x, _ in pts) / len(pts), sum(y for _, y in pts) / len(pts)


def _render_frame(scene_path, frame, out_path):
    result = subprocess.run(
        [os.environ["LULLABY_RENDER"], "-t", "png", str(scene_path), "-o", str(out_path), "--time", f"{frame}f"],
        capture_output=True, encoding="utf-8", errors="replace", env={**os.environ, "LC_ALL": "C"}, check=True)
    log = [line for line in (result.stdout + result.stderr).splitlines() if "error" in line.lower()]
    assert not log, "\n".join(log)
    files = sorted(out_path.parent.glob(f"{out_path.stem}*.png"))
    assert files
    return files[0].read_bytes()


def _make_3x3_head_scene(path):
    """3x3 pose grid scene: nose position (x, y), eye color, AND a Switch Group view."""
    scene = Scene.new(width=320, height=180, fps=24, frames=24)
    scene.add_layer("solid_color", "Bg", {"color": (0.0, 0.0, 0.0, 1.0)})
    head = scene.add_group("HeadRig")

    nose = head.canvas.add_layer("circle", "Nose", {"color": (0.0, 1.0, 0.0, 1.0), "radius": 0.35, "origin": (0.0, 0.0)})
    # 9 poses (c in 0..2 -> x in -1.5, 0, +1.5; r in 0..2 -> y in -1.0, 0, +1.0) at frames 0..8.
    wps = []
    sw_wps = []
    idx = 0
    for r, y in enumerate((-1.0, 0.0, 1.0)):
        for c, x in enumerate((-1.5, 0.0, 1.5)):
            t = scene.seconds(idx)
            wps.append(Waypoint(t, (x, y), "linear", "linear"))
            sw_wps.append(Waypoint(t, "RightView" if c == 2 else "FrontView", "constant", "constant"))
            idx += 1
    nose.param("origin").set_waypoints(wps)

    badge = head.canvas.add_switch("ViewSwitch", "FrontView")
    front = badge.canvas.add_group("FrontView")
    front.canvas.add_layer("circle", "RedBadge", {"color": (1.0, 0.0, 0.0, 1.0), "radius": 0.25, "origin": (-3.0, 1.5)})
    right = badge.canvas.add_group("RightView")
    right.canvas.add_layer("circle", "BlueBadge", {"color": (0.0, 0.0, 1.0, 1.0), "radius": 0.25, "origin": (-3.0, 1.5)})
    badge.param("layer_name").set_waypoints(sw_wps)

    scene.save(path)
    return path


def test_pose_grid_3x3_wiring_and_non_rendered_panel(tmp_path):
    scene_path = _make_3x3_head_scene(tmp_path / "head.sif")
    res = _run_plugin(scene_path, {"name": "Head", "mode": "grid", "cols": "3", "rows": "3", "pose_step": "1"}, tmp_path)
    assert res.returncode == 0, res.stderr

    scene = Scene.open(scene_path)
    panel = scene.find("Controllers")
    assert panel.exclude_from_rendering is True
    assert "ctrl_Head_handle" in scene.library()
    # 9 bilinear weights exported in Library.
    weights = [k for k in scene.library() if k.startswith("ctrl_Head_w_")]
    assert len(weights) == 9
    assert not scene.find("HeadRig/Nose").param("origin").is_animated
    assert scene.find("HeadRig/ViewSwitch").param("layer_name").node.tag == "switch"


def test_no_animated_params_fails_cleanly(smoke_scene, tmp_path):
    scene_path = tmp_path / "static.sif"
    scene_path.write_bytes(smoke_scene.read_bytes())
    before = scene_path.read_bytes()
    res = _run_plugin(scene_path, {"name": "Empty", "mode": "slider", "cols": "2"}, tmp_path)
    assert res.returncode != 0
    assert scene_path.read_bytes() == before


def test_joystick_5_poses_and_timeloop_mode(tmp_path):
    # 5-pose joystick
    joy_path = tmp_path / "joy.sif"
    scene = Scene.new(width=160, height=90, fps=24, frames=10)
    dot = scene.add_layer("circle", "Dot", {"color": (1.0, 0.0, 0.0, 1.0), "radius": 0.3, "origin": (0.0, 0.0)})
    dot.param("origin").set_waypoints([
        Waypoint(scene.seconds(0), (0.0, 0.0)),
        Waypoint(scene.seconds(1), (1.0, 0.0)),
        Waypoint(scene.seconds(2), (-1.0, 0.0)),
        Waypoint(scene.seconds(3), (0.0, 1.0)),
        Waypoint(scene.seconds(4), (0.0, -1.0)),
    ])
    scene.save(joy_path)
    res = _run_plugin(joy_path, {"name": "Joy", "mode": "joystick"}, tmp_path)
    assert res.returncode == 0, res.stderr
    loaded = Scene.open(joy_path)
    assert loaded.find("Controllers").exclude_from_rendering is True
    assert not loaded.find("Dot").param("origin").is_animated

    # Smart-Bone Time Loop (duration=0s)
    tl_path = tmp_path / "smartbone.sif"
    scene = Scene.new(width=160, height=90, fps=24, frames=10)
    dot = scene.add_layer("circle", "Shape", {"color": (0.0, 1.0, 0.0, 1.0), "radius": 0.5})
    dot.param("radius").set_waypoints([
        Waypoint(scene.seconds(0), 0.2, "linear", "linear"),
        Waypoint(scene.seconds(2), 1.4, "linear", "linear"),
    ])
    scene.save(tl_path)
    res2 = _run_plugin(tl_path, {"name": "Flex", "mode": "timeloop", "cols": "3", "pose_step": "1"}, tmp_path)
    assert res2.returncode == 0, res2.stderr
    tl_scene = Scene.open(tl_path)
    rad_node = tl_scene.find("Shape").param("radius").node
    assert rad_node.tag == "timeloop"
    assert rad_node.find("duration/time").get("value") == "0s"
    assert rad_node.find("local_time/time").get("value") == "0s"


@pytest.mark.skipif("LULLABY_RENDER" not in os.environ, reason="LULLABY_RENDER is not set")
def test_engine_renders_3x3_pose_grid_bilinear_and_switch(tmp_path):
    scene_path = _make_3x3_head_scene(tmp_path / "head_render.sif")
    assert _run_plugin(scene_path, {"name": "Head", "mode": "grid", "cols": "3", "rows": "3"}, tmp_path).returncode == 0

    scene = Scene.open(scene_path)
    x0, y0, width, height = controllers._corner_box(scene, 0, is_1d=False)

    # Animate handle through 4 grid points:
    # f0: bottom-left (0, 0) -> Nose at (-1.5, -1.0), FrontView (red)
    # f1: center (1, 1) -> Nose at (0, 0), FrontView (red)
    # f2: top-right (2, 2) -> Nose at (+1.5, +1.0), RightView (blue)
    # f3: halfway between center and top-right (1.5, 1.5) -> Nose at (+0.75, +0.5)
    scene.exported("ctrl_Head_handle").set_waypoints([
        Waypoint(scene.seconds(0), (x0, y0), "constant", "constant"),
        Waypoint(scene.seconds(1), (x0 + width * 0.5, y0 + height * 0.5), "constant", "constant"),
        Waypoint(scene.seconds(2), (x0 + width, y0 + height), "constant", "constant"),
        Waypoint(scene.seconds(3), (x0 + width * 0.75, y0 + height * 0.75), "constant", "constant"),
    ])
    scene.save()

    is_green = lambda px: px[1] > 180 and px[0] < 40 and px[2] < 40
    is_red = lambda px: px[0] > 180 and px[1] < 40 and px[2] < 40
    is_blue = lambda px: px[2] > 180 and px[0] < 40 and px[1] < 40
    is_pink = lambda px: px[0] > 180 and px[1] > 100 and px[2] > 150

    frames = [_decode_png_rgb(_render_frame(scene_path, f, tmp_path / f"f{f}.png"))[2] for f in range(4)]

    # Controller panel (pink handle) must never appear in renders.
    for rows in frames:
        assert not any(is_pink(px) for row in rows for px in row)

    c0 = _centroid(frames[0], is_green)
    c1 = _centroid(frames[1], is_green)
    c2 = _centroid(frames[2], is_green)
    c3 = _centroid(frames[3], is_green)

    # Bilinear blend: c1 is midpoint of c0 and c2; c3 is midpoint of c1 and c2!
    assert c1[0] == pytest.approx((c0[0] + c2[0]) / 2, abs=2.0)
    assert c1[1] == pytest.approx((c0[1] + c2[1]) / 2, abs=2.0)
    assert c3[0] == pytest.approx((c1[0] + c2[0]) / 2, abs=2.0)
    assert c3[1] == pytest.approx((c1[1] + c2[1]) / 2, abs=2.0)
    assert c2[0] > c1[0] > c0[0]
    assert c2[1] < c1[1] < c0[1]  # screen Y decreases upward

    # Switch Group switched from FrontView (red) at f0/f1 to RightView (blue) at f2!
    assert any(is_red(px) for row in frames[1] for px in row)
    assert not any(is_blue(px) for row in frames[1] for px in row)
    assert any(is_blue(px) for row in frames[2] for px in row)
    assert not any(is_red(px) for row in frames[2] for px in row)


@pytest.mark.skipif("LULLABY_RENDER" not in os.environ, reason="LULLABY_RENDER is not set")
def test_engine_renders_bone_and_timeloop_controller(rig_scene, tmp_path):
    # Drive a bone's angle + a layer param simultaneously with one slider.
    scene_path = tmp_path / "bone_ctrl.sif"
    scene = Scene.open(rig_scene)
    arm_bone = scene.element.find("bones/bone")
    angle_holder = arm_bone.find("angle")
    for child in list(angle_holder):
        angle_holder.remove(child)
    angle_holder.append(animated("angle", [
        Waypoint(scene.seconds(0), 0.0, "linear", "linear"),
        Waypoint(scene.seconds(1), 90.0, "linear", "linear"),
    ]))
    # Attach a bright green circle to the Arm bone at offset (1, 0) so rotating the bone moves it!
    scene.add_layer("circle", "HandDot", {
        "color": (0.0, 1.0, 0.0, 1.0),
        "radius": 0.3,
        "origin": bone_link("vector", scene.bone("Arm"), (1.0, 0.0)),
    })
    scene.save(scene_path)

    res = _run_plugin(scene_path, {"name": "ArmCurl", "mode": "slider", "cols": "2", "include_bones": "1"}, tmp_path)
    assert res.returncode == 0, res.stderr

    scene = Scene.open(scene_path)
    x0, y0, width, height = controllers._corner_box(scene, 0, is_1d=True)
    scene.exported("ctrl_ArmCurl_handle").set_waypoints([
        Waypoint(scene.seconds(0), (x0, y0 + height * 0.5), "constant", "constant"),
        Waypoint(scene.seconds(1), (x0 + width, y0 + height * 0.5), "constant", "constant"),
    ])
    scene.save()

    is_green = lambda px: px[1] > 180 and px[0] < 40 and px[2] < 40
    r0 = _decode_png_rgb(_render_frame(scene_path, 0, tmp_path / "b0.png"))[2]
    r1 = _decode_png_rgb(_render_frame(scene_path, 1, tmp_path / "b1.png"))[2]
    p0, p1 = _centroid(r0, is_green), _centroid(r1, is_green)
    assert abs(p1[0] - p0[0]) > 15 or abs(p1[1] - p0[1]) > 15

    # Verify Smart-Bone Time Loop (duration=0s) changes rendered circle size when dragging slider.
    tl_path = tmp_path / "tl_render.sif"
    tl = Scene.new(width=160, height=90, fps=24, frames=4)
    tl.add_layer("solid_color", "Bg", {"color": (0.0, 0.0, 0.0, 1.0)})
    c = tl.add_layer("circle", "Flex", {"color": (0.0, 1.0, 0.0, 1.0), "radius": 0.2})
    c.param("radius").set_waypoints([
        Waypoint(tl.seconds(0), 0.2, "linear", "linear"),
        Waypoint(tl.seconds(1), 1.2, "linear", "linear"),
    ])
    tl.save(tl_path)
    assert _run_plugin(tl_path, {"name": "Smart", "mode": "timeloop", "cols": "2"}, tmp_path).returncode == 0
    tl = Scene.open(tl_path)
    tx0, ty0, tw, th = controllers._corner_box(tl, 0, is_1d=True)
    tl.exported("ctrl_Smart_handle").set_waypoints([
        Waypoint(tl.seconds(0), (tx0, ty0 + th * 0.5), "constant", "constant"),
        Waypoint(tl.seconds(1), (tx0 + tw, ty0 + th * 0.5), "constant", "constant"),
    ])
    tl.save()
    t0 = _decode_png_rgb(_render_frame(tl_path, 0, tmp_path / "t0.png"))[2]
    t1 = _decode_png_rgb(_render_frame(tl_path, 1, tmp_path / "t1.png"))[2]
    green_count_0 = sum(1 for row in t0 for px in row if is_green(px))
    green_count_1 = sum(1 for row in t1 for px in row if is_green(px))
    assert green_count_1 > green_count_0 * 5


def test_checkbox_and_inverted_slider():
    scene = Scene.new(width=160, height=90, fps=24, frames=6)
    circle = scene.add_layer("circle", "Blink", {"radius": 0.2})
    circle.param("radius").set_waypoints([
        Waypoint(scene.seconds(0), 0.2, "linear", "linear"),
        Waypoint(scene.seconds(1), 1.0, "linear", "linear"),
    ])
    report = controllers.create_controller(scene, name="BlinkChk", mode="checkbox")
    assert report.linked_params == 1

    scene2 = Scene.new(width=160, height=90, fps=24, frames=6)
    c2 = scene2.add_layer("circle", "Slide", {"radius": 0.2})
    c2.param("radius").set_waypoints([
        Waypoint(scene2.seconds(0), 0.2, "linear", "linear"),
        Waypoint(scene2.seconds(1), 1.0, "linear", "linear"),
    ])
    report2 = controllers.create_controller(scene2, name="InvSlider", mode="slider", cols=2, invert=True, horizontal=False)
    assert report2.linked_params == 1
