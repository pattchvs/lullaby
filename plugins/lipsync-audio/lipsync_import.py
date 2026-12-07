#!/usr/bin/env python3
"""Importer plugin: open a .wav or .ogg file as a Lullaby scene with Rhubarb lip sync."""
import sys
from pathlib import Path

sys.dont_write_bytecode = True  # the installed folder must not change
sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "lib"))

from lipsync import RECOGNIZERS, import_audio_scene, load_mapping, run_rhubarb  # noqa: E402
from lullaby_sif import PluginError, run_importer, tr  # noqa: E402
from lullaby_sif.dialogs import Choice, File, Number, ask  # noqa: E402


def _fields():
    map_types = (
        (tr("Mapping files", "Arquivos de mapeamento"), "*.json *.txt *.csv *.tsv *.map"),
        ("JSON", "*.json"),
        (tr("All files", "Todos os arquivos"), "*"),
    )
    return [
        Number("fps", tr("Scene FPS", "FPS da cena"), 24.0, 1.0, 240.0),
        Number("start_frame", tr("Start frame", "Quadro inicial"), 0, 0),
        File("mapping", tr("Mouth mapping (optional)", "Mapeamento de bocas (opcional)"), types=map_types, optional=True),
        Choice("recognizer", tr("Recognizer", "Reconhecedor"), default=RECOGNIZERS[0], options=RECOGNIZERS),
    ]


def _read_options(context):
    fields = _fields()
    if context.dialog:
        answers = {}
        try:
            for item in fields:
                raw = context.dialog.get(item.key)
                answers[item.key] = item.default if raw is None else item.parse(str(raw))
        except ValueError as error:
            raise PluginError(str(error)) from None
        return answers
    return ask(tr("Import Lip Sync Audio", "Importar áudio para lip sync"), fields)


def main(audio_path, context):
    options = _read_options(context)
    try:
        mapping = load_mapping(options["mapping"] or None)
        cues = run_rhubarb(audio_path, recognizer=options["recognizer"])
        return import_audio_scene(
            audio_path,
            cues,
            fps=options["fps"],
            start_frame=options["start_frame"],
            mapping=mapping,
        )
    except (OSError, ValueError) as error:
        raise PluginError(str(error)) from None


if __name__ == "__main__":
    run_importer(main)
