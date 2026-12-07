"""Read Toon Boom Harmony .plt palette files and export them to a Lullaby scene Library."""
from dataclasses import dataclass
from pathlib import Path
import re

from lullaby_sif.palette import Palette, PaletteEntry, export_names

_SOLID_RE = re.compile(
    r'^\s*Solid\s+(?:"([^"]+)"|(\S+))\s+(?:0x)?([0-9a-fA-F]{6,32})\s+(\d+)\s+(\d+)\s+(\d+)(?:\s+(\d+))?\s*$'
)
_NON_SOLID_RE = re.compile(r'^\s*(Linear|Radial|Gradient|Texture)\s+(?:"([^"]+)"|(\S+))', re.IGNORECASE)


@dataclass(frozen=True)
class HarmonyColor:
    """One solid swatch parsed from a Harmony .plt file."""
    palette_name: str
    name: str
    color_id: str
    rgba: tuple  # (r, g, b, a) in 0..1


@dataclass(frozen=True)
class HarmonyPaletteResult:
    """Exported Harmony colors mapped by color ID, swatch name, and RGBA."""
    by_id: dict
    by_name: dict
    by_rgba: list
    exported_names: tuple
    skipped_swatches: tuple


def normalize_color_id(raw_id):
    """Normalize a Harmony color ID hex string (strip optional 0x prefix, lowercase, zero-pad 16 chars)."""
    text = str(raw_id or "").strip().lower()
    if text.startswith("0x"):
        text = text[2:]
    return text.zfill(16) if text else ""


def parse_harmony_plt(path):
    """Parse a Harmony .plt palette file into (colors, skipped_swatches)."""
    path = Path(path)
    palette_name = path.stem
    text = path.read_text(encoding="utf-8-sig", errors="replace")
    colors = []
    skipped = []
    for line in text.splitlines():
        stripped = line.strip()
        if not stripped or stripped.startswith(("ToonBoomAnimationInc", "Palette", "#", "{", "}")):
            continue
        match = _SOLID_RE.match(stripped)
        if match:
            name = (match.group(1) if match.group(1) is not None else match.group(2)).strip()
            color_id = normalize_color_id(match.group(3))
            r, g, b = int(match.group(4)), int(match.group(5)), int(match.group(6))
            a = int(match.group(7)) if match.group(7) is not None else 255
            rgba = (
                max(0.0, min(1.0, r / 255.0)),
                max(0.0, min(1.0, g / 255.0)),
                max(0.0, min(1.0, b / 255.0)),
                max(0.0, min(1.0, a / 255.0)),
            )
            colors.append(HarmonyColor(palette_name, name, color_id, rgba))
            continue
        non_solid = _NON_SOLID_RE.match(stripped)
        if non_solid:
            swatch_name = non_solid.group(2) if non_solid.group(2) is not None else non_solid.group(3)
            skipped.append(f"{palette_name}: {non_solid.group(1)} swatch '{swatch_name}'")
    return colors, skipped


def discover_palette_files(scene_dir):
    """Find Harmony .plt files in palette-library/, PALETTE_LIST, and elements/*/palette-library/."""
    root = Path(scene_dir)
    found = []
    seen = set()

    def add(path):
        resolved = path.resolve()
        if path.is_file() and path.suffix.lower() == ".plt" and resolved not in seen:
            seen.add(resolved)
            found.append(path)

    palette_list = root / "PALETTE_LIST"
    if palette_list.is_file():
        for raw in palette_list.read_text(encoding="utf-8-sig", errors="replace").splitlines():
            item = raw.strip()
            if not item or item.startswith(("ToonBoomAnimationInc", "#")):
                continue
            token = item.split()[-1]
            for candidate in (
                root / f"{token}.plt",
                root / "palette-library" / f"{token}.plt",
                root / token,
            ):
                add(candidate)

    for folder in (root / "palette-library", root / "palettes"):
        if folder.is_dir():
            for plt in sorted(folder.rglob("*.plt"), key=lambda p: p.as_posix().lower()):
                add(plt)

    elements_dir = root / "elements"
    if elements_dir.is_dir():
        for plt in sorted(elements_dir.rglob("*.plt"), key=lambda p: p.as_posix().lower()):
            add(plt)

    return found


def import_harmony_palettes(scene, scene_dir):
    """Load Harmony .plt palettes and export them to `scene` Library using T1.1 naming."""
    all_colors = []
    skipped = []
    for plt_path in discover_palette_files(scene_dir):
        colors, bad = parse_harmony_plt(plt_path)
        all_colors.extend(colors)
        skipped.extend(bad)

    if not all_colors:
        return HarmonyPaletteResult({}, {}, [], (), tuple(skipped))

    palette = Palette(
        name=Path(scene_dir).name,
        entries=tuple(PaletteEntry(c.name, c.rgba) for c in all_colors),
    )
    names = export_names(palette)
    existing = scene.library()
    by_id = {}
    by_name = {}
    by_rgba = []
    exported = []

    for color, (base_name, _) in zip(all_colors, names):
        export_name = base_name if base_name not in existing else scene.free_name(base_name)
        ref = scene.export(export_name, color.rgba, "color")
        existing[export_name] = scene.exported(export_name)
        exported.append(export_name)
        by_id[color.color_id] = ref
        by_name.setdefault(color.name, ref)
        by_name.setdefault(color.name.lower(), ref)
        by_rgba.append((color.rgba, ref))

    return HarmonyPaletteResult(by_id, by_name, by_rgba, tuple(exported), tuple(skipped))


def match_palette_color(palette_result, color_id=None, color_name=None, rgba=None, tolerance=0.015):
    """Resolve a Harmony color reference to an exported Library Ref, or fallback to literal RGBA."""
    if palette_result is not None:
        if color_id:
            norm = normalize_color_id(color_id)
            ref = palette_result.by_id.get(norm)
            if ref is not None:
                return ref
        if color_name:
            key = str(color_name).strip()
            ref = palette_result.by_name.get(key) or palette_result.by_name.get(key.lower())
            if ref is not None:
                return ref
        if rgba is not None:
            r, g, b, a = rgba
            for prgba, ref in palette_result.by_rgba:
                if max(abs(r - prgba[0]), abs(g - prgba[1]), abs(b - prgba[2]), abs(a - prgba[3])) <= tolerance:
                    return ref
    return rgba if rgba is not None else (0.0, 0.0, 0.0, 1.0)
