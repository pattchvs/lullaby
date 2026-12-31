import json
import math
import os
from pathlib import Path
import shutil
import stat
import struct
import subprocess
import sys
import wave

import pytest
from lullaby_sif import PluginError, Scene

PLUGIN_DIR = Path(__file__).resolve().parent
sys.path.insert(0, str(PLUGIN_DIR))

import lipsync  # noqa: E402

MENU_PLUGIN = PLUGIN_DIR / "lipsync_audio.py"
IMPORT_PLUGIN = PLUGIN_DIR / "lipsync_import.py"


def _write_wav(path, duration_seconds=1.0, sample_rate=16000, speech_bursts=False):
    frames = int(duration_seconds * sample_rate)
    samples = bytearray()
    for index in range(frames):
        t = index / sample_rate
        if speech_bursts:
            # Modulated syllables (~3 Hz bursts of formant-like harmonics) so real Rhubarb detects speech.
            envelope = max(0.0, math.sin(2 * math.pi * 1.5 * t))
            signal = envelope * (
                0.5 * math.sin(2 * math.pi * 220 * t)
                + 0.3 * math.sin(2 * math.pi * 660 * t)
                + 0.2 * math.sin(2 * math.pi * 1320 * t)
            )
            value = int(20000 * signal)
        else:
            value = int(8000 * math.sin(2 * math.pi * 440 * t))
        samples.extend(struct.pack("<h", max(-32768, min(32767, value))))
    with wave.open(str(path), "wb") as handle:
        handle.setnchannels(1)
        handle.setsampwidth(2)
        handle.setframerate(sample_rate)
        handle.writeframes(bytes(samples))


def _make_fake_rhubarb(tmp_path, tsv_output, exit_code=0):
    """Create a cross-platform fake Rhubarb executable for subprocess tests."""
    helper = tmp_path / "fake_rhubarb_impl.py"
    helper.write_text(
        "import sys\n"
        f"sys.stdout.write({tsv_output!r})\n"
        f"sys.exit({exit_code})\n",
        encoding="utf-8",
    )
    if sys.platform == "win32":
        wrapper = tmp_path / "rhubarb.cmd"
        wrapper.write_text(f'@echo off\r\n"{sys.executable}" "{helper}" %*\r\n', encoding="utf-8")
        return wrapper
    wrapper = tmp_path / "rhubarb"
    wrapper.write_text(f'#!/bin/sh\nexec "{sys.executable}" "{helper}" "$@"\n', encoding="utf-8")
    wrapper.chmod(wrapper.stat().st_mode | stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)
    return wrapper


def test_find_rhubarb_per_platform(tmp_path):
    for plat, rel in (
        ("linux", "bin/linux/Rhubarb-1.14/rhubarb"),
        ("darwin", "bin/macos/rhubarb"),
        ("win32", "bin/windows/rhubarb.exe"),
    ):
        root = tmp_path / plat
        exe = root / rel
        exe.parent.mkdir(parents=True)
        exe.write_text("", encoding="utf-8")
        assert lipsync.find_rhubarb(plugin_dir=root, platform=plat, env={"PATH": ""}) == exe

    env_exe = tmp_path / "custom_rhubarb"
    env_exe.write_text("", encoding="utf-8")
    assert lipsync.find_rhubarb(plugin_dir=tmp_path / "empty", env={"LULLABY_RHUBARB": str(env_exe), "PATH": ""}) == env_exe

    with pytest.raises(PluginError, match="Rhubarb"):
        lipsync.find_rhubarb(plugin_dir=tmp_path / "empty", platform="linux", env={"PATH": "", "HOME": str(tmp_path)})


def test_load_mapping_json_and_text(tmp_path):
    assert lipsync.load_mapping(None) == {shape: shape for shape in lipsync.SHAPES}

    json_map = tmp_path / "rig.json"
    json_map.write_text(json.dumps({"a": "Mouth_Closed", "X": "Mouth_Rest"}), encoding="utf-8")
    loaded = lipsync.load_mapping(json_map)
    assert loaded["A"] == "Mouth_Closed"
    assert loaded["X"] == "Mouth_Rest"
    assert loaded["B"] == "B"

    txt_map = tmp_path / "rig.txt"
    txt_map.write_text("# comment\nA = Closed\nB: Smile\nC\tWide\nD, Open\n", encoding="utf-8")
    loaded_txt = lipsync.load_mapping(txt_map)
    assert (loaded_txt["A"], loaded_txt["B"], loaded_txt["C"], loaded_txt["D"]) == ("Closed", "Smile", "Wide", "Open")

    bad = tmp_path / "bad.json"
    bad.write_text('{"Z": "Nope"}', encoding="utf-8")
    with pytest.raises(ValueError, match="unknown mouth shape"):
        lipsync.load_mapping(bad)

    with pytest.raises(ValueError, match="not found"):
        lipsync.load_mapping(tmp_path / "missing.json")


def test_parse_tsv_and_quantize_cues():
    cues = lipsync.parse_tsv("0.00\tX\n0.12\tB\n0.13\tB\n0.25\tC\n0.50\tX\n")
    waypoints = lipsync.quantize_cues(cues, fps=24.0)
    assert [(round(w.time * 24), w.value, w.before, w.after) for w in waypoints] == [
        (0, "X", "constant", "constant"),
        (3, "B", "constant", "constant"),
        (6, "C", "constant", "constant"),
        (12, "X", "constant", "constant"),
    ]

    # When A and X map to the same layer, consecutive holds collapse cleanly.
    mapped = lipsync.quantize_cues(lipsync.parse_tsv("0.25\tA\n0.50\tX\n"), fps=24.0,
                                   mapping={**{s: s for s in lipsync.SHAPES}, "A": "Closed", "X": "Closed"})
    assert [(round(w.time * 24), w.value) for w in mapped] == [(0, "Closed")]

    with pytest.raises(ValueError, match="Unknown Rhubarb"):
        lipsync.parse_tsv("0.00\tZ\n")


def test_importer_plugin_wav_and_ogg(tmp_path):
    wav = tmp_path / "line1.wav"
    ogg = tmp_path / "line2.ogg"
    _write_wav(wav, duration_seconds=2.0)
    ogg.write_bytes(b"OggS")
    fake = _make_fake_rhubarb(tmp_path, "0.00\tX\n0.25\tB\n0.75\tD\n1.50\tX\n")
    mapping = tmp_path / "mouths.txt"
    mapping.write_text("A = Closed\nB = Smile\nX = Rest\n", encoding="utf-8")

    env = {**os.environ, "LULLABY_RHUBARB": str(fake)}
    for audio, start_frame, expected_offset in ((wav, 24, -1.0), (ogg, 0, None)):
        target = tmp_path / f"{audio.stem}.sif"
        extra = tmp_path / f"{audio.stem}.json"
        extra.write_text(json.dumps({"dialog": {
            "fps": "24",
            "start_frame": str(start_frame),
            "mapping": str(mapping),
            "recognizer": "phonetic",
        }}), encoding="utf-8")
        result = subprocess.run([sys.executable, IMPORT_PLUGIN, audio, target, extra],
                                capture_output=True, text=True, env=env)
        assert result.returncode == 0, result.stderr
        scene = Scene.open(target)
        group = scene.find(audio.stem)
        if expected_offset is None:
            assert "time_offset" not in group.params
        else:
            assert group.param("time_offset").get() == pytest.approx(expected_offset)
        sound = group.canvas.find(f"{audio.stem} Audio")
        assert sound.param("delay").get() == pytest.approx(start_frame / 24.0)
        mouth = group.canvas.find(f"{audio.stem} Mouth")
        assert [child.name for child in mouth.canvas.children] == ["Closed", "Smile", "C", "D", "E", "F", "G", "H", "Rest"]
        assert [(round(w.time * 24), w.value) for w in mouth.param("layer_name").waypoints()] == [
            (0, "Rest"), (6, "Smile"), (18, "D"), (36, "Rest")
        ]


def test_menu_plugin_two_lines_at_different_frames(smoke_scene, tmp_path):
    scene_path = shutil.copy(smoke_scene, tmp_path / "shot.sif")
    wav1, wav2 = tmp_path / "hello.wav", tmp_path / "reply.wav"
    _write_wav(wav1, 1.0)
    _write_wav(wav2, 1.0)
    fake = _make_fake_rhubarb(tmp_path, "0.00\tX\n0.125\tB\n0.50\tC\n0.75\tX\n")
    env = {**os.environ, "LULLABY_RHUBARB": str(fake)}

    for audio, frame, name in ((wav1, 12, "Alice"), (wav2, 36, "Bob")):
        extra = tmp_path / f"{name}.json"
        extra.write_text(json.dumps({
            "canvas_state": {"current_time": "00:00:00.0"},
            "dialog": {"audio": str(audio), "start_frame": str(frame), "group_name": name},
        }), encoding="utf-8")
        res = subprocess.run([sys.executable, MENU_PLUGIN, scene_path, extra],
                             capture_output=True, text=True, env=env)
        assert res.returncode == 0, res.stderr

    scene = Scene.open(scene_path)
    alice, bob = scene.find("Alice"), scene.find("Bob")
    assert alice.param("time_offset").get() == pytest.approx(-0.5)
    assert bob.param("time_offset").get() == pytest.approx(-1.5)
    assert alice.canvas.find("Alice Audio").param("delay").get() == pytest.approx(0.5)
    assert bob.canvas.find("Bob Audio").param("delay").get() == pytest.approx(1.5)
    assert alice.canvas.find("Alice Audio").param("filename").get() == "hello.wav"
    assert [c.name for c in alice.canvas.find("Alice Mouth").canvas.children] == list(lipsync.SHAPES)


def test_rhubarb_failure_leaves_scene_untouched(smoke_scene, tmp_path):
    scene_path = shutil.copy(smoke_scene, tmp_path / "shot.sif")
    before = scene_path.read_bytes()
    wav = tmp_path / "bad.wav"
    _write_wav(wav, 0.5)
    broken = _make_fake_rhubarb(tmp_path, "", exit_code=2)
    extra = tmp_path / "extra.json"
    extra.write_text(json.dumps({"dialog": {"audio": str(wav), "start_frame": "0"}}), encoding="utf-8")
    res = subprocess.run([sys.executable, MENU_PLUGIN, scene_path, extra],
                         capture_output=True, text=True, env={**os.environ, "LULLABY_RHUBARB": str(broken)})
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
def test_engine_renders_two_speeches_at_exact_start_frames(tmp_path):
    scene_path = tmp_path / "dialogue.sif"
    scene = Scene.new(width=160, height=90, fps=24, frames=60)
    scene.add_layer("solid_color", "Bg", {"color": (0.1, 0.1, 0.1, 1.0)})
    scene.save(scene_path)

    wav1, wav2 = tmp_path / "a.wav", tmp_path / "b.wav"
    _write_wav(wav1, 1.0)
    _write_wav(wav2, 1.0)
    # Speech 1: B at local frames 2..5 (global 12..15 when start_frame=10).
    # Speech 2: C at local frames 2..5 (global 27..30 when start_frame=25).
    cues1 = lipsync.parse_tsv("0.00\tX\n0.083333\tB\n0.25\tX\n")
    cues2 = lipsync.parse_tsv("0.00\tX\n0.083333\tC\n0.25\tX\n")

    scene = Scene.open(scene_path)
    g1 = lipsync.add_lipsync_group(scene, wav1, cues1, start_frame=10, group_name="Line1")
    g2 = lipsync.add_lipsync_group(scene, wav2, cues2, start_frame=25, group_name="Line2")
    g1.canvas.find("Line1 Mouth/B").canvas.add_layer("circle", "RedMouth", {"color": (1.0, 0.0, 0.0, 1.0), "radius": 1.0})
    g2.canvas.find("Line2 Mouth/C").canvas.add_layer("circle", "BlueMouth", {"color": (0.0, 0.0, 1.0, 1.0), "radius": 1.0})
    scene.save()

    f_before = _render_frame(scene_path, 5, tmp_path / "f05.png")
    f_line1 = _render_frame(scene_path, 13, tmp_path / "f13.png")
    f_gap = _render_frame(scene_path, 20, tmp_path / "f20.png")
    f_line2 = _render_frame(scene_path, 28, tmp_path / "f28.png")
    f_after = _render_frame(scene_path, 35, tmp_path / "f35.png")

    assert f_line1 != f_before
    assert f_gap == f_before
    assert f_line2 != f_before
    assert f_line2 != f_line1
    assert f_after == f_before


@pytest.mark.skipif("LULLABY_RHUBARB" not in os.environ, reason="LULLABY_RHUBARB is not set")
def test_real_rhubarb_30_second_wav(tmp_path):
    wav = tmp_path / "speech30.wav"
    _write_wav(wav, duration_seconds=30.0, speech_bursts=True)
    target = tmp_path / "speech30.sif"
    extra = tmp_path / "extra.json"
    extra.write_text(json.dumps({"dialog": {"fps": "24", "start_frame": "0", "recognizer": "phonetic"}}),
                     encoding="utf-8")
    res = subprocess.run([sys.executable, IMPORT_PLUGIN, wav, target, extra], capture_output=True, text=True)
    assert res.returncode == 0, res.stderr
    scene = Scene.open(target)
    assert scene.frame_count >= 720
    mouth = scene.find("speech30/speech30 Mouth")
    waypoints = mouth.param("layer_name").waypoints()
    assert len(waypoints) >= 5
    assert [c.name for c in mouth.canvas.children] == list(lipsync.SHAPES)
    if "LULLABY_RENDER" in os.environ:
        _render_frame(target, 0, tmp_path / "r0.png")


def test_pocketsphinx_without_its_model_says_so(tmp_path):
    # The packages carry only the phonetic recognizer's files
    import lipsync
    wav = tmp_path / "line.wav"
    _write_wav(wav, 0.5)
    fake = _make_fake_rhubarb(tmp_path, "0.00\tX\n")
    with pytest.raises(lipsync.PluginError, match="en-us.lm.bin"):
        lipsync.run_rhubarb(wav, executable=fake, recognizer="pocketSphinx")
    assert lipsync.run_rhubarb(wav, executable=fake, recognizer="phonetic")[0].shape == "X"
