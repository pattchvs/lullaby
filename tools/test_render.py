import http.server
import json
import os
import shutil
import subprocess
import threading
import wave
from pathlib import Path

import flamenco_submit
import pytest
import render_split
from lullaby_sif import Scene

REPO = Path(__file__).resolve().parent.parent
needs_engine = pytest.mark.skipif("LULLABY_RENDER" not in os.environ, reason="LULLABY_RENDER is not set")


def test_frames_and_chunks():
    assert render_split.parse_frames("10-20") == (10, 20)
    assert render_split.parse_frames("7") == (7, 7)
    with pytest.raises(ValueError):
        render_split.parse_frames("9-1")
    assert render_split.chunks(0, 48, 24) == [(0, 23), (24, 47), (48, 48)]


def test_check_frames(tmp_path):
    (tmp_path / "frame.0001.png").write_bytes(b"..." + render_split.PNG_END)
    render_split.check_frames(tmp_path, 1, 1)
    (tmp_path / "frame.0002.png").write_bytes(b"cut short")
    for last in (2, 3):
        with pytest.raises(RuntimeError, match="Frame 2"):
            render_split.check_frames(tmp_path, 1, last)


@pytest.mark.skipif(not shutil.which("node"), reason="node is not installed")
@pytest.mark.parametrize("fps, first, last", [(24.0, 0, 48), (23.976, 10, 33), (25.0, 7, 7)])
def test_farm_runs_the_same_commands(tmp_path, fps, first, last):
    settings = {"scene": "/s/a b.sif", "output": "/o/a.mp4", "frames_dir": "/o/f", "first": first, "last": last,
                "fps": fps, "chunk_size": 24, "width": 640, "height": 0, "threads": 2}
    script = tmp_path / "job.js"
    script.write_text("""
const tasks = [];
const author = {
  Command: (name, params) => params,
  Task: (name, type) => ({name, commands: [], dependencies: [], addCommand(c) { this.commands.push(c) },
                          addDependency(t) { this.dependencies.push(t.name) }}),
};
""" + (REPO / "flamenco/lullaby-render.js").read_text(encoding="utf-8") + f"""
compileJob({{settings: {json.dumps(settings)}, addTask: task => tasks.push(task)}});
console.log(JSON.stringify(tasks));
""", encoding="utf-8")
    tasks = json.loads(subprocess.run(["node", script], check=True, capture_output=True).stdout)
    blocks = render_split.chunks(first, last, 24)
    assert [task["commands"][0]["args"] for task in tasks] == [
        *(render_split.chunk_args("/s/a b.sif", "/o/f", *block, width=640, threads=2) for block in blocks),
        render_split.sound_args("/s/a b.sif", "/o/f", last, fps),
        render_split.video_args("/o/f", "/o/a.mp4", first, last, fps)]
    assert tasks[-1]["dependencies"] == [task["name"] for task in tasks[:-1]]


def test_submit(tmp_path, capsys):
    received = []

    class Manager(http.server.BaseHTTPRequestHandler):
        def do_POST(self):
            received.append((self.path, json.loads(self.rfile.read(int(self.headers["Content-Length"])))))
            self.send_response(200 if len(received) == 1 else 400)
            self.end_headers()
            self.wfile.write(b'{"id": "job-1"}')

        def log_message(self, *args):
            pass

    server = http.server.HTTPServer(("127.0.0.1", 0), Manager)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    command = [str(REPO / "tests/scenes/rig.sif"), "--manager", f"http://127.0.0.1:{server.server_port}/", "-o"]
    flamenco_submit.main([*command, str(tmp_path / "a.mp4")])
    assert capsys.readouterr().out.strip() == "job-1"
    path, job = received[0]
    settings = job["settings"]
    assert (path, job["type"], job["name"]) == ("/api/v3/jobs", "lullaby-render", "rig")
    assert (settings["first"], settings["last"], settings["fps"]) == (0, 47, 24)
    assert Path(settings["frames_dir"]).is_dir()
    with pytest.raises(SystemExit, match="did not accept"):
        flamenco_submit.main([*command, str(tmp_path / "b.mp4")])
    assert not list(tmp_path.glob("b-*"))
    server.shutdown()


@pytest.fixture
def talking_scene(tmp_path):
    """The rig scene with half a second of silence and then a square wave."""
    with wave.open(str(tmp_path / "voice.wav"), "wb") as sound:
        sound.setparams((1, 2, 48000, 0, "NONE", ""))
        sound.writeframes((b"\x00\x20" * 50 + b"\x00\xe0" * 50) * 960)
    scene = Scene.open(REPO / "tests/scenes/rig.sif")
    scene.add_sound("Voice", "voice.wav", delay=0.5)
    scene.save(tmp_path / "scene.sif")
    return scene.path


def probe(path, *options):
    command = ["ffprobe", "-v", "error", "-of", "json", *options, path]
    return json.loads(subprocess.run(command, check=True, capture_output=True).stdout)


@needs_engine
def test_blocks_give_the_same_frames_as_one_render(talking_scene, tmp_path):
    for name, chunk in (("split", "7"), ("whole", "1000")):
        render_split.main([str(talking_scene), "-o", str(tmp_path / f"{name}.mp4"), "--chunk", chunk,
                           "--keep-frames", str(tmp_path / name)])
    names = sorted(path.name for path in (tmp_path / "whole").glob("*.png"))
    assert len(names) == 48
    for name in names:
        assert (tmp_path / "split" / name).read_bytes() == (tmp_path / "whole" / name).read_bytes()
    streams = probe(tmp_path / "split.mp4", "-count_frames", "-show_streams")["streams"]
    assert [stream["codec_name"] for stream in streams] == ["h264", "aac"]
    assert streams[0]["nb_read_frames"] == "48"
    assert float(streams[1]["duration"]) == pytest.approx(2, abs=0.05)


@needs_engine
def test_part_of_a_scene_without_sound(tmp_path):
    render_split.main([str(REPO / "tests/scenes/rig.sif"), "-o", str(tmp_path / "a.mp4"), "--frames", "24-28",
                       "--chunk", "4", "--width", "101", "--height", "57"])
    streams = probe(tmp_path / "a.mp4", "-count_frames", "-show_streams")["streams"]
    assert [(s["nb_read_frames"], s["width"], s["height"]) for s in streams] == [("5", 102, 58)]


@needs_engine
def test_reports_frames_that_were_not_written(tmp_path, monkeypatch):
    monkeypatch.setattr(render_split, "chunk_args", lambda scene, folder, first, last, *rest: [
        str(scene), "-t", "png", "-o", f"{folder}/missing/frame.png"])
    with pytest.raises(SystemExit, match="was not rendered"):
        render_split.main([str(REPO / "tests/scenes/smoke.sif"), "-o", str(tmp_path / "a.mp4")])
