"""Palette files (.gpl and .spal), linking scene colors and swapping palettes."""
from dataclasses import dataclass
from pathlib import Path
import re

from .nodes import Ref
from .scene import _valid_name

_COLOR_EPSILON = 1e-4
_GPL_ENTRY = re.compile(r"^\s*(\d+)\s+(\d+)\s+(\d+)(?:\s+(.*))?$")


@dataclass(frozen=True)
class PaletteEntry:
    """One color in a palette. color is (r, g, b, a) in 0..1."""
    name: str
    color: tuple


@dataclass(frozen=True)
class Palette:
    """A named list of PaletteEntry values."""
    name: str
    entries: tuple


@dataclass(frozen=True)
class LinkReport:
    """What link_palette changed in a scene."""
    exported: tuple
    reused: tuple
    linked: int


@dataclass(frozen=True)
class SwapReport:
    """What swap_palette changed in a scene."""
    updated: tuple
    missing: tuple
    skipped: tuple


def load_palette(path):
    """Read a GIMP (.gpl) or Synfig/Lullaby (.spal) palette file."""
    path = Path(path)
    if not path.is_file():
        raise ValueError(f"Palette file not found: {path}")
    text = path.read_text(encoding="utf-8-sig")
    lines = text.splitlines()
    first = next((line.strip() for line in lines if line.strip()), "")
    suffix = path.suffix.lower()
    if first == "SYNFIGPAL1.0" or (not first.startswith("GIMP Palette") and suffix == ".spal"):
        return _parse_spal(lines, path)
    if first.startswith("GIMP Palette") or suffix == ".gpl":
        return _parse_gpl(lines, path)
    raise ValueError(f"{path.name}: unsupported palette format (use .gpl or .spal)")


def _parse_gpl(lines, path):
    index = 0
    while index < len(lines) and not lines[index].strip():
        index += 1
    if index >= len(lines) or not lines[index].strip().startswith("GIMP Palette"):
        raise ValueError(f"{path.name}: not a valid GIMP palette (.gpl)")
    index += 1
    name = path.stem
    entries = []
    in_header = True
    for line_number, raw in enumerate(lines[index:], start=index + 1):
        stripped = raw.strip()
        if not stripped or stripped.startswith("#"):
            continue
        if in_header and stripped.startswith("Name:"):
            name = stripped[5:].strip() or name
            continue
        if in_header and stripped.startswith("Columns:"):
            continue
        in_header = False
        match = _GPL_ENTRY.match(raw)
        if not match:
            raise ValueError(f"{path.name}:{line_number}: invalid color entry {raw!r}")
        r, g, b = (int(match.group(i)) for i in (1, 2, 3))
        if not all(0 <= channel <= 255 for channel in (r, g, b)):
            raise ValueError(f"{path.name}:{line_number}: RGB values must be between 0 and 255")
        swatch = (match.group(4) or "").strip()
        entries.append(PaletteEntry(swatch, (r / 255.0, g / 255.0, b / 255.0, 1.0)))
    if not entries:
        raise ValueError(f"{path.name}: palette has no colors")
    return Palette(name, tuple(entries))


def _parse_spal(lines, path):
    if not lines or lines[0].strip() != "SYNFIGPAL1.0":
        raise ValueError(f"{path.name}: not a valid Synfig/Lullaby palette (.spal)")
    if len(lines) < 2:
        raise ValueError(f"{path.name}: palette has no colors")
    name = lines[1].strip() or path.stem
    entries = []
    index = 2
    while index < len(lines):
        if not lines[index].strip() and all(not tail.strip() for tail in lines[index:]):
            break
        swatch = lines[index].strip()
        index += 1
        channels = []
        while index < len(lines) and len(channels) < 4:
            parts = lines[index].split()
            index += 1
            for part in parts:
                try:
                    channels.append(float(part))
                except ValueError:
                    raise ValueError(f"{path.name}:{index}: expected a color number, got {part!r}") from None
        if len(channels) != 4:
            raise ValueError(f"{path.name}: incomplete color entry for {swatch!r}")
        entries.append(PaletteEntry(swatch, tuple(channels)))
    if not entries:
        raise ValueError(f"{path.name}: palette has no colors")
    return Palette(name, tuple(entries))


def export_names(palette, prefix=""):
    """Map each PaletteEntry to a deterministic, Synfig-safe Library name.

    >>> export_names(Palette("Hero", (PaletteEntry("Skin", (0.9, 0.7, 0.6, 1.0)),)), prefix="Hero")
    [('Hero_Skin', PaletteEntry(name='Skin', color=(0.9, 0.7, 0.6, 1.0)))]
    """
    clean_prefix = prefix.strip()
    seen = {}
    result = []
    for position, entry in enumerate(palette.entries, start=1):
        raw_name = entry.name.strip()
        if not raw_name or raw_name.lower() == "untitled":
            raw_name = f"color_{position}"
        full = f"{clean_prefix}_{raw_name}" if clean_prefix else raw_name
        base = _valid_name(full)
        count = seen.get(base, 0) + 1
        seen[base] = count
        name = base if count == 1 else f"{base}_{count}"
        result.append((name, entry))
    return result


def _match_color(color, candidates, tolerance):
    limit = tolerance + _COLOR_EPSILON
    best_name = None
    best_sq = None
    for export_name, entry in candidates:
        diffs = tuple(a - b for a, b in zip(color, entry.color))
        if max(abs(d) for d in diffs) <= limit:
            sq = sum(d * d for d in diffs)
            if best_sq is None or sq < best_sq:
                best_sq = sq
                best_name = export_name
    return best_name


def _collect_layers(scene, layers):
    if layers is None:
        return scene.layers()
    collected = []
    seen = set()
    for layer in layers:
        for item in [layer] + (layer.canvas.layers() if layer.canvas else []):
            key = id(item.element)
            if key not in seen:
                seen.add(key)
                collected.append(item)
    return collected


def link_palette(scene, palette, tolerance=0.02, prefix="", layers=None):
    """Export every palette color to the Library and link matching layer colors to them.

    tolerance is the allowed difference per channel in 0..1 (default 0.02, about 2%).
    Existing color exports with the same name are reused; non-color collisions raise ValueError.
    """
    if tolerance < 0 or tolerance > 1:
        raise ValueError("tolerance must be between 0 and 1")
    named = export_names(palette, prefix=prefix)
    library = scene.library()
    for export_name, _ in named:
        existing = library.get(export_name)
        if existing is not None and existing.type != "color":
            raise ValueError(f"Library already has a non-color value named {export_name!r}; choose a prefix")

    exported = []
    reused = []
    for export_name, entry in named:
        if export_name in library:
            reused.append(export_name)
        else:
            scene.export(export_name, entry.color, "color")
            exported.append(export_name)

    linked = 0
    for layer in _collect_layers(scene, layers):
        for param in layer.params.values():
            if param.ref is not None or not param.is_constant or param.type != "color":
                continue
            match = _match_color(param.get(), named, tolerance)
            if match is not None:
                param.set(Ref(match))
                linked += 1
    return LinkReport(tuple(exported), tuple(reused), linked)


def swap_palette(scene, palette, prefix=""):
    """Update exported palette colors in the Library without touching any layer."""
    named = export_names(palette, prefix=prefix)
    library = scene.library()
    updated = []
    missing = []
    skipped = []
    for export_name, entry in named:
        existing = library.get(export_name)
        if existing is None or existing.type != "color":
            missing.append(export_name)
        elif not existing.is_constant:
            skipped.append(export_name)
        else:
            existing.set(entry.color)
            updated.append(export_name)
    return SwapReport(tuple(updated), tuple(missing), tuple(skipped))
