#!/usr/bin/env python3
"""Import an edited Xsheet CSV spreadsheet into the open scene's Switch Groups."""
import sys
from pathlib import Path

sys.dont_write_bytecode = True  # the installed folder must not change
sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "lib"))

from lullaby_sif import PluginError, import_xsheet_file, run_plugin, tr  # noqa: E402
from lullaby_sif.dialogs import File, ask  # noqa: E402


def _read_path(context):
    field = File("csv", tr("Xsheet CSV file", "Arquivo Xsheet CSV"), types=(
        (tr("CSV spreadsheet", "Planilha CSV"), "*.csv"),
        (tr("All files", "Todos os arquivos"), "*"),
    ))
    if context.dialog:
        raw = context.dialog.get("csv")
        try:
            return field.parse("" if raw is None else str(raw))
        except ValueError as error:
            raise PluginError(str(error)) from None
    return ask(tr("Import Xsheet CSV", "Importar Xsheet CSV"), [field])["csv"]


def main(scene, context):
    csv_path = _read_path(context)
    try:
        import_xsheet_file(scene, csv_path)
    except (OSError, ValueError) as error:
        raise PluginError(str(error)) from None


if __name__ == "__main__":
    run_plugin(main)
