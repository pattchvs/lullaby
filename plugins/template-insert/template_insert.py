#!/usr/bin/env python3
"""Insert a template scene (.sif/.sifz/.sfg) with renamed exports and fresh bone GUIDs."""
import copy
from dataclasses import dataclass
import os
from pathlib import Path
import sys
import uuid

sys.dont_write_bytecode = True  # the installed folder must not change
sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "lib"))

from lullaby_sif import PluginError, Ref, Scene, run_plugin, tr  # noqa: E402
from lullaby_sif import xml  # noqa: E402
from lullaby_sif.dialogs import Choice, File, Text, ask  # noqa: E402

_SCENE_EXTS = (".sif", ".sifz", ".sfg")
_SKIP_ATTRS = frozenset({
    "id", "guid", "type", "name", "desc", "version", "active", "time", "before", "after",
    "value", "loop", "exclude_from_rendering", "static", "width", "height", "xres", "yres",
    "view-box", "antialias", "fps", "begin-time", "end-time", "bgcolor", "tension", "bias",
    "continuity", "temporal-tension", "pos",
})


@dataclass(frozen=True)
class InsertReport:
    """Summary returned by insert_template()."""
    group_name: str
    renamed_exports: dict
    renamed_bones: dict
    inserted_layers: int


def list_templates(folder):
    """Return sorted .sif/.sifz/.sfg template paths inside `folder`."""
    root = Path(folder)
    if not root.is_dir():
        return []
    found = [p for p in root.rglob("*") if p.is_file() and p.suffix.lower() in _SCENE_EXTS]
    return sorted(found, key=lambda p: p.as_posix().lower())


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


def _unique_layer_name(scene, base):
    existing = {layer.name for layer in scene.children}
    if base not in existing:
        return base
    n = 2
    while f"{base}_{n}" in existing:
        n += 1
    return f"{base}_{n}"


def _ensure_bones_section(scene):
    bones = scene.element.find("bones")
    if bones is None:
        bones = xml.Element("bones")
        bones.tail = "\n"
        xml.SubElement(bones, "bone_root", {"type": "bone_object", "guid": uuid.uuid4().hex})
        # Place <bones> before <defs> and <layer>, matching Synfig's savecanvas.cpp.
        insert_at = 0
        for index, child in enumerate(list(scene.element)):
            if child.tag in ("defs", "layer"):
                insert_at = index
                break
            insert_at = index + 1
        scene.element.insert(insert_at, bones)
    root_el = bones.find("bone_root")
    if root_el is None:
        root_el = xml.Element("bone_root", {"type": "bone_object", "guid": uuid.uuid4().hex})
        bones.insert(0, root_el)
    return bones, root_el.get("guid")


def _ensure_defs_section(scene):
    defs = scene.element.find("defs")
    if defs is None:
        defs = xml.Element("defs")
        defs.tail = "\n"
        layers = scene.element.findall("layer")
        position = list(scene.element).index(layers[0]) if layers else len(scene.element)
        scene.element.insert(position, defs)
    return defs


def _rewrite_ref_value(value, id_map):
    if not value or "#" in value:
        return value
    stripped = value[1:] if value.startswith(":") else value
    head, sep, tail = stripped.partition(":")
    if head in id_map:
        new_id = id_map[head]
        return f":{new_id}:{tail}" if sep else f":{new_id}"
    return value


def _rewrite_element_tree(element, id_map, guid_map, template_dir, scene_dir):
    for node in element.iter():
        if not isinstance(node.tag, str):
            continue
        # Rewrite bone GUID references.
        if node.tag in ("bone", "bone_valuenode", "bone_root"):
            old_guid = node.get("guid")
            if old_guid in guid_map:
                node.set("guid", guid_map[old_guid])
        elif node.get("guid"):
            # Regenerate non-bone ValueNode GUIDs so duplicated instances never alias.
            node.set("guid", uuid.uuid4().hex)

        # Rewrite exported Library references in `use` and converter link attributes.
        for attr, val in list(node.attrib.items()):
            if attr in _SKIP_ATTRS:
                continue
            updated = _rewrite_ref_value(val, id_map)
            if updated != val:
                node.set(attr, updated)

        # Rebase relative filenames (import images, sound layers) from template_dir to scene_dir.
        if node.tag == "param" and node.get("name") == "filename":
            str_el = node.find("string")
            if str_el is not None and str_el.text and template_dir is not None:
                raw_path = str_el.text.strip()
                if raw_path and not raw_path.startswith("#") and not Path(raw_path).is_absolute():
                    resolved = (template_dir / raw_path).resolve()
                    if scene_dir is not None:
                        try:
                            str_el.text = Path(os.path.relpath(resolved, scene_dir)).as_posix()
                        except ValueError:
                            str_el.text = resolved.as_posix()
                    else:
                        str_el.text = resolved.as_posix()


def insert_template(scene, template_path, instance_name=None):
    """Copy a template scene into `scene`, renaming exports and bones to avoid collisions."""
    tpl_path = Path(template_path)
    if not tpl_path.is_file():
        raise ValueError(f"Template file not found: {tpl_path}")
    template = Scene.open(tpl_path)
    tpl_layers = template.children
    if not tpl_layers:
        raise ValueError(f"Template {tpl_path.name} has no layers")

    base_name = (instance_name or tpl_path.stem or "Template").strip()
    group_name = _unique_layer_name(scene, base_name)

    # 1. Plan non-colliding Library export names.
    id_map = {}
    tpl_defs = template.element.find("defs")
    copied_defs = []
    if tpl_defs is not None:
        # Track names we reserve during this insert so internal names stay unique too.
        reserved = set(scene.library())
        for item in xml.elements(tpl_defs):
            old_id = item.get("id")
            if not old_id:
                continue
            candidate = scene.free_name(f"{group_name}_{old_id}")
            while candidate in reserved:
                candidate = scene.free_name(f"{candidate}_2")
            reserved.add(candidate)
            id_map[old_id] = candidate
            clone = copy.deepcopy(item)
            clone.set("id", candidate)
            copied_defs.append(clone)

    # 2. Plan fresh bone GUIDs and non-colliding bone names.
    guid_map = {}
    renamed_bones = {}
    tpl_bones = template.element.find("bones")
    copied_bones = []
    if tpl_bones is not None and tpl_bones.findall("bone"):
        target_bones, target_root_guid = _ensure_bones_section(scene)
        tpl_root = tpl_bones.find("bone_root")
        if tpl_root is not None and tpl_root.get("guid"):
            guid_map[tpl_root.get("guid")] = target_root_guid
        existing_bone_names = {b.name for b in scene.bones()}
        for bone_el in tpl_bones.findall("bone"):
            old_guid = bone_el.get("guid")
            new_guid = uuid.uuid4().hex
            if old_guid:
                guid_map[old_guid] = new_guid
            clone = copy.deepcopy(bone_el)
            name_el = clone.find("name/string")
            if name_el is not None and name_el.text:
                old_bname = name_el.text
                new_bname = f"{group_name}_{old_bname}"
                n = 2
                while new_bname in existing_bone_names:
                    new_bname = f"{group_name}_{old_bname}_{n}"
                    n += 1
                existing_bone_names.add(new_bname)
                name_el.text = new_bname
                renamed_bones[old_bname] = new_bname
            copied_bones.append(clone)
    else:
        target_bones = None

    template_dir = tpl_path.resolve().parent
    scene_dir = Path(scene.path).resolve().parent if scene.path else None

    # 3. Rewrite references inside copied bones, defs and layers, then insert them.
    if target_bones is not None:
        for bone_el in copied_bones:
            _rewrite_element_tree(bone_el, id_map, guid_map, template_dir, scene_dir)
            bone_el.tail = "\n"
            target_bones.append(bone_el)

    if copied_defs:
        target_defs = _ensure_defs_section(scene)
        for def_el in copied_defs:
            _rewrite_element_tree(def_el, id_map, guid_map, template_dir, scene_dir)
            def_el.tail = "\n"
            # Preserve Synfig ordering: constants before converters before sub-canvases.
            found = list(target_defs)
            is_const = def_el.tag in ("real", "integer", "bool", "angle", "time", "string", "vector", "color",
                                      "transformation", "gradient")
            pos = next((i for i, existing in enumerate(found) if existing.tag == "canvas"
                        or (is_const and isinstance(existing.tag, str)
                            and existing.tag not in ("real", "integer", "bool", "angle", "time", "string",
                                                     "vector", "color", "transformation", "gradient"))), len(found))
            target_defs.insert(pos, def_el)

    cloned_layers = [copy.deepcopy(layer.element) for layer in tpl_layers]
    for el in cloned_layers:
        _rewrite_element_tree(el, id_map, guid_map, template_dir, scene_dir)
        el.tail = "\n"

    if len(cloned_layers) == 1 and cloned_layers[0].get("type") == "group":
        cloned_layers[0].set("desc", group_name)
        scene.element.append(cloned_layers[0])
    else:
        wrapper = scene.add_group(group_name)
        for el in cloned_layers:
            wrapper.canvas.element.append(el)

    return InsertReport(group_name, id_map, renamed_bones, len(cloned_layers))


def _read_options(scene, context):
    folder = default_templates_dir(scene.path)
    discovered = list_templates(folder)
    choices = tuple(str(p.relative_to(folder).as_posix()) for p in discovered)

    fields = []
    if choices:
        fields.append(Choice("template_choice", tr("Template from folder", "Template da pasta"), default=choices[0], options=choices))
    fields.append(File(
        "template_file",
        tr("Or choose a .sif file", "Ou escolha um arquivo .sif"),
        types=((tr("Lullaby / Synfig scenes", "Cenas Lullaby / Synfig"), "*.sif *.sifz *.sfg"),),
        optional=bool(choices),
    ))
    fields.append(Text("instance_name", tr("Instance name (optional)", "Nome da instância (opcional)"), ""))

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
    else:
        answers = ask(tr("Insert Template", "Inserir template"), fields)

    chosen_file = answers.get("template_file", "").strip()
    if chosen_file:
        path = Path(chosen_file)
    elif choices and answers.get("template_choice"):
        path = folder / answers["template_choice"]
    else:
        raise PluginError(tr("Choose a template file.", "Escolha um arquivo de template."))
    return path, answers.get("instance_name", "").strip() or None


def main(scene, context):
    template_path, instance_name = _read_options(scene, context)
    try:
        insert_template(scene, template_path, instance_name=instance_name)
    except (OSError, ValueError) as error:
        raise PluginError(str(error)) from None


if __name__ == "__main__":
    run_plugin(main)
