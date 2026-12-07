#!/usr/bin/env python3
"""Export a palette (.gpl or .spal) to the Library and link matching scene colors."""
import sys
from pathlib import Path

sys.dont_write_bytecode = True  # the installed folder must not change
sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "lib"))

from lullaby_sif import PluginError, link_palette, load_palette, run_plugin, tr  # noqa: E402
from lullaby_sif.dialogs import Check, File, Number, Text, ask  # noqa: E402


def _fields(has_selection):
    types = (
        (tr("Palette files", "Arquivos de paleta"), "*.gpl *.spal"),
        (tr("GIMP palette", "Paleta do GIMP"), "*.gpl"),
        (tr("Lullaby / Synfig palette", "Paleta do Lullaby / Synfig"), "*.spal"),
    )
    fields = [
        File("palette", tr("Palette file", "Arquivo de paleta"), types=types),
        Number("tolerance", tr("Tolerance (%)", "Tolerância (%)"), 2.0, 0.0, 100.0),
        Text("prefix", tr("Name prefix", "Prefixo dos nomes"), ""),
    ]
    if has_selection:
        fields.append(Check("selected_only", tr("Selected layers only", "Somente camadas selecionadas"), False))
    return fields


def _read_options(context):
    fields = _fields(bool(context.selected))
    if context.dialog:
        answers = {}
        try:
            for item in fields:
                raw = context.dialog.get(item.key)
                if raw is None and not isinstance(item, File):
                    answers[item.key] = item.default
                elif isinstance(item, Check):
                    answers[item.key] = str(raw).strip().lower() in ("1", "true", "yes")
                else:
                    answers[item.key] = item.parse("" if raw is None else str(raw))
        except ValueError as error:
            raise PluginError(str(error)) from None
        return answers
    return ask(tr("Link Palette", "Vincular paleta"), fields)


def main(scene, context):
    options = _read_options(context)
    try:
        palette = load_palette(options["palette"])
        target = context.selected if options.get("selected_only") else None
        link_palette(scene, palette, tolerance=options["tolerance"] / 100.0, prefix=options["prefix"], layers=target)
    except (OSError, ValueError) as error:
        raise PluginError(str(error)) from None


if __name__ == "__main__":
    run_plugin(main)
