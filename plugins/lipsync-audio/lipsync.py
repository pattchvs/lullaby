"""Rhubarb Lip Sync runner, mouth mapping and Synfig/Lullaby group builder."""
from dataclasses import dataclass
import json
import math
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import wave

from lullaby_sif import PluginError, Scene, Waypoint, tr

SHAPES = ("A", "B", "C", "D", "E", "F", "G", "H", "X")
SUPPORTED_EXTENSIONS = (".wav", ".ogg")
RECOGNIZERS = ("phonetic", "pocketSphinx")

_PLUGIN_DIR = Path(__file__).resolve().parent


@dataclass(frozen=True)
class Cue:
    """One mouth shape change at `time` seconds."""
    time: float
    shape: str


def _rhubarb_names(platform=None):
    plat = platform or sys.platform
    if plat == "win32":
        return ("rhubarb.exe",), ("windows", "win64", "win32")
    if plat == "darwin":
        return ("rhubarb",), ("macos", "darwin", "osx")
    return ("rhubarb",), ("linux",)


def _user_tools_dirs(platform=None, env=None):
    plat = platform or sys.platform
    env = os.environ if env is None else env
    home = Path(env.get("HOME") or Path.home())
    if plat == "win32":
        appdata = env.get("APPDATA")
        return [Path(appdata) / "Lullaby/tools"] if appdata else []
    if plat == "darwin":
        return [home / "Library/Application Support/Lullaby/tools"]
    xdg = Path(env.get("XDG_CONFIG_HOME") or home / ".config")
    return [xdg / "lullaby/tools"]


def _candidate_rhubarb_paths(plugin_dir=None, platform=None, env=None):
    plugin_dir = Path(plugin_dir or _PLUGIN_DIR)
    env = os.environ if env is None else env
    exe_names, os_dirs = _rhubarb_names(platform)
    candidates = []

    for key in ("LULLABY_RHUBARB", "RHUBARB_BIN"):
        configured = env.get(key, "").strip()
        if configured:
            candidates.append(Path(configured))

    search_roots = []
    for folder in os_dirs:
        search_roots.append(plugin_dir / "bin" / folder)
    search_roots.append(plugin_dir / "bin")
    synfig_root = env.get("SYNFIG_ROOT", "").strip()
    if synfig_root:
        search_roots.extend([Path(synfig_root) / "bin", Path(synfig_root) / "share/lullaby/tools"])
    search_roots.extend(_user_tools_dirs(platform, env))

    for root in search_roots:
        for exe in exe_names:
            candidates.append(root / exe)
        if root.is_dir():
            for child in sorted(root.iterdir()):
                if child.is_dir():
                    for exe in exe_names:
                        candidates.append(child / exe)
    return candidates


def find_rhubarb(plugin_dir=None, platform=None, env=None):
    """Locate the Rhubarb Lip Sync executable for Windows, Linux or macOS."""
    env = os.environ if env is None else env
    for candidate in _candidate_rhubarb_paths(plugin_dir=plugin_dir, platform=platform, env=env):
        if candidate.is_file():
            return candidate
    on_path = shutil.which("rhubarb", path=env.get("PATH"))
    if on_path:
        return Path(on_path)
    raise PluginError(tr(
        "Rhubarb Lip Sync was not found. Install it from https://github.com/DanielSWolf/rhubarb-lip-sync/releases "
        "and put 'rhubarb' on your PATH, set LULLABY_RHUBARB, or place it in plugins/lipsync-audio/bin/<os>/.",
        "O Rhubarb Lip Sync não foi encontrado. Baixe em https://github.com/DanielSWolf/rhubarb-lip-sync/releases "
        "e coloque 'rhubarb' no PATH, defina LULLABY_RHUBARB ou salve em plugins/lipsync-audio/bin/<sistema>/.",
    ))


def load_mapping(path=None):
    """Return {rhubarb_letter: rig_mouth_name} for A..H and X.

    Accepts a JSON object or a text file with lines like `A = Mouth_Closed`,
    `B: Mouth_B`, `C\\tMouth_C`, or `D, Mouth_D`.
    """
    mapping = {shape: shape for shape in SHAPES}
    if not path:
        return mapping
    file_path = Path(path)
    if not file_path.is_file():
        raise ValueError(f"Mapping file not found: {file_path}")
    text = file_path.read_text(encoding="utf-8-sig").strip()
    if not text:
        return mapping
    if file_path.suffix.lower() == ".json" or text.startswith("{"):
        try:
            data = json.loads(text)
        except json.JSONDecodeError as error:
            raise ValueError(f"{file_path.name}: invalid JSON ({error.msg})") from None
        if not isinstance(data, dict):
            raise ValueError(f"{file_path.name}: mapping JSON must be an object")
        for key, value in data.items():
            shape = str(key).strip().upper()
            if shape not in SHAPES:
                raise ValueError(f"{file_path.name}: unknown mouth shape {key!r} (expected one of {', '.join(SHAPES)})")
            target = str(value).strip()
            if not target:
                raise ValueError(f"{file_path.name}: empty mouth name for {shape}")
            mapping[shape] = target
        return mapping

    for line_number, raw in enumerate(text.splitlines(), start=1):
        stripped = raw.strip()
        if not stripped or stripped.startswith("#"):
            continue
        match = re.match(r"^([A-Za-z])\s*(?:[=:,\t]|\s+)\s*(.+?)\s*$", stripped)
        if not match:
            raise ValueError(f"{file_path.name}:{line_number}: invalid mapping line {raw!r}")
        shape = match.group(1).upper()
        if shape not in SHAPES:
            raise ValueError(f"{file_path.name}:{line_number}: unknown mouth shape {shape!r}")
        mapping[shape] = match.group(2).strip()
    return mapping


def parse_tsv(text):
    """Parse Rhubarb TSV output (`<seconds>\\t<shape>`) into a list of Cue."""
    cues = []
    for line_number, raw in enumerate(text.splitlines(), start=1):
        stripped = raw.strip()
        if not stripped:
            continue
        parts = stripped.split()
        if len(parts) < 2:
            raise ValueError(f"Invalid Rhubarb TSV line {line_number}: {raw!r}")
        try:
            seconds = float(parts[0])
        except ValueError:
            raise ValueError(f"Invalid time on Rhubarb TSV line {line_number}: {parts[0]!r}") from None
        shape = parts[1].upper()
        if shape not in SHAPES:
            raise ValueError(f"Unknown Rhubarb mouth shape on line {line_number}: {parts[1]!r}")
        cues.append(Cue(seconds, shape))
    if not cues:
        raise ValueError("Rhubarb returned no mouth cues")
    return cues


def run_rhubarb(audio_path, executable=None, recognizer="phonetic", dialog_file=None):
    """Run Rhubarb on a .wav or .ogg file and return its list of Cue."""
    audio = Path(audio_path)
    if not audio.is_file():
        raise ValueError(f"Audio file not found: {audio}")
    if audio.suffix.lower() not in SUPPORTED_EXTENSIONS:
        raise ValueError(f"Unsupported audio format {audio.suffix!r} (use .wav or .ogg)")
    if recognizer not in RECOGNIZERS:
        raise ValueError(f"Unknown recognizer {recognizer!r}; use one of {', '.join(RECOGNIZERS)}")

    binary = Path(executable) if executable else find_rhubarb()
    # The packages carry only the phonetic recognizer's files (it works for any language)
    if recognizer == "pocketSphinx" and not (binary.parent / "res" / "sphinx" / "en-us.lm.bin").is_file():
        raise PluginError(tr(
            "The pocketSphinx recognizer needs Rhubarb's English model (res/sphinx/en-us.lm.bin), "
            "which Lullaby does not bundle. Use the phonetic recognizer, or install the full Rhubarb "
            "and set LULLABY_RHUBARB.",
            "O reconhecedor pocketSphinx precisa do modelo de inglês do Rhubarb (res/sphinx/en-us.lm.bin), "
            "que o Lullaby não traz. Use o reconhecedor phonetic, ou instale o Rhubarb completo e "
            "defina LULLABY_RHUBARB.",
        ))
    command = [str(binary), "-r", recognizer, "-f", "tsv", "--extendedShapes", "GHX", "-q"]
    if dialog_file:
        dialog = Path(dialog_file)
        if not dialog.is_file():
            raise ValueError(f"Dialog text file not found: {dialog}")
        command += ["-d", str(dialog)]
    command.append(str(audio))

    result = subprocess.run(command, capture_output=True, encoding="utf-8", errors="replace", check=False)
    if result.returncode != 0:
        details = (result.stderr or result.stdout).strip()
        raise PluginError(tr(
            f"Rhubarb failed (exit {result.returncode}): {details}",
            f"O Rhubarb falhou (código {result.returncode}): {details}",
        ))
    return parse_tsv(result.stdout)


def quantize_cues(cues, fps, mapping=None):
    """Snap cues to the scene frame grid, apply mouth mapping, and drop redundant holds."""
    mapping = mapping or {shape: shape for shape in SHAPES}
    by_frame = {}
    for cue in cues:
        frame = max(0, round(cue.time * fps))
        by_frame[frame] = mapping.get(cue.shape, cue.shape)
    if 0 not in by_frame:
        by_frame[0] = mapping.get("X", "X")

    waypoints = []
    previous = None
    for frame in sorted(by_frame):
        mouth = by_frame[frame]
        if mouth == previous:
            continue
        waypoints.append(Waypoint(frame / fps, mouth, "constant", "constant"))
        previous = mouth
    return waypoints


def _audio_duration_seconds(audio_path, cues):
    path = Path(audio_path)
    if path.suffix.lower() == ".wav":
        try:
            with wave.open(str(path), "rb") as handle:
                rate = handle.getframerate()
                if rate > 0:
                    return handle.getnframes() / rate
        except (OSError, wave.Error):
            pass
    return max((cue.time for cue in cues), default=0.0)


def _scene_audio_path(audio_path, scene_path, force_absolute=False):
    audio = Path(audio_path).resolve()
    if force_absolute or scene_path is None:
        return audio.as_posix()
    try:
        rel = os.path.relpath(audio, Path(scene_path).resolve().parent)
        return Path(rel).as_posix()
    except ValueError:
        return audio.as_posix()


def add_lipsync_group(scene, audio_path, cues, start_frame=0, mapping=None, group_name=None, absolute_audio=False):
    """Add a group with the sound layer, animated Switch Group and empty mouth layers.

    Group time_offset is set to -start_time so local t=0 aligns with start_frame.
    Because Synfig's Layer_PasteCanvas does not forward time_offset to SoundProcessor,
    the sound layer also carries delay=+start_time so audio and mouth start together.
    """
    if start_frame < 0:
        raise ValueError("start_frame must be 0 or greater")
    mapping = mapping or {shape: shape for shape in SHAPES}
    start_time = scene.seconds(start_frame)
    audio = Path(audio_path)
    name = (group_name or audio.stem or "LipSync").strip()

    group = scene.add_group(name)
    if start_time != 0.0:
        group.set("time_offset", -start_time, "time")

    sound_ref = _scene_audio_path(audio, scene.path, force_absolute=absolute_audio)
    group.canvas.add_sound(f"{name} Audio", sound_ref, delay=start_time, volume=1.0)

    waypoints = quantize_cues(cues, scene.fps, mapping)
    initial_mouth = waypoints[0].value if waypoints else mapping["X"]
    switch_group = group.canvas.add_switch(f"{name} Mouth", active=initial_mouth)

    seen = set()
    for shape in SHAPES:
        mouth_name = mapping[shape]
        if mouth_name not in seen:
            seen.add(mouth_name)
            switch_group.canvas.add_group(mouth_name)

    switch_group.param("layer_name").set_waypoints(waypoints)
    return group


def import_audio_scene(audio_path, cues, fps=24.0, start_frame=0, mapping=None, group_name=None,
                       width=1920, height=1080):
    """Create a standalone Scene with a lip sync group sized to fit the audio."""
    if fps <= 0:
        raise ValueError("fps must be positive")
    duration = _audio_duration_seconds(audio_path, cues)
    frames = max(120, start_frame + math.ceil(duration * fps) + 1)
    scene = Scene.new(width=width, height=height, fps=fps, frames=frames)
    add_lipsync_group(scene, audio_path, cues, start_frame=start_frame, mapping=mapping,
                      group_name=group_name, absolute_audio=True)
    return scene
