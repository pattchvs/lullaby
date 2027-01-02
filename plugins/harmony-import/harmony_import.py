#!/usr/bin/env python3
"""Import a Toon Boom Harmony (.xstage or .tpl) scene folder into Lullaby (.sif)."""
from dataclasses import dataclass, field
import math
import re
from pathlib import Path
import struct
import sys
import tempfile

sys.dont_write_bytecode = True  # the installed folder must not change
PLUGIN_DIR = Path(__file__).resolve().parent
sys.path.insert(0, str(PLUGIN_DIR.parent / "lib"))
sys.path.insert(0, str(PLUGIN_DIR))

from harmony_palette import import_harmony_palettes, normalize_color_id  # noqa: E402
from harmony_tvg import decode_tvg_into_canvas, find_tvg_decoder  # noqa: E402
from lullaby_sif import Cancelled, Context, PluginError, Scene, Waypoint, composite, nodes, tr, xml  # noqa: E402

_STRUCTURAL_TYPES = frozenset({
    "PEG", "READ", "COMPOSITE", "DISPLAY", "WRITE", "GROUP", "MULTIPORT_IN", "MULTIPORT_OUT",
    "CUTTER", "AUTOPATCHMODULE", "OVERLAY", "UNDERLAY", "LINE_ART", "COLOR_ART",
    "BLUR", "BLUR_RADIAL", "BLUR_DIRECTIONAL", "TRANSPARENCY", "FADE", "VISIBILITY",
    "GLOW", "SHADOW", "DROP_SHADOW", "TONE", "HIGHLIGHT",
    "COLOR_OVERRIDE", "COLOUR_OVERRIDE", "APPLY_PEG_TRANSFORMATION",
    "WEIGHTEDDEFORM", "BONEMODULE", "GAMEBONE", "BENDYBONE", "ARTICULATION",
    "KINEMATICOUTPUTMODULE", "DEFORMATIONROOT", "DEFORMATIONSWITCH",
    "TRANSFORMATIONSWITCH", "DEFORMATIONCOMPOSITE", "FREEFORMDEFORMATION",
    "ENVELOPEMODULE", "GLUE",
    "MASTERCONTROLLER", "MASTER_CONTROLLER", "MASTERCONTROLLERNODE",
    "MULTILAYERWRITE", "MULTI_LAYER_WRITE", "SCALEOUTPUT", "SCALE_OUTPUT",
    "DEFORMATIONSWITCHMODULE", "TBDCOLORSELECTOR",
})
_TRANSFORM_PASSTHROUGH_TYPES = frozenset({
    "OFFSETMODULE", "CURVEMODULE", "BONEMODULE", "KINEMATICOUTPUTMODULE",
    "TRANSFORMATIONSWITCH", "WEIGHTEDDEFORM", "DEFORMATIONCOMPOSITE",
    "DEFORMATIONUNIFORMSCALE", "DEFORMATIONWAVE", "DEFORMATIONFOLD", "DEFORMATIONROOT",
    "DEFORMATIONSCALE", "DEFORMATIONSWITCH",
})


def _static_constraint_inverted(element):
    inverted = element.find("attrs/inverted")
    return inverted is not None and str(inverted.get("val", "false")).lower() == "true"


def _passes_transform(module_type):
    """Deformers hand down the Peg above them, also the ones that are not imported yet."""
    kind = module_type.upper()
    if kind.endswith("MODULE"):
        kind = kind[:-len("MODULE")]
    return (kind in _TRANSFORM_PASSTHROUGH_TYPES or kind + "MODULE" in _TRANSFORM_PASSTHROUGH_TYPES
            or kind.startswith("DEFORMATION") or kind in ("BENDYBONE", "GAMEBONE", "ARTICULATION", "FREEFORMDEFORMATION"))


_COMPOSITE_PASSTHROUGH_TYPES = frozenset({
    "CUTTER", "VISIBILITY", "FADE", "TRANSPARENCY", "GLOW", "BLUR", "BLUR_RADIAL",
    "BLUR_DIRECTIONAL", "COLOR_SCALE", "COLOUR_SCALE", "HUE_SATURATION", "TONE", "HIGHLIGHT",
})
_ART_EXTRACTOR_TAG = {
    "UNDERLAY": b"tUAA",
    "COLOR_ART": b"tCAA",
    "LINE_ART": b"tLAA",
    "OVERLAY": b"tOAA",
}
_ART_EXTRACTOR_NAME = {
    "UNDERLAY": "underlay",
    "COLOR_ART": "color_art",
    "LINE_ART": "line_art",
    "OVERLAY": "overlay",
}
_GRAPH_EFFECT_TYPES = frozenset({
    "BLUR", "BLUR_RADIAL", "BLUR_DIRECTIONAL", "TRANSPARENCY", "FADE", "VISIBILITY",
    "GLOW", "SHADOW", "DROP_SHADOW", "TONE", "HIGHLIGHT",
    "COLOR_OVERRIDE", "COLOUR_OVERRIDE", "TBDCOLORSELECTOR",
})
_GRAPH_IMAGE_SOURCE_TYPES = frozenset({
    "READ", "COMPOSITE", "CUTTER", "AUTOPATCHMODULE", "APPLY_PEG_TRANSFORMATION",
    "UNDERLAY", "COLOR_ART", "LINE_ART", "OVERLAY",
}) | _GRAPH_EFFECT_TYPES
_GRAPH_IMAGE_CONSUMER_TYPES = (_GRAPH_IMAGE_SOURCE_TYPES - {"READ"}) | {"DISPLAY"}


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
    deformers_imported: list = field(default_factory=list)
    palette_colors: list = field(default_factory=list)
    decoded_drawings: list = field(default_factory=list)
    placeholder_drawings: list = field(default_factory=list)
    sounds_imported: list = field(default_factory=list)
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
            f"Imported curve deformers ({len(self.deformers_imported)}): "
            + (", ".join(self.deformers_imported) if self.deformers_imported else "none"),
            f"Exported palette colors ({len(self.palette_colors)}): "
            + (", ".join(self.palette_colors) if self.palette_colors else "none"),
            f"Decoded vector/bitmap drawings: {len(self.decoded_drawings)}",
            f"Placeholder drawing layers: {len(self.placeholder_drawings)}",
        ]
        if self.sounds_imported:
            lines.append(f"Imported audio tracks ({len(self.sounds_imported)}): " + ", ".join(self.sounds_imported))
        lines.append("")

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
    if any(k in upper for k in ("AUTOPATCH", "OVERLAY", "UNDERLAY", "LINE_ART", "COLOR_ART")):
        return "Art Layer Routing"
    if any(k in upper for k in ("GLOW", "BLUR", "CUTTER", "MATTE", "TRANSPARENCY", "FADE", "VISIBILITY",
                                "COLOR", "COLOUR", "TONE", "HIGHLIGHT", "SHADOW", "PARTICLE", "LIGHT", "FILTER")):
        return "Effects & Compositing"
    return "Other Nodes"


def parse_exposure_ranges(text):
    """Parse Harmony 1-based exposure strings like '1-4,7,10-12' into sorted 0-based frame indices."""
    frames = []
    for chunk in (text or "").split(","):
        part = chunk.strip()
        if not part:
            continue
        if "-" in part and not part.startswith("-"):
            start_s, end_s = part.split("-", 1)
            start, end = round(float(start_s.strip())), round(float(end_s.strip()))
            lo, hi = (start, end) if start <= end else (end, start)
            frames.extend(range(max(0, lo - 1), max(0, hi)))
        else:
            frames.append(max(0, round(float(part)) - 1))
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


def _collapse_curve_points(points):
    """Deduplicate identical frame keys and collapse redundant middle constant holds."""
    if not points:
        return []
    by_frame = {}
    for frame, val, const_seg in points:
        by_frame[frame] = (val, const_seg)
    ordered = [(f, by_frame[f][0], by_frame[f][1]) for f in sorted(by_frame)]
    if len(ordered) <= 2:
        return ordered
    compact = [ordered[0]]
    for idx in range(1, len(ordered) - 1):
        prev_f, prev_v, prev_c = compact[-1]
        cur_f, cur_v, cur_c = ordered[idx]
        nxt_f, nxt_v, _nxt_c = ordered[idx + 1]
        # Drop middle keyframe only when both incoming and outgoing segments are identical constant holds.
        if prev_c and cur_c and abs(cur_v - prev_v) < 1e-9 and abs(nxt_v - cur_v) < 1e-9:
            continue
        compact.append((cur_f, cur_v, cur_c))
    compact.append(ordered[-1])
    return compact


def _parse_columns(scene_el):
    drawing_cols = {}
    curve_cols = {}
    path3d_cols = {}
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
        elif col_type == "1":
            # Harmony Sound column (<soundSequence name="clip.wav" startFrame="1"/>).
            seqs = col.findall("soundSequence")
            if seqs:
                for seq in seqs:
                    start_f = max(0, round(float(seq.get("startFrame", "1"))) - 1)
                    sound_cols.append({
                        "name": col_name or seq.get("name") or "Sound",
                        "audio_name": seq.get("name") or "",
                        "start_frame": start_f,
                    })
            else:
                sound_cols.append({"name": col_name or "Sound", "audio_name": "", "start_frame": 0})
        elif col_type == "2":
            # Harmony 3D Path column (<path3D><points><pt val="x,y,z" lockedInTime="frame"/></points></path3D>).
            pts_3d = []
            for idx, pt in enumerate(col.findall(".//path3D/points/pt")):
                val_raw = pt.get("val")
                if not val_raw:
                    continue
                parts = [float(p.strip()) for p in val_raw.split(",") if p.strip()]
                if len(parts) < 2:
                    continue
                x_v, y_v = parts[0], parts[1]
                z_v = parts[2] if len(parts) >= 3 else 0.0
                locked = pt.get("lockedInTime")
                frame = max(0, round(float(locked)) - 1) if locked else idx
                pts_3d.append((frame, x_v, y_v, z_v))
            if pts_3d:
                pts_3d.sort(key=lambda item: item[0])
                path3d_cols[col_name] = pts_3d
        elif col_type in ("3", "4"):
            points = []
            for pt in col.findall(".//pt") + col.findall(".//point"):
                x_raw = pt.get("x")
                y_raw = pt.get("y") if pt.get("y") is not None else pt.get("yLocal")
                if x_raw is None or y_raw is None:
                    continue
                try:
                    y_val = float(y_raw)
                except ValueError:
                    continue
                const_seg = (pt.get("constSeg", "false").lower() == "true")
                if "," in x_raw or ("-" in x_raw and not x_raw.strip().startswith("-")):
                    for frame in parse_exposure_ranges(x_raw):
                        points.append((frame, y_val, const_seg))
                else:
                    try:
                        frame = max(0, round(float(x_raw)) - 1)
                    except ValueError:
                        continue
                    points.append((frame, y_val, const_seg))
            curve_cols[col_name] = _collapse_curve_points(points)

    for sound in scene_el.findall("./columns/soundColumn"):
        sound_cols.append({
            "name": sound.get("name") or "Sound",
            "audio_name": sound.get("name") or "",
            "start_frame": 0,
        })
    return drawing_cols, curve_cols, path3d_cols, sound_cols


def _port_int(val, default=0):
    try:
        return int(val)
    except (TypeError, ValueError):
        return default


def _parse_xy_pair(raw):
    parts = [p.strip() for p in (raw or "").split(",") if p.strip()]
    if len(parts) < 2:
        return None
    try:
        return float(parts[0]), float(parts[1])
    except ValueError:
        return None


def _collect_network(group_el, prefix=""):
    """Collect modules, links, collapsed group positions, and backdrops recursively."""
    modules = {}
    groups = {}  # group_full_name -> {"mp_in": full_name|None, "mp_out": full_name|None}
    group_positions = {}  # group_full_name -> (x, y)
    backdrops = []  # [{"group": str, "title": str, "description": str, "color": str, "x": float, "y": float, "w": float, "h": float}]
    raw_links = []

    def walk(el, pfx):
        mp_in = None
        mp_out = None
        owner_group = pfx[:-1] if pfx.endswith("/") else pfx

        nodeslist = el.find("nodeslist")
        if nodeslist is not None:
            for child in xml.elements(nodeslist):
                if child.tag == "module":
                    name = child.get("name", "")
                    mtype = child.get("type", "")
                    if mtype == "StaticConstraint" and not _static_constraint_inverted(child):
                        # A fixed transformation over the one of its parent, e.g. the mirror of
                        # the back limbs: the same attributes as a Peg, so it is read as one.
                        mtype = "PEG"
                    full = f"{pfx}{name}" if pfx else name
                    modules[full] = {"name": name, "full_name": full, "type": mtype, "element": child}
                    if mtype == "MULTIPORT_IN":
                        mp_in = full
                    elif mtype == "MULTIPORT_OUT":
                        mp_out = full
                elif child.tag == "group":
                    gname = child.get("name", "Group")
                    gfull = f"{pfx}{gname}" if pfx else gname
                    if child.get("pos"):
                        group_positions[gfull] = _parse_module_pos(child)
                    sub_in, sub_out = walk(child, f"{gfull}/")
                    groups[gfull] = {"mp_in": sub_in, "mp_out": sub_out}

        backdrops_el = el.find("backdrops")
        if backdrops_el is not None:
            for bd in backdrops_el.findall("backdrop"):
                tl = _parse_xy_pair(bd.get("topLeft"))
                br = _parse_xy_pair(bd.get("bottomRight"))
                if not tl or not br:
                    continue
                x = min(tl[0], br[0])
                y = min(tl[1], br[1])
                w = abs(br[0] - tl[0])
                h = abs(br[1] - tl[1])
                if w <= 1.0 or h <= 1.0:
                    continue
                bg_el = bd.find("background")
                title_el = bd.find("title")
                desc_el = bd.find("description")
                color = (bg_el.get("color", "").strip() if bg_el is not None else "") or "#3C4654FF"
                title = (title_el.get("text", "").strip() if title_el is not None else "")
                desc = (desc_el.get("text", "").strip() if desc_el is not None else "")
                backdrops.append({
                    "group": owner_group,
                    "title": title,
                    "description": desc,
                    "color": color,
                    "x": x,
                    "y": y,
                    "w": w,
                    "h": h,
                })

        linkedlist = el.find("linkedlist")
        if linkedlist is not None:
            for link in linkedlist.findall("link"):
                out_name = link.get("out", "")
                in_name = link.get("in", "")
                if not out_name or not in_name:
                    continue
                out_full = f"{pfx}{out_name}" if pfx else out_name
                in_full = f"{pfx}{in_name}" if pfx else in_name
                outport = _port_int(link.get("outport"), 0)
                inport = _port_int(link.get("inport"), 0)
                raw_links.append((out_full, outport, in_full, inport))
        return mp_in, mp_out

    walk(group_el, prefix)

    # Index links leaving MULTIPORT_IN and entering MULTIPORT_OUT inside each group.
    mp_in_targets = {}   # (mp_in_full, outport) -> [(target_full, target_inport)]
    mp_out_sources = {}  # (mp_out_full, inport) -> [(source_full, source_outport)]
    for out_full, outport, in_full, inport in raw_links:
        if out_full in modules and modules[out_full]["type"] == "MULTIPORT_IN":
            mp_in_targets.setdefault((out_full, outport), []).append((in_full, inport))
            mp_in_targets.setdefault((out_full, None), []).append((in_full, inport))
        if in_full in modules and modules[in_full]["type"] == "MULTIPORT_OUT":
            mp_out_sources.setdefault((in_full, inport), []).append((out_full, outport))
            mp_out_sources.setdefault((in_full, None), []).append((out_full, outport))

    def resolve_in(node_full, inport, depth=0):
        """Resolve a link target; if it is a <group>, forward through its MULTIPORT_IN."""
        if depth > 12 or node_full not in groups:
            return [(node_full, inport)]
        mp_in = groups[node_full]["mp_in"]
        if not mp_in:
            return []
        targets = mp_in_targets.get((mp_in, inport)) or mp_in_targets.get((mp_in, None)) or []
        resolved = []
        for t_node, t_inport in targets:
            resolved.extend(resolve_in(t_node, t_inport, depth + 1))
        return resolved

    def resolve_out(node_full, outport, depth=0):
        """Resolve a link source; if it is a <group>, trace back through its MULTIPORT_OUT."""
        if depth > 12 or node_full not in groups:
            return [(node_full, outport)]
        mp_out = groups[node_full]["mp_out"]
        if not mp_out:
            return []
        sources = mp_out_sources.get((mp_out, outport)) or mp_out_sources.get((mp_out, None)) or []
        resolved = []
        for s_node, s_outport in sources:
            resolved.extend(resolve_out(s_node, s_outport, depth + 1))
        return resolved

    links = []
    seen_links = set()
    for out_full, outport, in_full, inport in raw_links:
        # Skip internal links anchored directly on MULTIPORT_IN / MULTIPORT_OUT; they are expanded via groups.
        if (out_full in modules and modules[out_full]["type"] == "MULTIPORT_IN") or (
            in_full in modules and modules[in_full]["type"] == "MULTIPORT_OUT"
        ):
            continue
        sources = resolve_out(out_full, outport)
        targets = resolve_in(in_full, inport)
        for s_node, _ in sources:
            for t_node, t_inport in targets:
                key = (s_node, t_node, t_inport)
                if key not in seen_links:
                    seen_links.add(key)
                    links.append(key)

    return modules, links, group_positions, backdrops


def _attr_val_and_col(parent_el, path, default=0.0):
    if parent_el is None:
        return default, None
    el = parent_el.find(path)
    if el is None:
        return default, None
    val_raw = el.get("val")
    if val_raw is None:
        val_raw = el.get("defaultValue")
    try:
        val = float(val_raw) if val_raw not in (None, "") else default
    except ValueError:
        val = default
    col = el.get("col") or None
    return val, col


def _curve_to_node(scene, value_type, static_val, col_name, curve_cols, scale_factor=1.0, add_offset=0.0):
    pts = curve_cols.get(col_name) if col_name else None
    if not pts:
        return nodes.constant(static_val * scale_factor + add_offset, value_type)
    if len(pts) == 1:
        return nodes.constant(pts[0][1] * scale_factor + add_offset, value_type)

    waypoints = []
    prev_const = False
    for frame, raw_val, const_seg in pts:
        before = "constant" if prev_const else "clamped"
        after = "constant" if const_seg else "clamped"
        waypoints.append(Waypoint(scene.seconds(frame), raw_val * scale_factor + add_offset, before, after))
        prev_const = const_seg
    return nodes.animated(value_type, waypoints)


def _static_z_for_module(mod_el, curve_cols, path3d_cols):
    """Return the initial Z value (Harmony +Z = closer to camera) for static depth sorting."""
    attrs = mod_el.find("attrs")
    if attrs is None:
        return 0.0
    pos_parent = attrs.find("position")
    if pos_parent is None:
        pos_parent = attrs.find("offset")
    if pos_parent is None:
        return 0.0
    sep_el = pos_parent.find("separate")
    if sep_el is not None and (sep_el.get("val", "true").lower() == "false"):
        p3_el = pos_parent.find("attr3dpath")
        p3_col = p3_el.get("col") if p3_el is not None else None
        if p3_col and p3_col in path3d_cols:
            return path3d_cols[p3_col][0][3]
    z_val, z_col = _attr_val_and_col(pos_parent, "z", 0.0)
    if z_col and z_col in curve_cols and curve_cols[z_col]:
        return curve_cols[z_col][0][1]
    return z_val


def _is_module_enabled(mod_el):
    en_el = mod_el.find("attrs/enable")
    if en_el is not None and (en_el.get("val", "true").lower() == "false"):
        return False
    # A node turned off in the Node View (its eye, or D) keeps <options><disabled val="true"/>
    dis_el = mod_el.find("options/disabled")
    if dis_el is not None and dis_el.get("val", "false").lower() == "true":
        return False
    return True


def _read_art_layers_mask(mod_el):
    """Read Harmony READ module's 4-art-layer visibility flags."""
    attrs = mod_el.find("attrs")
    if attrs is None:
        return None
    mapping = (
        ("readUnderlay", b"tUAA"),
        ("readColorArt", b"tCAA"),
        ("readLineArt", b"tLAA"),
        ("readOverlay", b"tOAA"),
    )
    mask = {}
    found_any = False
    for attr_name, tag in mapping:
        el = attrs.find(attr_name)
        if el is not None:
            found_any = True
            mask[tag] = (el.get("val", "true").lower() != "false")
        else:
            mask[tag] = True
    return mask if found_any else None


def _apply_module_transform(scene, layer, mod_el, curve_cols, path3d_cols, unit_scale_x, unit_scale_y):
    """Apply Harmony PEG or READ attrs (position/offset, rotation, skew, scale, pivot, opacity) to `layer`."""
    if not _is_module_enabled(mod_el):
        layer.active = False

    attrs = mod_el.find("attrs")
    if attrs is None:
        return

    # Opacity on READ (0..100 -> Synfig amount 0..1).
    op_val, op_col = _attr_val_and_col(attrs, "opacity", 100.0)
    if (op_col in curve_cols and curve_cols[op_col]) or abs(op_val - 100.0) > 1e-6:
        layer.set("amount", _curve_to_node(scene, "real", op_val, op_col, curve_cols, scale_factor=0.01))

    pos_parent = attrs.find("position")
    if pos_parent is None:
        pos_parent = attrs.find("offset")

    use_3d_path = False
    path3d_pts = None
    if pos_parent is not None:
        sep_el = pos_parent.find("separate")
        if sep_el is not None and (sep_el.get("val", "true").lower() == "false"):
            p3_el = pos_parent.find("attr3dpath")
            p3_col = p3_el.get("col") if p3_el is not None else None
            if p3_col and p3_col in path3d_cols:
                use_3d_path = True
                path3d_pts = path3d_cols[p3_col]

    px, px_col = _attr_val_and_col(pos_parent, "x", 0.0)
    py, py_col = _attr_val_and_col(pos_parent, "y", 0.0)
    pz, pz_col = _attr_val_and_col(pos_parent, "z", 0.0)

    # Harmony +Z = closer to camera (front); Synfig z_depth smaller = closer to camera (front).
    if use_3d_path and path3d_pts:
        if any(abs(z3) > 1e-9 for _, _, _, z3 in path3d_pts):
            if len(path3d_pts) == 1:
                layer.set("z_depth", -path3d_pts[0][3], "real")
            else:
                z_wps = [
                    Waypoint(scene.seconds(f), -z3, "clamped", "clamped")
                    for f, _, _, z3 in path3d_pts
                ]
                layer.set("z_depth", nodes.animated("real", z_wps))
    elif pz_col and curve_cols.get(pz_col):
        layer.set("z_depth", _curve_to_node(scene, "real", pz, pz_col, curve_cols, scale_factor=-1.0))
    elif abs(pz) > 1e-9:
        layer.set("z_depth", -pz, "real")

    rot_parent = attrs.find("rotation")
    rz, rz_col = _attr_val_and_col(rot_parent, "anglez", 0.0)
    if rz_col is None and abs(rz) <= 1e-9:
        rz, rz_col = _attr_val_and_col(attrs, "angle", 0.0)

    sk_val, sk_col = _attr_val_and_col(attrs, "skew", 0.0)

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
    piv_x_s = piv_x * unit_scale_x
    piv_y_s = piv_y * unit_scale_y
    has_pivot = abs(piv_x_s) > 1e-9 or abs(piv_y_s) > 1e-9

    if has_pivot:
        layer.set("origin", (piv_x_s, piv_y_s), "vector")

    has_px_curve = bool(px_col and curve_cols.get(px_col))
    has_py_curve = bool(py_col and curve_cols.get(py_col))
    has_rz_curve = bool(rz_col and curve_cols.get(rz_col))
    has_sk_curve = bool(sk_col and curve_cols.get(sk_col))
    has_sx_curve = bool(sx_col and curve_cols.get(sx_col))
    has_sy_curve = bool(sy_col and curve_cols.get(sy_col))
    has_sxy_curve = bool(sxy_col and curve_cols.get(sxy_col))

    has_transform = any((
        has_pivot,
        use_3d_path,
        abs(px) > 1e-9, abs(py) > 1e-9, has_px_curve, has_py_curve,
        abs(rz) > 1e-9, has_rz_curve,
        abs(sk_val) > 1e-9, has_sk_curve,
        abs(sx - 1.0) > 1e-9, abs(sy - 1.0) > 1e-9, has_sx_curve, has_sy_curve,
    ))
    if not has_transform:
        return

    # In Synfig, Layer_PasteCanvas computes: offset + R * Skew * S * (p - origin).
    # Therefore transformation.offset MUST include +origin so a non-zero pivot does not shift the layer!
    if use_3d_path and path3d_pts:
        if len(path3d_pts) == 1:
            _, x3, y3, _ = path3d_pts[0]
            offset_node = (x3 * unit_scale_x + piv_x_s, y3 * unit_scale_y + piv_y_s)
        else:
            wps = [
                Waypoint(
                    scene.seconds(f),
                    (x3 * unit_scale_x + piv_x_s, y3 * unit_scale_y + piv_y_s),
                    "clamped",
                    "clamped",
                )
                for f, x3, y3, _ in path3d_pts
            ]
            offset_node = nodes.animated("vector", wps)
    elif has_px_curve or has_py_curve:
        offset_node = composite(
            "vector",
            x=_curve_to_node(scene, "real", px, px_col, curve_cols, unit_scale_x, add_offset=piv_x_s),
            y=_curve_to_node(scene, "real", py, py_col, curve_cols, unit_scale_y, add_offset=piv_y_s),
        )
    else:
        offset_node = (px * unit_scale_x + piv_x_s, py * unit_scale_y + piv_y_s)

    angle_node = _curve_to_node(scene, "angle", rz, rz_col, curve_cols, 1.0) if has_rz_curve else rz
    # Harmony positive skew tilts +Y clockwise; Synfig skew_angle tilts +Y counterclockwise.
    skew_node = _curve_to_node(scene, "angle", sk_val, sk_col, curve_cols, -1.0) if has_sk_curve else -sk_val

    if has_sx_curve or has_sy_curve or not separate_scale:
        if not separate_scale and has_sxy_curve:
            s_node = _curve_to_node(scene, "real", sxy, sxy_col, curve_cols, 1.0)
            scale_node = composite("vector", x=s_node, y=s_node)
        elif has_sx_curve or has_sy_curve:
            scale_node = composite(
                "vector",
                x=_curve_to_node(scene, "real", sx, sx_col, curve_cols, 1.0),
                y=_curve_to_node(scene, "real", sy, sy_col, curve_cols, 1.0),
            )
        else:
            scale_node = (sx, sy)
    else:
        scale_node = (sx, sy)

    layer.set(
        "transformation",
        composite("transformation", offset=offset_node, angle=angle_node, skew_angle=skew_node, scale=scale_node),
    )


def _switch_drawings(switch_el):
    """Drawing names by input port of a Harmony Transformation Switch (port k = `transformationk`)."""
    names = switch_el.find("attrs/transformationnames") if switch_el is not None else None
    ports = {}
    if names is None:
        return ports
    for item in names:
        if item.tag.startswith("transformation") and item.tag[len("transformation"):].isdigit():
            port = int(item.tag[len("transformation"):])
            for drawing in (item.get("val") or "").split(";"):
                if drawing.strip():
                    ports.setdefault(drawing.strip(), port)
    return ports


def _deformer_unit(source, modules, in_edges):
    """What deforms a drawing from `source`: `(composite, [chain, ...])`, or None.

    A chain is `[Offset, Curve, ...]`. A Deformation Composite joins several chains, each
    moving the part of the drawing nearest to it; `composite` names it, or is None for one chain.
    """
    kind = modules[source]["type"].upper()
    if kind == "CURVEMODULE":
        chain = _find_deformer_chain(source, modules, in_edges, include_self=True)
        return (None, [chain]) if chain else None
    if kind == "DEFORMATIONCOMPOSITEMODULE":
        chains = []
        for src, _ in sorted(in_edges.get(source, ()), key=lambda item: item[1]):
            if modules[src]["type"].upper() == "CURVEMODULE":
                chain = _find_deformer_chain(src, modules, in_edges, include_self=True)
                if chain:
                    chains.append(chain)
        if len(chains) == 1:
            return None, chains
        return (source, chains) if chains else None
    return None


def _find_deformer_chains(node_name, modules, in_edges):
    """The deformers of a drawing: `(switch, {port: unit}, {drawing: port})`, or None.

    Without a Transformation Switch the single unit sits on port 1 and `switch` is None. With a
    switch, each input port above 0 holds the unit of the drawings the switch names for it;
    port 0 is the Peg, for drawings left undeformed. See _deformer_unit for a unit.
    """
    source = next((src for src, port in in_edges.get(node_name, ()) if port == 0), None)
    if source is None:
        return None
    if modules[source]["type"].upper() in ("TRANSFORMATIONSWITCH", "DEFORMATIONSWITCHMODULE"):
        units = {}
        for src, port in in_edges.get(source, ()):
            if port > 0:
                unit = _deformer_unit(src, modules, in_edges)
                if unit:
                    units[port] = unit
        if not units:
            return None
        return source, units, _switch_drawings(modules[source]["element"])
    unit = _deformer_unit(source, modules, in_edges)
    return (None, {1: unit}, {}) if unit else None


def _find_deformer_chain(node_name, modules, in_edges, include_self=False):
    """Return the `[Offset, Curve, ...]` module names that deform `node_name`, or None.

    With `include_self`, `node_name` is the last Curve of the chain.
    """
    chain = [node_name] if include_self else []
    current = node_name
    while True:
        source = next((src for src, port in in_edges.get(current, ()) if port == 0), None)
        if source is None or source in chain:
            return None
        mtype = modules[source]["type"].upper()
        if mtype not in ("CURVEMODULE", "OFFSETMODULE"):
            return None
        chain.insert(0, source)
        if mtype == "OFFSETMODULE":
            return chain if len(chain) > 1 else None
        current = source


def _value_at(static_val, col_name, curve_cols, frame):
    """Value and hold flag of a Harmony function at a frame."""
    points = curve_cols.get(col_name) if col_name else None
    if not points:
        return static_val, True
    if frame <= points[0][0]:
        return points[0][1], points[0][2]
    for (f0, v0, hold), (f1, v1, _) in zip(points, points[1:]):
        if f0 <= frame < f1:
            return (v0 if hold else v0 + (v1 - v0) * (frame - f0) / (f1 - f0)), hold
    return points[-1][1], points[-1][2]


def _deformer_spline(scene, chain, modules, curve_cols, unit_scale_x, unit_scale_y, resting):
    """Build the rest or the animated spline of a Harmony deformer chain.

    Offset holds the first point and each Curve adds a Bezier segment: the handle leaving the
    last point, the next point and the handle arriving there. Handles are a length and an angle
    in Harmony fields, which are wider than tall, so they are converted to scene units.
    """
    def attribute(module, rest_name, name):
        attrs = modules[module]["element"].find("attrs")
        value, column = _attr_val_and_col(attrs, rest_name if resting else name, 0.0)
        return value, None if resting else column

    def point(module):
        x, x_col = attribute(module, "restingoffset/x", "offset/x")
        y, y_col = attribute(module, "restingoffset/y", "offset/y")
        return composite(
            "vector",
            x=_curve_to_node(scene, "real", x, x_col, curve_cols, unit_scale_x),
            y=_curve_to_node(scene, "real", y, y_col, curve_cols, unit_scale_y),
        )

    def tangent(module, end):
        length, length_col = attribute(module, f"restlength{end}", f"length{end}")
        angle, angle_col = attribute(module, f"restingorientation{end}", f"orientation{end}")
        frames = sorted({f for col in (length_col, angle_col) for f, _, _ in curve_cols.get(col) or ()}) or [0]
        radius_keys, theta_keys = [], []
        previous_hold = False
        for frame in frames:
            size, size_hold = _value_at(length, length_col, curve_cols, frame)
            degrees, angle_hold = _value_at(angle, angle_col, curve_cols, frame)
            x = size * math.cos(math.radians(degrees)) * unit_scale_x
            y = size * math.sin(math.radians(degrees)) * unit_scale_y
            # Stay on the same turn as Harmony, so a handle never spins the long way round.
            theta = math.degrees(math.atan2(y, x)) if x or y else degrees
            theta += 360.0 * round((degrees - theta) / 360.0)
            hold = size_hold and angle_hold
            before, after = ("constant" if flag else "clamped" for flag in (previous_hold, hold))
            # Synfig tangents are three times the Bezier handle.
            radius_keys.append(Waypoint(scene.seconds(frame), 3.0 * math.hypot(x, y), before, after))
            theta_keys.append(Waypoint(scene.seconds(frame), theta, before, after))
            previous_hold = hold
        node = xml.Element("radial_composite", {"type": "vector"})
        for tag, kind, keys in (("radius", "real", radius_keys), ("theta", "angle", theta_keys)):
            value = nodes.constant(keys[0].value, kind) if len(keys) == 1 else nodes.animated(kind, keys)
            xml.SubElement(node, tag).append(value)
        return node

    offset, *curves = chain
    spline = xml.Element("bline", {"type": "bline_point", "loop": "false"})
    for index, module in enumerate(chain):
        arriving = tangent(module, 1) if index else tangent(curves[0], 0)
        leaving = tangent(curves[index], 0) if index < len(curves) else tangent(module, 1)
        xml.SubElement(spline, "entry").append(composite(
            "bline_point", point=point(module), width=1.0, origin=0.5, split=True,
            t1=arriving, t2=leaving, split_radius=True, split_angle=True,
        ))
    return spline


# Bitmap drawings Harmony keeps in an element folder (an imported reference image is often a .jpg)
_BITMAP_SUFFIXES = (".png", ".jpg", ".jpeg")


def _bitmap_size(path):
    """Width and height in pixels of a PNG or JPEG file, read from its header, or None."""
    try:
        with open(path, "rb") as f:
            head = f.read(24)
            if head[:8] == b"\x89PNG\r\n\x1a\n" and head[12:16] == b"IHDR":
                return struct.unpack(">II", head[16:24])
            if head[:2] != b"\xff\xd8":
                return None
            f.seek(2)
            while True:
                marker = f.read(2)
                if len(marker) < 2 or marker[0] != 0xFF:
                    return None
                if marker[1] in (0xD8, 0x01) or 0xD0 <= marker[1] <= 0xD7:
                    continue
                length = struct.unpack(">H", f.read(2))[0]
                # Start of frame: baseline, progressive and the other coding processes
                if marker[1] in (0xC0, 0xC1, 0xC2, 0xC3, 0xC5, 0xC6, 0xC7, 0xC9, 0xCA, 0xCB, 0xCD, 0xCE, 0xCF):
                    height, width = struct.unpack(">xHH", f.read(5))
                    return (width, height)
                f.seek(length - 2, 1)
    except (OSError, struct.error):
        return None


def _bitmap_corners(path, view_box):
    """Corners for a bitmap drawing: the camera's height, its own proportion, centred (Harmony's vertical fit)."""
    size = _bitmap_size(path)
    if not size or not size[0] or not size[1]:
        return None, None
    left, top, right, bottom = view_box
    half_h = abs(top - bottom) / 2.0
    half_w = half_h * size[0] / size[1]
    cx, cy = (left + right) / 2.0, (top + bottom) / 2.0
    return (cx - half_w, cy + half_h), (cx + half_w, cy - half_h)


def _find_drawing_asset(scene_dir, element_info, dwg_name, drawing_layer=""):
    """Find a .tvg or bitmap (.png, .jpg) drawing file for `dwg_name` inside the Harmony element folder.

    An element can hold several drawing layers (`<layer val="toe"/>`), saved as `toe-1.tvg`.
    """
    if not element_info:
        return None
    folder = Path(scene_dir) / element_info["root_folder"] / element_info["folder"]
    if not folder.is_dir():
        return None
    el_name = element_info["name"]
    el_folder = element_info["folder"]
    candidates = [
        folder / f"{drawing_layer}-{dwg_name}{suffix}" for suffix in (".tvg",) + _BITMAP_SUFFIXES if drawing_layer
    ] + [
        folder / f"{el_name}-{dwg_name}.tvg",
        folder / f"{el_folder}-{dwg_name}.tvg",
        folder / f"{dwg_name}.tvg",
    ] + [
        folder / f"{stem}{suffix}"
        for suffix in _BITMAP_SUFFIXES
        for stem in (f"{el_name}-{dwg_name}", f"{el_folder}-{dwg_name}", dwg_name)
    ]
    for path in candidates:
        if path.is_file():
            return path
    return None


def _populate_switch_drawings(scene, switch_layer, col_info, elements, scene_dir, palette_result,
                              unit_scale, pixel_per_model_unit, art_layers, decoder, report,
                              group_art_layers=False, drawing_layer=""):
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
        asset = _find_drawing_asset(scene_dir, el_info, dwg_name, drawing_layer)
        if asset is not None and asset.suffix.lower() in _BITMAP_SUFFIXES:
            top_left, bottom_right = _bitmap_corners(asset, scene.view_box)
            switch_layer.canvas.add_image(dwg_name, asset.resolve().as_posix(), top_left, bottom_right)
            report.decoded_drawings.append(f"{switch_layer.name}/{dwg_name} ({asset.name})")
            continue

        dwg_group = switch_layer.canvas.add_group(dwg_name)
        if asset is not None and asset.suffix.lower() == ".tvg":
            created, err = decode_tvg_into_canvas(
                asset,
                dwg_group.canvas,
                palette_result,
                unit_scale,
                scene.view_box,
                decoder=decoder,
                canvas_height=scene.height,
                pixel_per_model_unit=pixel_per_model_unit,
                art_layers=art_layers,
                group_art_layers=group_art_layers,
            )
            if created > 0 and err is None:
                report.decoded_drawings.append(f"{switch_layer.name}/{dwg_name} ({asset.name}, {created} layers)")
            elif err is None:
                # Valid .tvg drawing that is intentionally blank on the enabled art layers.
                report.decoded_drawings.append(f"{switch_layer.name}/{dwg_name} ({asset.name}, empty art layer)")
            else:
                report.placeholder_drawings.append(f"{switch_layer.name}/{dwg_name} ({asset.name}: {err})")
        else:
            report.placeholder_drawings.append(f"{switch_layer.name}/{dwg_name} (no drawing file found)")


def _selected_colour_names(module_el, palette_result):
    """Library names of the palette colours a Harmony Colour Selector keeps."""
    raw = module_el.findtext("attrs/selectedcolors/val") or ""
    names = []
    for match in re.finditer(r'\{[^{}]*\}', raw):
        item = match.group(0)
        colour_id = re.search(r'"colorId"\s*:\s*"([^"]+)"', item)
        name = re.search(r'"name"\s*:\s*"([^"]+)"', item)
        ref = None
        if colour_id and palette_result is not None:
            ref = palette_result.by_id.get(normalize_color_id(colour_id.group(1)))
        found = str(ref) if ref is not None else (name.group(1) if name else "")
        if found and found not in names:
            names.append(found)
    return names


def _parse_module_pos(mod_el):
    raw = mod_el.get("pos", "")
    parts = [p.strip() for p in raw.split(",") if p.strip()]
    try:
        x = float(parts[0]) if len(parts) >= 1 else 0.0
        y = float(parts[1]) if len(parts) >= 2 else 0.0
        return x, y
    except ValueError:
        return 0.0, 0.0


def _parse_harmony_color(attrs_el, default_hex="#000000", default_alpha=None):
    """Extract Harmony <color> or <colour> RGBA values into (#RRGGBB, alpha_0_1)."""
    if attrs_el is None:
        return default_hex, default_alpha
    col_el = attrs_el.find("color")
    if col_el is None:
        col_el = attrs_el.find("colour")
    if col_el is None:
        return default_hex, default_alpha

    def _chan(tag, default_v):
        c = col_el.find(tag)
        if c is None:
            return default_v
        try:
            v = float(c.get("val", str(default_v)))
            return max(0, min(255, round(v * 255.0) if v <= 1.0 and "." in c.get("val", "") else round(v)))
        except ValueError:
            return default_v

    r = _chan("red", 0)
    g = _chan("green", 0)
    b = _chan("blue", 0)
    a_el = col_el.find("alpha")
    alpha = default_alpha
    if a_el is not None:
        try:
            av = float(a_el.get("val", "255"))
            alpha = max(0.0, min(1.0, av if av <= 1.0 and "." in a_el.get("val", "") else av / 255.0))
        except ValueError:
            pass
    return f"#{r:02X}{g:02X}{b:02X}", alpha


def _effect_layer_params(scene, attrs, values, animated, attrs_el, curve_cols):
    """Parameters of the lullaby_node_params layer of an effect node."""
    effect = attrs["effect_type"]
    params = {"effect": nodes.constant(effect, "string")}
    for name, (path, default, factor, offset) in animated.items():
        val, col = _attr_val_and_col(attrs_el, path, default)
        params[name] = _curve_to_node(scene, "real", val, col, curve_cols, factor, offset)
    if effect in ("drop_shadow", "tone", "highlight"):
        default = {"drop_shadow": (0.15, -0.15, 0.55), "tone": (-0.16, 0.16, 0.45), "highlight": (0.16, -0.16, 0.55)}[effect]
        offset = {}
        for axis, path, fallback in (("x", "offsetX", default[0]), ("y", "offsetY", default[1])):
            val = float(values.get(f"offset_{axis}", fallback))
            col = _attr_val_and_col(attrs_el, path)[1] if f"offset_{axis}" in values else None
            offset[axis] = _curve_to_node(scene, "real", val, col, curve_cols)
        params["displacement"] = nodes.composite("vector", **offset)
        opacity = float(attrs.get("opacity", 1.0))
        params["opacity"] = nodes.constant(opacity if opacity < 0.999 else default[2], "real")
        params["inverted"] = nodes.constant(attrs.get("inverted") == "true", "bool")
    color = values.get("color")
    if color == "source":
        params["use_source_color"] = nodes.constant(True, "bool")
    elif color:
        params["color"] = nodes.constant(
            tuple(int(color[i:i + 2], 16) / 255.0 for i in (1, 3, 5)) + (1.0,), "color")
    return params


def _build_lullaby_graph_xml(modules, links, in_edges, out_edges, layer_desc_by_id,
                             find_transform_children, unit_scale_y,
                             group_positions=None, backdrops=None, deformer_of=None,
                             scene=None, curve_cols=None, effect_layers=None, switch_of=None,
                             palette_result=None, composite_deformers=()):
    """Translate Harmony's complete Node View DAG into <lullaby_graph version="1.0"> XML."""
    deformer_of = deformer_of or {}
    switch_of = switch_of or {}
    units = list(deformer_of.values()) + [u for _, kept, _ in switch_of.values() for u in kept.values()]
    deformer_ids = {chain[-1] for _, chains in units for chain in chains}
    switch_ports = {switch: mapping for switch, _, mapping in switch_of.values()}

    def unit_wires(peg, unit, target, port):
        composite_name, chains = unit
        if composite_name is None:
            return [(peg, chains[0][-1], 0), (chains[0][-1], target, port)]
        wires = [(composite_name, target, port)]
        for index, chain in enumerate(chains):
            wires += [(peg, chain[-1], 0), (chain[-1], composite_name, index)]
        return wires
    graph_el = xml.Element("lullaby_graph", {"version": "1.0"})
    graph_node_ids = set()
    display_ids = []
    composite_ids = []
    layer_names = set(layer_desc_by_id.values())

    for full_name, mod in modules.items():
        mtype_u = mod["type"].upper()
        el = mod["element"]
        x, y = _parse_module_pos(el)
        group_path = full_name.rsplit("/", 1)[0] if "/" in full_name else ""
        enabled = _is_module_enabled(el)

        attrs = {"id": full_name, "name": mod["name"]}
        extra_params = []
        animated = {}  # parameter -> (Harmony attribute, default, scale, offset)

        if mtype_u == "PEG":
            attrs["type"] = "peg"
            attrs["layer"] = layer_desc_by_id.get(full_name, mod["name"])
        elif full_name in deformer_ids:
            # The last Curve of a chain stands for the whole deformer.
            attrs["type"] = "deformer"
            attrs["layer"] = layer_desc_by_id[full_name]
        elif mtype_u == "WEIGHTEDDEFORM" or full_name in composite_deformers:
            attrs["type"] = "weighted_deform"
        elif mtype_u in ("BONEMODULE", "GAMEBONE", "BENDYBONE"):
            attrs["type"] = "bone_deformer"
            if mtype_u == "GAMEBONE":
                extra_params.append(("game_bone", "true"))
        elif mtype_u == "KINEMATICOUTPUTMODULE":
            attrs["type"] = "kinematic_output"
        elif mtype_u in ("DEFORMATIONSWITCH", "TRANSFORMATIONSWITCH", "DEFORMATIONSWITCHMODULE"):
            attrs["type"] = "deformation_switch"
            if full_name in switch_ports:
                extra_params.append(("drawing_ports", switch_ports[full_name]))
        elif mtype_u == "GLUE":
            attrs["type"] = "glue"
        elif mtype_u in ("MASTERCONTROLLER", "MASTER_CONTROLLER", "MASTERCONTROLLERNODE"):
            attrs["type"] = "master_controller"
            extra_params.append(("mc_label", mod["name"]))
            wtype = str(el.get("widgetType", el.get("type", ""))).lower()
            if "grid" in wtype:
                extra_params.append(("widget_type", "1"))
                extra_params.append(("interp_mode", "1"))
            elif "point" in wtype or "joystick" in wtype:
                extra_params.append(("widget_type", "1"))
                extra_params.append(("interp_mode", "2"))
            elif "check" in wtype:
                extra_params.append(("widget_type", "2"))
                extra_params.append(("interp_mode", "4"))
            else:
                extra_params.append(("widget_type", "0"))
                extra_params.append(("interp_mode", "0"))
        elif mtype_u == "READ":
            attrs["type"] = "drawing"
            attrs["layer"] = layer_desc_by_id.get(full_name, mod["name"])
            art_mask = _read_art_layers_mask(el)
            if art_mask:
                if not art_mask.get(b"tUAA", True):
                    attrs["underlay"] = "false"
                if not art_mask.get(b"tCAA", True):
                    attrs["color_art"] = "false"
                if not art_mask.get(b"tLAA", True):
                    attrs["line_art"] = "false"
                if not art_mask.get(b"tOAA", True):
                    attrs["overlay"] = "false"
        elif mtype_u == "COMPOSITE":
            attrs["type"] = "composite"
            mode_el = el.find("attrs/compositeMode")
            mode_val = mode_el.get("val", "") if mode_el is not None else ""
            attrs["mode"] = "passthrough" if mode_val == "compositePassthrough" else "bitmap"
            composite_ids.append(full_name)
        elif mtype_u == "CUTTER":
            attrs["type"] = "cutter"
            inv_el = el.find("attrs/inverted")
            is_inv = inv_el is not None and inv_el.get("val", "false").lower() == "true"
            attrs["inverted"] = "true" if is_inv else "false"
        elif mtype_u == "AUTOPATCHMODULE":
            attrs["type"] = "auto_patch"
        elif mtype_u in _ART_EXTRACTOR_NAME:
            attrs["type"] = "art_layer"
            attrs["art"] = _ART_EXTRACTOR_NAME[mtype_u]
        elif mtype_u in ("BLUR", "BLUR_RADIAL", "BLUR_DIRECTIONAL"):
            attrs["type"] = "effect"
            attrs["effect_type"] = "blur"
            rad_val, _ = _attr_val_and_col(el.find("attrs"), "radius", 0.0)
            extra_params.append(("radius", f"{max(0.0, rad_val * unit_scale_y * 0.25):.6f}"))
            animated["radius"] = ("radius", rad_val, unit_scale_y * 0.25, 0.0)
        elif mtype_u in ("TRANSPARENCY", "FADE"):
            attrs["type"] = "effect"
            attrs["effect_type"] = "transparency"
            tr_val, _ = _attr_val_and_col(el.find("attrs"), "transparency", 50.0)
            opacity = max(0.0, min(1.0, 1.0 - tr_val / 100.0))
            animated["opacity"] = ("transparency", tr_val, -0.01, 1.0)
            if opacity < 0.999999:
                attrs["opacity"] = f"{opacity:.6f}"
        elif mtype_u == "TBDCOLORSELECTOR":
            # Keeps only the parts painted with the chosen palette colours.
            attrs["type"] = "effect"
            attrs["effect_type"] = "colour_selector"
            names = _selected_colour_names(el, palette_result)
            extra_params.append(("colours", ";".join(names)))
            inv_el = el.find("attrs/invert")
            if inv_el is not None and inv_el.get("val", "false").lower() == "true":
                attrs["inverted"] = "true"
        elif mtype_u == "VISIBILITY":
            attrs["type"] = "effect"
            attrs["effect_type"] = "visibility"
            soft_el = el.find("attrs/softrender")
            if soft_el is not None and soft_el.get("val", "true").lower() == "false":
                attrs["opacity"] = "0"
        elif mtype_u == "GLOW":
            attrs["type"] = "effect"
            attrs["effect_type"] = "glow"
            attrs_el = el.find("attrs")
            rad_val, _ = _attr_val_and_col(attrs_el, "radius", 8.0)
            extra_params.append(("radius", f"{max(0.0, rad_val * unit_scale_y * 0.25):.6f}"))
            animated["radius"] = ("radius", rad_val, unit_scale_y * 0.25, 0.0)
            int_val, _ = _attr_val_and_col(attrs_el, "intensity", 1.0)
            extra_params.append(("intensity", f"{max(0.0, int_val):.6f}"))
            animated["intensity"] = ("intensity", int_val, 1.0, 0.0)
            use_src = attrs_el.find("useSourceColor") if attrs_el is not None else None
            if use_src is not None and use_src.get("val", "false").lower() == "true":
                extra_params.append(("color", "source"))
            else:
                hex_c, _ = _parse_harmony_color(attrs_el, "#FFFFFF")
                extra_params.append(("color", hex_c))
        elif mtype_u in ("SHADOW", "DROP_SHADOW"):
            attrs["type"] = "effect"
            attrs["effect_type"] = "drop_shadow"
            attrs_el = el.find("attrs")
            rad_val, _ = _attr_val_and_col(attrs_el, "radius", 6.0)
            extra_params.append(("radius", f"{max(0.0, rad_val * unit_scale_y * 0.25):.6f}"))
            animated["radius"] = ("radius", rad_val, unit_scale_y * 0.25, 0.0)
            ox_val, _ = _attr_val_and_col(attrs_el, "offsetX", 0.15)
            oy_val, _ = _attr_val_and_col(attrs_el, "offsetY", -0.15)
            extra_params.append(("offset_x", f"{ox_val:.6f}"))
            extra_params.append(("offset_y", f"{oy_val:.6f}"))
            hex_c, alpha = _parse_harmony_color(attrs_el, "#000000", 0.55)
            extra_params.append(("color", hex_c))
            if alpha is not None:
                attrs["opacity"] = f"{alpha:.6f}"
        elif mtype_u in ("TONE", "HIGHLIGHT"):
            attrs["type"] = "effect"
            attrs["effect_type"] = "tone" if mtype_u == "TONE" else "highlight"
            attrs_el = el.find("attrs")
            rad_val, _ = _attr_val_and_col(attrs_el, "radius", 4.0)
            extra_params.append(("radius", f"{max(0.0, rad_val * unit_scale_y * 0.25):.6f}"))
            animated["radius"] = ("radius", rad_val, unit_scale_y * 0.25, 0.0)
            inv_el = attrs_el.find("inverted") if attrs_el is not None else None
            if inv_el is not None and inv_el.get("val", "false").lower() == "true":
                attrs["inverted"] = "true"
            def_hex = "#1A2440" if mtype_u == "TONE" else "#FFF8D8"
            def_a = 0.45 if mtype_u == "TONE" else 0.55
            hex_c, alpha = _parse_harmony_color(attrs_el, def_hex, def_a)
            extra_params.append(("color", hex_c))
            if alpha is not None:
                attrs["opacity"] = f"{alpha:.6f}"
        elif mtype_u in ("COLOR_OVERRIDE", "COLOUR_OVERRIDE"):
            attrs["type"] = "effect"
            attrs["effect_type"] = "colour_override"
            attrs_el = el.find("attrs")
            rules = []
            if attrs_el is not None:
                for ov in attrs_el.findall(".//override"):
                    src_c = ov.get("from", "").strip()
                    dst_c = ov.get("to", "").strip()
                    if src_c and dst_c:
                        rules.append(f"{src_c}:{dst_c}")
            if rules:
                extra_params.append(("overrides", ";".join(rules)))
        elif mtype_u == "APPLY_PEG_TRANSFORMATION":
            attrs["type"] = "apply_peg"
        elif mtype_u == "DISPLAY":
            attrs["type"] = "display"
            display_ids.append(full_name)
        elif mtype_u == "WRITE":
            attrs["type"] = "write"
            extra_params.append(("filename_prefix", mod["name"] + "_"))
        elif mtype_u in ("MULTILAYERWRITE", "MULTI_LAYER_WRITE"):
            attrs["type"] = "multi_layer_write"
            extra_params.append(("filename_prefix", mod["name"] + "_"))
        elif mtype_u in ("SCALEOUTPUT", "SCALE_OUTPUT"):
            attrs["type"] = "scale_output"
        else:
            continue

        if group_path:
            attrs["group"] = group_path
        if not enabled:
            attrs["enabled"] = "false"
        attrs["x"] = f"{x:g}"
        attrs["y"] = f"{y:g}"

        if (effect_layers is not None and attrs["type"] == "effect"
                and attrs["effect_type"] not in ("visibility", "colour_selector")):
            # The layer holds the animation. The values in the graph are for older versions.
            desc = full_name
            while desc in layer_names:
                desc += "_FX"
            layer_names.add(desc)
            attrs["layer"] = desc
            effect_layers.append((desc, _effect_layer_params(
                scene, attrs, dict(extra_params), animated, el.find("attrs"), curve_cols)))

        node_el = xml.SubElement(graph_el, "node", attrs)
        for k, v in extra_params:
            xml.SubElement(node_el, "param", {"key": k, "value": v})
        graph_node_ids.add(full_name)

    def _resolve_image_sources(src_id, visited=None):
        visited = set() if visited is None else visited
        if src_id in visited or src_id not in modules:
            return []
        visited.add(src_id)
        stype_u = modules[src_id]["type"].upper()
        if src_id in graph_node_ids and stype_u in _GRAPH_IMAGE_SOURCE_TYPES:
            return [src_id]
        if stype_u in ("PEG", "WRITE", "DISPLAY", "MULTIPORT_IN", "MULTIPORT_OUT"):
            return []
        # Bypass unsupported intermediate effects (e.g. Glow, Colour-Scale) so no limb is dropped.
        found = []
        for up_src, up_port in in_edges.get(src_id, ()):
            if up_port == 0:
                found.extend(_resolve_image_sources(up_src, visited.copy()))
        return found

    seen_links = set()

    # 1. Transform links (PEG/READ -> child PEG/READ, through the deformer of the child if it has one).
    for full_name, mod in modules.items():
        if full_name not in graph_node_ids or mod["type"].upper() not in ("PEG", "READ"):
            continue
        for child_id in find_transform_children(full_name):
            if child_id not in graph_node_ids or child_id == full_name:
                continue
            if child_id in switch_of:
                switch, kept, _ = switch_of[child_id]
                wires = [(full_name, switch, 0), (switch, child_id, 0)]
                for port, unit in sorted(kept.items()):
                    wires += unit_wires(full_name, unit, switch, port)
            elif child_id in deformer_of:
                wires = unit_wires(full_name, deformer_of[child_id], child_id, 0)
            else:
                wires = [(full_name, child_id, 0)]
            for src_id, dst_id, port in wires:
                key = (src_id, 0, dst_id, port, "transform")
                if key not in seen_links:
                    seen_links.add(key)
                    xml.SubElement(graph_el, "link", {
                        "from": src_id, "from_port": "0",
                        "to": dst_id, "to_port": str(port), "kind": "transform",
                    })

    # 2. Image links (READ/Composite/Cutter/Auto-Patch/ArtLayer/Effect/ApplyPeg -> consumer ports).
    nodes_with_img_in = set()
    for out_name, in_name, inport in links:
        if in_name not in graph_node_ids:
            continue
        in_type_u = modules[in_name]["type"].upper()
        if in_type_u == "APPLY_PEG_TRANSFORMATION":
            # Harmony Apply-Peg-Transformation: inport 0 = Peg transform, inport 1 = Image
            if inport == 0 and out_name in graph_node_ids and modules[out_name]["type"].upper() in ("PEG", "READ"):
                key = (out_name, 0, in_name, 0, "transform")
                if key not in seen_links:
                    seen_links.add(key)
                    xml.SubElement(graph_el, "link", {
                        "from": out_name, "from_port": "0",
                        "to": in_name, "to_port": "0", "kind": "transform",
                    })
                continue
            target_port = 0
        else:
            if in_type_u not in _GRAPH_IMAGE_CONSUMER_TYPES:
                continue
            target_port = inport
        for src_id in _resolve_image_sources(out_name):
            if src_id == in_name:
                continue
            key = (src_id, 0, in_name, target_port, "image")
            if key not in seen_links:
                seen_links.add(key)
                nodes_with_img_in.add(in_name)
                xml.SubElement(graph_el, "link", {
                    "from": src_id, "from_port": "0",
                    "to": in_name, "to_port": str(target_port), "kind": "image",
                })

    # 3. Pick root output node (prefer root Display, else any wired Display, else the main Composite).
    output_id = ""
    if "Display" in display_ids and "Display" in nodes_with_img_in:
        output_id = "Display"
    else:
        for d in display_ids:
            if d in nodes_with_img_in:
                output_id = d
                break
    if not output_id:
        if "Composite" in composite_ids and "Composite" in nodes_with_img_in:
            output_id = "Composite"
        else:
            # Templates have no Display: the whole character is the composite fed by most nodes.
            sources = {}
            for src_id, _, dst_id, _, kind in seen_links:
                if kind == "image":
                    sources.setdefault(dst_id, set()).add(src_id)

            def count_upstream(node_id):
                found, pending = set(), [node_id]
                while pending:
                    new = sources.get(pending.pop(), set()) - found
                    found |= new
                    pending.extend(new)
                return len(found)

            output_id = max(reversed(composite_ids), key=count_upstream, default="")
            if output_id not in nodes_with_img_in:
                output_id = ""
    if not output_id:
        # Fallback for minimal scenes without Display/Composite: wire all READs into a synthetic Composite.
        read_ids = [k for k, m in modules.items() if k in graph_node_ids and m["type"].upper() == "READ"]
        if read_ids:
            output_id = "__Composite"
            xml.SubElement(graph_el, "node", {
                "id": output_id, "type": "composite", "name": "Composite",
                "mode": "passthrough", "x": "0", "y": "0",
            })
            for idx, rid in enumerate(read_ids):
                xml.SubElement(graph_el, "link", {
                    "from": rid, "from_port": "0",
                    "to": output_id, "to_port": str(idx), "kind": "image",
                })

    if output_id:
        graph_el.set("output", output_id)

    # 4. Preserve Harmony collapsed <group pos="x,y"> positions and <backdrop> panels.
    if group_positions:
        for gpath, (gx, gy) in group_positions.items():
            xml.SubElement(graph_el, "group_pos", {
                "path": gpath,
                "x": f"{gx:g}",
                "y": f"{gy:g}",
            })
    if backdrops:
        for bd in backdrops:
            attrs = {
                "color": bd.get("color", "#3C4654FF"),
                "x": f"{bd['x']:g}",
                "y": f"{bd['y']:g}",
                "w": f"{bd['w']:g}",
                "h": f"{bd['h']:g}",
            }
            if bd.get("group"):
                attrs["group"] = bd["group"]
            if bd.get("title"):
                attrs["title"] = bd["title"]
            if bd.get("description"):
                attrs["description"] = bd["description"]
            xml.SubElement(graph_el, "backdrop", attrs)

    raw_bytes = xml.serialize(graph_el)
    text = raw_bytes.decode("utf-8")
    if text.startswith("<?xml"):
        _, _, text = text.partition("\n")
    return text.strip()


def _resolve_xstage_path(path):
    """Accept either an `.xstage` file or a Harmony scene / `.tpl` template directory."""
    candidate = Path(path)
    if candidate.is_dir():
        scene_xstage = candidate / "scene.xstage"
        if scene_xstage.is_file():
            return scene_xstage
        matches = sorted(
            p for p in candidate.glob("*.xstage")
            if p.is_file() and not p.name.startswith("._")
        )
        if matches:
            return matches[0]
        raise ValueError(f"No .xstage file found inside Harmony folder: {candidate}")
    if not candidate.is_file():
        raise ValueError(f"Harmony scene file not found: {candidate}")
    return candidate


def import_harmony_scene(xstage_path, report_path=None, decoder=None):
    """Import a Toon Boom Harmony `.xstage` file (or `.tpl` folder) and return `(Scene, HarmonyImportReport)`."""
    xstage = _resolve_xstage_path(xstage_path)
    scene_dir = xstage.resolve().parent
    root = xml.parse(xstage.read_bytes())

    # 1. Read canvas resolution, FPS, metrics, vector model scale and frame count.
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
    aspect_x = float(metrics_el.get("unitAspectRatioX", "4")) if metrics_el is not None else 4.0
    aspect_y = float(metrics_el.get("unitAspectRatioY", "3")) if metrics_el is not None else 3.0
    unit_aspect = (aspect_x / aspect_y) if (aspect_x > 0 and aspect_y > 0) else (4.0 / 3.0)

    ppmu_el = root.find(".//options/pixelPerModelUnitForVectorLayers")
    pixel_per_model_unit = float(ppmu_el.get("val", "0.288")) if ppmu_el is not None else 0.288
    if pixel_per_model_unit <= 0:
        pixel_per_model_unit = 0.288

    scene_el = root.find(".//scenes/scene")
    if scene_el is None:
        raise ValueError(f"{xstage.name}: missing <scenes>/<scene> section")

    elements = _parse_elements(root)
    drawing_cols, curve_cols, path3d_cols, sound_cols = _parse_columns(scene_el)

    nbframes_raw = scene_el.get("nbframes")
    frames = int(nbframes_raw) if nbframes_raw and nbframes_raw.isdigit() and int(nbframes_raw) > 0 else 1
    for col in drawing_cols.values():
        if col["frame_map"]:
            frames = max(frames, max(col["frame_map"]) + 1)

    scene = Scene.new(width=width, height=height, fps=fps, frames=frames)
    left, top, right, bottom = scene.view_box
    unit_scale_y = (top - bottom) / harmony_y_units
    unit_scale_x = unit_scale_y * unit_aspect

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

    # Import audio tracks when present in `<scene_dir>/audio/`.
    audio_dir = scene_dir / "audio"
    for sound_info in sound_cols:
        audio_name = sound_info["audio_name"]
        audio_file = (audio_dir / audio_name) if audio_name else None
        if audio_file is not None and audio_file.is_file():
            snd_layer = scene.add_layer("sound", sound_info["name"])
            snd_layer.set("filename", audio_file.resolve().as_posix(), "string")
            if sound_info["start_frame"] > 0:
                snd_layer.set("delay", scene.seconds(sound_info["start_frame"]), "time")
            report.sounds_imported.append(f"{sound_info['name']} ({audio_file.name})")
        else:
            report.untranslated_nodes.append(("Audio", "SOUND_COLUMN", sound_info["name"]))

    # 3. Collect Node View network (<nodeslist> + <linkedlist>, resolving <group> multi-ports, positions & backdrops).
    rootgroup = scene_el.find("rootgroup")
    if rootgroup is not None:
        modules, links, group_positions, backdrops = _collect_network(rootgroup)
    else:
        modules, links, group_positions, backdrops = {}, [], {}, []

    # Build adjacency maps for transform hierarchy (passing through Deformers) and Composite order.
    out_edges = {}
    in_edges = {}
    for out_name, in_name, inport in links:
        if out_name in modules and in_name in modules:
            out_edges.setdefault(out_name, []).append((in_name, inport))
            in_edges.setdefault(in_name, []).append((out_name, inport))

    # Curve deformer chains that end in a drawing. The last Curve names the deformer.
    # A Transformation Switch picks the deformer by the drawing on show: when every drawing of the
    # element uses the same one, it deforms the drawing directly; otherwise the switch stays in
    # the graph with the port of each drawing, so a drawing swapped later still finds its deformer.
    deformer_chains = {}  # last Curve -> chain
    deformer_of = {}  # drawing -> unit
    switch_of = {}  # drawing -> (switch, {port: unit}, "drawing:port;...")
    composite_deformers = set()
    for name, mod in modules.items():
        found = _find_deformer_chains(name, modules, in_edges) if mod["type"] == "READ" else None
        if not found:
            continue
        switch, units, drawing_ports = found
        col_el = mod["element"].find("attrs/drawing/element")
        col_info = drawing_cols.get(col_el.get("col")) if col_el is not None else None
        el_info = elements.get((col_info or {}).get("element_id"))
        drawings = set((el_info or {}).get("drawings") or ()) | set((col_info or {}).get("drawings") or ())
        drawings |= set(((col_info or {}).get("frame_map") or {}).values())
        drawings.discard("")
        if el_info:
            # A drawing without a file (such as "0FF") shows nothing, so any deformer suits it.
            layer_el = col_el.find("layer") if col_el is not None else None
            art = (layer_el.get("val") or "") if layer_el is not None else ""
            drawings = {d for d in drawings if _find_drawing_asset(scene_dir, el_info, d, art) is not None}
        if switch is None:
            used = {1}
        else:
            used = {drawing_ports.get(d, 0) for d in drawings} or {0}
            used = {port if port in units else 0 for port in used}
        kept = {port: units[port] for port in used - {0}}
        for composite_name, chains in kept.values():
            for chain in chains:
                deformer_chains[chain[-1]] = chain
            if composite_name:
                composite_deformers.add(composite_name)
        if not kept:
            continue
        if len(used) == 1:
            deformer_of[name] = next(iter(kept.values()))
            continue
        mapping = ";".join(f"{d}:{drawing_ports[d]}" for d in sorted(drawings)
                           if drawing_ports.get(d) in kept)
        switch_of[name] = (switch, kept, mapping)
    imported_deformers = {name for chain in deformer_chains.values() for name in chain}
    imported_deformers |= composite_deformers | {switch for switch, _, _ in switch_of.values()}

    for mod in modules.values():
        mtype = mod["type"]
        if mtype.upper() == "DEFORMATIONCOMPOSITEMODULE" and not out_edges.get(mod["full_name"]):
            continue  # a Deformation Composite wired to nothing does nothing
        if mtype.upper() not in _STRUCTURAL_TYPES and mod["full_name"] not in imported_deformers:
            report.untranslated_nodes.append((_classify_untranslated(mtype), mtype, mod["full_name"]))

    def _find_transform_children(start_name):
        """Follow transform links from a PEG/READ, passing transparently through deformer chains."""
        found = []
        seen = {start_name}
        stack = [dst for dst, _ in out_edges.get(start_name, ())]
        while stack:
            cur = stack.pop(0)
            if cur in seen or cur not in modules:
                continue
            seen.add(cur)
            ctype = modules[cur]["type"]
            if ctype in ("PEG", "READ"):
                found.append(cur)
            elif _passes_transform(ctype):
                for nxt, _ in out_edges.get(cur, ()):
                    if nxt not in seen:
                        stack.append(nxt)
        return found

    children_of = {}
    parent_of = {}
    for name, mod in modules.items():
        if mod["type"] not in ("PEG", "READ"):
            continue
        for child in _find_transform_children(name):
            if child not in parent_of and child != name:
                children_of.setdefault(name, []).append(child)
                parent_of[child] = name

    # Assign unique, human-readable layer descriptions for every PEG and READ module.
    short_name_counts = {}
    for full_name, mod in modules.items():
        if mod["type"] in ("PEG", "READ") or full_name in deformer_chains:
            short_name_counts[mod["name"]] = short_name_counts.get(mod["name"], 0) + 1
    layer_desc_by_id = {
        full_name: (mod["name"] if short_name_counts.get(mod["name"], 0) == 1 else full_name)
        for full_name, mod in modules.items()
        if mod["type"] in ("PEG", "READ") or full_name in deformer_chains
    }

    # Harmony Composite XML: inport=0 is BACKMOST (rightmost in Harmony UI), higher inport is FRONTMOST.
    def composite_order_key(node_name, visited=None):
        """Return a tuple representing back-to-front Composite port path (smaller tuple = further back)."""
        visited = set() if visited is None else visited
        if node_name in visited or node_name not in modules:
            return None
        visited.add(node_name)
        best = None

        for dst, inport in out_edges.get(node_name, ()):
            dst_mod = modules.get(dst)
            if not dst_mod:
                continue
            dtype = dst_mod["type"]
            if dtype == "COMPOSITE":
                parent_key = composite_order_key(dst, visited.copy())
                key = (parent_key + (inport,)) if parent_key is not None else (inport,)
                if best is None or key < best:
                    best = key
            elif dtype.upper() in _COMPOSITE_PASSTHROUGH_TYPES or dtype.upper() in _ART_EXTRACTOR_TAG or dtype.upper() == "AUTOPATCHMODULE":
                if dtype == "CUTTER" and inport != 0:
                    continue
                key = composite_order_key(dst, visited.copy())
                if key is not None and (best is None or key < best):
                    best = key

        for child in children_of.get(node_name, ()):
            ckey = composite_order_key(child, visited.copy())
            if ckey is not None and (best is None or ckey < best):
                best = ckey
        return best

    # Precompute static Harmony Z per module (+Z = closer to camera = front) for Timeline panel ordering.
    node_local_z = {
        name: _static_z_for_module(mod["element"], curve_cols, path3d_cols)
        for name, mod in modules.items()
        if mod["type"] in ("PEG", "READ")
    }

    def subtree_max_z(node_name, acc_z=0.0, visited=None):
        visited = set() if visited is None else visited
        if node_name in visited:
            return acc_z
        visited.add(node_name)
        cur_z = acc_z + node_local_z.get(node_name, 0.0)
        best_z = cur_z
        for child in children_of.get(node_name, ()):
            best_z = max(best_z, subtree_max_z(child, cur_z, visited))
        return best_z

    def sort_back_to_front(names, parent_z=0.0):
        def sort_key(n):
            z = round(subtree_max_z(n, parent_z), 6)
            port_path = composite_order_key(n)
            return (z, port_path if port_path is not None else (-1,), n.lower())
        return sorted(names, key=sort_key)

    used_drawing_cols = set()
    has_graph_nodes = any(m["type"] in ("PEG", "READ") for m in modules.values())
    if has_graph_nodes:
        effect_layers = []
        graph_xml = _build_lullaby_graph_xml(
            modules, links, in_edges, out_edges, layer_desc_by_id,
            _find_transform_children, unit_scale_y,
            group_positions=group_positions,
            backdrops=backdrops,
            deformer_of=deformer_of,
            scene=scene, curve_cols=curve_cols, effect_layers=effect_layers,
            switch_of=switch_of, palette_result=palette_result,
            composite_deformers=composite_deformers,
        )
        root_target_canvas = scene.add_node_graph("Node Graph", graph_xml).canvas
        for desc, params in effect_layers:
            layer = root_target_canvas.add_layer("lullaby_node_params", desc)
            for param, value in params.items():
                layer.set(param, value)
    else:
        root_target_canvas = scene

    def build_node(parent_canvas, node_name, visited, parent_z=0.0):
        if node_name in visited:
            return
        visited.add(node_name)
        mod = modules[node_name]
        mtype = mod["type"]
        cur_z = parent_z + node_local_z.get(node_name, 0.0)
        kids = sort_back_to_front(children_of.get(node_name, []), parent_z=cur_z)
        layer_desc = layer_desc_by_id.get(node_name, mod["name"])

        if mtype == "PEG":
            group = parent_canvas.add_group(layer_desc)
            _apply_module_transform(scene, group, mod["element"], curve_cols, path3d_cols, unit_scale_x, unit_scale_y)
            report.pegs_imported.append(mod["full_name"])
            for kid in kids:
                build_node(group.canvas, kid, visited, parent_z=cur_z)
        elif mtype == "READ":
            col_el = mod["element"].find("attrs/drawing/element")
            col_name = col_el.get("col") if col_el is not None else None
            layer_el = col_el.find("layer") if col_el is not None else None
            col_info = drawing_cols.get(col_name) if col_name else None
            if col_name and col_info is not None:
                used_drawing_cols.add(col_name)

            first_active = ""
            if col_info and col_info["frame_map"]:
                first_active = col_info["frame_map"].get(0, "")
            elif col_info and col_info["drawings"]:
                first_active = col_info["drawings"][0]

            switch = parent_canvas.add_switch(layer_desc, first_active)
            _apply_module_transform(scene, switch, mod["element"], curve_cols, path3d_cols, unit_scale_x, unit_scale_y)
            _populate_switch_drawings(
                scene, switch, col_info, elements, scene_dir, palette_result,
                unit_scale_y, pixel_per_model_unit, None, tvg_decoder, report,
                group_art_layers=True,
                drawing_layer=(layer_el.get("val") or "") if layer_el is not None else "",
            )
            if col_info and col_info["frame_map"]:
                wps = _exposures_to_waypoints(scene, col_info["frame_map"], frames)
                if wps:
                    switch.param("layer_name").set_waypoints(wps)
            report.columns_imported.append(mod["name"])

            units = [deformer_of[node_name]] if node_name in deformer_of else [
                unit for _, unit in sorted(switch_of[node_name][1].items())] if node_name in switch_of else []
            deformers = [chain[-1] for _, chains in units for chain in chains]
            for deformer in deformers:
                if deformer in visited:
                    continue
                visited.add(deformer)
                layer = parent_canvas.add_layer("lullaby_curve_deform", layer_desc_by_id[deformer])
                for param, resting in (("rest_bline", True), ("deform_bline", False)):
                    layer.set(param, _deformer_spline(
                        scene, deformer_chains[deformer], modules, curve_cols,
                        unit_scale_x, unit_scale_y, resting))
                report.deformers_imported.append(modules[deformer]["full_name"])

            if kids:
                # Keep child transform nodes visible in the Layers panel without double-applying READ's transform.
                kids_grp = parent_canvas.add_group(f"{layer_desc}_Children")
                for kid in kids:
                    build_node(kids_grp.canvas, kid, visited, parent_z=cur_z)

    root_nodes = [
        name for name, mod in modules.items()
        if mod["type"] in ("PEG", "READ") and name not in parent_of
    ]
    visited = set()
    for node_name in sort_back_to_front(root_nodes):
        build_node(root_target_canvas, node_name, visited)

    # Also import any drawing columns not attached to a READ module so no timing is lost.
    for col_name, col_info in drawing_cols.items():
        if col_name in used_drawing_cols:
            continue
        el_info = elements.get(col_info.get("element_id"))
        label = el_info["name"] if el_info else col_name
        first_active = col_info["frame_map"].get(0, "") if col_info["frame_map"] else ""
        switch = scene.add_switch(label, first_active)
        _populate_switch_drawings(
            scene, switch, col_info, elements, scene_dir, palette_result,
            unit_scale_y, pixel_per_model_unit, None, tvg_decoder, report,
        )
        if col_info["frame_map"]:
            wps = _exposures_to_waypoints(scene, col_info["frame_map"], frames)
            if wps:
                switch.param("layer_name").set_waypoints(wps)
        report.columns_imported.append(label)

    if report.placeholder_drawings and not tvg_decoder:
        report.notes.append(
            "Some drawings could not be decoded natively (non-OTVGfull or missing .tvg files) "
            "and were imported as empty named layers."
        )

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
