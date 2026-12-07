import io
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import zipfile
import zlib

import pytest
from lullaby_sif import Ref, Scene, Waypoint, scale

PLUGIN_DIR = Path(__file__).resolve().parent
sys.path.insert(0, str(PLUGIN_DIR))

import scene_cleanup  # noqa: E402

PLUGIN = PLUGIN_DIR / "scene_cleanup.py"


def _mini_png(r, g, b):
    """Build a valid 4x4 RGB PNG using stdlib only."""
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)
    raw = b"".join(b"\x00" + bytes([r, g, b]) * 4 for _ in range(4))
    ihdr = struct.pack(">IIBBBBB", 4, 4, 8, 2, 0, 0, 0)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b"")


def _make_messy_sfg(path):
    """Create an .sfg scene with active + inactive layers, used + transitive + unused exports, and used + unused images."""
    scene = Scene.new(width=160, height=90, fps=24, frames=24)
    # Transitive export chain: ActiveRadius uses BaseRadius -> BOTH must survive!
    base_rad = scene.export("BaseRadius", 0.5, "real")
    active_rad = scene.export("ActiveRadius", scale("real", base_rad, 1.5), "real")
    # Export used ONLY by an inactive layer -> must be cleaned up!
    dead_color = scene.export("DeadColor", (1.0, 0.0, 1.0, 1.0), "color")
    # Completely unused export -> must be cleaned up!
    scene.export("OrphanColor", (0.5, 0.5, 0.5, 1.0), "color")

    scene.add_image("UsedBg", "#images/used.png")
    dot = scene.add_layer("circle", "ActiveDot", {"color": (0.0, 1.0, 0.0, 1.0), "radius": active_rad, "origin": (0.0, 0.0)})
    dot.param("origin").set_waypoints([
        Waypoint(0.0, (-1.0, 0.0), "linear", "linear"),
        Waypoint(scene.seconds(12), (1.0, 0.0), "linear", "linear"),
    ])

    inactive = scene.add_layer("circle", "OldDraft", {"color": dead_color, "radius": 2.0})
    inactive.active = False
    inactive_img = scene.add_image("OldImg", "#images/unused.png")
    inactive_img.active = False

    # Save as .sfg with both used.png and unused.png embedded.
    scene._container = [
        (zipfile.ZipInfo("images/used.png"), _mini_png(30, 60, 90)),
        (zipfile.ZipInfo("images/unused.png"), _mini_png(200, 10, 10)),
    ]
    scene.save(path)
    return path


def _run_cleanup(scene_path, dialog, tmp_path):
    extra = tmp_path / "extra.json"
    extra.write_text(json.dumps({"dialog": dialog}), encoding="utf-8")
    return subprocess.run([sys.executable, PLUGIN, scene_path, extra], capture_output=True, text=True)


def test_cleanup_removes_only_unused_and_respects_cancel(tmp_path):
    sfg = _make_messy_sfg(tmp_path / "messy.sfg")
    before_bytes = sfg.read_bytes()

    # Cancelling leaves the scene untouched.
    cancel = _run_cleanup(sfg, {"confirm": "0"}, tmp_path)
    assert cancel.returncode == 0
    assert sfg.read_bytes() == before_bytes

    # Confirming removes unused exports, inactive layers, and unused embedded image, keeping transitive exports!
    plan = scene_cleanup.analyze_cleanup(Scene.open(sfg))
    assert set(plan.unused_exports) == {"DeadColor", "OrphanColor"}
    assert set(plan.inactive_layers) == {"OldDraft", "OldImg"}
    assert plan.unused_images == ("images/unused.png",)

    ok = _run_cleanup(sfg, {"confirm": "1"}, tmp_path)
    assert ok.returncode == 0, ok.stderr

    cleaned = Scene.open(sfg)
    assert set(cleaned.library()) == {"BaseRadius", "ActiveRadius"}
    assert [layer.name for layer in cleaned.children] == ["UsedBg", "ActiveDot"]
    with zipfile.ZipFile(sfg) as archive:
        names = set(archive.namelist())
        assert "images/used.png" in names
        assert "images/unused.png" not in names


def test_selective_cleanup_preserves_refs_of_kept_inactive_layers(tmp_path):
    sfg = _make_messy_sfg(tmp_path / "selective.sfg")
    ok = _run_cleanup(sfg, {"confirm": "1", "remove_exports": "1", "remove_inactive": "0", "remove_images": "1"}, tmp_path)
    assert ok.returncode == 0, ok.stderr

    cleaned = Scene.open(sfg)
    # DeadColor is still used by OldDraft (kept), so only OrphanColor is removed.
    assert set(cleaned.library()) == {"BaseRadius", "ActiveRadius", "DeadColor"}
    assert "OldDraft" in [layer.name for layer in cleaned.children]
    with zipfile.ZipFile(sfg) as archive:
        names = set(archive.namelist())
        assert "images/used.png" in names
        assert "images/unused.png" in names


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
def test_engine_renders_identical_frames_before_and_after_cleanup(tmp_path):
    used_png = tmp_path / "used.png"
    unused_png = tmp_path / "unused.png"
    used_png.write_bytes(_mini_png(30, 60, 90))
    unused_png.write_bytes(_mini_png(200, 10, 10))

    scene = Scene.new(width=160, height=90, fps=24, frames=24)
    base_rad = scene.export("BaseRadius", 0.5, "real")
    active_rad = scene.export("ActiveRadius", scale("real", base_rad, 1.5), "real")
    dead_color = scene.export("DeadColor", (1.0, 0.0, 1.0, 1.0), "color")
    scene.export("OrphanColor", (0.5, 0.5, 0.5, 1.0), "color")

    scene.add_image("UsedBg", used_png.name)
    dot = scene.add_layer("circle", "ActiveDot", {"color": (0.0, 1.0, 0.0, 1.0), "radius": active_rad, "origin": (0.0, 0.0)})
    dot.param("origin").set_waypoints([
        Waypoint(0.0, (-1.0, 0.0), "linear", "linear"),
        Waypoint(scene.seconds(12), (1.0, 0.0), "linear", "linear"),
    ])
    inactive = scene.add_layer("circle", "OldDraft", {"color": dead_color, "radius": 2.0})
    inactive.active = False
    inactive_img = scene.add_image("OldImg", unused_png.name)
    inactive_img.active = False
    scene._container = [(zipfile.ZipInfo("images/orphan.png"), _mini_png(200, 10, 10))]
    sfg = tmp_path / "render_cleanup.sfg"
    scene.save(sfg)

    before_f0 = _render_frame(sfg, 0, tmp_path / "before0.png")
    before_f12 = _render_frame(sfg, 12, tmp_path / "before12.png")
    assert before_f0 != before_f12

    res = _run_cleanup(sfg, {"confirm": "1"}, tmp_path)
    assert res.returncode == 0, res.stderr

    with zipfile.ZipFile(sfg) as archive:
        assert "images/orphan.png" not in archive.namelist()

    after_f0 = _render_frame(sfg, 0, tmp_path / "after0.png")
    after_f12 = _render_frame(sfg, 12, tmp_path / "after12.png")
    assert after_f0 == before_f0
    assert after_f12 == before_f12
