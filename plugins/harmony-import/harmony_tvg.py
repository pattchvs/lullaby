"""Optional Toon Boom .tvg drawing decoder (cpsdqs/tvg or compatible JSON/SVG CLI)."""
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

from harmony_palette import match_palette_color
from lullaby_sif import Ref, nodes, xml

_HEX_COLOR_RE = re.compile(r"^#([0-9a-fA-F]{3}|[0-9a-fA-F]{6}|[0-9a-fA-F]{8})$")
_RGB_COLOR_RE = re.compile(
    r"^rgba?\(\s*([0-9.]+)\s*,\s*([0-9.]+)\s*,\s*([0-9.]+)(?:\s*,\s*([0-9.]+))?\s*\)$",
    re.IGNORECASE,
)
_SVG_TOKEN_RE = re.compile(r"[MmLlHhVvCcQqZz]|[-+]?(?:\d+\.?\d*|\.\d+)(?:[eE][-+]?\d+)?")
_NAMED_COLORS = {
    "black": (0.0, 0.0, 0.0, 1.0),
    "white": (1.0, 1.0, 1.0, 1.0),
    "red": (1.0, 0.0, 0.0, 1.0),
    "green": (0.0, 0.501961, 0.0, 1.0),
    "blue": (0.0, 0.0, 1.0, 1.0),
    "yellow": (1.0, 1.0, 0.0, 1.0),
    "cyan": (0.0, 1.0, 1.0, 1.0),
    "magenta": (1.0, 0.0, 1.0, 1.0),
    "gray": (0.501961, 0.501961, 0.501961, 1.0),
    "grey": (0.501961, 0.501961, 0.501961, 1.0),
}


def find_tvg_decoder(env=None):
    """Find the optional cpsdqs/tvg (or compatible) CLI executable, or return None."""
    env = os.environ if env is None else env
    configured = env.get("LULLABY_TVG_DECODER", "").strip()
    if configured:
        candidate = Path(configured)
        return str(candidate) if candidate.is_file() else None

    names = ("tvg.exe", "tvg-cli.exe", "tvg2svg.exe") if sys.platform == "win32" else (
        "tvg", "tvg-cli", "tvg2svg")
    for name in names:
        found = shutil.which(name)
        if found:
            return found

    home = Path(env.get("HOME") or Path.home())
    for folder in (home / ".cargo/bin", Path("/usr/local/bin")):
        for name in names:
            candidate = folder / name
            if candidate.is_file():
                return str(candidate)
    return None


def _parse_color_value(raw):
    if raw is None:
        return None
    if isinstance(raw, (list, tuple)) and len(raw) in (3, 4):
        vals = [float(v) for v in raw]
        if any(v > 1.0 for v in vals[:3]):
            r, g, b = vals[0] / 255.0, vals[1] / 255.0, vals[2] / 255.0
            a = vals[3] / 255.0 if len(vals) == 4 and vals[3] > 1.0 else (vals[3] if len(vals) == 4 else 1.0)
            return (r, g, b, a)
        return (vals[0], vals[1], vals[2], vals[3] if len(vals) == 4 else 1.0)
    if isinstance(raw, dict):
        r = float(raw.get("r", 0.0))
        g = float(raw.get("g", 0.0))
        b = float(raw.get("b", 0.0))
        a = float(raw.get("a", 255.0 if max(r, g, b) > 1.0 else 1.0))
        return _parse_color_value((r, g, b, a))
    text = str(raw).strip().lower()
    if not text or text == "none" or text == "transparent":
        return None
    if text in _NAMED_COLORS:
        return _NAMED_COLORS[text]
    m_hex = _HEX_COLOR_RE.match(text)
    if m_hex:
        h = m_hex.group(1)
        if len(h) == 3:
            r, g, b = (int(c * 2, 16) / 255.0 for c in h)
            return (r, g, b, 1.0)
        r = int(h[0:2], 16) / 255.0
        g = int(h[2:4], 16) / 255.0
        b = int(h[4:6], 16) / 255.0
        a = int(h[6:8], 16) / 255.0 if len(h) == 8 else 1.0
        return (r, g, b, a)
    m_rgb = _RGB_COLOR_RE.match(text)
    if m_rgb:
        r, g, b = float(m_rgb.group(1)) / 255.0, float(m_rgb.group(2)) / 255.0, float(m_rgb.group(3)) / 255.0
        a = float(m_rgb.group(4)) if m_rgb.group(4) is not None else 1.0
        return (r, g, b, a)
    return None


def _make_bline_element(points, loop=True):
    """Build a Synfig <bline type='bline_point'> XML element from normalized vertices.

    Each item in `points` is (vertex_xy, t1_xy, t2_xy_or_None).
    """
    bline = xml.Element("bline", {"type": "bline_point", "loop": "true" if loop else "false"})
    for vertex, t1, t2 in points:
        entry = xml.SubElement(bline, "entry")
        bp = xml.SubElement(entry, "bline_point")
        xml.SubElement(bp, "vertex").append(nodes.constant(vertex, "vector"))
        xml.SubElement(bp, "t1").append(nodes.constant(t1, "vector"))
        if t2 is not None and t2 != t1:
            xml.SubElement(bp, "t2").append(nodes.constant(t2, "vector"))
        xml.SubElement(bp, "width").append(nodes.constant(1.0, "real"))
        xml.SubElement(bp, "origin").append(nodes.constant(0.5, "real"))
    return bline


def _make_wplist_element(width_points):
    """Build a Synfig <wplist type='width_point'> XML element from [(pos_0_1, rel_width), ...]."""
    wplist = xml.Element("wplist", {"type": "width_point", "loop": "false"})
    for pos, width in width_points:
        entry = xml.SubElement(wplist, "entry")
        comp = xml.SubElement(entry, "composite", {"type": "width_point"})
        xml.SubElement(comp, "position").append(nodes.constant(max(0.0, min(1.0, float(pos))), "real"))
        xml.SubElement(comp, "width").append(nodes.constant(max(0.0, float(width)), "real"))
        xml.SubElement(comp, "side_before").append(nodes.constant(0, "integer"))
        xml.SubElement(comp, "side_after").append(nodes.constant(0, "integer"))
        lb = nodes.constant(0.0, "real")
        lb.set("static", "true")
        ub = nodes.constant(1.0, "real")
        ub.set("static", "true")
        xml.SubElement(comp, "lower_bound").append(lb)
        xml.SubElement(comp, "upper_bound").append(ub)
    return wplist


def _set_layer_color(layer, color_value):
    if isinstance(color_value, Ref):
        layer.set("color", color_value)
    else:
        layer.set("color", color_value, "color")


def _add_region(canvas, name, color_value, points, loop=True):
    if len(points) < 2:
        return None
    layer = canvas.add_layer("region", name)
    _set_layer_color(layer, color_value)
    param = xml.SubElement(layer.element, "param", {"name": "bline"})
    param.append(_make_bline_element(points, loop=loop))
    return layer


def _add_advanced_outline(canvas, name, color_value, points, base_width, loop=False, width_points=None):
    if len(points) < 2:
        return None
    layer = canvas.add_layer("advanced_outline", name)
    _set_layer_color(layer, color_value)
    layer.set("width", max(1e-4, float(base_width)), "real")
    bline_param = xml.SubElement(layer.element, "param", {"name": "bline"})
    bline_param.append(_make_bline_element(points, loop=loop))
    if width_points:
        wp_param = xml.SubElement(layer.element, "param", {"name": "wplist"})
        wp_param.append(_make_wplist_element(width_points))
    return layer


def _normalize_json_points(raw_points, scale, y_flip=1.0):
    """Convert JSON point list (plain [x,y] or dict with x/y/in/out) to [(v, t1, t2), ...]."""
    out = []
    for item in raw_points or []:
        if isinstance(item, (list, tuple)) and len(item) >= 2:
            vx, vy = float(item[0]) * scale, float(item[1]) * scale * y_flip
            out.append(((vx, vy), (0.0, 0.0), None))
        elif isinstance(item, dict):
            vx = float(item.get("x", 0.0)) * scale
            vy = float(item.get("y", 0.0)) * scale * y_flip
            h_in = item.get("in") or item.get("t1")
            h_out = item.get("out") or item.get("t2")
            t1 = (float(h_in[0]) * scale, float(h_in[1]) * scale * y_flip) if h_in else (0.0, 0.0)
            t2 = (float(h_out[0]) * scale, float(h_out[1]) * scale * y_flip) if h_out else None
            out.append(((vx, vy), t1, t2))
    return out


def _normalize_width_points(raw_widths, base_width):
    if not raw_widths:
        return [(0.0, 1.0), (1.0, 1.0)]
    if isinstance(raw_widths[0], dict):
        result = []
        for item in raw_widths:
            pos = float(item.get("position", item.get("t", 0.0)))
            w = float(item.get("width", item.get("w", 1.0)))
            result.append((pos, w / base_width if base_width > 0 and item.get("absolute") else w))
        return result
    n = len(raw_widths)
    if n == 1:
        val = float(raw_widths[0])
        return [(0.0, val), (1.0, val)]
    return [(i / (n - 1), float(w)) for i, w in enumerate(raw_widths)]


def _populate_from_json(canvas, payload, palette_result, unit_scale):
    """Create Region and Advanced Outline layers from decoded JSON TVG data."""
    created = 0
    y_flip = -1.0 if payload.get("y_down") else 1.0
    scale = float(payload.get("scale", unit_scale))

    fills = payload.get("fills") or payload.get("regions") or []
    for idx, fill in enumerate(fills, start=1):
        pts = _normalize_json_points(fill.get("points"), scale, y_flip=y_flip)
        color = match_palette_color(
            palette_result,
            color_id=fill.get("color_id") or fill.get("colorId"),
            color_name=fill.get("color_name") or fill.get("colorName"),
            rgba=_parse_color_value(fill.get("color") or fill.get("rgba")),
        )
        name = fill.get("name") or f"Fill_{idx}"
        if _add_region(canvas, name, color, pts, loop=bool(fill.get("closed", fill.get("loop", True)))):
            created += 1

    strokes = payload.get("strokes") or payload.get("lines") or []
    for idx, stroke in enumerate(strokes, start=1):
        pts = _normalize_json_points(stroke.get("points"), scale, y_flip=y_flip)
        color = match_palette_color(
            palette_result,
            color_id=stroke.get("color_id") or stroke.get("colorId"),
            color_name=stroke.get("color_name") or stroke.get("colorName"),
            rgba=_parse_color_value(stroke.get("color") or stroke.get("rgba")),
        )
        base_w = float(stroke.get("width", stroke.get("thickness", 0.04))) * scale
        raw_widths = stroke.get("widths") or stroke.get("thickness_profile") or stroke.get("wplist")
        wplist = _normalize_width_points(raw_widths, base_w) if raw_widths else [(0.0, 1.0), (1.0, 1.0)]
        name = stroke.get("name") or f"Stroke_{idx}"
        if _add_advanced_outline(
            canvas, name, color, pts, base_w,
            loop=bool(stroke.get("closed", stroke.get("loop", False))),
            width_points=wplist,
        ):
            created += 1

    return created


def _parse_svg_path_d(d_text, transform_pt):
    """Parse an SVG path `d` attribute into a list of (points, closed) subpaths."""
    tokens = _SVG_TOKEN_RE.findall(d_text or "")
    subpaths = []
    current = []
    closed = False
    cx = cy = 0.0
    sx = sy = 0.0
    cmd = None
    i = 0

    def finish():
        nonlocal current, closed
        if len(current) >= 2:
            subpaths.append((current, closed))
        current = []
        closed = False

    def add_point(x, y, t1=(0.0, 0.0)):
        vx, vy = transform_pt(x, y)
        current.append([(vx, vy), t1, None])

    while i < len(tokens):
        tok = tokens[i]
        if tok.isalpha():
            cmd = tok
            i += 1
            if cmd in ("Z", "z"):
                closed = True
                cx, cy = sx, sy
                finish()
                continue
        if cmd is None:
            break

        if cmd in ("M", "m"):
            finish()
            x, y = float(tokens[i]), float(tokens[i + 1])
            i += 2
            if cmd == "m":
                x, y = cx + x, cy + y
            cx, cy = sx, sy = x, y
            add_point(cx, cy)
            cmd = "L" if cmd == "M" else "l"
        elif cmd in ("L", "l"):
            x, y = float(tokens[i]), float(tokens[i + 1])
            i += 2
            if cmd == "l":
                x, y = cx + x, cy + y
            cx, cy = x, y
            add_point(cx, cy)
        elif cmd in ("H", "h"):
            x = float(tokens[i])
            i += 1
            cx = cx + x if cmd == "h" else x
            add_point(cx, cy)
        elif cmd in ("V", "v"):
            y = float(tokens[i])
            i += 1
            cy = cy + y if cmd == "v" else y
            add_point(cx, cy)
        elif cmd in ("C", "c"):
            x1, y1, x2, y2, x, y = (float(tokens[i + k]) for k in range(6))
            i += 6
            if cmd == "c":
                x1, y1 = cx + x1, cy + y1
                x2, y2 = cx + x2, cy + y2
                x, y = cx + x, cy + y
            p0 = transform_pt(cx, cy)
            c1 = transform_pt(x1, y1)
            c2 = transform_pt(x2, y2)
            p1 = transform_pt(x, y)
            if current:
                # Synfig Hermite tangent: t2 = 3 * (C1 - P0)
                current[-1][2] = (3.0 * (c1[0] - p0[0]), 3.0 * (c1[1] - p0[1]))
            # Synfig Hermite incoming tangent: t1 = 3 * (P1 - C2)
            t1_in = (3.0 * (p1[0] - c2[0]), 3.0 * (p1[1] - c2[1]))
            current.append([p1, t1_in, None])
            cx, cy = x, y
        elif cmd in ("Q", "q"):
            qx, qy, x, y = (float(tokens[i + k]) for k in range(4))
            i += 4
            if cmd == "q":
                qx, qy = cx + qx, cy + qy
                x, y = cx + x, cy + y
            # Elevate quadratic Bezier to cubic handles.
            c1x, c1y = cx + (2.0 / 3.0) * (qx - cx), cy + (2.0 / 3.0) * (qy - cy)
            c2x, c2y = x + (2.0 / 3.0) * (qx - x), y + (2.0 / 3.0) * (qy - y)
            p0 = transform_pt(cx, cy)
            c1 = transform_pt(c1x, c1y)
            c2 = transform_pt(c2x, c2y)
            p1 = transform_pt(x, y)
            if current:
                current[-1][2] = (3.0 * (c1[0] - p0[0]), 3.0 * (c1[1] - p0[1]))
            t1_in = (3.0 * (p1[0] - c2[0]), 3.0 * (p1[1] - c2[1]))
            current.append([p1, t1_in, None])
            cx, cy = x, y
        else:
            break

    finish()
    return [(tuple((v, t1, t2) for v, t1, t2 in pts), is_closed) for pts, is_closed in subpaths]


def _style_dict(element):
    props = {}
    style = element.get("style") or ""
    for chunk in style.split(";"):
        if ":" in chunk:
            k, v = chunk.split(":", 1)
            props[k.strip().lower()] = v.strip()
    for attr in ("fill", "stroke", "stroke-width", "opacity", "fill-opacity", "stroke-opacity"):
        if element.get(attr) is not None:
            props[attr] = element.get(attr).strip()
    return props


def _populate_from_svg(canvas, svg_text, palette_result, view_box):
    """Create Region and Advanced Outline layers from decoded SVG output."""
    root = xml.parse(svg_text.encode("utf-8"))
    left, top, right, bottom = view_box
    canvas_w = right - left
    canvas_h = top - bottom

    vb_text = root.get("viewBox") or root.get("viewbox")
    if vb_text:
        parts = [float(p) for p in re.split(r"[\s,]+", vb_text.strip()) if p]
        vx, vy, vw, vh = parts[:4]
    else:
        vx, vy = 0.0, 0.0
        vw = float(re.sub(r"[^0-9.+-]", "", root.get("width") or "1920") or 1920)
        vh = float(re.sub(r"[^0-9.+-]", "", root.get("height") or "1080") or 1080)

    scale = min(canvas_w / vw, canvas_h / vh) if vw > 0 and vh > 0 else 1.0
    cx_svg = vx + vw / 2.0
    cy_svg = vy + vh / 2.0

    def to_canvas(x, y):
        return ((x - cx_svg) * scale, -(y - cy_svg) * scale)

    created = 0
    for idx, node in enumerate(root.iter(), start=1):
        if not isinstance(node.tag, str):
            continue
        tag = node.tag.rsplit("}", 1)[-1].lower()
        subpaths = []
        if tag == "path":
            subpaths = _parse_svg_path_d(node.get("d", ""), to_canvas)
        elif tag in ("polygon", "polyline"):
            nums = [float(n) for n in re.findall(r"[-+]?(?:\d+\.?\d*|\.\d+)(?:[eE][-+]?\d+)?", node.get("points", ""))]
            pts = tuple((to_canvas(nums[k], nums[k + 1]), (0.0, 0.0), None) for k in range(0, len(nums) - 1, 2))
            if len(pts) >= 2:
                subpaths = [(pts, tag == "polygon")]
        elif tag == "rect":
            x, y = float(node.get("x", 0)), float(node.get("y", 0))
            w, h = float(node.get("width", 0)), float(node.get("height", 0))
            if w > 0 and h > 0:
                pts = tuple((to_canvas(px, py), (0.0, 0.0), None)
                            for px, py in ((x, y), (x + w, y), (x + w, y + h), (x, y + h)))
                subpaths = [(pts, True)]
        if not subpaths:
            continue

        props = _style_dict(node)
        fill_rgba = _parse_color_value(props.get("fill"))
        stroke_rgba = _parse_color_value(props.get("stroke"))
        color_id = node.get("data-color-id") or node.get("data-fill-color-id")
        stroke_color_id = node.get("data-stroke-color-id") or (color_id if fill_rgba is None else None)
        label = node.get("id") or f"{tag}_{idx}"

        if fill_rgba is not None:
            fill_col = match_palette_color(palette_result, color_id=color_id, rgba=fill_rgba)
            for sub_idx, (pts, _) in enumerate(subpaths, start=1):
                if _add_region(canvas, f"{label}_fill_{sub_idx}", fill_col, pts, loop=True):
                    created += 1

        if stroke_rgba is not None:
            stroke_col = match_palette_color(palette_result, color_id=stroke_color_id, rgba=stroke_rgba)
            sw_raw = float(re.sub(r"[^0-9.+-]", "", props.get("stroke-width", "2")) or 2.0)
            stroke_w = max(1e-4, sw_raw * scale)
            for sub_idx, (pts, is_closed) in enumerate(subpaths, start=1):
                if _add_advanced_outline(canvas, f"{label}_stroke_{sub_idx}", stroke_col, pts, stroke_w, loop=is_closed):
                    created += 1

    return created


def decode_tvg_into_canvas(tvg_path, canvas, palette_result, unit_scale, view_box, decoder=None):
    """Run the optional .tvg decoder and populate `canvas` with Region/Advanced Outline layers.

    Returns (layers_created, error_message_or_None).
    """
    exe = decoder or find_tvg_decoder()
    if not exe:
        return 0, "no .tvg decoder installed"

    result = subprocess.run(
        [exe, str(tvg_path)],
        capture_output=True,
        encoding="utf-8",
        errors="replace",
    )
    if result.returncode != 0:
        detail = (result.stderr or result.stdout or "").strip()
        return 0, f"decoder failed (exit {result.returncode}): {detail}"

    output = (result.stdout or "").strip()
    if not output:
        return 0, "decoder produced empty output"

    try:
        if output.startswith("{"):
            return _populate_from_json(canvas, json.loads(output), palette_result, unit_scale), None
        if "<svg" in output[:512].lower():
            return _populate_from_svg(canvas, output, palette_result, view_box), None
        return 0, "unrecognized decoder output (expected JSON or SVG)"
    except Exception as error:
        return 0, f"failed to parse decoded drawing: {error}"
