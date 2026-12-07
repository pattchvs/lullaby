#!/usr/bin/env python3
"""Menu plugin: import a .wav or .ogg speech line into the open scene with lip sync."""
import sys
from pathlib import Path

sys.dont_write_bytecode = True  # the installed folder must not change
sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "lib"))

from lipsync import RECOGNIZERS, add_lipsync_group, load_mapping, run_rhubarb  # noqa: E402
from lullaby_sif import PluginError, run_plugin, tr  # noqa: E402
from lullaby_sif.dialogs import Choice, File, Number, Text, ask  # noqa: E402


def _fields(default_frame):
    audio_types = (
        (tr("Audio files", "Arquivos de áudio"), "*.wav *.ogg"),
        ("WAV", "*.wav"),
        ("OGG", "*.ogg"),
    )
    map_types = (
        (tr("Mapping files", "Arquivos de mapeamento"), "*.json *.txt *.csv *.tsv *.map"),
        ("JSON", "*.json"),
        (tr("All files", "Todos os arquivos"), "*"),
    )
    return [
        File("audio", tr("Audio file", "Arquivo de áudio"), types=audio_types),
        Number("start_frame", tr("Start frame", "Quadro inicial"), int(default_frame), 0),
        Text("group_name", tr("Group name (optional)", "Nome do grupo (opcional)"), ""),
        File("mapping", tr("Mouth mapping (optional)", "Mapeamento de bocas (opcional)"), types=map_types, optional=True),
        Choice("recognizer", tr("Recognizer", "Reconhecedor"), default=RECOGNIZERS[0], options=RECOGNIZERS),
    ]


def _read_options(scene, context):
    default_frame = max(0, scene.frame(context.current_time))
    fields = _fields(default_frame)
    if context.dialog:
        answers = {}
        try:
            for item in fields:
                raw = context.dialog.get(item.key)
                if raw is None and not (isinstance(item, File) and not item.optional):
                    answers[item.key] = item.default
                else:
                    answers[item.key] = item.parse("" if raw is None else str(raw))
        except ValueError as error:
            raise PluginError(str(error)) from None
        return answers
    return ask(tr("Lip Sync from Audio", "Lip sync a partir do áudio"), fields)


def main(scene, context):
    options = _read_options(scene, context)
    try:
        mapping = load_mapping(options["mapping"] or None)
        cues = run_rhubarb(options["audio"], recognizer=options["recognizer"])
        add_lipsync_group(
            scene,
            options["audio"],
            cues,
            start_frame=options["start_frame"],
            mapping=mapping,
            group_name=options["group_name"] or None,
        )
    except (OSError, ValueError) as error:
        raise PluginError(str(error)) from None


if __name__ == "__main__":
    run_plugin(main)
