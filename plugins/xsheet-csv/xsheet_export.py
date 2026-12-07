#!/usr/bin/env python3
"""Export all Switch Groups in a scene to an Xsheet CSV spreadsheet."""
import sys
from pathlib import Path

sys.dont_write_bytecode = True  # the installed folder must not change
sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "lib"))

from lullaby_sif import PluginError, export_xsheet_file, run_exporter, switch_columns, tr  # noqa: E402


def main(scene, target_path, context):
    if not switch_columns(scene):
        raise PluginError(tr(
            "This scene has no Switch Groups to export.",
            "Esta cena não tem nenhuma Switch Group para exportar.",
        ))
    try:
        export_xsheet_file(scene, target_path)
    except (OSError, ValueError) as error:
        raise PluginError(str(error)) from None


if __name__ == "__main__":
    run_exporter(main)
