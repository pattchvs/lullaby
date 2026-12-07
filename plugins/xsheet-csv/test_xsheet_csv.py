import json
import os
from pathlib import Path
import subprocess
import sys

import pytest
from lullaby_sif import Scene, Waypoint

PLUGIN_DIR = Path(__file__).resolve().parent
EXPORT_PLUGIN = PLUGIN_DIR / "xsheet_export.py"
IMPORT_PLUGIN = PLUGIN_DIR / "xsheet_import.py"


def _make_renderable_switch_scene(path):
    scene = Scene.new(width=160, height=90, fps=24, frames=12)
    scene.add_layer("solid_color", "Bg", {"color": (0.1, 0.1, 0.1, 1.0)})
    mouth = scene.add_switch("Mouth", "Closed")
    closed = mouth.canvas.add_group("Closed")
    closed.canvas.add_layer("circle", "Red", {"color": (1.0, 0.0, 0.0, 1.0), "radius": 1.0})
    open_g = mouth.canvas.add_group("Open")
    open_g.canvas.add_layer("circle", "Green", {"color": (0.0, 1.0, 0.0, 1.0), "radius": 1.0})
    wide = mouth.canvas.add_group("Wide")
    wide.canvas.add_layer("circle", "Blue", {"color": (0.0, 0.0, 1.0, 1.0), "radius": 1.0})
    mouth.param("layer_name").set_waypoints([
        Waypoint(0.0, "Closed", "constant", "constant"),
        Waypoint(scene.seconds(4), "Open", "constant", "constant"),
        Waypoint(scene.seconds(8), "Wide", "constant", "constant"),
    ])
    scene.save(path)
    return path


def _run_import(scene_path, csv_path, tmp_path):
    extra = tmp_path / "extra.json"
    extra.write_text(json.dumps({"dialog": {"csv": str(csv_path)}}), encoding="utf-8")
    return subprocess.run([sys.executable, IMPORT_PLUGIN, scene_path, extra], capture_output=True, text=True)


def test_xsheet_export_and_import_plugins_roundtrip(tmp_path):
    scene_path = _make_renderable_switch_scene(tmp_path / "shot.sif")
    before = Scene.open(scene_path)
    before_wps = before.find("Mouth").param("layer_name").waypoints()
    csv_path = tmp_path / "shot.csv"

    exp = subprocess.run([sys.executable, EXPORT_PLUGIN, scene_path, csv_path], capture_output=True, text=True)
    assert exp.returncode == 0, exp.stderr
    assert csv_path.is_file()
    exported_first = csv_path.read_text(encoding="utf-8")

    imp = _run_import(scene_path, csv_path, tmp_path)
    assert imp.returncode == 0, imp.stderr
    after = Scene.open(scene_path)
    assert after.find("Mouth").param("layer_name").waypoints() == before_wps

    csv_again = tmp_path / "shot_again.csv"
    assert subprocess.run([sys.executable, EXPORT_PLUGIN, scene_path, csv_again], check=False).returncode == 0
    assert csv_again.read_text(encoding="utf-8") == exported_first


def test_xsheet_export_without_switches_fails_cleanly(smoke_scene, tmp_path):
    csv_path = tmp_path / "out.csv"
    res = subprocess.run([sys.executable, EXPORT_PLUGIN, smoke_scene, csv_path], capture_output=True, text=True)
    assert res.returncode != 0
    assert not csv_path.exists()


def test_xsheet_import_error_leaves_scene_untouched(tmp_path):
    scene_path = _make_renderable_switch_scene(tmp_path / "shot.sif")
    before = scene_path.read_bytes()
    bad_csv = tmp_path / "bad.csv"
    bad_csv.write_text("Frame,Nonexistent\n0,Open\n", encoding="utf-8")
    res = _run_import(scene_path, bad_csv, tmp_path)
    assert res.returncode != 0
    assert scene_path.read_bytes() == before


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
def test_engine_renders_edited_xsheet_timing(tmp_path):
    scene_path = _make_renderable_switch_scene(tmp_path / "shot.sif")
    csv_path = tmp_path / "shot.csv"
    assert subprocess.run([sys.executable, EXPORT_PLUGIN, scene_path, csv_path], check=False).returncode == 0

    # Render initial frames: f0=Closed (red), f5=Open (green), f9=Wide (blue).
    f0_red = _render_frame(scene_path, 0, tmp_path / "orig0.png")
    f5_green = _render_frame(scene_path, 5, tmp_path / "orig5.png")
    f9_blue = _render_frame(scene_path, 9, tmp_path / "orig9.png")
    assert len({f0_red, f5_green, f9_blue}) == 3

    # Simulate editing in LibreOffice (semicolons, shifted timing: Wide starts at frame 2, Closed returns at frame 8).
    csv_path.write_text(
        "\ufeffFrame;Mouth\r\n"
        "0;Open\r\n"
        "1;\r\n"
        "2;Wide\r\n"
        "3;\r\n"
        "8;Closed\r\n",
        encoding="utf-8",
    )
    res = _run_import(scene_path, csv_path, tmp_path)
    assert res.returncode == 0, res.stderr

    # Frame 0 should now match Open (green), frame 5 should hold Wide (blue), frame 9 should hold Closed (red).
    assert _render_frame(scene_path, 0, tmp_path / "edit0.png") == f5_green
    assert _render_frame(scene_path, 5, tmp_path / "edit5.png") == f9_blue
    assert _render_frame(scene_path, 9, tmp_path / "edit9.png") == f0_red
