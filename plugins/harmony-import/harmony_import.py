#!/usr/bin/env python3
"""Import a Toon Boom Harmony (.xstage) scene folder into Lullaby (.sif)."""
from dataclasses import dataclass, field
import os
from pathlib import Path
import re
import sys
import tempfile

sys.dont_write_bytecode = True  # the installed folder must not change
PLUGIN_DIR = Path(__file__).resolve().parent
sys.path.insert(0, str(PLUGIN_DIR.parent / "lib"))
sys.path.insert(0, str(PLUGIN_DIR))

from harmony_palette import import_harmony_palettes  # noqa: E402
from harmony_tvg import decode_tvg_into_canvas, find_tvg_decoder  # noqa: E402
from lullaby_sif import Cancelled, Context, PluginError, Scene, Waypoint, composite, nodes, tr, xml  # noqa: E402

_STRUCTURAL_TYPES = frozenset({"PEG", "READ", "COMPOSITE", "DISPLAY", "WRITE", "GROUP", "MULTIPORT_IN", "MULTIPORT_OUT"})


@dataclass
class HarmonyImportReport:
    """Summary of what was imported and what needs manual recreation in Lullaby."""
    source_path: Path
    width: int
    height: int
    fps: float
    frames: int
    columns_imported: list = field(default_factory=list)
    pegs_imported: list = field(default_factory=list)
    palette_colors: list = field(default_factory=list)
    decoded_drawings: list = field(default_factory=list)
    placeholder_drawings: list = field(default_factory=list)
    untranslated_nodes: list = field(default_factory=list)  # [(category, module_type, module_name)]
    skipped_swatches: list = field(default_factory=list)
    notes: list = field(default_factory=list)

    def format_text(self):
        lines = [
            "Lullaby Harmony (.xstage) Import Report",
            "=" * 40,
            f"Source: {self.source_path}",
            f"Canvas: {self.width}x{self.height} @ {self.fps:g} fps ({self.frames} frames)",
            "",
            f"Imported drawing columns ({len(self.columns_imported)}): "
            + (", ".join(self.columns_imported) if self.columns_imported else "none"),
            f"Imported pegs ({len(self.pegs_imported)}): "
            + (", ".join(self.pegs_imported) if self.pegs_imported else "none"),
            f"Exported palette colors ({len(self.palette_colors)}): "
            + (", ".join(self.palette_colors) if self.palette_colors else "none"),
            f"Decoded vector/bitmap drawings: {len(self.decoded_drawings)}",
            f"Placeholder drawing layers: {len(self.placeholder_drawings)}",
            "",
        ]

        if self.untranslated_nodes:
            lines.append(f"Untranslated Harmony nodes ({len(self.untranslated_nodes)}):")
            by_cat = {}
            for cat, mod_type, mod_name in self.untranslated_nodes:
                by_cat.setdefault(cat, []).append((mod_type, mod_name))
            for cat in sorted(by_cat):
                lines.append(f"  [{cat}]")
                for mod_type, mod_name in by_cat[cat]:
                    lines.append(f"    - {mod_name} ({mod_type})")
            lines.append("")
        else:
            lines.append("Untranslated Harmony nodes: none")
            lines.append("")

        if self.skipped_swatches:
            lines.append(f"Skipped non-solid palette swatches ({len(self.skipped_swatches)}):")
            for item in self.skipped_swatches:
                lines.append(f"  - {item}")
            lines.append("")

        if self.placeholder_drawings:
            lines.append("Drawings created as empty named layers:")
            for item in self.placeholder_drawings:
                lines.append(f"  - {item}")
            lines.append("")

        if self.notes:
            lines.append("Notes:")
            for note in self.notes:
                lines.append(f"  - {note}")
            lines.append("")

        return "\n".join(lines)


def _classify_untranslated(mod_type):
    upper = (mod_type or "UNKNOWN").upper()
    if any(k in upper for k in ("DEFORM", "CURVE", "BONE", "OFFSETMODULE", "KINEMATIC", "ENVELOPE", "MESH")):
        return "Deformers"
    if "MASTER" in upper or "CONTROLLER" in upper or "SCRIPT" in upper:
        return "Master Controllers"
    if "CAMERA" in upper:
        return "Camera"
    if any(k in upper for k in ("GLOW", "BLUR", "CUTTER", "MATTE", "TRANSPARENCY", "COLOR", "COLOUR",
                                "TONE", "HIGHLIGHT", "SHADOW", "PARTICLE", "LIGHT", "FILTER")):
        return "Effects & Compositing"
    return "Other Nodes"


def parse_exposure_ranges(text):
    """Parse Harmony 1-based exposure strings like '1-4,7,10-12' into sorted 0-based frame indices."""
    frames = []
    for chunk in (text or "").split(","):
        part = chunk.strip()
        if not part:
            continue
        if "-" in part:
            start_s, end_s = part.split("-", 1)
            start, end = int(start_s.strip()), int(end_s.strip())
            lo, hi = (start, end) if start <= end else (end, start)
            frames.extend(range(max(0, lo - 1), max(0, hi)))
        else:
            frames.append(max(0, int(part) - 1))
    return sorted(set(frames))


def _exposures_to_waypoints(scene, frame_map, total_frames):
    """Convert {frame_0based: drawing_name} into Constant waypoints matching T1.4 Xsheet."""
    if not frame_map:
        return []
    last_frame = max(total_frames - 1, max(frame_map))
    waypoints = []
    current = None
    for frame in range(0, last_frame + 1):
        val = frame_map.get(frame, "")
        if frame == 0 or val != current:
            waypoints.append(Waypoint(scene.seconds(frame), val, "constant", "constant"))
            current = val
    return waypoints


def _parse_elements(root):
    elements = {}
    for el in root.findall(".//elements/element"):
        el_id = el.get("id")
        if not el_id:
            continue
        drawings = [dwg.get("name") for dwg in el.findall("drawings/dwg") if dwg.get("name")]
        elements[el_id] = {
            "id": el_id,
            "name": el.get("elementName") or el.get("elementFolder") or f"Element_{el_id}",
            "folder": el.get("elementFolder") or el.get("elementName") or "",
            "root_folder": el.get("rootFolder") or "elements",
            "drawings": drawings,
        }
    return elements


def _parse_columns(scene_el):
    drawing_cols = {}
    curve_cols = {}
    sound_cols = []
    for col in scene_el.findall("./columns/column"):
        col_type = col.get("type", "")
        col_name = col.get("name", "")
        if col_type == "0":
            frame_map = {}
            drawings_order = []
            el_id = col.get("id")
            for seq in col.findall("elementSeq"):
                val = seq.get("val", "")
                if not el_id and seq.get("id"):
                    el_id = seq.get("id")
                if val and val not in drawings_order:
                    drawings_order.append(val)
                for frame in parse_exposure_ranges(seq.get("exposures", "")):
                    frame_map[frame] = val
            drawing_cols[col_name] = {
                "name": col_name,
                "element_id": el_id,
                "frame_map": frame_map,
                "drawings": drawings_order,
            }
        elif col_type in ("1", "3", "4"):
            points = []
            for pt in col.findall(".//pt") + col.findall(".//point"):
                x_raw = pt.get("x")
                y_raw = pt.get("y") if pt.get("y") is not None else pt.get("yLocal")
                if x_raw is None or y_raw is None:
                    continue
                frame = max(0, round(float(x_raw)) - 1)
                const_seg = (pt.get("constSeg", "false").lower() == "true")
                points.append((frame, float(y_raw), const_seg))
            points.sort(key=lambda item: item[0])
            curve_cols[col_name] = points
        elif col_type == "2":
            sound_cols.append(col_name)

    for sound in scene_el.findall("./columns/soundColumn"):
        sound_cols.append(sound.get("name") or "Sound")
    return drawing_cols, curve_cols, sound_cols


def _collect_network(group_el, prefix=""):
    """Collect modules and links recursively from <rootgroup> and nested <group> elements."""
    modules = {}
    links = []
    nodeslist = group_el.find("nodeslist")
    if nodeslist is not None:
        for child in xml.elements(nodeslist):
            if child.tag == "module":
                name = child.get("name", "")
                full = f"{prefix}{name}" if prefix else name
                modules[full] = {"name": name, "full_name": full, "type": child.get("type", ""), "element": child}
            elif child.tag == "group":
                gname = child.get("name", "Group")
                sub_mods, sub_links = _collect_network(child, prefix=f"{prefix}{gname}/")
                modules.update(sub_mods)
                links.extend(sub_links)

    linkedlist = group_el.find("linkedlist")
    if linkedlist is not None:
        for link in linkedlist.findall("link"):
            out_name = link.get("out", "")
            in_name = link.get("in", "")
            if not out_name or not in_name:
                continue
            out_full = f"{prefix}{out_name}" if prefix and f"{prefix}{out_name}" in modules else out_name
            in_full = f"{prefix}{in_name}" if prefix and f"{prefix}{in_name}" in modules else in_name
            inport = int(link.get("inport", "0")) if (link.get("inport") or "").isdigit() else 0
            links.append((out_full, in_full, inport))
    return modules, links


def _attr_val_and_col(parent_el, path, default=0.0):
    if parent_el is None:
        return default, None
    el = parent_el.find(path)
    if el is None:
        return default, None
    val_raw = el.get("val")
    if val_raw is None:
        val_raw = el.get("defaultValue")
    val = float(val_raw) if val_raw not in (None, "") else default
    col = el.get("col") or None
    return val, col


def _curve_to_node(scene, value_type, static_val, col_name, curve_cols, scale_factor=1.0):
    pts = curve_cols.get(col_name) if col_name else None
    if not pts:
        return nodes.constant(static_val * scale_factor, value_type)
    if len(pts) == 1:
        return nodes.constant(pts[0][1] * scale_factor, value_type)

    waypoints = []
    prev_const = False
    for frame, raw_val, const_seg in pts:
        before = "constant" if prev_const else "clamped"
        after = "constant" if const_seg else "clamped"
        waypoints.append(Waypoint(scene.seconds(frame), raw_val * scale_factor, before, after))
        prev_const = const_seg
    return nodes.animated(value_type, waypoints)


def _apply_module_transform(scene, layer, mod_el, curve_cols, unit_scale):
    """Apply Harmony PEG or READ attrs (position/offset, rotation.anglez, scale, pivot) to `layer`."""
    attrs = mod_el.find("attrs")
    if attrs is None:
        return

    pos_parent = attrs.find("position")
    if pos_parent is None:
        pos_parent = attrs.find("offset")
    px, px_col = _attr_val_and_col(pos_parent, "x", 0.0)
    py, py_col = _attr_val_and_col(pos_parent, "y", 0.0)

    rot_parent = attrs.find("rotation")
    rz, rz_col = _attr_val_and_col(rot_parent, "anglez", 0.0)

    scale_parent = attrs.find("scale")
    sxy, sxy_col = _attr_val_and_col(scale_parent, "xy", 1.0)
    sx, sx_col = _attr_val_and_col(scale_parent, "x", sxy)
    sy, sy_col = _attr_val_and_col(scale_parent, "y", sxy)
    separate_scale = True
    if scale_parent is not None:
        sep_el = scale_parent.find("separate")
        if sep_el is not None and (sep_el.get("val", "true").lower() == "false"):
            separate_scale = False
            sx, sx_col = sxy, sxy_col
            sy, sy_col = sxy, sxy_col

    piv_parent = attrs.find("pivot")
    piv_x, _ = _attr_val_and_col(piv_parent, "x", 0.0)
    piv_y, _ = _attr_val_and_col(piv_parent, "y", 0.0)

    if abs(piv_x) > 1e-9 or abs(piv_y) > 1e-9:
        layer.set("origin", (piv_x * unit_scale, piv_y * unit_scale), "vector")

    has_transform = any((
        abs(px) > 1e-9, abs(py) > 1e-9, px_col in curve_cols, py_col in curve_cols,
        abs(rz) > 1e-9, rz_col in curve_cols,
        abs(sx - 1.0) > 1e-9, abs(sy - 1.0) > 1e-9, sx_col in curve_cols, sy_col in curve_cols,
    ))
    if not has_transform:
        return

    if (px_col in curve_cols) or (py_col in curve_cols):
        offset_node = composite(
            "vector",
            x=_curve_to_node(scene, "real", px, px_col, curve_cols, unit_scale),
            y=_curve_to_node(scene, "real", py, py_col, curve_cols, unit_scale),
        )
    else:
        offset_node = (px * unit_scale, py * unit_scale)

    angle_node = _curve_to_node(scene, "angle", rz, rz_col, curve_cols, 1.0) if rz_col in curve_cols else rz

    if (sx_col in curve_cols) or (sy_col in curve_cols) or not separate_scale:
        if not separate_scale and sxy_col in curve_cols:
            s_node = _curve_to_node(scene, "real", sxy, sxy_col, curve_cols, 1.0)
            scale_node = composite("vector", x=s_node, y=s_node)
        elif (sx_col in curve_cols) or (sy_col in curve_cols):
            scale_node = composite(
                "vector",
                x=_curve_to_node(scene, "real", sx, sx_col, curve_cols, 1.0),
                y=_curve_to_node(scene, "real", sy, sy_col, curve_cols, 1.0),
            )
        else:
            scale_node = (sx, sy)
    else:
        scale_node = (sx, sy)

    layer.set("transformation", composite("transformation", offset=offset_node, angle=angle_node, scale=scale_node))


def _find_drawing_asset(scene_dir, element_info, dwg_name):
    """Find a .tvg or .png drawing file for `dwg_name` inside the Harmony element folder."""
    if not element_info:
        return None
    folder = Path(scene_dir) / element_info["root_folder"] / element_info["folder"]
    if not folder.is_dir():
        return None
    el_name = element_info["name"]
    el_folder = element_info["folder"]
    candidates = [
        folder / f"{el_name}-{dwg_name}.tvg",
        folder / f"{el_folder}-{dwg_name}.tvg",
        folder / f"{dwg_name}.tvg",
        folder / f"{el_name}-{dwg_name}.png",
        folder / f"{el_folder}-{dwg_name}.png",
        folder / f"{dwg_name}.png",
    ]
    for path in candidates:
        if path.is_file():
            return path
    return None


def _populate_switch_drawings(scene, switch_layer, col_info, elements, scene_dir, palette_result,
                              unit_scale, decoder, report):
    el_info = elements.get(col_info.get("element_id")) if col_info else None
    all_drawings = []
    if el_info:
        for d in el_info["drawings"]:
            if d not in all_drawings:
                all_drawings.append(d)
    if col_info:
        for d in col_info["drawings"]:
            if d and d not in all_drawings:
                all_drawings.append(d)

    for dwg_name in all_drawings:
        asset = _find_drawing_asset(scene_dir, el_info, dwg_name)
        if asset is not None and asset.suffix.lower() == ".png":
            switch_layer.canvas.add_image(dwg_name, asset.resolve().as_posix())
            report.decoded_drawings.append(f"{switch_layer.name}/{dwg_name} ({asset.name})")
            continue

        dwg_group = switch_layer.canvas.add_group(dwg_name)
        if asset is not None and asset.suffix.lower() == ".tvg":
            created, err = decode_tvg_into_canvas(
                asset, dwg_group.canvas, palette_result, unit_scale, scene.view_box, decoder=decoder
            )
            if created > 0 and err is None:
                report.decoded_drawings.append(f"{switch_layer.name}/{dwg_name} ({asset.name}, {created} layers)")
            else:
                reason = err or "no vector shapes decoded"
                report.placeholder_drawings.append(f"{switch_layer.name}/{dwg_name} ({asset.name}: {reason})")
        else:
            report.placeholder_drawings.append(f"{switch_layer.name}/{dwg_name} (no drawing file found)")


def import_harmony_scene(xstage_path, report_path=None, decoder=None):
    """Import a Toon Boom Harmony `.xstage` file and return `(Scene, HarmonyImportReport)`."""
    xstage = Path(xstage_path)
    if not xstage.is_file():
        raise ValueError(f"Harmony scene file not found: {xstage}")

    scene_dir = xstage.resolve().parent
    root = xml.parse(xstage.read_bytes())

    # 1. Read canvas resolution, FPS, metrics and frame count.
    width, height = 1920, 1080
    res_el = root.find(".//options/resolution")
    if res_el is not None and res_el.get("size"):
        parts = [int(p.strip()) for p in res_el.get("size").split(",") if p.strip()]
        if len(parts) >= 2 and parts[0] > 0 and parts[1] > 0:
            width, height = parts[0], parts[1]

    fps_el = root.find(".//options/framerate")
    fps = float(fps_el.get("val", "24")) if fps_el is not None else 24.0
    if fps <= 0:
        fps = 24.0

    metrics_el = root.find(".//options/metrics")
    harmony_y_units = float(metrics_el.get("numberOfUnitsY", "24")) if metrics_el is not None else 24.0
    if harmony_y_units <= 0:
        harmony_y_units = 24.0

    scene_el = root.find(".//scenes/scene")
    if scene_el is None:
        raise ValueError(f"{xstage.name}: missing <scenes>/<scene> section")

    elements = _parse_elements(root)
    drawing_cols, curve_cols, sound_cols = _parse_columns(scene_el)

    nbframes_raw = scene_el.get("nbframes")
    frames = int(nbframes_raw) if nbframes_raw and nbframes_raw.isdigit() and int(nbframes_raw) > 0 else 1
    for col in drawing_cols.values():
        if col["frame_map"]:
            frames = max(frames, max(col["frame_map"]) + 1)

    scene = Scene.new(width=width, height=height, fps=fps, frames=frames)
    left, top, right, bottom = scene.view_box
    unit_scale = (top - bottom) / harmony_y_units

    report = HarmonyImportReport(
        source_path=xstage.resolve(),
        width=width,
        height=height,
        fps=fps,
        frames=frames,
    )

    # 2. Import Harmony .plt palettes into scene Library (same format as T1.1).
    palette_result = import_harmony_palettes(scene, scene_dir)
    report.palette_colors.extend(palette_result.exported_names)
    report.skipped_swatches.extend(palette_result.skipped_swatches)

    tvg_decoder = decoder if decoder is not None else find_tvg_decoder()
    if tvg_decoder is None:
        report.notes.append(
            "No .tvg decoder found (install cpsdqs/tvg or set LULLABY_TVG_DECODER); "
            "vector drawings were imported as empty named layers."
        )

    for sound_name in sound_cols:
        report.untranslated_nodes.append(("Audio", "SOUND_COLUMN", sound_name))

    # 3. Collect Node View network (<nodeslist> + <linkedlist>).
    rootgroup = scene_el.find("rootgroup")
    modules, links = _collect_network(rootgroup) if rootgroup is not None else ({}, [])

    for mod in modules.values():
        mtype = mod["type"]
        if mtype not in _STRUCTURAL_TYPES:
            report.untranslated_nodes.append((_classify_untranslated(mtype), mtype, mod["full_name"]))

    # Build parent -> children map for PEG/READ hierarchy and Composite port order.
    children_of = {}
    has_parent = set()
    comp_port = {}
    for out_name, in_name, inport in links:
        out_mod = modules.get(out_name)
        in_mod = modules.get(in_name)
        if not out_mod or not in_mod:
            continue
        if in_mod["type"] == "COMPOSITE":
            comp_port[out_name] = min(comp_port.get(out_name, inport), inport)
        elif out_mod["type"] in ("PEG", "READ") and in_mod["type"] in ("PEG", "READ"):
            if in_name not in has_parent:
                children_of.setdefault(out_name, []).append(in_name)
                has_parent.add(in_name)

    def subtree_port(node_name, visited=None):
        visited = set() if visited is None else visited
        if node_name in visited:
            return 10**6
        visited.add(node_name)
        best = comp_port.get(node_name, 10**6)
        for child in children_of.get(node_name, ()):
            best = min(best, subtree_port(child, visited))
        return best

    # Synfig renders earlier XML layers in the back and later layers in front;
    # Harmony Composite port 0 is frontmost, so higher inport comes first.
    def sort_back_to_front(names):
        return sorted(names, key=lambda n: (-subtree_port(n), n.lower()))

    used_drawing_cols = set()

    def build_node(parent_canvas, node_name, visited):
        if node_name in visited:
            return
        visited.add(node_name)
        mod = modules[node_name]
        mtype = mod["type"]
        kids = sort_back_to_front(children_of.get(node_name, []))

        if mtype == "PEG":
            group = parent_canvas.add_group(mod["name"])
            _apply_module_transform(scene, group, mod["element"], curve_cols, unit_scale)
            report.pegs_imported.append(mod["full_name"])
            for kid in kids:
                build_node(group.canvas, kid, visited)
        elif mtype == "READ":
            col_el = mod["element"].find("attrs/drawing/element")
            col_name = col_el.get("col") if col_el is not None else None
            col_info = drawing_cols.get(col_name) if col_name else None
            if col_name and col_info is not None:
                used_drawing_cols.add(col_name)

            target_canvas = parent_canvas
            if kids:
                # Wrap READ + its child nodes so children inherit its transform without Switch hiding them.
                wrapper = parent_canvas.add_group(f"{mod['name']}_Hierarchy")
                _apply_module_transform(scene, wrapper, mod["element"], curve_cols, unit_scale)
                target_canvas = wrapper.canvas

            first_active = ""
            if col_info and col_info["frame_map"]:
                first_active = col_info["frame_map"].get(0, "")
            elif col_info and col_info["drawings"]:
                first_active = col_info["drawings"][0]

            switch = target_canvas.add_switch(mod["name"], first_active)
            if not kids:
                _apply_module_transform(scene, switch, mod["element"], curve_cols, unit_scale)
            _populate_switch_drawings(
                scene, switch, col_info, elements, scene_dir, palette_result, unit_scale, tvg_decoder, report
            )
            if col_info and col_info["frame_map"]:
                wps = _exposures_to_waypoints(scene, col_info["frame_map"], frames)
                if wps:
                    switch.param("layer_name").set_waypoints(wps)
            report.columns_imported.append(mod["name"])

            for kid in kids:
                build_node(target_canvas, kid, visited)

    root_nodes = [
        name for name, mod in modules.items()
        if mod["type"] in ("PEG", "READ") and name not in has_parent
    ]
    visited = set()
    for node_name in sort_back_to_front(root_nodes):
        build_node(scene, node_name, visited)

    # Also import any drawing columns not attached to a READ module so no timing is lost.
    for col_name, col_info in drawing_cols.items():
        if col_name in used_drawing_cols:
            continue
        el_info = elements.get(col_info.get("element_id"))
        label = el_info["name"] if el_info else col_name
        first_active = col_info["frame_map"].get(0, "") if col_info["frame_map"] else ""
        switch = scene.add_switch(label, first_active)
        _populate_switch_drawings(
            scene, switch, col_info, elements, scene_dir, palette_result, unit_scale, tvg_decoder, report
        )
        if col_info["frame_map"]:
            wps = _exposures_to_waypoints(scene, col_info["frame_map"], frames)
            if wps:
                switch.param("layer_name").set_waypoints(wps)
        report.columns_imported.append(label)

    if report_path is not None:
        Path(report_path).write_text(report.format_text(), encoding="utf-8")

    return scene, report


def _report_path_for(scene_path):
    p = Path(scene_path)
    return p.parent / f"{p.stem}_harmony_report.txt"


def main(argv=None):
    argv = sys.argv[1:] if argv is None else argv
    if len(argv) < 2:
        sys.exit(tr("Run this plugin via File -> Import in Lullaby.", "Use este plugin pelo menu Arquivo -> Importar no Lullaby."))
    source = Path(argv[0])
    target = Path(argv[1])
    _ = Context.load(argv[2]) if len(argv) > 2 else Context()
    try:
        target_report = _report_path_for(target)
        scene, report = import_harmony_scene(source, report_path=target_report)
        scene.save(target)
        # When the studio imports into a temporary file, also place the report next to the .xstage file.
        try:
            tmp_root = Path(tempfile.gettempdir()).resolve()
            if str(target.resolve()).startswith(str(tmp_root)):
                source_report = _report_path_for(source)
                if source_report.resolve() != target_report.resolve():
                    source_report.write_text(report.format_text(), encoding="utf-8")
        except OSError:
            pass
    except Cancelled:
        sys.exit(tr("Import cancelled.", "Importação cancelada."))
    except (OSError, ValueError, PluginError) as error:
        sys.exit(str(error))


if __name__ == "__main__":
    main()
