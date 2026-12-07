import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

import pytest
from lullaby_sif import Ref, Scene

PLUGIN_DIR = Path(__file__).resolve().parent
sys.path.insert(0, str(PLUGIN_DIR))

import template_insert  # noqa: E402

PLUGIN = PLUGIN_DIR / "template_insert.py"


def _run_insert(scene_path, dialog, tmp_path, env=None):
    extra = tmp_path / "extra.json"
    extra.write_text(json.dumps({"dialog": dialog}), encoding="utf-8")
    return subprocess.run([sys.executable, PLUGIN, scene_path, extra], capture_output=True, text=True, env=env)


def test_insert_same_character_twice_creates_independent_instances(rig_scene, tmp_path):
    templates_dir = tmp_path / "templates"
    templates_dir.mkdir()
    tpl = shutil.copy(rig_scene, templates_dir / "hero.sif")

    assert template_insert.list_templates(templates_dir) == [tpl]

    scene_path = tmp_path / "shot.sif"
    Scene.new(width=320, height=180, fps=24, frames=24).save(scene_path)
    env = {**os.environ, "LULLABY_TEMPLATES_DIR": str(templates_dir)}

    res1 = _run_insert(scene_path, {"template_choice": "hero.sif", "instance_name": "Hero"}, tmp_path, env=env)
    assert res1.returncode == 0, res1.stderr
    res2 = _run_insert(scene_path, {"template_choice": "hero.sif", "instance_name": "Hero"}, tmp_path, env=env)
    assert res2.returncode == 0, res2.stderr

    scene = Scene.open(scene_path)
    assert [layer.name for layer in scene.children] == ["Hero", "Hero_2"]

    # Exported values must be completely separate and linked to each instance.
    assert scene.find("Hero/Head").param("color").ref == Ref("Hero_Skin")
    assert scene.find("Hero_2/Head").param("color").ref == Ref("Hero_2_Skin")
    assert scene.find("Hero/Head").param("radius").ref == Ref("Hero_Beat")
    assert scene.find("Hero_2/Head").param("radius").ref == Ref("Hero_2_Beat")

    # Changing Hero_Skin must NOT change Hero_2_Skin.
    scene.exported("Hero_Skin").set((0.0, 1.0, 0.0, 1.0))
    assert scene.exported("Hero_2_Skin").get() == pytest.approx((0.8, 0.5, 0.4, 1.0))

    # Bones must have distinct GUIDs and names.
    bones = scene.bones()
    assert len(bones) == 2
    assert len({b.guid for b in bones}) == 2
    assert {b.name for b in bones} == {"Hero_Arm", "Hero_2_Arm"}


def test_insert_missing_template_fails_cleanly(smoke_scene, tmp_path):
    scene_path = shutil.copy(smoke_scene, tmp_path / "shot.sif")
    before = scene_path.read_bytes()
    res = _run_insert(scene_path, {"template_file": str(tmp_path / "missing.sif")}, tmp_path)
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
def test_engine_renders_two_inserted_characters_independently(tmp_path):
    # Create a character template with an exported Skin color.
    tpl_path = tmp_path / "char.sif"
    tpl = Scene.new(width=320, height=180, fps=24, frames=12)
    skin = tpl.export("Skin", (1.0, 0.0, 0.0, 1.0), "color")
    body = tpl.add_group("Body")
    body.canvas.add_layer("circle", "Head", {"color": skin, "radius": 0.6, "origin": (0.0, 0.0)})
    tpl.save(tpl_path)

    shot_path = tmp_path / "shot.sif"
    shot = Scene.new(width=320, height=180, fps=24, frames=12)
    shot.add_layer("solid_color", "Bg", {"color": (0.0, 0.0, 0.0, 1.0)})
    shot.save(shot_path)

    assert _run_insert(shot_path, {"template_file": str(tpl_path), "instance_name": "Char"}, tmp_path).returncode == 0
    assert _run_insert(shot_path, {"template_file": str(tpl_path), "instance_name": "Char"}, tmp_path).returncode == 0

    shot = Scene.open(shot_path)
    shot.find("Char").set("origin", (1.5, 0.0))
    shot.find("Char_2").set("origin", (-1.5, 0.0))
    shot.save()
    both_red = _render_frame(shot_path, 0, tmp_path / "both_red.png")

    # Recolor ONLY Char's exported Skin -> rendered image changes while Char_2 stays red.
    shot.exported("Char_Skin").set((0.0, 1.0, 0.0, 1.0))
    shot.save()
    one_green = _render_frame(shot_path, 0, tmp_path / "one_green.png")
    assert one_green != both_red

    # Now recolor Char_2 as well -> changes again (proving Char_2 was still red and independent).
    shot.exported("Char_2_Skin").set((0.0, 0.0, 1.0, 1.0))
    shot.save()
    green_and_blue = _render_frame(shot_path, 0, tmp_path / "green_and_blue.png")
    assert green_and_blue != one_green
    assert green_and_blue != both_red
