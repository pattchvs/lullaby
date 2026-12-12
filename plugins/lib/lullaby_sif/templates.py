"""Shared by the plugins that save and insert template scenes."""
import os
import sys
from pathlib import Path

_SKIP_ATTRS = frozenset({
    "id", "guid", "type", "name", "desc", "version", "active", "time", "before", "after",
    "value", "loop", "exclude_from_rendering", "static", "width", "height", "xres", "yres",
    "view-box", "antialias", "fps", "begin-time", "end-time", "bgcolor", "tension", "bias",
    "continuity", "temporal-tension", "lullaby_temporal_tension_in", "pos",
})


def default_templates_dir(scene_path=None, env=None):
    """Find the studio templates folder from env, scene neighborhood, or user config."""
    env = os.environ if env is None else env
    configured = env.get("LULLABY_TEMPLATES_DIR", "").strip()
    if configured:
        return Path(configured)
    if scene_path:
        base = Path(scene_path).resolve().parent
        for candidate in (base / "templates", base.parent / "templates", base.parent / "assets/characters"):
            if candidate.is_dir():
                return candidate
    home = Path(env.get("HOME") or Path.home())
    if sys.platform == "win32" and env.get("APPDATA"):
        return Path(env["APPDATA"]) / "Lullaby/templates"
    if sys.platform == "darwin":
        return home / "Library/Application Support/Lullaby/templates"
    xdg = Path(env.get("XDG_CONFIG_HOME") or home / ".config")
    return xdg / "lullaby/templates"


def reference_id(attr, value):
    """Name of the exported value or canvas that an attribute may refer to, or None."""
    if attr in _SKIP_ATTRS or not value or "#" in value:
        return None
    return (value[1:] if value.startswith(":") else value).split(":", 1)[0]


def rebase_filenames(element, old_dir, new_dir):
    """Keep relative image and sound paths valid when layers go to a scene in another folder."""
    for node in element.iter("param"):
        text = node.find("string") if node.get("name") == "filename" else None
        raw = (text.text or "").strip() if text is not None else ""
        if not raw or raw.startswith("#") or Path(raw).is_absolute():
            continue
        resolved = (Path(old_dir) / raw).resolve()
        text.text = resolved.as_posix()
        if new_dir is not None:
            try:
                text.text = Path(os.path.relpath(resolved, new_dir)).as_posix()
            except ValueError:  # another drive on Windows
                pass
