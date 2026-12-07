import os
import subprocess
import sys
import xml.etree.ElementTree as ET
import zipfile
from pathlib import Path

import pytest
from lullaby_sif import (Ref, Scene, Waypoint, animated, bone_link, composite, constant, linear, random, scale, switch,
                         time_loop)

REPO = Path(__file__).parents[2]
sys.path.insert(0, str(REPO / "bench"))
import make_scenes  # noqa: E402
import run as bench  # noqa: E402


def canonical(path):
    return ET.canonicalize(from_file=str(path), with_comments=True)


@pytest.fixture
def rig(rig_scene):
    return Scene.open(rig_scene)


@pytest.mark.parametrize("name", [*bench.SCENES, "rig", "smoke"])
def test_round_trip_keeps_everything(name, tmp_path):
    if name in ("rig", "smoke"):
        source = REPO / f"tests/scenes/{name}.sif"
    else:
        make_scenes.make(tmp_path)
        source = bench.SCENES[name][0] or tmp_path / f"{name}.sif"
    target = tmp_path / "copy.sif"
    Scene.open(source).save(target)
    assert canonical(target) == canonical(source)


@pytest.mark.parametrize("kind", ["sifz", "sfg"])
def test_compressed_formats(rig, rig_scene, tmp_path, kind):
    rig.save(tmp_path / f"scene.{kind}")
    again = Scene.open(tmp_path / f"scene.{kind}")
    again.save()
    Scene.open(again.path).save(tmp_path / "plain.sif")
    assert canonical(tmp_path / "plain.sif") == canonical(rig_scene)


def test_sfg_keeps_embedded_files(rig, tmp_path):
    path = tmp_path / "scene.sfg"
    rig.save(path)
    with zipfile.ZipFile(path, "a") as archive:
        archive.writestr("images/", b"")
        archive.writestr("images/a.png", b"pixels")
    Scene.open(path).save()
    with zipfile.ZipFile(path) as archive:
        assert archive.read("images/a.png") == b"pixels"
    with pytest.raises(ValueError, match="embedded"):
        Scene.open(path).save(tmp_path / "scene.sif")


def test_refuses_other_files(tmp_path):
    (tmp_path / "a.sif").write_text("<svg/>")
    with pytest.raises(ValueError, match="not a scene"):
        Scene.open(tmp_path / "a.sif")
    with zipfile.ZipFile(tmp_path / "a.sfg", "w") as archive:
        archive.writestr("other", b"")
    with pytest.raises(ValueError, match="no project"):
        Scene.open(tmp_path / "a.sfg")


def test_canvas_settings(rig):
    assert (rig.width, rig.height, rig.fps) == (480, 270, 24)
    assert rig.view_box == (-4, 2.25, 4, -2.25)
    assert (rig.frame_count, rig.duration, rig.begin) == (48, 2, 0)
    assert rig.frame(rig.seconds(13)) == 13


def test_find_layers(rig):
    assert [layer.name for layer in rig.layers(type="circle")] == ["Ball", "Head", "Hand"]
    assert rig.layers("Hand") == [rig.find("Body/Hand")] == [rig.find(["Body", "Hand"])]
    assert len({rig.find("Body"), rig.find("Body")}) == 1
    assert repr(rig.find("Body")) == "<Layer group 'Body'>"
    for path in ("Body/Leg", "Body/Hand/Finger"):
        with pytest.raises(KeyError):
            rig.find(path)


def test_layer_at_uses_studio_paths(rig):
    assert rig.layer_at("/layer[1]").name == "Body"
    assert rig.layer_at("/layer[1]/param[@name='canvas']/canvas/layer[2]").name == "Hand"
    assert rig.layer_at("Prop/layer[1]").name == rig.layer_at(":Prop/layer[1]").name == "Ball"
    for path in ("/layer[9]", "Nothing/layer[1]"):
        with pytest.raises(KeyError):
            rig.layer_at(path)


def test_edit_layer(rig):
    hand = rig.find("Body/Hand")
    assert not hand.active
    hand.active, hand.name = True, "Left hand"
    assert rig.find("Body/Left hand").active
    hand.param("radius").set(1)
    assert hand.param("radius").type == "real"
    assert hand.param("radius").get() == 1.0
    hand.set("amount", 0.5)
    hand.set("amount", 0.25)
    assert hand.param("amount").get() == 0.25
    with pytest.raises(KeyError):
        hand.param("nothing")
    with pytest.raises(TypeError):
        hand.set("bad", None)
    assert "bad" not in hand.params


def test_waypoints(rig):
    origin = rig.find("Body/Head").param("origin")
    assert origin.waypoints() == []
    origin.set_waypoint(1, (1, 1), "linear")
    origin.set_waypoint(0, (0, 0))
    origin.set_waypoint(0.5, (9, 9))
    origin.set_waypoint(0.5001, (2, 2), "constant", "halt")
    assert [(point.time, point.value) for point in origin.waypoints()] == [(0, (0, 0)), (0.5001, (2, 2)), (1, (1, 1))]
    assert (origin.waypoints()[1].before, origin.waypoints()[1].after) == ("constant", "halt")
    with pytest.raises(ValueError, match="not fixed"):
        origin.get()
    with pytest.raises(ValueError, match="interpolation"):
        origin.set_waypoint(0, (0, 0), "smooth")
    origin.set(linear("vector", (1, 0), (0, 0)))
    with pytest.raises(ValueError, match="converter"):
        origin.set_waypoint(0, (0, 0))


def test_waypoints_of_a_linked_value(rig):
    radius = rig.find("Body/Head").param("radius")
    points = radius.waypoints()
    assert points[1] == Waypoint(1, 1.0, "auto", "linear", {"tension": "0.500000"})
    radius.set_waypoint(2, 3)
    assert radius.ref == "Beat"
    assert len(rig.exported("Beat").waypoints()) == 3
    radius.set_waypoints(points)
    assert rig.exported("Beat").waypoints() == points
    rig.find("Body/Hand").param("radius").set_waypoint(0, Ref("Beat"))
    assert rig.find("Body/Hand").param("radius").waypoints()[0].value == Ref("Beat")


def test_library(rig):
    assert list(rig.library()) == ["Skin", "Beat"]
    head = rig.find("Body/Head").param("color")
    rig.exported("Skin").set((0, 0, 1, 1))
    assert head.get() == (0, 0, 1, 1)
    rig.export("Line", (0.0, 0.0, 0.0, 1.0))
    rig.export("Double", scale("real", Ref("Beat"), 2))
    assert [item.get("id") for item in rig.element.find("defs")] == ["Skin", "Line", "Beat", "Double", "Prop"]
    head.set(Ref("Line"))
    assert head.ref == "Line"
    head.set((1, 1, 1, 1))
    assert head.ref is None
    assert rig.exported("Line").get() == (0, 0, 0, 1)
    assert head.export("White") == head.export("ignored") == "White"
    with pytest.raises(ValueError, match="already"):
        rig.export("Skin", 1.0)
    with pytest.raises(ValueError, match="try 'Dark_skin'"):
        rig.export("Dark skin", 1.0)
    with pytest.raises(ValueError, match="another"):
        rig.exported("Skin").set(Ref("Line"))
    with pytest.raises(KeyError):
        rig.exported("Nothing")


def test_free_name(rig):
    assert rig.free_name("Skin") == "Skin_2"
    assert rig.free_name("1 a") == "_1_a"
    assert rig.free_name("maçã") == "maçã"
    # The second byte of this letter is one that Synfig refuses.
    assert rig.free_name("à") == "_"


def test_references():
    assert Ref("Skin").path == ":Skin"
    for path in (":Prop:Size", "other.sif#:Skin"):
        assert Ref.from_path(path).path == path


def test_constants():
    with pytest.raises(TypeError):
        constant(constant(1.0), "vector")
    with pytest.raises(TypeError):
        constant(1, "gradient")
    with pytest.raises(ValueError):
        constant((1, 2, 3), "vector")
    with pytest.raises(ValueError):
        constant(Ref("Skin"))
    with pytest.raises(TypeError):
        composite("gradient")
    with pytest.raises(TypeError, match="takes x, y"):
        composite("vector", x=1)


def build_everything():
    """A scene that uses every kind of layer and converter."""
    scene = Scene.open(REPO / "tests/scenes/rig.sif")
    beat, night = Ref("Beat"), scene.export("IsNight", True)
    swing = animated("angle", [Waypoint(1, 90), Waypoint(0, 0)])
    origins = {
        "linear": linear("vector", (1, 0), (-2, 0)),
        "scale": scale("vector", (1, 1), beat),
        "composite": composite("vector", x=beat, y=0),
        "switch": switch("vector", (0, 0), (2, 0), night),
        "loop": time_loop("vector", animated("vector", [Waypoint(0, (0, 0)), Waypoint(1, (1, 0))]), 1),
        "random": random("vector", (0, 0), radius=0.1, seed=7),
        "bone": bone_link("vector", scene.bone("Arm"), (0, 0)),
    }
    for name, origin in origins.items():
        scene.add_layer("circle", name, {"color": (1.0, 0.0, 0.0, 1.0), "radius": 0.1, "origin": origin})
    group = scene.add_group("Group", [scene.find("linear"), scene.find("scale")], index=1)
    group.set("transformation", composite("transformation", angle=swing))
    pick = scene.add_switch("Pick", "switch", [scene.find("switch"), scene.find("loop")])
    pick.param("layer_name").set_waypoint(1, "loop", "constant")
    scene.add_sound("Voice", "missing.wav", delay=0.5)
    scene.add_image("Photo", "photo.png", (-1, 1), (1, -1))
    return scene


def test_build_layers():
    scene = build_everything()
    assert [layer.name for layer in scene.children] == [
        "Body", "Group", "composite", "random", "bone", "Pick", "Voice", "Photo"]
    assert scene.find("Voice").canvas is None
    assert scene.find("Voice").param("delay").get() == 0.5
    with pytest.raises(ValueError, match="not directly"):
        scene.add_group("Bad", [scene.find("Body/Head")])
    with pytest.raises(ValueError, match="version"):
        scene.add_layer("unknown")
    with pytest.raises(KeyError):
        scene.bone("Leg")


def test_new_scene(tmp_path):
    scene = Scene.new(1000, 500, 25, 50)
    scene.export("Size", 1.0)
    scene.add_image("Background", "a.png")
    scene.save(tmp_path / "new.sif")
    again = Scene.open(tmp_path / "new.sif")
    assert (again.fps, again.frame_count, again.view_box) == (25, 50, (-4.5, 2.25, 4.5, -2.25))
    assert again.find("Background").param("br").get() == (4.5, -2.25)


@pytest.mark.skipif("LULLABY_RENDER" not in os.environ, reason="LULLABY_RENDER is not set")
@pytest.mark.parametrize("kind", ["sif", "sifz", "sfg"])
def test_engine_reads_what_the_library_writes(tmp_path, kind):
    make_scenes.write_png(tmp_path / "photo.png", 8, 8, 1)
    scene = build_everything()
    scene.element.remove(scene.find("Voice").element)
    scene.save(tmp_path / f"scene.{kind}")
    result = subprocess.run(
        [os.environ["LULLABY_RENDER"], tmp_path / f"scene.{kind}", "-o", tmp_path / "out.png", "--time", "1s"],
        capture_output=True, encoding="utf-8", errors="replace", env={**os.environ, "LC_ALL": "C"}, check=True)
    log = [line for line in (result.stdout + result.stderr).splitlines() if "scene." in line or "error" in line]
    assert not [line for line in log if "error" in line or "warning" in line]
    assert list(tmp_path.glob("out*.png"))
