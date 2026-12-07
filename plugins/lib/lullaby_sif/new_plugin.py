"""Create a plugin folder with plugin.xml, script and test.

    cd plugins/lib && python3 -m lullaby_sif.new_plugin camera-rig "Camera Rig" "Rig de câmera"
"""
import argparse
import re
import sys
from pathlib import Path
from xml.sax.saxutils import escape

PLUGIN_XML = """<?xml version="1.0" encoding="UTF-8"?>
<plugin>
  <name>{english}</name>
  <name lang="pt_BR">{portuguese}</name>
  <exec selected_layers="optional">{script}.py</exec>
</plugin>
"""

SCRIPT = '''#!/usr/bin/env python3
import sys
from pathlib import Path

sys.dont_write_bytecode = True  # the installed folder must not change
sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "lib"))
from lullaby_sif import PluginError, run_plugin, tr  # noqa: E402


def main(scene, context):
    if not context.selected:
        raise PluginError(tr("Select a layer first.", "Selecione uma camada antes."))
    # Example: hide the selected layers.
    for layer in context.selected:
        layer.active = False


if __name__ == "__main__":
    run_plugin(main)
'''

TEST = '''import json
import shutil
import subprocess
import sys
from pathlib import Path

from lullaby_sif import Scene

PLUGIN = Path(__file__).with_name("{script}.py")


def test_{script}(smoke_scene, tmp_path):
    path = shutil.copy(smoke_scene, tmp_path / "scene.sif")
    extra = tmp_path / "extra.json"
    extra.write_text(json.dumps({{"canvas_state": {{"selected_layers": ["/layer[2]"]}}}}))
    subprocess.run([sys.executable, PLUGIN, path, extra], check=True)
    assert [layer.active for layer in Scene.open(path).children] == [True, False]
'''


def create(parent, folder, english, portuguese):
    """Write the files and return the new folder."""
    if not re.fullmatch(r"[a-z][a-z0-9-]*", folder):
        raise ValueError("Use lowercase letters, digits and dashes in the folder name")
    script = folder.replace("-", "_")
    target = Path(parent) / folder
    target.mkdir()
    for name, text in (
            ("plugin.xml", PLUGIN_XML.format(english=escape(english), portuguese=escape(portuguese), script=script)),
            (f"{script}.py", SCRIPT), (f"test_{script}.py", TEST.format(script=script))):
        (target / name).write_text(text, encoding="utf-8")
    return target


def main(argv=None):
    parser = argparse.ArgumentParser(description="Create a Lullaby plugin.")
    parser.add_argument("folder", help="for example camera-rig")
    parser.add_argument("english", help="menu name in English")
    parser.add_argument("portuguese", help="menu name in Portuguese")
    parser.add_argument("--into", type=Path, default=Path(__file__).resolve().parents[2], help="plugins folder")
    args = parser.parse_args(argv)
    try:
        print(create(args.into, args.folder, args.english, args.portuguese))
    except (ValueError, FileExistsError) as error:
        sys.exit(str(error))


if __name__ == "__main__":
    main()
