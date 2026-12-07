import json
import shutil
import subprocess
import sys

import pytest
from lullaby_sif import Cancelled, Context, PluginError, Scene, new_plugin, run_exporter, run_importer, run_plugin, tr
from lullaby_sif.times import format_time, parse_time


@pytest.mark.parametrize("text, seconds", [
    ("1.5s", 1.5), ("2s 12f", 2.5), ("12f", 0.5), ("1m 3s", 63), ("1h", 3600), ("0", 0), ("48", 2),
    ("-1s", -1), ("00:00:02.12", 2.5), ("00:01:00", 60)])
def test_parse_time(text, seconds):
    assert parse_time(text, 24) == pytest.approx(seconds)


def test_format_time():
    assert [format_time(value) for value in (0, 1.5, 1 / 24, 10, -0.0)] == ["0s", "1.5s", "0.04166667s", "10s", "0s"]
    for text in ("SOT", "EOT"):
        assert format_time(parse_time(text, 24)) == text
    with pytest.raises(ValueError):
        parse_time("soon", 24)


def test_context_reads_the_studio_file(rig_scene, tmp_path):
    extra = tmp_path / "extra.json"
    # Exactly what the studio writes: no quotes around the time, 50 milliseconds as "50".
    extra.write_text('{"canvas_state":{"current_time":00:00:01.50,"selected_layers":["/layer[1]"]},"dialog":{"a":"b"}}')
    context = Context.load(extra, Scene.open(rig_scene))
    assert context.current_time == 1.05
    assert [layer.name for layer in context.selected] == ["Body"]
    assert context.dialog == {"a": "b"}


def test_run_plugin(rig_scene, tmp_path):
    path = shutil.copy(rig_scene, tmp_path / "a.sif")

    def rename(scene, context):
        scene.find("Body").name = "Torso"

    def fail(error):
        def main(scene, context):
            scene.find("Torso").name = "Lost"
            raise error
        return main

    run_plugin(rename, [str(path)])
    run_plugin(fail(Cancelled()), [str(path)])
    with pytest.raises(SystemExit, match="Pick a layer"):
        run_plugin(fail(PluginError("Pick a layer")), [str(path)])
    assert Scene.open(path).children[0].name == "Torso"
    with pytest.raises(SystemExit):
        run_plugin(rename, [])


def test_run_importer_and_exporter(tmp_path):
    source, scene_path, target = tmp_path / "in.txt", tmp_path / "a.sif", tmp_path / "out.txt"
    source.write_text("30")
    run_importer(lambda path, context: Scene.new(frames=int(path.read_text())), [str(source), str(scene_path)])
    run_exporter(lambda scene, path, context: path.write_text(str(scene.frame_count)), [str(scene_path), str(target)])
    assert target.read_text() == "30"

    def cancel(*args):
        raise Cancelled
    run_exporter(cancel, [str(scene_path), str(target)])
    with pytest.raises(SystemExit):
        run_importer(cancel, [str(source), str(scene_path)])


def test_tr(monkeypatch):
    monkeypatch.setenv("LANGUAGE", "pt_BR")
    assert tr("Yes", "Sim") == "Sim"
    monkeypatch.setenv("LANGUAGE", "en_US")
    assert tr("Yes", "Sim") == "Yes"


def test_generated_plugin_passes_its_own_test(smoke_scene, tmp_path):
    root = smoke_scene.parents[2]
    shutil.copytree(root / "plugins/lib", tmp_path / "plugins/lib")
    shutil.copy(root / "plugins/conftest.py", tmp_path / "plugins")
    shutil.copytree(root / "tests/scenes", tmp_path / "tests/scenes")
    new_plugin.main(["hide-it", "Hide & seek", "Esconder", "--into", str(tmp_path / "plugins")])
    assert "Hide &amp; seek" in (tmp_path / "plugins/hide-it/plugin.xml").read_text(encoding="utf-8")
    subprocess.run([sys.executable, "-m", "pytest", "-q", tmp_path / "plugins/hide-it"], check=True, cwd=tmp_path)
    for name in ("hide-it", "Bad Name"):
        with pytest.raises(SystemExit):
            new_plugin.main([name, "A", "B", "--into", str(tmp_path / "plugins")])


def test_context_without_file():
    assert json.dumps(Context.load(None).dialog) == "{}"
