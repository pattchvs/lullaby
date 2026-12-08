import json
import os
import subprocess
import sys
from pathlib import Path

import pytest
from lullaby_sif import Scene, xml

PLUGINS = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(PLUGINS / "template-save"))

import template_save  # noqa: E402

GRAPH = """<graph version="1.0" output="Display">
<node id="Peg" type="peg" name="Peg" layer="Peg"/>
<node id="Bend" type="deformer" name="Bend" layer="Bend"/>
<node id="Arm" type="drawing" name="Arm" layer="Arm"/>
<node id="Composite" type="composite" name="Composite" mode="passthrough"/>
<node id="Display" type="display" name="Display"/>
<link from="Peg" to="Bend" kind="transform"/>
<link from="Bend" to="Arm" kind="transform"/>
<link from="Arm" to="Composite" kind="image"/>
<link from="Composite" to="Display" kind="image"/>
</graph>"""


def _curve(points):
    entries = "".join(
        f"<entry><composite type='bline_point'><point><vector><x>{x}</x><y>{y}</y></vector></point>"
        "<width><real value='1'/></width><origin><real value='0.5'/></origin>"
        "<split><bool value='false'/></split>"
        "<t1><vector><x>0</x><y>0</y></vector></t1><t2><vector><x>0</x><y>0</y></vector></t2>"
        "<split_radius><bool value='false'/></split_radius><split_angle><bool value='false'/></split_angle>"
        "</composite></entry>" for x, y in points)
    return xml.parse(f"<bline type='bline_point' loop='false'>{entries}</bline>".encode())


def _make_rig(path, texture=False):
    scene = Scene.new(width=160, height=90, fps=24, frames=12)
    skin = scene.export("Skin", (1.0, 0.2, 0.1, 1.0), "color")
    scene.export("Unused", (0.0, 0.0, 1.0, 1.0), "color")
    scene.add_layer("solid_color", "Background", {"color": (0.0, 0.0, 0.0, 1.0)})
    rig = scene.add_node_graph("Hero", GRAPH)
    peg = rig.canvas.add_group("Peg")
    peg.set("origin", (0.5, 0.0))
    arm = peg.canvas.add_switch("Arm", "1")
    art = arm.canvas.add_group("1").canvas.add_group("ColorArt")
    art.canvas.add_layer("rectangle", "Fill", {"point1": (-1.5, -0.3), "point2": (1.5, 0.3), "color": skin}, version="0.2")
    if texture:
        art.canvas.add_image("Texture", "images/skin.png")
    bend = peg.canvas.add_layer("lullaby_curve_deform", "Bend")
    bend.set("rest_bline", _curve([(-1.5, 0), (0, 0), (1.5, 0)]))
    bend.set("deform_bline", _curve([(-1.5, 0), (0, 0), (0, 1.5)]))
    scene.save(path)
    return path


def _run(plugin, scene_path, dialog, tmp_path, templates):
    extra = tmp_path / "extra.json"
    extra.write_text(json.dumps({"dialog": dialog}), encoding="utf-8")
    script = PLUGINS / plugin / (plugin.replace("-", "_") + ".py")
    return subprocess.run([sys.executable, script, scene_path, extra], capture_output=True, text=True,
                          env={**os.environ, "LULLABY_TEMPLATES_DIR": str(templates)})


def test_save_keeps_only_the_rig(tmp_path):
    shot = _make_rig(tmp_path / "shot.sif", texture=True)
    before = shot.read_bytes()
    templates = tmp_path / "library" / "characters"
    result = _run("template-save", shot, {"name": "Hero: A"}, tmp_path, templates)
    assert result.returncode == 0, result.stderr
    assert shot.read_bytes() == before

    template = Scene.open(templates / "Hero_ A.sif")
    assert [layer.name for layer in template.children] == ["Hero"]
    assert set(template.library()) == {"Skin"}
    texture = template.find("Hero/Peg/Arm/1/ColorArt/Texture")
    assert texture.param("filename").get() == "../../images/skin.png"

    saved = (templates / "Hero_ A.sif").read_bytes()
    assert _run("template-save", shot, {"name": "Hero: A"}, tmp_path, templates).returncode != 0
    assert (templates / "Hero_ A.sif").read_bytes() == saved
    assert _run("template-save", shot, {"name": "Hero: A", "replace": "1"}, tmp_path, templates).returncode == 0


def test_selection_inside_a_rig_saves_the_rig(tmp_path):
    scene = Scene.open(_make_rig(tmp_path / "shot.sif"))
    inside = [scene.find("Hero/Peg/Arm"), scene.find("Hero/Peg")]
    assert [layer.get("desc") for layer in template_save.choose_layers(scene, inside)] == ["Hero"]
    other = [scene.find("Background")]
    assert [layer.get("desc") for layer in template_save.choose_layers(scene, other)] == ["Background"]


def test_scene_without_rig_asks_for_a_selection(smoke_scene):
    with pytest.raises(ValueError):
        template_save.choose_layers(Scene.open(smoke_scene), [])


def _render(scene_path, out):
    result = subprocess.run([os.environ["LULLABY_RENDER"], "-t", "png", str(scene_path), "-o", str(out), "--time", "0f"],
                            capture_output=True, encoding="utf-8", errors="replace", env={**os.environ, "LC_ALL": "C"},
                            check=True)
    log = [line for line in (result.stdout + result.stderr).splitlines() if "error" in line.lower()]
    assert not log, "\n".join(log)
    return sorted(out.parent.glob(f"{out.stem}*.png"))[0].read_bytes()


@pytest.mark.skipif("LULLABY_RENDER" not in os.environ, reason="LULLABY_RENDER is not set")
def test_engine_renders_the_inserted_rig_like_the_original(tmp_path):
    shot = _make_rig(tmp_path / "shot.sif")
    templates = tmp_path / "templates"
    assert _run("template-save", shot, {"name": "Hero"}, tmp_path, templates).returncode == 0

    other = tmp_path / "other.sif"
    scene = Scene.new(width=160, height=90, fps=24, frames=12)
    scene.add_layer("solid_color", "Background", {"color": (0.0, 0.0, 0.0, 1.0)})
    scene.save(other)
    empty = _render(other, tmp_path / "empty.png")
    result = _run("template-insert", other, {"template_choice": "Hero.sif"}, tmp_path, templates)
    assert result.returncode == 0, result.stderr
    original = _render(shot, tmp_path / "original.png")
    assert original != empty
    assert _render(other, tmp_path / "inserted.png") == original

    # The bend and the Peg must be part of that image.
    for name, param, value in (("Hero/Peg", "origin", (0.0, 0.0)),
                               ("Hero/Peg/Bend", "deform_bline", _curve([(-1.5, 0), (0, 0), (1.5, 0)]))):
        changed = Scene.open(other)
        changed.find(name).set(param, value)
        changed.save(tmp_path / "changed.sif")
        assert _render(tmp_path / "changed.sif", tmp_path / f"{param}.png") != original

    # A second one is independent: it stays the same when the first one changes color and leaves the frame.
    assert _run("template-insert", other, {"template_choice": "Hero.sif"}, tmp_path, templates).returncode == 0
    both = Scene.open(other)
    assert [layer.name for layer in both.children] == ["Background", "Hero", "Hero_2"]
    both.exported("Hero_Skin").set((0.0, 1.0, 0.0, 1.0))
    both.find("Hero/Peg").set("origin", (50.0, 0.0))
    both.save()
    assert _render(other, tmp_path / "both.png") == original
