import json
import os
import shutil
import subprocess
import sys
from pathlib import Path

import pytest
from lullaby_sif import Ref, Scene

PLUGIN = Path(__file__).with_name("palette_link.py")

DAY_GPL = """GIMP Palette
Name: Lullaby Day
115 167 179 Sky
229 150 196 Pink
 31  58  66 Ink
"""


def _run_link(scene_path, dialog, tmp_path, selected=()):
    extra = tmp_path / "extra.json"
    extra.write_text(json.dumps({
        "canvas_state": {"selected_layers": list(selected)},
        "dialog": dialog,
    }), encoding="utf-8")
    return subprocess.run([sys.executable, PLUGIN, scene_path, extra], capture_output=True, text=True)


def test_palette_link_plugin(palette_scene, tmp_path):
    scene_path = shutil.copy(palette_scene, tmp_path / "scene.sif")
    gpl = tmp_path / "day.gpl"
    gpl.write_text(DAY_GPL, encoding="utf-8")

    result = _run_link(scene_path, {"palette": str(gpl), "tolerance": "2", "prefix": ""}, tmp_path)
    assert result.returncode == 0, result.stderr
    scene = Scene.open(scene_path)
    assert set(scene.library()) == {"Sky", "Pink", "Ink"}
    assert scene.find("Sky").param("color").ref == Ref("Sky")
    assert scene.find("Character/Body Fill").param("color").ref == Ref("Pink")
    assert scene.find("Character/Body Line").param("color").ref == Ref("Ink")
    assert scene.find("Character/Cheek").param("color").ref == Ref("Pink")
    assert scene.find("Character/Shadow").param("color").ref is None


def test_palette_link_selected_only(palette_scene, tmp_path):
    scene_path = shutil.copy(palette_scene, tmp_path / "scene.sif")
    gpl = tmp_path / "day.gpl"
    gpl.write_text(DAY_GPL, encoding="utf-8")

    result = _run_link(
        scene_path,
        {"palette": str(gpl), "tolerance": "2", "prefix": "Char", "selected_only": "1"},
        tmp_path,
        selected=["/layer[2]"],
    )
    assert result.returncode == 0, result.stderr
    scene = Scene.open(scene_path)
    assert scene.find("Sky").param("color").ref is None
    assert scene.find("Character/Body Fill").param("color").ref == Ref("Char_Pink")


def test_palette_link_errors_leave_scene_untouched(palette_scene, tmp_path):
    scene_path = shutil.copy(palette_scene, tmp_path / "scene.sif")
    before = scene_path.read_bytes()

    missing = _run_link(scene_path, {"palette": str(tmp_path / "nope.gpl")}, tmp_path)
    assert missing.returncode != 0
    assert "not found" in missing.stderr.lower()

    bad_tol = _run_link(scene_path, {"palette": str(tmp_path / "nope.gpl"), "tolerance": "200"}, tmp_path)
    assert bad_tol.returncode != 0

    no_file = _run_link(scene_path, {"tolerance": "2"}, tmp_path)
    assert no_file.returncode != 0
    assert scene_path.read_bytes() == before


def _render_frame(scene_path, out_path):
    result = subprocess.run(
        [os.environ["LULLABY_RENDER"], "-t", "png", str(scene_path), "-o", str(out_path), "--time", "0f"],
        capture_output=True, encoding="utf-8", errors="replace", env={**os.environ, "LC_ALL": "C"}, check=True)
    log = [line for line in (result.stdout + result.stderr).splitlines() if "error" in line.lower()]
    assert not log, "\n".join(log)
    files = sorted(out_path.parent.glob(f"{out_path.stem}*.png"))
    assert files, f"No PNG rendered for {scene_path}"
    return files[0].read_bytes()


@pytest.mark.skipif("LULLABY_RENDER" not in os.environ, reason="LULLABY_RENDER is not set")
def test_changing_exported_color_recolors_region_and_outline(palette_scene, tmp_path):
    scene_path = shutil.copy(palette_scene, tmp_path / "scene.sif")
    gpl = tmp_path / "day.gpl"
    gpl.write_text(DAY_GPL, encoding="utf-8")

    # Link with zero tolerance so exact colors render identically before and after linking.
    original_png = _render_frame(scene_path, tmp_path / "before.png")
    result = _run_link(scene_path, {"palette": str(gpl), "tolerance": "0"}, tmp_path)
    assert result.returncode == 0, result.stderr
    linked_png = _render_frame(scene_path, tmp_path / "linked.png")
    assert linked_png == original_png

    # Change Pink (region) and Ink (outline) in the Library: rendered frame must change.
    scene = Scene.open(scene_path)
    scene.exported("Pink").set((0.1, 0.8, 0.2, 1.0))
    scene.save()
    pink_changed_png = _render_frame(scene_path, tmp_path / "pink_changed.png")
    assert pink_changed_png != linked_png

    scene.exported("Ink").set((0.95, 0.95, 0.1, 1.0))
    scene.save()
    ink_changed_png = _render_frame(scene_path, tmp_path / "ink_changed.png")
    assert ink_changed_png != pink_changed_png
