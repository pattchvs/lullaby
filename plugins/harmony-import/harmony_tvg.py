"""Toon Boom .tvg drawing decoder (native pure-Python OTVGfull + optional CLI fallback)."""
import json
import math
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import zlib

from harmony_palette import match_palette_color, normalize_color_id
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

# Harmony art layers in back-to-front drawing order.
_ART_LAYERS = (
    (b"tUAA", "Underlay"),
    (b"tCAA", "ColorArt"),
    (b"tLAA", "LineArt"),
    (b"tOAA", "Overlay"),
)
_BLEND_ALPHA_OVER = 19  # Synfig Color::BLEND_ALPHA_OVER: punches transparent holes inside a Group.


def find_tvg_decoder(env=None):
    """Find an optional external cpsdqs/tvg (or compatible) CLI executable, or return None."""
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


def _bline_point(parent, vertex, t1, t2):
    bp = xml.SubElement(parent, "bline_point")
    xml.SubElement(bp, "vertex").append(nodes.constant(vertex, "vector"))
    xml.SubElement(bp, "t1").append(nodes.constant(t1, "vector"))
    if t2 is not None and t2 != t1:
        xml.SubElement(bp, "t2").append(nodes.constant(t2, "vector"))
    xml.SubElement(bp, "width").append(nodes.constant(1.0, "real"))
    xml.SubElement(bp, "origin").append(nodes.constant(0.5, "real"))
    return bp


def _make_bline_element(points, loop=True, static=False):
    """Build a Synfig spline from normalized vertices: each item is (vertex_xy, t1_xy, t2_xy_or_None).

    A drawing is not animated point by point, so `static=True` writes a plain <list> of points
    instead of a <bline> of value nodes: a big rig opens in a third of the time and memory. A
    static list has no loop flag, so a closed one repeats its first point at the end, which
    draws the same. To move its points on the stage, convert the parameter to a Spline.
    """
    if static:
        lst = xml.Element("list")
        for vertex, t1, t2 in points:
            _bline_point(lst, vertex, t1, t2)
        if loop and points:
            _bline_point(lst, *points[0])
        return lst
    bline = xml.Element("bline", {"type": "bline_point", "loop": "true" if loop else "false"})
    for vertex, t1, t2 in points:
        _bline_point(xml.SubElement(bline, "entry"), vertex, t1, t2)
    return bline


def _make_wplist_element(width_points, static=False):
    """Build a Synfig width point list from [(pos_0_1, rel_width), ...]; see _make_bline_element."""
    clamp = lambda pos: max(0.0, min(1.0, float(pos)))
    if static:
        lst = xml.Element("list")
        for pos, width in width_points:
            wp = xml.SubElement(lst, "width_point")
            xml.SubElement(wp, "position").append(nodes.constant(clamp(pos), "real"))
            xml.SubElement(wp, "width").append(nodes.constant(max(0.0, float(width)), "real"))
            xml.SubElement(wp, "side_before").append(nodes.constant(0, "integer"))
            xml.SubElement(wp, "side_after").append(nodes.constant(0, "integer"))
        return lst
    wplist = xml.Element("wplist", {"type": "width_point", "loop": "false"})
    for pos, width in width_points:
        entry = xml.SubElement(wplist, "entry")
        comp = xml.SubElement(entry, "composite", {"type": "width_point"})
        xml.SubElement(comp, "position").append(nodes.constant(clamp(pos), "real"))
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


def _add_region(canvas, name, color_value, points, loop=True, blend_method=None):
    if len(points) < 2:
        return None
    layer = canvas.add_layer("region", name)
    _set_layer_color(layer, color_value)
    if blend_method is not None:
        layer.set("blend_method", int(blend_method), "integer")
    param = xml.SubElement(layer.element, "param", {"name": "bline"})
    param.append(_make_bline_element(points, loop=loop, static=True))
    return layer


def _add_advanced_outline(canvas, name, color_value, points, base_width, loop=False, width_points=None):
    if len(points) < 2:
        return None
    layer = canvas.add_layer("advanced_outline", name)
    _set_layer_color(layer, color_value)
    layer.set("width", max(1e-4, float(base_width)), "real")
    bline_param = xml.SubElement(layer.element, "param", {"name": "bline"})
    # A closed outline keeps its value nodes: a repeated point would draw a seam
    bline_param.append(_make_bline_element(points, loop=loop, static=not loop))
    if width_points:
        wp_param = xml.SubElement(layer.element, "param", {"name": "wplist"})
        wp_param.append(_make_wplist_element(width_points, static=True))
    return layer


# ---------------------------------------------------------------------------
# Native pure-Python OTVGfull (.tvg) binary decoder
# ---------------------------------------------------------------------------

def _chunk_body(data, tag_pos):
    """Where the contents of the chunk with its 4-byte tag at `tag_pos` start and end.

    The size is a 32-bit number. Since Harmony 25, a byte (1 or 3) comes first and says that the
    size has 8 or 16 bits; a 2 says there is no size (see below). In the older format that byte and the next three are the size itself,
    so `_Compact` payloads are marked when the file is opened.
    """
    pos = tag_pos + 4
    if not isinstance(data, _Compact):
        start, size = pos + 4, struct.unpack_from("<I", data, pos)[0]
    elif data[pos] == 1:
        start, size = pos + 2, data[pos + 1]
    elif data[pos] == 3:
        start, size = pos + 3, struct.unpack_from("<H", data, pos + 1)[0]
    elif data[pos] == 2:
        # No size at all, then one more byte: the end comes from the contents. A path says how
        # many points it has; a group of strokes runs to the next group.
        start, tag = pos + 2, bytes(data[tag_pos:tag_pos + 4])
        if tag == b"TGBP" and start + 4 <= len(data):
            npts = struct.unpack_from("<I", data, start)[0]
            size = 4 + (npts + 7) // 8 + 8 * npts
        elif tag == b"TGLY":
            following = data.find(b"TGLY", start)
            size = (len(data) if following < 0 else following) - start
        else:
            raise ValueError("broken chunk")
    else:
        # Not seen yet: the next size would be 32 bits.
        start, size = pos + 5, struct.unpack_from("<I", data, pos + 1)[0]
    if start + size > len(data):
        raise ValueError("broken chunk")
    return start, start + size


class _Compact(bytes):
    """Bytes of a drawing saved by Harmony 25 or newer. Slices keep the mark."""

    def __getitem__(self, key):
        value = super().__getitem__(key)
        return _Compact(value) if isinstance(key, slice) else value


def _parse_indexed_sections(data, pos):
    """Sections of a drawing saved by Harmony 25 or newer: an index, then 64-bit sizes."""
    count = struct.unpack_from("<I", data, pos + 8)[0]
    pos += 12 + 12 * count  # the index is not needed, the sections follow one another
    if data[pos:pos + 4] != b"UNCO":
        return None
    end = pos + 12 + struct.unpack_from("<Q", data, pos + 4)[0]
    if end > len(data):
        return None
    pos += 12
    sections = {}
    while pos + 16 <= end:
        tag, mode, size = struct.unpack_from("<4s4sQ", data, pos)
        payload = data[pos + 16:pos + 16 + size]
        if mode == b"ZLIB":
            payload = zlib.decompress(payload[8:])
        sections[tag] = _Compact(payload)
        pos += 16 + size
    return sections


def _parse_otvg_sections(data):
    """Parse an OTVGfull binary buffer into {4-byte section tag: raw bytes}."""
    if not data.startswith(b"OTVGfull"):
        return None
    endt = data.find(b"ENDT")
    if endt < 0 or endt + 16 > len(data):
        return None
    pos = endt + 8  # skip b"ENDT" + uint32(0)
    if data[pos:pos + 4] != b"UNCO":
        return None
    body_len = struct.unpack_from("<I", data, pos + 4)[0]
    if body_len == 0 and data[pos + 8:pos + 12] == b"TTOC":
        return _parse_indexed_sections(data, pos + 8)
    body = data[pos + 8:pos + 8 + body_len]
    sections = {}
    p = 0
    while p + 12 <= len(body):
        tag = body[p:p + 4]
        mode = body[p + 4:p + 8]
        sz = struct.unpack_from("<I", body, p + 8)[0]
        if p + 12 + sz > len(body):
            break
        if mode == b"UNCO":
            payload = body[p + 12:p + 12 + sz]
        elif mode == b"ZLIB" and sz >= 4:
            payload = zlib.decompress(body[p + 16:p + 12 + sz])
        else:
            payload = body[p + 12:p + 12 + sz]
        sections[tag] = payload
        p += 12 + sz
    return sections


def _parse_otvg_tpal(payload):
    """Extract embedded TPAL colors as {normalized_hex16_id: (name, rgba_0_1)}."""
    colors = {}
    if not payload:
        return colors
    q = 0
    while True:
        idx = payload.find(b"TCSC", q)
        if idx < 0 or idx + 12 > len(payload):
            break
        start, _end = _chunk_body(payload, idx)
        r, g, b, a = payload[start:start + 4]
        cid_idx = payload.find(b"TCID", start + 4)
        if cid_idx < 0 or cid_idx + 12 > len(payload):
            break
        start, _end = _chunk_body(payload, cid_idx)
        nchars = struct.unpack_from("<I", payload, start)[0]
        name_start = start + 4
        name_end = name_start + 2 * nchars
        if name_end + 8 > len(payload):
            break
        name = payload[name_start:name_end].decode("utf-16le", errors="replace").strip()
        cid_int = struct.unpack_from("<Q", payload, name_end)[0]
        cid = f"{cid_int:016x}"
        colors[cid] = (name, (r / 255.0, g / 255.0, b / 255.0, a / 255.0))
        q = name_end + 8
    return colors


def _parse_tgbp_segments(bp_bytes):
    """Parse a TGBP chunk into cubic Bezier segments [(p0, c1, c2, p1), ...]."""
    if len(bp_bytes) < 4:
        return []
    npts = struct.unpack_from("<I", bp_bytes, 0)[0]
    if npts < 2:
        return []
    mask_bytes_len = (npts + 7) // 8
    pts_offset = 4 + mask_bytes_len
    if pts_offset + 8 * npts > len(bp_bytes):
        return []
    mask_bytes = bp_bytes[4:pts_offset]
    pts = [struct.unpack_from("<ff", bp_bytes, pts_offset + 8 * k) for k in range(npts)]
    anchors = [k for k in range(npts) if (mask_bytes[k // 8] >> (k % 8)) & 1]
    if not anchors:
        anchors = list(range(npts))
    if anchors[0] != 0:
        anchors.insert(0, 0)
    if anchors[-1] != npts - 1:
        anchors.append(npts - 1)

    segments = []
    for a_idx, b_idx in zip(anchors, anchors[1:]):
        p0 = pts[a_idx]
        p1 = pts[b_idx]
        span = b_idx - a_idx
        if span == 1:
            # Straight line segment (zero Hermite tangents).
            segments.append((p0, p0, p1, p1))
        elif span == 2:
            # Quadratic Bezier elevated to cubic.
            q = pts[a_idx + 1]
            c1 = (p0[0] + (2.0 / 3.0) * (q[0] - p0[0]), p0[1] + (2.0 / 3.0) * (q[1] - p0[1]))
            c2 = (p1[0] + (2.0 / 3.0) * (q[0] - p1[0]), p1[1] + (2.0 / 3.0) * (q[1] - p1[1]))
            segments.append((p0, c1, c2, p1))
        elif span >= 3:
            # Cubic Bezier (standard Harmony TGBP representation).
            c1 = pts[a_idx + 1]
            c2 = pts[b_idx - 1]
            segments.append((p0, c1, c2, p1))
    return segments


def _reverse_segments(segments):
    return [(p1, c2, c1, p0) for p0, c1, c2, p1 in reversed(segments)]


def _dist2(a, b):
    dx = a[0] - b[0]
    dy = a[1] - b[1]
    return dx * dx + dy * dy


def _seg_start_dir(seg):
    p0, c1, c2, p1 = seg
    for pt in (c1, c2, p1):
        dx, dy = pt[0] - p0[0], pt[1] - p0[1]
        if dx * dx + dy * dy > 1e-9:
            return math.atan2(dy, dx)
    return 0.0


def _seg_end_dir(seg):
    p0, c1, c2, p1 = seg
    for pt in (c2, c1, p0):
        dx, dy = p1[0] - pt[0], p1[1] - pt[1]
        if dx * dx + dy * dy > 1e-9:
            return math.atan2(dy, dx)
    return 0.0


def _chain_directed_edges(edges, eps=0.5):
    """Chain directed multi-segment half-edges into closed loops of cubic segments."""
    if not edges:
        return []
    eps2 = eps * eps
    unused = [True] * len(edges)
    loops = []

    def quantize(pt):
        return (round(pt[0] / eps), round(pt[1] / eps))

    start_buckets = {}
    for idx, segs in enumerate(edges):
        if not segs:
            unused[idx] = False
            continue
        key = quantize(segs[0][0])
        start_buckets.setdefault(key, []).append(idx)

    def find_next(cur_end, incoming_angle):
        gx, gy = quantize(cur_end)
        best_idx = None
        best_score = None
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                for idx in start_buckets.get((gx + dx, gy + dy), ()):
                    if not unused[idx]:
                        continue
                    d2 = _dist2(cur_end, edges[idx][0][0])
                    if d2 <= eps2:
                        # Prefer minimal right-turn (keeps interior strictly on the left at junctions).
                        out_ang = _seg_start_dir(edges[idx][0])
                        turn = (out_ang - incoming_angle + math.pi) % (2.0 * math.pi)
                        score = (d2 > 1e-4, turn, d2)
                        if best_score is None or score < best_score:
                            best_score = score
                            best_idx = idx
        return best_idx

    for start_idx in range(len(edges)):
        if not unused[start_idx]:
            continue
        unused[start_idx] = False
        chain = list(edges[start_idx])
        origin = chain[0][0]
        while True:
            cur_end = chain[-1][3]
            if _dist2(cur_end, origin) <= eps2:
                loops.append(chain)
                break
            nxt = find_next(cur_end, _seg_end_dir(chain[-1]))
            if nxt is None:
                # Fallback: linear search with slightly wider tolerance for snapped vertices.
                best_i = None
                best_d2 = (eps * 4.0) ** 2
                for idx in range(len(edges)):
                    if unused[idx]:
                        d2 = _dist2(cur_end, edges[idx][0][0])
                        if d2 < best_d2:
                            best_d2 = d2
                            best_i = idx
                if best_i is None:
                    if len(chain) >= 2:
                        loops.append(chain)
                    break
                nxt = best_i
            unused[nxt] = False
            chain.extend(edges[nxt])
    return loops


def _sample_loop_polygon(segments, steps_per_seg=4):
    """Sample a closed list of cubic segments into a polygon for area & containment tests."""
    poly = []
    for p0, c1, c2, p1 in segments:
        poly.append(p0)
        if _dist2(p0, c1) > 1e-6 or _dist2(p1, c2) > 1e-6:
            for s in range(1, steps_per_seg):
                t = s / steps_per_seg
                mt = 1.0 - t
                x = (mt**3) * p0[0] + 3 * (mt**2) * t * c1[0] + 3 * mt * (t**2) * c2[0] + (t**3) * p1[0]
                y = (mt**3) * p0[1] + 3 * (mt**2) * t * c1[1] + 3 * mt * (t**2) * c2[1] + (t**3) * p1[1]
                poly.append((x, y))
    return poly


def _polygon_signed_area(poly):
    n = len(poly)
    if n < 3:
        return 0.0
    area2 = 0.0
    for i in range(n):
        x1, y1 = poly[i]
        x2, y2 = poly[(i + 1) % n]
        area2 += x1 * y2 - x2 * y1
    return 0.5 * area2


def _point_in_polygon(pt, poly):
    x, y = pt
    inside = False
    n = len(poly)
    for i in range(n):
        x1, y1 = poly[i]
        x2, y2 = poly[(i + 1) % n]
        if (y1 > y) != (y2 > y):
            x_int = x1 + (y - y1) * (x2 - x1) / (y2 - y1)
            if x < x_int:
                inside = not inside
    return inside


def _segments_to_bline_points(segments, scale, closed=False):
    """Convert cubic segments [(p0, c1, c2, p1), ...] into Synfig bline [(v, t1, t2), ...]."""
    if not segments:
        return []

    def sc(pt):
        return (pt[0] * scale, pt[1] * scale)

    n = len(segments)
    if closed:
        # In a closed loop of n segments, there are n vertices; vertex i is segments[i][0]
        # with incoming tangent from segments[i-1] and outgoing tangent to segments[i].
        pts = []
        for i in range(n):
            prev_seg = segments[(i - 1) % n]
            cur_seg = segments[i]
            v = sc(cur_seg[0])
            c2_prev = sc(prev_seg[2])
            c1_cur = sc(cur_seg[1])
            t1 = (3.0 * (v[0] - c2_prev[0]), 3.0 * (v[1] - c2_prev[1]))
            t2 = (3.0 * (c1_cur[0] - v[0]), 3.0 * (c1_cur[1] - v[1]))
            pts.append((v, t1, t2))
        return pts

    # Open path of n segments has n + 1 vertices.
    pts = []
    first = segments[0]
    v0 = sc(first[0])
    c1_0 = sc(first[1])
    pts.append((v0, (0.0, 0.0), (3.0 * (c1_0[0] - v0[0]), 3.0 * (c1_0[1] - v0[1]))))
    for i in range(n):
        cur_seg = segments[i]
        v = sc(cur_seg[3])
        c2 = sc(cur_seg[2])
        t1 = (3.0 * (v[0] - c2[0]), 3.0 * (v[1] - c2[1]))
        if i + 1 < n:
            nxt_seg = segments[i + 1]
            c1_n = sc(nxt_seg[1])
            t2 = (3.0 * (c1_n[0] - v[0]), 3.0 * (c1_n[1] - v[1]))
        else:
            t2 = (0.0, 0.0)
        pts.append((v, t1, t2))
    return pts


def _parse_thickness(data, profiles):
    """Read the tGTB chunk after a stroke path: `[(position_0_1, radius), ...]`, or None.

    A profile gives the left and right radius along a whole pencil line. The pieces of that line
    share it: each one has the id of the profile and the part (start, end) that it covers.
    `profiles` keeps the ones already read in this art layer.
    """
    if data[:4] != b"tGTB" or len(data) < 8:
        return None
    start, end = _chunk_body(data, 0)
    body = data[start:end]
    if len(body) < 29:
        return None
    profile_id = struct.unpack_from("<i", body, 1)[0]
    if body[0] == 1:
        count = struct.unpack_from("<I", body, 7)[0]
        if count < 2 or 11 + 44 * count > len(body):
            return None
        # Each key: position, then radius, handle before and handle after for left and for right.
        profiles[profile_id] = [struct.unpack_from("<11f", body, 11 + 44 * k) for k in range(count)]
    keys = profiles.get(profile_id)
    if not keys:
        return None
    start, end = struct.unpack_from("<f", body, len(body) - 24)[0], struct.unpack_from("<f", body, len(body) - 12)[0]
    if not (math.isfinite(start) and math.isfinite(end)) or abs(end - start) < 1e-6:
        return None

    def radius(position):
        if position < 0.0 or position > 1.0:
            position %= 1.0  # a closed line may start before its first point
        for left, right in zip(keys, keys[1:]):
            if position <= right[0]:
                break
        span = right[0] - left[0]
        t = min(1.0, max(0.0, (position - left[0]) / span)) if span > 1e-9 else 1.0
        total = 0.0
        for side in (1, 6):
            # A handle without length leaves the curve at the key itself.
            v0, v3 = left[side], right[side]
            v1 = left[side + 4] if left[side + 3] > 1e-6 else v0
            v2 = right[side + 2] if right[side + 1] > 1e-6 else v3
            total += v0 * (1 - t) ** 3 + 3 * v1 * t * (1 - t) ** 2 + 3 * v2 * t * t * (1 - t) + v3 * t ** 3
        return max(0.0, total / 2.0)

    steps = 8
    samples = [(k / steps, radius(start + (end - start) * k / steps)) for k in range(steps + 1)]
    values = [value for _, value in samples]
    if not all(math.isfinite(value) and value < 1e4 for value in values):
        return None
    if max(values) - min(values) < 1e-3 * max(values):
        return [samples[0], samples[-1]]
    return samples


def _parse_otvg_art_layer(payload):
    """Parse one Harmony art layer (tUAA/tCAA/tLAA/tOAA) into (groups, tgrv_or_None).

    Each group is a list of stroke records:
      {"flags": int, "pencil": (thickness, cid) | None, "left_cid": str | None,
       "right_cid": str | None, "segments": list, "radii": [(position, radius), ...] | None}
    """
    tgrv = None
    tgrv_idx = payload.find(b"TGRV")
    if tgrv_idx >= 0:
        start, end = _chunk_body(payload, tgrv_idx)
        if end - start >= 8:
            val = struct.unpack_from("<d", payload, start)[0]
            if 1e-6 < val < 100.0:
                tgrv = val

    objs = [None]  # Unified 1-based serial table shared by TGCO and TGBP across the art layer.
    groups = []
    profiles = {}
    q = 0
    while True:
        idx = payload.find(b"TGLY", q)
        if idx < 0 or idx + 8 > len(payload):
            break
        start, q = _chunk_body(payload, idx)
        gdata = payload[start:q]
        if len(gdata) < 6:
            continue
        _gtype, gcount = struct.unpack_from("<HI", gdata, 0)
        r = 6
        strokes = []
        for _ in range(gcount):
            if r + 8 > len(gdata) or gdata[r:r + 4] != b"TGVS":
                break
            start, r = _chunk_body(gdata, r)
            vdata = gdata[start:r]
            if len(vdata) < 8 or vdata[:4] != b"TGSD":
                continue
            start, sd_end = _chunk_body(vdata, 0)
            sd = vdata[start:sd_end]
            if not sd:
                continue
            flags = sd[0]
            pencil = None
            off = 1
            if (flags & 0x04) and len(sd) >= 13:
                thick = struct.unpack_from("<f", sd, 1)[0]
                scid_int = struct.unpack_from("<Q", sd, 5)[0]
                pencil = (thick, f"{scid_int:016x}")
                off = 13

            side_cids = [None, None]
            for s in range(2):
                if off >= len(sd):
                    break
                kind = sd[off]
                if kind == 0:
                    if off + 5 > len(sd):
                        break
                    cidx = struct.unpack_from("<I", sd, off + 1)[0]
                    off += 5
                    if 0 < cidx < len(objs) and objs[cidx][0] == "TGCO":
                        side_cids[s] = objs[cidx][1]
                elif kind == 1:
                    if off + 11 > len(sd) or sd[off + 3:off + 7] != b"TGCO":
                        break
                    start, off = _chunk_body(sd, off + 3)
                    co = sd[start:off]
                    if len(co) >= 57:
                        cid_int = struct.unpack_from("<Q", co, 49)[0]
                        cid = f"{cid_int:016x}"
                    else:
                        cid = None
                    objs.append(("TGCO", cid))
                    side_cids[s] = cid
                else:
                    break

            rest = vdata[sd_end:]
            segments = []
            after_path = b""
            if rest:
                if rest[0] == 1 and len(rest) >= 9 and rest[1:5] == b"TGBP":
                    start, end = _chunk_body(rest, 1)
                    segments = _parse_tgbp_segments(rest[start:end])
                    after_path = rest[end:]
                    objs.append(("TGBP", segments))
                elif rest[0] == 0 and len(rest) >= 5:
                    ref_idx = struct.unpack_from("<I", rest, 1)[0]
                    after_path = rest[5:]
                    if 0 < ref_idx < len(objs) and objs[ref_idx][0] == "TGBP":
                        segments = objs[ref_idx][1]

            radii = _parse_thickness(after_path, profiles) if pencil else None
            if segments:
                strokes.append({
                    "flags": flags,
                    "pencil": pencil,
                    "left_cid": side_cids[0],
                    "right_cid": side_cids[1],
                    "segments": segments,
                    "radii": radii,
                })
        if strokes:
            groups.append(strokes)
    return groups, tgrv


def _resolve_tvg_color(cid, palette_result, embedded_tpal):
    """Resolve a Harmony 16-hex color ID using scene .plt Library first, then embedded TPAL."""
    norm = normalize_color_id(cid)
    tpal_entry = embedded_tpal.get(norm)
    tpal_name = tpal_entry[0] if tpal_entry else None
    tpal_rgba = tpal_entry[1] if tpal_entry else None
    return match_palette_color(palette_result, color_id=norm, color_name=tpal_name, rgba=tpal_rgba)


def _emit_fill_loops(canvas, label, color_value, loops, tvg_scale):
    """Emit Region layers for chained fill loops, using Group + BLEND_ALPHA_OVER for holes."""
    if not loops:
        return 0
    outers = []
    holes = []
    for segs in loops:
        poly = _sample_loop_polygon(segs)
        area = _polygon_signed_area(poly)
        if abs(area) < 1e-4:
            continue
        if area > 0.0:
            outers.append((area, poly, segs, []))
        else:
            holes.append((abs(area), poly, segs))

    # If all loops came out CW (degenerate/reversed), treat them as regular regions.
    if not outers and holes:
        created = 0
        for idx, (_, _, segs) in enumerate(holes, start=1):
            pts = _segments_to_bline_points(segs, tvg_scale, closed=True)
            if _add_region(canvas, f"{label}_{idx}", color_value, pts, loop=True):
                created += 1
        return created

    # Match each hole to the smallest enclosing outer contour.
    outers.sort(key=lambda item: item[0])
    for _h_area, h_poly, h_segs in holes:
        probe = h_poly[0]
        for _o_area, o_poly, _o_segs, o_holes in outers:
            if _point_in_polygon(probe, o_poly):
                o_holes.append(h_segs)
                break

    created = 0
    # Draw larger outers before smaller nested ones.
    for idx, (_o_area, _o_poly, o_segs, o_holes) in enumerate(reversed(outers), start=1):
        pts = _segments_to_bline_points(o_segs, tvg_scale, closed=True)
        if not o_holes:
            if _add_region(canvas, f"{label}_{idx}", color_value, pts, loop=True):
                created += 1
        else:
            grp = canvas.add_group(f"{label}_{idx}")
            if _add_region(grp.canvas, f"{label}_{idx}_outer", color_value, pts, loop=True):
                created += 1
            for h_idx, h_segs in enumerate(o_holes, start=1):
                h_pts = _segments_to_bline_points(h_segs, tvg_scale, closed=True)
                if _add_region(
                    grp.canvas, f"{label}_{idx}_hole_{h_idx}", (0.0, 0.0, 0.0, 1.0), h_pts,
                    loop=True, blend_method=_BLEND_ALPHA_OVER
                ):
                    created += 1
    return created


def decode_otvg_native(tvg_path, canvas, palette_result, view_box, canvas_height=1080,
                       pixel_per_model_unit=0.288, art_layers=None, group_art_layers=False):
    """Natively decode a Harmony OTVGfull binary `.tvg` file into `canvas`.

    When `group_art_layers=True`, each non-empty art layer (`Underlay`, `ColorArt`,
    `LineArt`, `Overlay`) is placed inside its own named Group so `lullaby_node_graph`
    can extract individual art layers (Overlay/Underlay/LineArt/ColorArt) and evaluate
    Harmony Auto-Patch nodes accurately.

    Returns `(layers_created, error_message_or_None)`.
    """
    data = Path(tvg_path).read_bytes()
    sections = _parse_otvg_sections(data)
    if not sections:
        return 0, "not a supported OTVGfull .tvg file"

    embedded_tpal = _parse_otvg_tpal(sections.get(b"TPAL", b""))
    _left, top, _right, bottom = view_box
    view_h = abs(top - bottom)
    px_scale = view_h / max(1.0, float(canvas_height))

    created = 0
    for tag, art_label in _ART_LAYERS:
        if art_layers is not None and not art_layers.get(tag, True):
            continue
        payload = sections.get(tag)
        if not payload or b"TGLY" not in payload:
            continue
        groups, tgrv = _parse_otvg_art_layer(payload)
        ppmu = tgrv if tgrv is not None else float(pixel_per_model_unit or 0.288)
        tvg_scale = px_scale * ppmu

        art_group = None
        target_canvas = canvas
        if group_art_layers:
            art_group = canvas.add_group(art_label)
            target_canvas = art_group.canvas

        art_created = 0
        for g_idx, strokes in enumerate(groups, start=1):
            # 1. Build fill regions from half-edges with distinct left/right colors.
            edges_by_cid = {}
            cid_order = []
            for st in strokes:
                lc, rc = st["left_cid"], st["right_cid"]
                if lc == rc:
                    continue
                if lc is not None:
                    if lc not in edges_by_cid:
                        cid_order.append(lc)
                        edges_by_cid[lc] = []
                    edges_by_cid[lc].append(st["segments"])
                if rc is not None:
                    if rc not in edges_by_cid:
                        cid_order.append(rc)
                        edges_by_cid[rc] = []
                    edges_by_cid[rc].append(_reverse_segments(st["segments"]))

            for c_idx, cid in enumerate(cid_order, start=1):
                loops = _chain_directed_edges(edges_by_cid[cid])
                color_val = _resolve_tvg_color(cid, palette_result, embedded_tpal)
                art_created += _emit_fill_loops(
                    target_canvas, f"{art_label}_{g_idx}_Fill_{c_idx}", color_val, loops, tvg_scale
                )

            # 2. Emit pencil strokes (flags & 0x04) on top of fills in this group.
            p_idx = 0
            for st in strokes:
                if st["pencil"] is None:
                    continue
                p_idx += 1
                radius, scid = st["pencil"]
                segs = st["segments"]
                is_closed = len(segs) >= 2 and _dist2(segs[0][0], segs[-1][3]) <= 0.25
                pts = _segments_to_bline_points(segs, tvg_scale, closed=is_closed)
                if len(pts) < 2:
                    continue
                color_val = _resolve_tvg_color(scid, palette_result, embedded_tpal)
                # Harmony keeps the radius of the line, in the units of the drawing.
                radii = st["radii"] or [(0.0, radius), (1.0, radius)]
                widest = max(value for _, value in radii)
                width = max(1e-4, 2.0 * widest * tvg_scale)
                profile = [(pos, value / widest if widest > 0.0 else 1.0) for pos, value in radii]
                if _add_advanced_outline(
                    target_canvas, f"{art_label}_{g_idx}_Pencil_{p_idx}", color_val, pts, width,
                    loop=is_closed, width_points=profile
                ):
                    art_created += 1

        if art_group is not None and art_created == 0:
            canvas.element.remove(art_group.element)
        created += art_created

    return created, None


# ---------------------------------------------------------------------------
# External JSON / SVG CLI decoder support (cpsdqs/tvg or compatible)
# ---------------------------------------------------------------------------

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
                current[-1][2] = (3.0 * (c1[0] - p0[0]), 3.0 * (c1[1] - p0[1]))
            t1_in = (3.0 * (p1[0] - c2[0]), 3.0 * (p1[1] - c2[1]))
            current.append([p1, t1_in, None])
            cx, cy = x, y
        elif cmd in ("Q", "q"):
            qx, qy, x, y = (float(tokens[i + k]) for k in range(4))
            i += 4
            if cmd == "q":
                qx, qy = cx + qx, cy + qy
                x, y = cx + x, cy + y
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


def decode_tvg_into_canvas(tvg_path, canvas, palette_result, unit_scale, view_box, decoder=None,
                           canvas_height=1080, pixel_per_model_unit=0.288, art_layers=None,
                           group_art_layers=False):
    """Decode a `.tvg` file into `canvas` using native OTVGfull support or an optional CLI decoder.

    Returns (layers_created, error_message_or_None).
    """
    exe = decoder if decoder is not None else find_tvg_decoder()
    if exe:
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

    try:
        return decode_otvg_native(
            tvg_path,
            canvas,
            palette_result,
            view_box,
            canvas_height=canvas_height,
            pixel_per_model_unit=pixel_per_model_unit,
            art_layers=art_layers,
            group_art_layers=group_art_layers,
        )
    except Exception as error:
        return 0, f"native .tvg decode failed: {error}"
