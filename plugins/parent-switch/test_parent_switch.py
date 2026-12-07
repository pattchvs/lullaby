import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import zlib

import pytest
from lullaby_sif import Scene, Waypoint, animated, constant
from lullaby_sif import xml

PLUGIN_DIR = Path(__file__).resolve().parent
sys.path.insert(0, str(PLUGIN_DIR))

import parent_switch  # noqa: E402

PLUGIN = PLUGIN_DIR / "parent_switch.py"


def _add_bone(bones_el, guid, name, parent_guid, origin, angle, length=1.0):
    bone = xml.SubElement(bones_el, "bone", {"type": "bone_object", "guid": guid})
    xml.SubElement(bone, "name").append(constant(name, "string"))
    parent = xml.SubElement(bone, "parent")
    xml.SubElement(parent, "bone_valuenode", {"type": "bone_object", "guid": parent_guid})
    orig_el = xml.SubElement(bone, "origin")
    orig_el.append(origin if hasattr(origin, "tag") else constant(origin, "vector"))
    ang_el = xml.SubElement(bone, "angle")
    ang_el.append(angle if hasattr(angle, "tag") else constant(angle, "angle"))
    xml.SubElement(bone, "scalelx").append(constant(1.0, "real"))
    xml.SubElement(bone, "width").append(constant(0.1, "real"))
    xml.SubElement(bone, "scalex").append(constant(1.0, "real"))
    xml.SubElement(bone, "tipwidth").append(constant(0.1, "real"))
    xml.SubElement(bone, "bone_depth").append(constant(0.0, "real"))
    xml.SubElement(bone, "length").append(constant(length, "real"))
    return bone


def _make_two_hands_scene(path):
    """Scene with moving/rotating LeftHand and RightHand bones and a Cup group."""
    scene = Scene.new(width=320, height=180, fps=24, frames=25)
    bones = xml.Element("bones")
    root_guid = "00000000000000000000000000000001"
    left_guid = "00000000000000000000000000000002"
    right_guid = "00000000000000000000000000000003"
    xml.SubElement(bones, "bone_root", {"type": "bone_object", "guid": root_guid})

    # LeftHand moves (-2, 0) -> (0, 0.4) at f12 -> (-2.2, 0.8) at f24, rotating 0 -> 35 -> 10 deg.
    _add_bone(
        bones, left_guid, "LeftHand", root_guid,
        animated("vector", [
            Waypoint(scene.seconds(0), (-2.0, 0.0), "linear", "linear"),
            Waypoint(scene.seconds(12), (0.0, 0.4), "linear", "linear"),
            Waypoint(scene.seconds(24), (-2.2, 0.8), "linear", "linear"),
        ]),
        animated("angle", [
            Waypoint(scene.seconds(0), 0.0, "linear", "linear"),
            Waypoint(scene.seconds(12), 35.0, "linear", "linear"),
            Waypoint(scene.seconds(24), 10.0, "linear", "linear"),
        ]),
    )
    # RightHand moves (2, -0.5) -> (0.4, 0.1) at f12 -> (2.3, 0.6) at f24, rotating 0 -> -40 -> 20 deg.
    _add_bone(
        bones, right_guid, "RightHand", root_guid,
        animated("vector", [
            Waypoint(scene.seconds(0), (2.0, -0.5), "linear", "linear"),
            Waypoint(scene.seconds(12), (0.4, 0.1), "linear", "linear"),
            Waypoint(scene.seconds(24), (2.3, 0.6), "linear", "linear"),
        ]),
        animated("angle", [
            Waypoint(scene.seconds(0), 0.0, "linear", "linear"),
            Waypoint(scene.seconds(12), -40.0, "linear", "linear"),
            Waypoint(scene.seconds(24), 20.0, "linear", "linear"),
        ]),
    )
    scene.element.insert(0, bones)

    scene.add_layer("solid_color", "Bg", {"color": (0.0, 0.0, 0.0, 1.0)})
    cup = scene.add_group("Cup")
    # Asymmetric green cup (two circles) so both position AND rotation jumps are visible!
    cup.canvas.add_layer("circle", "CupBody", {"color": (0.0, 1.0, 0.0, 1.0), "radius": 0.3, "origin": (0.0, 0.0)})
    cup.canvas.add_layer("circle", "CupHandle", {"color": (0.0, 1.0, 0.0, 1.0), "radius": 0.14, "origin": (0.35, 0.15)})
    cup.set("transformation", parent_switch.composite("transformation", offset=(-1.6, 0.2), angle=15.0))
    scene.save(path)
    return path


def _run_plugin(scene_path, dialog, tmp_path, selected=()):
    extra = tmp_path / "extra.json"
    extra.write_text(json.dumps({
        "canvas_state": {"selected_layers": list(selected)},
        "dialog": dialog,
    }), encoding="utf-8")
    return subprocess.run([sys.executable, PLUGIN, scene_path, extra], capture_output=True, text=True)


def test_parent_switch_matrix_compensation_and_errors(tmp_path):
    scene_path = _make_two_hands_scene(tmp_path / "hands.sif")
    scene = Scene.open(scene_path)
    cup = scene.find("Cup")

    report = parent_switch.setup_parent_switch(scene, cup, "LeftHand", "RightHand", switch_frame=12)
    assert report.weight_ref == "ps_Cup_weight"

    # At switch frame (t = 0.5s), Bone A * base_a MUST equal Bone B * base_b!
    t12 = scene.seconds(12)
    m_a = parent_switch.bone_link_matrix(scene, scene.bone("LeftHand").guid, t12)
    m_b = parent_switch.bone_link_matrix(scene, scene.bone("RightHand").guid, t12)
    assert m_a.transform_point(report.base_a) == pytest.approx(m_b.transform_point(report.base_b), abs=1e-6)
    assert m_a.transform_point(report.base_a) == pytest.approx(report.world_at_switch, abs=1e-6)

    with pytest.raises(ValueError, match="two different bones"):
        parent_switch.setup_parent_switch(scene, cup, "LeftHand", "LeftHand", switch_frame=12)


def test_parent_switch_plugin_errors_leave_scene_untouched(smoke_scene, tmp_path):
    scene_path = tmp_path / "no_bones.sif"
    scene_path.write_bytes(smoke_scene.read_bytes())
    before = scene_path.read_bytes()
    res = _run_plugin(scene_path, {}, tmp_path)
    assert res.returncode != 0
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
def test_engine_renders_seamless_hand_off_with_zero_jump(tmp_path):
    scene_path = _make_two_hands_scene(tmp_path / "handoff.sif")
    res = _run_plugin(scene_path, {
        "bone_a": "LeftHand",
        "bone_b": "RightHand",
        "switch_frame": "12",
        "attach_frame": "0",
        "blend_frames": "0",
        "layer_name": "Cup",
    }, tmp_path)
    assert res.returncode == 0, res.stderr

    # Render frame 12 (w = 1.0, in RightHand) and frame 24 (after RightHand moves right).
    f12_right = _render_frame(scene_path, 12, tmp_path / "f12_right.png")
    f24_right = _render_frame(scene_path, 24, tmp_path / "f24_right.png")

    # Compare frame 12 with w forced to 0.0 (still in LeftHand): MUST BE PIXEL-IDENTICAL (zero jump)!
    probe_path = tmp_path / "probe_left.sif"
    probe = Scene.open(scene_path)
    probe.exported("ps_Cup_weight").set(0.0)
    probe.save(probe_path)
    f12_left = _render_frame(probe_path, 12, tmp_path / "f12_left.png")
    assert f12_right == f12_left

    # At frame 24, the cup followed RightHand strongly to the RIGHT (not back left with LeftHand).
    is_green = lambda px: px[1] > 180 and px[0] < 40 and px[2] < 40
    x12 = _centroid_x(_decode_png_rgb(f12_right)[2], is_green)
    x24 = _centroid_x(_decode_png_rgb(f24_right)[2], is_green)
    assert x24 > x12 + 40
