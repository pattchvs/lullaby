import xml.etree.ElementTree as ET

import make_scenes
import run


def values(open_ms=100.0, render_ms=100.0, viewport_ms=100.0):
    return {"open_ms": open_ms, "render_ms": render_ms, "viewport_ms": viewport_ms}


def test_ten_percent_is_allowed_and_more_is_not():
    assert run.worse(values(), values(viewport_ms=109)) == []
    assert run.worse(values(), values(viewport_ms=112)) == ["viewport_ms"]
    assert run.worse(values(), values(viewport_ms=50)) == []


def test_tiny_differences_are_noise():
    assert run.worse(values(open_ms=1), values(open_ms=3)) == []


def test_table_shows_before_and_after():
    text, regressions = run.table({"a": values(open_ms=150)}, {"a": values()})
    assert "100.0 → 150.0 (+50%) ❌" in text
    assert regressions == ["a: Open +50%"]


def test_table_without_baseline():
    text, regressions = run.table({"a": values()})
    assert "| a | 100.0 | 100.0 | 100.0 |" in text
    assert regressions == []


def test_suspected_regression_is_measured_again(monkeypatch):
    # The first new run is slow by accident, the following ones are not.
    new_times = iter([200, 100, 100, 100, 100])
    calls = []

    def measure(build, *_):
        calls.append(build)
        return values(open_ms=next(new_times) if build == "new" else 100)

    monkeypatch.setattr(run, "measure", measure)
    old, new = run.benchmark(["old", "new"], "scene", 1, 1, runs=1)
    assert run.worse(old, new) == []
    assert calls.count("old") == calls.count("new") == 3


def test_synthetic_scenes_are_valid_and_repeatable(tmp_path):
    folders = [tmp_path / "a", tmp_path / "b"]
    for folder in folders:
        folder.mkdir()
        make_scenes.make(folder)
    names = sorted(path.name for path in folders[0].iterdir())
    assert {f"{name}.sif" for name, scene in run.SCENES.items() if scene[0] is None} <= set(names)
    for name in names:
        assert (folders[0] / name).read_bytes() == (folders[1] / name).read_bytes()
        if name.endswith(".sif"):
            ET.parse(folders[0] / name)
