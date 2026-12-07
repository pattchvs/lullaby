import json
import os
import shutil
import subprocess
import sys
from pathlib import Path

import pytest
from lullaby_sif import Scene

LINK_PLUGIN = Path(__file__).resolve().parent.parent / "palette-link/palette_link.py"
SWAP_PLUGIN = Path(__file__).with_name("palette_swap.py")

DAY_GPL = """GIMP Palette
Name: Day
115 167 179 Sky
229 150 196 Pink
 31  58  66 Ink
"""

NIGHT_GPL = """GIMP Palette
Name: Night
 28  44  68 Sky
120  80 128 Pink
 12  18  28 Ink
"""

SUNSET_SPAL = """SYNFIGPAL1.0
Sunset
Sky
0.900000
0.550000
0.390000
1.000000
Pink
0.820000
0.430000
0.510000
1.000000
Ink
0.190000
0.090000
0.150000
1.000000
"""


def _run(plugin, scene_path, dialog, tmp_path):
    extra = tmp_path / "extra.json"
    extra.write_text(json.dumps({"dialog": dialog}), encoding="utf-8")
    return subprocess.run([sys.executable, plugin, scene_path, extra], capture_output=True, text=True)


def test_palette_swap_twice_and_back_restores_original(palette_scene, tmp_path):
    scene_path = shutil.copy(palette_scene, tmp_path / "scene.sif")
    day = tmp_path / "day.gpl"
    night = tmp_path / "night.gpl"
    sunset = tmp_path / "sunset.spal"
    day.write_text(DAY_GPL, encoding="utf-8")
    night.write_text(NIGHT_GPL, encoding="utf-8")
    sunset.write_text(SUNSET_SPAL, encoding="utf-8")

    assert _run(LINK_PLUGIN, scene_path, {"palette": str(day), "tolerance": "2"}, tmp_path).returncode == 0
    linked_xml = scene_path.read_bytes()

    assert _run(SWAP_PLUGIN, scene_path, {"palette": str(night)}, tmp_path).returncode == 0
    assert scene_path.read_bytes() != linked_xml
    assert Scene.open(scene_path).exported("Sky").get() == pytest.approx((28 / 255, 44 / 255, 68 / 255, 1.0), abs=1e-6)

    assert _run(SWAP_PLUGIN, scene_path, {"palette": str(sunset)}, tmp_path).returncode == 0
    assert Scene.open(scene_path).exported("Ink").get() == pytest.approx((0.19, 0.09, 0.15, 1.0))

    assert _run(SWAP_PLUGIN, scene_path, {"palette": str(day)}, tmp_path).returncode == 0
    assert scene_path.read_bytes() == linked_xml


def test_palette_swap_without_matching_exports_fails_cleanly(palette_scene, tmp_path):
    scene_path = shutil.copy(palette_scene, tmp_path / "scene.sif")
    before = scene_path.read_bytes()
    night = tmp_path / "night.gpl"
    night.write_text(NIGHT_GPL, encoding="utf-8")

    result = _run(SWAP_PLUGIN, scene_path, {"palette": str(night)}, tmp_path)
    assert result.returncode != 0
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
def test_palette_swap_renders_and_restores_pixels(palette_scene, tmp_path):
    scene_path = shutil.copy(palette_scene, tmp_path / "scene.sif")
    day = tmp_path / "day.gpl"
    night = tmp_path / "night.gpl"
    sunset = tmp_path / "sunset.spal"
    day.write_text(DAY_GPL, encoding="utf-8")
    night.write_text(NIGHT_GPL, encoding="utf-8")
    sunset.write_text(SUNSET_SPAL, encoding="utf-8")

    assert _run(LINK_PLUGIN, scene_path, {"palette": str(day), "tolerance": "2"}, tmp_path).returncode == 0
    day_png_1 = _render_frame(scene_path, tmp_path / "day1.png")

    assert _run(SWAP_PLUGIN, scene_path, {"palette": str(night)}, tmp_path).returncode == 0
    night_png = _render_frame(scene_path, tmp_path / "night.png")
    assert night_png != day_png_1

    assert _run(SWAP_PLUGIN, scene_path, {"palette": str(sunset)}, tmp_path).returncode == 0
    sunset_png = _render_frame(scene_path, tmp_path / "sunset.png")
    assert sunset_png != night_png

    assert _run(SWAP_PLUGIN, scene_path, {"palette": str(day)}, tmp_path).returncode == 0
    day_png_2 = _render_frame(scene_path, tmp_path / "day2.png")
    assert day_png_2 == day_png_1
