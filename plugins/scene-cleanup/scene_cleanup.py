#!/usr/bin/env python3
"""Remove unused exported values, deactivated layers and unused embedded images after confirmation."""
from dataclasses import dataclass
from pathlib import Path
import sys

sys.dont_write_bytecode = True  # the installed folder must not change
sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "lib"))

from lullaby_sif import Cancelled, PluginError, run_plugin, tr  # noqa: E402
from lullaby_sif import xml  # noqa: E402
from lullaby_sif.dialogs import Check, ask  # noqa: E402

_SKIP_REF_ATTRS = frozenset({
    "id", "guid", "type", "name", "desc", "version", "active", "time", "before", "after",
    "value", "loop", "exclude_from_rendering", "static", "width", "height", "xres", "yres",
    "view-box", "antialias", "fps", "begin-time", "end-time", "bgcolor", "pos",
})


@dataclass(frozen=True)
class CleanupPlan:
    """Items detected as safe to remove without changing any rendered frame."""
    unused_exports: tuple
    inactive_layers: tuple
    unused_images: tuple

    @property
    def is_empty(self):
        return not (self.unused_exports or self.inactive_layers or self.unused_images)


def _extract_refs(element, known_ids):
    refs = set()
    for node in element.iter():
        if not isinstance(node.tag, str):
            continue
        for attr, val in node.attrib.items():
            if attr in _SKIP_REF_ATTRS or not val or "#" in val:
                continue
            stripped = val[1:] if val.startswith(":") else val
            head = stripped.split(":", 1)[0]
            if head in known_ids:
                refs.add(head)
    return refs


def _iter_active_layers(canvas_el):
    """Yield every active <layer> element (skipping inactive layers and their subtrees)."""
    for layer in canvas_el.findall("layer"):
        if layer.get("active", "true") == "false":
            continue
        yield layer
        sub_canvas = layer.find("param[@name='canvas']/canvas")
        if sub_canvas is not None:
            yield from _iter_active_layers(sub_canvas)


def _iter_inactive_layers(canvas_el, prefix=()):
    """Yield (path_label, parent_canvas_el, layer_el) for top-most inactive layers."""
    for layer in canvas_el.findall("layer"):
        name = layer.get("desc") or layer.get("type") or "layer"
        path = "/".join(prefix + (name,))
        if layer.get("active", "true") == "false":
            yield path, canvas_el, layer
        else:
            sub_canvas = layer.find("param[@name='canvas']/canvas")
            if sub_canvas is not None:
                yield from _iter_inactive_layers(sub_canvas, prefix + (name,))


def _active_referenced_filenames(active_layer_elements):
    used = set()
    for layer in active_layer_elements:
        for param in layer.findall("param[@name='filename']"):
            text = (param.findtext("string") or "").strip()
            if text:
                normalized = text.lstrip("#").replace("\\", "/")
                used.add(normalized)
                used.add(Path(normalized).name)
    return used


def analyze_cleanup(scene, remove_inactive=True):
    """Inspect `scene` and list unused exports, deactivated layers and unused embedded images."""
    defs = scene.element.find("defs")
    def_items = {}
    if defs is not None:
        for item in xml.elements(defs):
            item_id = item.get("id")
            if item_id:
                def_items[item_id] = item
    known_ids = set(def_items)

    inactive_entries = list(_iter_inactive_layers(scene.element))
    # Also scan exported sub-canvases only if reachable.
    active_roots = list(_iter_active_layers(scene.element)) if remove_inactive else list(scene.element.iter("layer"))

    reachable = set()
    queue = set()
    for layer in active_roots:
        queue.update(_extract_refs(layer, known_ids))
    bones = scene.element.find("bones")
    if bones is not None:
        queue.update(_extract_refs(bones, known_ids))

    # Transitively mark every exported def used by active layers, bones, or reachable defs.
    while queue:
        current = queue.pop()
        if current in reachable:
            continue
        reachable.add(current)
        node = def_items.get(current)
        if node is None:
            continue
        if node.tag == "canvas":
            sub_active = list(_iter_active_layers(node)) if remove_inactive else list(node.iter("layer"))
            active_roots.extend(sub_active)
            for sub_layer in sub_active:
                queue.update(_extract_refs(sub_layer, known_ids) - reachable)
        else:
            queue.update(_extract_refs(node, known_ids) - reachable)

    unused_exports = tuple(item_id for item_id in def_items if item_id not in reachable)
    inactive_labels = tuple(path for path, _, _ in inactive_entries)

    unused_images = []
    if scene._container:
        used_files = _active_referenced_filenames(active_roots)
        for info, _ in scene._container:
            norm = info.filename.replace("\\", "/")
            if norm not in used_files and Path(norm).name not in used_files:
                unused_images.append(info.filename)

    return CleanupPlan(unused_exports, inactive_labels, tuple(unused_images))


def apply_cleanup(scene, remove_exports=True, remove_inactive=True, remove_images=True):
    """Remove selected unused items from `scene` and return what was removed."""
    plan = analyze_cleanup(scene, remove_inactive=remove_inactive)

    removed_inactive = []
    if remove_inactive:
        for path, parent_el, layer_el in list(_iter_inactive_layers(scene.element)):
            parent_el.remove(layer_el)
            removed_inactive.append(path)

    removed_exports = []
    if remove_exports and plan.unused_exports:
        defs = scene.element.find("defs")
        if defs is not None:
            drop = set(plan.unused_exports)
            for item in list(xml.elements(defs)):
                if item.get("id") in drop:
                    defs.remove(item)
                    removed_exports.append(item.get("id"))
            if not xml.elements(defs):
                scene.element.remove(defs)

    removed_images = []
    if remove_images and plan.unused_images and scene._container is not None:
        drop_imgs = set(plan.unused_images)
        scene._container = [(info, data) for info, data in scene._container if info.filename not in drop_imgs]
        removed_images = list(plan.unused_images)

    return CleanupPlan(tuple(removed_exports), tuple(removed_inactive), tuple(removed_images))


def _format_summary(plan):
    parts = []
    if plan.unused_exports:
        parts.append(tr(
            f"Unused exports ({len(plan.unused_exports)}): {', '.join(plan.unused_exports[:6])}",
            f"Valores exportados sem uso ({len(plan.unused_exports)}): {', '.join(plan.unused_exports[:6])}",
        ))
    if plan.inactive_layers:
        parts.append(tr(
            f"Deactivated layers ({len(plan.inactive_layers)}): {', '.join(plan.inactive_layers[:6])}",
            f"Camadas desativadas ({len(plan.inactive_layers)}): {', '.join(plan.inactive_layers[:6])}",
        ))
    if plan.unused_images:
        parts.append(tr(
            f"Unused embedded images ({len(plan.unused_images)}): {', '.join(plan.unused_images[:6])}",
            f"Imagens embutidas sem uso ({len(plan.unused_images)}): {', '.join(plan.unused_images[:6])}",
        ))
    return " | ".join(parts)


def _confirm_and_choose(plan, context):
    if context.dialog:
        if str(context.dialog.get("confirm", "1")).strip().lower() not in ("1", "true", "yes"):
            raise Cancelled
        return (
            str(context.dialog.get("remove_exports", "1")).strip().lower() in ("1", "true", "yes"),
            str(context.dialog.get("remove_inactive", "1")).strip().lower() in ("1", "true", "yes"),
            str(context.dialog.get("remove_images", "1")).strip().lower() in ("1", "true", "yes"),
        )

    fields = [
        Check(
            "remove_exports",
            tr(f"Remove unused exported values ({len(plan.unused_exports)})",
               f"Remover valores exportados sem uso ({len(plan.unused_exports)})"),
            bool(plan.unused_exports),
        ),
        Check(
            "remove_inactive",
            tr(f"Remove deactivated layers ({len(plan.inactive_layers)})",
               f"Remover camadas desativadas ({len(plan.inactive_layers)})"),
            bool(plan.inactive_layers),
        ),
        Check(
            "remove_images",
            tr(f"Remove unused embedded images ({len(plan.unused_images)})",
               f"Remover imagens embutidas sem uso ({len(plan.unused_images)})"),
            bool(plan.unused_images),
        ),
    ]
    answers = ask(tr(f"Clean Up Scene — {_format_summary(plan)}", f"Limpar cena — {_format_summary(plan)}"), fields)
    return answers["remove_exports"], answers["remove_inactive"], answers["remove_images"]


def main(scene, context):
    plan = analyze_cleanup(scene)
    if plan.is_empty:
        return
    rem_exports, rem_inactive, rem_images = _confirm_and_choose(plan, context)
    if not (rem_exports or rem_inactive or rem_images):
        raise Cancelled
    apply_cleanup(scene, remove_exports=rem_exports, remove_inactive=rem_inactive, remove_images=rem_images)


if __name__ == "__main__":
    run_plugin(main)
