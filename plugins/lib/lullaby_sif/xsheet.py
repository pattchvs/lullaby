"""Xsheet (exposure sheet) CSV export and import for Switch Groups.

Each Switch Group in the scene becomes one CSV column, and each frame becomes
one row. An empty cell keeps the previous drawing (hold). Importing rewrites
`layer_name` waypoints with Constant interpolation.
"""
import csv
from dataclasses import dataclass
import io
from pathlib import Path

from .nodes import Waypoint

_FRAME_HEADERS = {"", "frame", "frames", "quadro", "quadros"}
_IGNORED_HEADERS = {"", "notes", "note", "notas", "nota", "dialogue", "dialog", "fala", "falas"}


@dataclass(frozen=True)
class XsheetReport:
    """Summary returned by import_xsheet()."""
    updated: tuple
    ignored_columns: tuple


def _collect_switches(canvas, prefix=()):
    found = []
    for layer in canvas.children:
        path = prefix + (layer.name,)
        if layer.type in ("switch", "lullaby_drawing_clone"):
            found.append((path, layer))
        if layer.canvas is not None:
            found.extend(_collect_switches(layer.canvas, path))
    return found


def switch_columns(scene):
    """Return [(column_name, layer)] for every Switch Group in the scene.

    Uses the layer's short name when it is unique, or its slash-separated path
    when two Switch Groups share a name.
    """
    entries = _collect_switches(scene)
    counts = {}
    for path, _ in entries:
        short = path[-1]
        counts[short] = counts.get(short, 0) + 1

    columns = []
    seen = {}
    for path, layer in entries:
        short = path[-1]
        base = short if (short and counts[short] == 1) else "/".join(path)
        if not base:
            base = f"Switch_{len(columns) + 1}"
        count = seen.get(base, 0) + 1
        seen[base] = count
        name = base if count == 1 else f"{base}#{count}"
        columns.append((name, layer))
    return columns


def _switch_exposures(scene, layer):
    """Return {frame: drawing_name} for a Switch Group's active layer changes."""
    param = layer.params.get("layer_name")
    if param is None:
        return {}
    if param.is_animated:
        exposures = {}
        for wp in sorted(param.waypoints(), key=lambda item: item.time):
            exposures[scene.frame(wp.time)] = str(wp.value)
        return exposures
    if param.is_constant:
        return {scene.frame(scene.begin): str(param.get())}
    return {}


def export_xsheet(scene):
    """Export all Switch Groups in `scene` as a UTF-8 CSV string."""
    columns = switch_columns(scene)
    first = scene.frame(scene.begin)
    last = scene.frame(scene.end)

    per_column = []
    max_frame = last
    for col_name, layer in columns:
        exposures = _switch_exposures(scene, layer)
        if exposures:
            max_frame = max(max_frame, max(exposures))
        per_column.append((col_name, exposures))

    output = io.StringIO()
    writer = csv.writer(output, lineterminator="\n")
    writer.writerow(["Frame"] + [col_name for col_name, _ in per_column])

    # Track the active drawing per column so unchanged frames stay blank (holds).
    current = {}
    for col_name, exposures in per_column:
        prior = [f for f in exposures if f < first]
        if prior:
            current[col_name] = exposures[max(prior)]

    for frame in range(first, max_frame + 1):
        row = [str(frame)]
        for col_name, exposures in per_column:
            if frame in exposures:
                value = exposures[frame]
                if col_name not in current or value != current[col_name]:
                    row.append(value)
                    current[col_name] = value
                else:
                    row.append("")
            elif frame == first and col_name in current:
                row.append(current[col_name])
            else:
                row.append("")
        writer.writerow(row)
    return output.getvalue()


def export_xsheet_file(scene, path):
    """Write the scene's Xsheet CSV to `path`."""
    Path(path).write_text(export_xsheet(scene), encoding="utf-8")


def _detect_delimiter(text):
    first_line = next((line for line in text.splitlines() if line.strip()), "")
    for candidate in (";", "\t", ","):
        if candidate in first_line:
            if candidate == "," or first_line.count(candidate) >= first_line.count(","):
                return candidate
    return ","


def _resolve_column(header, by_path, by_name, by_col):
    key = header.strip()
    if key in by_col:
        return by_col[key]
    if key in by_path:
        return by_path[key]
    matches = by_name.get(key, [])
    if len(matches) == 1:
        return matches[0]
    if len(matches) > 1:
        paths = ", ".join("/".join(path) for path, _ in matches)
        raise ValueError(f"Column {key!r} matches multiple Switch Groups; use a full path ({paths})")
    return None


def _child_names(layer):
    return {child.name for child in layer.canvas.children} if layer.canvas else set()


def import_xsheet(scene, text):
    """Apply an Xsheet CSV to the Switch Groups in `scene`.

    Empty cells keep the previous drawing (hold). Non-empty cells rewrite
    `layer_name` waypoints with Constant interpolation.
    """
    delimiter = _detect_delimiter(text)
    rows = list(csv.reader(io.StringIO(text), delimiter=delimiter))
    rows = [row for row in rows if any(cell.strip() for cell in row)]
    if not rows:
        raise ValueError("Xsheet CSV is empty")

    headers = [cell.strip() for cell in rows[0]]
    if len(headers) < 2:
        raise ValueError("Xsheet CSV needs a Frame column and at least one Switch Group column")
    if headers[0].lower() not in _FRAME_HEADERS:
        raise ValueError(f"First column must be 'Frame' (got {headers[0]!r})")

    entries = _collect_switches(scene)
    by_path = {"/".join(path): layer for path, layer in entries}
    by_name = {}
    for path, layer in entries:
        by_name.setdefault(path[-1], []).append((path, layer))
    by_col = {name: layer for name, layer in switch_columns(scene)}

    mapped_columns = []
    ignored = []
    for col_index, header in enumerate(headers[1:], start=1):
        if not header or header.startswith("#") or header.lower() in _IGNORED_HEADERS:
            if header:
                ignored.append(header)
            continue
        resolved = _resolve_column(header, by_path, by_name, by_col)
        if resolved is None:
            available = ", ".join(name for name, _ in switch_columns(scene)) or "(none)"
            raise ValueError(f"Unknown Switch Group column {header!r}; available: {available}")
        layer = resolved[1] if isinstance(resolved, tuple) else resolved
        mapped_columns.append((col_index, header, layer))

    if not mapped_columns:
        raise ValueError("No Switch Group columns found in the Xsheet CSV")

    # Parse all frame rows before mutating the scene so an error leaves it untouched.
    parsed_rows = []
    for line_number, row in enumerate(rows[1:], start=2):
        frame_text = row[0].strip() if row else ""
        if not frame_text or frame_text.startswith("#"):
            continue
        try:
            frame = int(frame_text)
        except ValueError:
            raise ValueError(f"Line {line_number}: expected an integer frame number, got {frame_text!r}") from None
        parsed_rows.append((frame, row))

    if not parsed_rows:
        raise ValueError("Xsheet CSV has no frame rows")
    parsed_rows.sort(key=lambda item: item[0])

    first_scene_frame = scene.frame(scene.begin)
    updated = []
    for col_index, header, layer in mapped_columns:
        children = _child_names(layer)
        events = []
        previous = None
        for frame, row in parsed_rows:
            cell = row[col_index].strip() if col_index < len(row) else ""
            if not cell:
                continue  # empty cell = hold previous drawing
            drawing = "" if (cell == "-" and "-" not in children) else cell
            if previous is not None and drawing == previous:
                continue
            events.append((frame, drawing))
            previous = drawing

        if not events:
            continue

        existing = layer.params.get("layer_name")
        if len(events) == 1 and events[0][0] == first_scene_frame and existing is not None and existing.is_constant and not existing.is_animated:
            layer.set("layer_name", events[0][1], "string")
        else:
            waypoints = [Waypoint(scene.seconds(frame), drawing, "constant", "constant") for frame, drawing in events]
            if existing is None:
                layer.set("layer_name", events[0][1], "string")
            layer.param("layer_name").set_waypoints(waypoints)
        updated.append(header)

    return XsheetReport(tuple(updated), tuple(ignored))


def import_xsheet_file(scene, path):
    """Read an Xsheet CSV file (UTF-8, optional BOM) and apply it to `scene`."""
    file_path = Path(path)
    if not file_path.is_file():
        raise ValueError(f"Xsheet file not found: {file_path}")
    return import_xsheet(scene, file_path.read_text(encoding="utf-8-sig"))
