#!/usr/bin/env python3
"""Update exported palette colors in the Library from another palette file."""
import sys
from pathlib import Path

sys.dont_write_bytecode = True  # the installed folder must not change
sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "lib"))

from lullaby_sif import PluginError, load_palette, run_plugin, swap_palette, tr  # noqa: E402
from lullaby_sif.dialogs import File, Text, ask  # noqa: E402


def _fields():
    types = (
        (tr("Palette files", "Arquivos de paleta"), "*.gpl *.spal"),
        (tr("GIMP palette", "Paleta do GIMP"), "*.gpl"),
        (tr("Lullaby / Synfig palette", "Paleta do Lullaby / Synfig"), "*.spal"),
    )
    return [
        File("palette", tr("Palette file", "Arquivo de paleta"), types=types),
        Text("prefix", tr("Name prefix", "Prefixo dos nomes"), ""),
    ]


def _read_options(context):
    fields = _fields()
    if context.dialog:
        answers = {}
        try:
            for item in fields:
                raw = context.dialog.get(item.key)
                if raw is None and not isinstance(item, File):
                    answers[item.key] = item.default
                else:
                    answers[item.key] = item.parse("" if raw is None else str(raw))
        except ValueError as error:
            raise PluginError(str(error)) from None
        return answers
    return ask(tr("Swap Palette", "Trocar paleta"), fields)


def main(scene, context):
    options = _read_options(context)
    try:
        palette = load_palette(options["palette"])
        report = swap_palette(scene, palette, prefix=options["prefix"])
    except (OSError, ValueError) as error:
        raise PluginError(str(error)) from None
    if not report.updated:
        raise PluginError(tr(
            "No exported palette colors in this scene match the chosen palette. Link a palette first or check the prefix.",
            "Nenhuma cor exportada nesta cena corresponde à paleta escolhida. Vincule uma paleta antes ou confira o prefixo.",
        ))


if __name__ == "__main__":
    run_plugin(main)
