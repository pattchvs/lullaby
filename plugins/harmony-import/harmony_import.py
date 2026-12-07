#!/usr/bin/env python3
"""Import a Toon Boom Harmony (.xstage or .tpl) scene folder into Lullaby (.sif)."""
from dataclasses import dataclass, field
from pathlib import Path
import sys
import tempfile

sys.dont_write_bytecode = True  # the installed folder must not change
PLUGIN_DIR = Path(__file__).resolve().parent
sys.path.insert(0, str(PLUGIN_DIR.parent / "lib"))
sys.path.insert(0, str(PLUGIN_DIR))

from harmony_palette import import_harmony_palettes  # noqa: E402
from harmony_tvg import decode_tvg_into_canvas, find_tvg_decoder  # noqa: E402
from lullaby_sif import Cancelled, Context, PluginError, Scene, Waypoint, composite, nodes, tr, xml  # noqa: E402

_STRUCTURAL_TYPES = frozenset({
    "PEG", "READ", "COMPOSITE", "DISPLAY", "WRITE", "GROUP", "MULTIPORT_IN", "MULTIPORT_OUT",
})
_TRANSFORM_PASSTHROUGH_TYPES = frozenset({
    "OFFSETMODULE", "CURVEMODULE", "BONEMODULE", "KINEMATICOUTPUTMODULE",
    "TRANSFORMATIONSWITCH", "WEIGHTEDDEFORM", "DEFORMATIONCOMPOSITE",
    "DEFORMATIONUNIFORMSCALE", "DEFORMATIONWAVE", "DEFORMATIONFOLD", "DEFORMATIONROOT",
    "DEFORMATIONSCALE", "DEFORMATIONSWITCH",
})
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
_BLEND_ONTO = 13  # Synfig Color::BLEND_ONTO: clips layer to alpha of siblings below inside the same Group.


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


def _collect_network(group_el, prefix=""):
    """Collect modules and links recursively, resolving nested <group> MULTIPORT_IN/OUT wiring."""
    modules = {}
    groups = {}  # group_full_name -> {"mp_in": full_name|None, "mp_out": full_name|None}
    raw_links = []

    def walk(el, pfx):
        mp_in = None
        mp_out = None
        nodeslist = el.find("nodeslist")
        if nodeslist is not None:
            for child in xml.elements(nodeslist):
                if child.tag == "module":
                    name = child.get("name", "")
                    mtype = child.get("type", "")
                    full = f"{pfx}{name}" if pfx else name
                    modules[full] = {"name": name, "full_name": full, "type": mtype, "element": child}
                    if mtype == "MULTIPORT_IN":
                        mp_in = full
                    elif mtype == "MULTIPORT_OUT":
                        mp_out = full
                elif child.tag == "group":
                    gname = child.get("name", "Group")
                    gfull = f"{pfx}{gname}" if pfx else gname
                    sub_in, sub_out = walk(child, f"{gfull}/")
                    groups[gfull] = {"mp_in": sub_in, "mp_out": sub_out}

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
                              unit_scale, pixel_per_model_unit, art_layers, decoder, report):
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
                asset,
                dwg_group.canvas,
                palette_result,
                unit_scale,
                scene.view_box,
                decoder=decoder,
                canvas_height=scene.height,
                pixel_per_model_unit=pixel_per_model_unit,
                art_layers=art_layers,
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

    # 3. Collect Node View network (<nodeslist> + <linkedlist>, resolving <group> multi-ports).
    rootgroup = scene_el.find("rootgroup")
    modules, links = _collect_network(rootgroup) if rootgroup is not None else ({}, [])

    for mod in modules.values():
        mtype = mod["type"]
        if mtype not in _STRUCTURAL_TYPES:
            report.untranslated_nodes.append((_classify_untranslated(mtype), mtype, mod["full_name"]))

    # Build adjacency maps for transform hierarchy (passing through Deformers) and Composite order.
    out_edges = {}
    in_edges = {}
    for out_name, in_name, inport in links:
        if out_name in modules and in_name in modules:
            out_edges.setdefault(out_name, []).append((in_name, inport))
            in_edges.setdefault(in_name, []).append((out_name, inport))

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
            elif ctype.upper() in _TRANSFORM_PASSTHROUGH_TYPES:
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

    # Detect Harmony CUTTER (inverted=true) clipping where cut layers and their matte share a parent Group.
    # In Harmony CUTTER: inport 0 = image being cut, inport 1 = matte.
    def _collect_upstream_reads(node_name, visited=None):
        visited = set() if visited is None else visited
        if node_name in visited or node_name not in modules:
            return set()
        visited.add(node_name)
        mtype = modules[node_name]["type"]
        if mtype == "READ":
            return {node_name}
        if mtype == "COMPOSITE":
            reads = set()
            for src, _ in in_edges.get(node_name, ()):
                reads.update(_collect_upstream_reads(src, visited))
            return reads
        if mtype.upper() in ("AUTOPATCHMODULE", "OVERLAY", "UNDERLAY", "LINE_ART", "COLOR_ART"):
            reads = set()
            for src, _ in in_edges.get(node_name, ()):
                reads.update(_collect_upstream_reads(src, visited))
            return reads
        if mtype == "CUTTER":
            reads = set()
            for src, ip in in_edges.get(node_name, ()):
                if ip == 0:
                    reads.update(_collect_upstream_reads(src, visited))
            return reads
        return set()

    def _ancestors(node_name):
        chain = []
        cur = node_name
        seen = set()
        while cur and cur not in seen:
            seen.add(cur)
            chain.append(cur)
            cur = parent_of.get(cur)
        return chain

    def _subtree_reads(node_name, visited=None):
        visited = set() if visited is None else visited
        if node_name in visited or node_name not in modules:
            return set()
        visited.add(node_name)
        res = {node_name} if modules[node_name]["type"] == "READ" else set()
        for ch in children_of.get(node_name, ()):
            res.update(_subtree_reads(ch, visited))
        return res

    # Classify each READ's compositing role:
    # - direct_comp_reads: exits directly to a COMPOSITE (unclipped).
    # - routed_art_tags[read]: when a READ only reaches a COMPOSITE via OVERLAY/LINE_ART/COLOR_ART/UNDERLAY,
    #   restrict its visible art layers to those tags (e.g. eyebrow Overlay stays visible, cutter matte stays hidden).
    # - matte_only_reads: only feeds CUTTER port 1 (matte) and never reaches a COMPOSITE -> keep layer disabled.
    def _reaches_composite(node_name, visited=None):
        visited = set() if visited is None else visited
        if node_name in visited or node_name not in modules:
            return False
        visited.add(node_name)
        mtype = modules[node_name]["type"]
        if mtype == "COMPOSITE":
            return True
        for dst, ip in out_edges.get(node_name, ()):
            if dst not in modules:
                continue
            dt = modules[dst]["type"]
            if dt == "CUTTER" and ip != 0:
                continue
            if dt == "COMPOSITE" or dt.upper() in _COMPOSITE_PASSTHROUGH_TYPES or dt.upper() in _ART_EXTRACTOR_TAG or dt.upper() == "AUTOPATCHMODULE":
                if _reaches_composite(dst, visited):
                    return True
        return False

    direct_comp_reads = set()
    routed_art_tags = {}
    matte_only_reads = set()
    for name, mod in modules.items():
        if mod["type"] != "READ":
            continue
        outs = out_edges.get(name, ())
        has_direct_comp = False
        has_full_comp_path = False
        extracted_tags = set()
        feeds_matte = False
        for dst, ip in outs:
            if dst not in modules:
                continue
            dt = modules[dst]["type"]
            dt_u = dt.upper()
            if dt == "COMPOSITE":
                has_direct_comp = True
                has_full_comp_path = True
            elif dt == "CUTTER" and ip == 1:
                feeds_matte = True
            elif dt_u in _COMPOSITE_PASSTHROUGH_TYPES:
                if _reaches_composite(dst):
                    has_full_comp_path = True
            elif dt_u in _ART_EXTRACTOR_TAG:
                if _reaches_composite(dst):
                    extracted_tags.add(_ART_EXTRACTOR_TAG[dt_u])
            elif dt_u == "AUTOPATCHMODULE":
                if _reaches_composite(dst):
                    extracted_tags.add(b"tCAA")
        if has_direct_comp:
            direct_comp_reads.add(name)
        if not has_full_comp_path:
            if extracted_tags:
                routed_art_tags[name] = extracted_tags
            elif feeds_matte:
                matte_only_reads.add(name)

    # Harmony Composite XML: inport=0 is BACKMOST (rightmost in Harmony UI), higher inport is FRONTMOST.
    def composite_order_key(node_name, visited=None):
        """Return a tuple representing back-to-front Composite port path (smaller tuple = further back)."""
        visited = set() if visited is None else visited
        if node_name in visited or node_name not in modules:
            return None
        visited.add(node_name)
        best = None

        # Prefer direct Composite / pass-through compositing exits (ignoring CUTTER matte port 1).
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
            elif dtype.upper() in _COMPOSITE_PASSTHROUGH_TYPES:
                if dtype == "CUTTER" and inport != 0:
                    continue
                key = composite_order_key(dst, visited.copy())
                if key is not None and (best is None or key < best):
                    best = key

        # If a READ only exits through an art-layer extractor (e.g. sobrancelha -> Overlay-Layer_5),
        # follow that extractor so it still sorts accurately in Composite order.
        if best is None and node_name in routed_art_tags:
            for dst, _ in out_edges.get(node_name, ()):
                dst_mod = modules.get(dst)
                if dst_mod and (dst_mod["type"].upper() in _ART_EXTRACTOR_TAG or dst_mod["type"].upper() == "AUTOPATCHMODULE"):
                    key = composite_order_key(dst, visited.copy())
                    if key is not None and (best is None or key < best):
                        best = key

        for child in children_of.get(node_name, ()):
            ckey = composite_order_key(child, visited.copy())
            if ckey is not None and (best is None or ckey < best):
                best = ckey
        return best

    # Precompute static Harmony Z per module (+Z = closer to camera = front).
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

    # Synfig renders earlier XML layers in the back and later layers in front.
    # Harmony sorts by Z ascending (+Z = closer to camera), breaking ties by Composite port
    # ascending (inport 0 = backmost, higher inport = closer to front).
    def sort_back_to_front(names, parent_z=0.0):
        def sort_key(n):
            z = round(subtree_max_z(n, parent_z), 6)
            port_path = composite_order_key(n)
            return (z, port_path if port_path is not None else (-1,), n.lower())
        return sorted(names, key=sort_key)

    blend_onto_nodes = set()
    for name, mod in modules.items():
        if mod["type"] != "CUTTER":
            continue
        inv_el = mod["element"].find("attrs/inverted")
        if inv_el is None or inv_el.get("val", "false").lower() != "true":
            continue
        cut_srcs = [src for src, ip in in_edges.get(name, ()) if ip == 0]
        matte_srcs = [src for src, ip in in_edges.get(name, ()) if ip == 1]
        cut_reads = set()
        for s in cut_srcs:
            cut_reads.update(_collect_upstream_reads(s))
        # A READ that also connects directly to a COMPOSITE unclipped (e.g. tronco) is never clipped as a whole.
        cut_reads -= direct_comp_reads
        matte_reads = set()
        for s in matte_srcs:
            matte_reads.update(_collect_upstream_reads(s))
        if not cut_reads or not matte_reads:
            continue
        # Only mark direct_child as BLEND_ONTO when EVERY READ inside direct_child is cut by this
        # cutter AND the matte sits BEFORE direct_child inside the same parent Group.
        for cr in cut_reads:
            cr_anc = _ancestors(cr)
            for mr in matte_reads:
                if mr == cr:
                    continue
                mr_anc = _ancestors(mr)
                mr_anc_set = set(mr_anc)
                for idx in range(1, len(cr_anc)):
                    anc = cr_anc[idx]
                    if anc in mr_anc_set:
                        direct_child = cr_anc[idx - 1]
                        mr_idx = mr_anc.index(anc)
                        matte_child = mr_anc[mr_idx - 1] if mr_idx > 0 else None
                        if direct_child not in mr_anc_set and matte_child and matte_child != direct_child:
                            sub_reads = _subtree_reads(direct_child)
                            if sub_reads and sub_reads.issubset(cut_reads):
                                ordered = sort_back_to_front(children_of.get(anc, []))
                                if matte_child in ordered and direct_child in ordered:
                                    if ordered.index(matte_child) < ordered.index(direct_child):
                                        blend_onto_nodes.add(direct_child)
                        break

    used_drawing_cols = set()

    def build_node(parent_canvas, node_name, visited, parent_z=0.0):
        if node_name in visited:
            return
        visited.add(node_name)
        mod = modules[node_name]
        mtype = mod["type"]
        cur_z = parent_z + node_local_z.get(node_name, 0.0)
        kids = sort_back_to_front(children_of.get(node_name, []), parent_z=cur_z)
        clip_onto = node_name in blend_onto_nodes

        if mtype == "PEG":
            group = parent_canvas.add_group(mod["name"])
            if clip_onto:
                group.set("blend_method", _BLEND_ONTO, "integer")
            _apply_module_transform(scene, group, mod["element"], curve_cols, path3d_cols, unit_scale_x, unit_scale_y)
            report.pegs_imported.append(mod["full_name"])
            for kid in kids:
                build_node(group.canvas, kid, visited, parent_z=cur_z)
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
                if clip_onto:
                    wrapper.set("blend_method", _BLEND_ONTO, "integer")
                _apply_module_transform(scene, wrapper, mod["element"], curve_cols, path3d_cols, unit_scale_x, unit_scale_y)
                target_canvas = wrapper.canvas

            first_active = ""
            if col_info and col_info["frame_map"]:
                first_active = col_info["frame_map"].get(0, "")
            elif col_info and col_info["drawings"]:
                first_active = col_info["drawings"][0]

            switch = target_canvas.add_switch(mod["name"], first_active)
            if not kids:
                if clip_onto:
                    switch.set("blend_method", _BLEND_ONTO, "integer")
                _apply_module_transform(scene, switch, mod["element"], curve_cols, path3d_cols, unit_scale_x, unit_scale_y)
            if node_name in matte_only_reads:
                switch.active = False
            art_mask = _read_art_layers_mask(mod["element"])
            if node_name in routed_art_tags:
                allowed = routed_art_tags[node_name]
                base_mask = art_mask or {t: True for t in (b"tUAA", b"tCAA", b"tLAA", b"tOAA")}
                art_mask = {t: (base_mask.get(t, True) and t in allowed) for t in (b"tUAA", b"tCAA", b"tLAA", b"tOAA")}
            _populate_switch_drawings(
                scene, switch, col_info, elements, scene_dir, palette_result,
                unit_scale_y, pixel_per_model_unit, art_mask, tvg_decoder, report,
            )
            if col_info and col_info["frame_map"]:
                wps = _exposures_to_waypoints(scene, col_info["frame_map"], frames)
                if wps:
                    switch.param("layer_name").set_waypoints(wps)
            report.columns_imported.append(mod["name"])

            for kid in kids:
                build_node(target_canvas, kid, visited, parent_z=cur_z)

    root_nodes = [
        name for name, mod in modules.items()
        if mod["type"] in ("PEG", "READ") and name not in parent_of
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
