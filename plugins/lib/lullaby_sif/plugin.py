"""Start-up code shared by every plugin."""
import json
import locale
import os
import re
import sys
from dataclasses import dataclass, field
from pathlib import Path

from .scene import Scene


class PluginError(Exception):
    """A problem to show to the user, without a traceback."""


class Cancelled(Exception):
    """The user closed a dialog. The scene is left as it was."""


@dataclass
class Context:
    """What the studio tells the plugin.

    current_time (seconds) and selected need current_time="optional" and
    selected_layers="optional" in plugin.xml. dialog has the answers of a .ui dialog.
    """
    current_time: float = 0.0
    selected: list = field(default_factory=list)
    dialog: dict = field(default_factory=dict)

    @classmethod
    def load(cls, path, scene=None):
        if path is None:
            return cls()
        text = Path(path).read_text(encoding="utf-8")
        # The studio writes the time without quotes, which is not valid JSON.
        text = re.sub(r'("current_time":)([\d:.]+)', r'\1"\2"', text, count=1)
        data = json.loads(text)
        state = data.get("canvas_state", {})
        layers = [scene.layer_at(item) for item in state.get("selected_layers", [])] if scene else []
        return cls(_clock(state.get("current_time", "")), layers, data.get("dialog", {}))


def _clock(text):
    """Seconds for hours:minutes:seconds.milliseconds; the last part has no leading zeros."""
    match = re.fullmatch(r"(\d+):(\d+):(\d+)\.(\d+)", text)
    if not match:
        return 0.0
    hours, minutes, seconds, thousandths = map(int, match.groups())
    return hours * 3600 + minutes * 60 + seconds + thousandths / 1000


def tr(english, portuguese):
    """The text in the user's language."""
    language = next((os.environ[key] for key in ("LANGUAGE", "LC_ALL", "LC_MESSAGES", "LANG")
                     if os.environ.get(key)), None) or locale.getlocale()[0] or ""
    return portuguese if language.lower().startswith(("pt", "portuguese")) else english


def _run(action, argv, paths):
    argv = sys.argv[1:] if argv is None else argv
    if len(argv) < paths:
        sys.exit(tr("Run this plugin from the Lullaby menu.", "Use este plugin pelo menu do Lullaby."))
    try:
        action(*argv[:paths], argv[paths] if len(argv) > paths else None)
    except PluginError as error:
        sys.exit(str(error))


def run_plugin(main, argv=None):
    """Menu plugin: main(scene, context) changes the scene, which is then saved."""
    def action(path, extra):
        scene = Scene.open(path)
        try:
            main(scene, Context.load(extra, scene))
        except Cancelled:
            return
        scene.save()
    _run(action, argv, 1)


def run_importer(main, argv=None):
    """Import plugin: main(path, context) returns the new Scene."""
    def action(source, target, extra):
        try:
            main(Path(source), Context.load(extra)).save(target)
        except Cancelled:
            raise PluginError(tr("Import cancelled.", "Importação cancelada.")) from None
    _run(action, argv, 2)


def run_exporter(main, argv=None):
    """Export plugin: main(scene, path, context) writes the file at path."""
    def action(source, target, extra):
        scene = Scene.open(source)
        try:
            main(scene, Path(target), Context.load(extra, scene))
        except Cancelled:
            pass
    _run(action, argv, 2)
