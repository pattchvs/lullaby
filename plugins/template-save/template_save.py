#!/usr/bin/env python3
"""Save a Node View rig, or the selected layers, as a template for Insert Template."""
import copy
import re
import sys
from pathlib import Path

sys.dont_write_bytecode = True  # the installed folder must not change
sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "lib"))

from lullaby_sif import Cancelled, PluginError, Scene, run_plugin, tr, xml  # noqa: E402
from lullaby_sif.dialogs import Check, Text, ask  # noqa: E402
from lullaby_sif.templates import default_templates_dir, rebase_filenames, reference_id  # noqa: E402

_RIG = "lullaby_node_graph"


def choose_layers(scene, selected):
    """Layers to save: the rigs that hold the selection, else the selection, else the only rig."""
    parents = {child: parent for parent in scene.element.iter() for child in parent}
    chosen = []
    for layer in selected:
        element = node = layer.element
        while node is not None:
            if node.tag == "layer" and node.get("type") == _RIG:
                element = node
            node = parents.get(node)
        if element not in chosen:
            chosen.append(element)
    if not chosen:
        chosen = [node for node in scene.element.iter("layer") if node.get("type") == _RIG]
        if len(chosen) != 1:
            raise ValueError(tr("Select the rig to save.", "Selecione o rig que você quer salvar."))

    # A layer inside another chosen one is already saved with it. Keep the order of the scene.
    inside = {node for element in chosen for node in element.iter("layer") if node is not element}
    return [node for node in scene.element.iter("layer") if node in chosen and node not in inside]


def _references(element):
    return {reference_id(attr, value) for node in element.iter() if isinstance(node.tag, str)
            for attr, value in node.attrib.items()}


def build_template(scene, layers, folder):
    """A new Scene with only `layers` and the exported values and bones that they use."""
    root = copy.deepcopy(scene.element)
    for tag in ("layer", "keyframe"):
        for node in root.findall(tag):
            root.remove(node)
    copies = [copy.deepcopy(layer) for layer in layers]
    for layer in copies:
        layer.tail = "\n"
        root.append(layer)

    defs, bones = root.find("defs"), root.find("bones")
    items = {} if defs is None else {item.get("id"): item for item in xml.elements(defs)}
    used, pending = set(), set().union(*map(_references, copies))
    if bones is not None:
        pending |= _references(bones)
    while pending:
        name = pending.pop()
        if name in items and name not in used:
            used.add(name)
            pending |= _references(items[name])
    for name, item in items.items():
        if name not in used:
            defs.remove(item)

    kept = copies + [items[name] for name in used]
    if bones is not None and not any(node.tag in ("bone", "bone_valuenode") for element in kept for node in element.iter()):
        root.remove(bones)

    for element in kept:
        for node in element.iter("param"):
            if node.get("name") == "filename" and (node.findtext("string") or "").strip().startswith("#"):
                raise ValueError(tr("This rig uses images embedded in the .sfg file. Save them as files first.",
                                    "Este rig usa imagens embutidas no arquivo .sfg. Salve as imagens em arquivos antes."))
        if scene.path:
            rebase_filenames(element, Path(scene.path).resolve().parent, Path(folder).resolve())
    return Scene(root)


def save_template(scene, selected, name, folder, replace=False):
    """Write the template and return its path."""
    layers = choose_layers(scene, selected)
    name = re.sub(r'[<>:"/\\|?*\x00-\x1f]', "_", name or layers[0].get("desc") or "").strip(" .") or "Rig"
    path = Path(folder) / f"{name}.sif"
    if path.exists() and not replace:
        raise ValueError(tr(f"{path} already exists. Choose another name or mark Replace.",
                            f"{path} já existe. Escolha outro nome ou marque Substituir."))
    template = build_template(scene, layers, folder)
    path.parent.mkdir(parents=True, exist_ok=True)
    template.save(path)
    return path


def main(scene, context):
    try:
        default_name = choose_layers(scene, context.selected)[0].get("desc") or "Rig"
        if context.dialog:
            answers = {"name": context.dialog.get("name", default_name),
                       "replace": str(context.dialog.get("replace", "")).lower() in ("1", "true", "yes")}
        else:
            answers = ask(tr("Save as Template", "Salvar como template"), [
                Text("name", tr("Template name", "Nome do template"), default_name),
                Check("replace", tr("Replace an existing template", "Substituir um template existente"), False)])
        save_template(scene, context.selected, answers["name"], default_templates_dir(scene.path), answers["replace"])
    except (OSError, ValueError) as error:
        raise PluginError(str(error)) from None
    raise Cancelled  # the scene itself did not change


if __name__ == "__main__":
    run_plugin(main)
