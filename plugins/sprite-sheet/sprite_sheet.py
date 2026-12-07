#!/usr/bin/env python3
"""Export a Lullaby scene as a packed PNG sprite sheet and Godot/Unity JSON metadata."""
from dataclasses import dataclass
import json
import math
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib

sys.dont_write_bytecode = True  # the installed folder must not change
sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "lib"))

from lullaby_sif import PluginError, run_exporter, tr  # noqa: E402
from lullaby_sif.dialogs import Number, ask  # noqa: E402

_PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"


@dataclass(frozen=True)
class SheetOptions:
    """Parameters controlling sprite sheet rendering and packing."""
    start_frame: int
    end_frame: int
    step: int = 1
    columns: int = 0
    padding: int = 0
    width: int = 0
    height: int = 0


@dataclass(frozen=True)
class SheetReport:
    """Paths and layout produced by export_sprite_sheet()."""
    png_path: Path
    json_path: Path
    frame_count: int
    columns: int
    rows: int
    frame_width: int
    frame_height: int
    sheet_width: int
    sheet_height: int


def find_renderer(env=None):
    """Locate the lullaby-render (or synfig) CLI executable across Linux, Windows and macOS."""
    env = os.environ if env is None else env
    configured = env.get("LULLABY_RENDER", "").strip()
    if configured:
        candidate = Path(configured)
        if candidate.is_file():
            return str(candidate)
        raise FileNotFoundError(f"LULLABY_RENDER does not exist: {configured}")

    exe_names = ("lullaby-render.exe", "lullaby-render", "synfig.exe", "synfig") if sys.platform == "win32" else (
        "lullaby-render", "synfig")
    for name in exe_names:
        found = shutil.which(name)
        if found:
            return found

    here = Path(__file__).resolve().parent
    search_dirs = [
        Path(sys.executable).resolve().parent,
        here.parent.parent / "bin",
        here.parent.parent.parent / "bin",
        here.parent.parent.parent / "MacOS",
        Path("/Applications/Lullaby.app/Contents/MacOS"),
    ]
    for folder in search_dirs:
        for name in exe_names:
            candidate = folder / name
            if candidate.is_file():
                return str(candidate)

    raise FileNotFoundError("lullaby-render executable not found")


def _paeth(a, b, c):
    p = a + b - c
    pa = abs(p - a)
    pb = abs(p - b)
    pc = abs(p - c)
    if pa <= pb and pa <= pc:
        return a
    if pb <= pc:
        return b
    return c


def _read_png_stdlib(path):
    """Decode a standard non-interlaced 8-bit PNG into (width, height, rgba_bytes)."""
    data = Path(path).read_bytes()
    if data[:8] != _PNG_SIGNATURE:
        raise ValueError(f"Not a PNG file: {path}")

    pos = 8
    width = height = bit_depth = color_type = interlace = 0
    palette = b""
    trns = b""
    idat = bytearray()
    while pos + 8 <= len(data):
        length, kind = struct.unpack(">I4s", data[pos:pos + 8])
        chunk = data[pos + 8:pos + 8 + length]
        pos += 12 + length
        if kind == b"IHDR":
            width, height, bit_depth, color_type, _, _, interlace = struct.unpack(">IIBBBBB", chunk)
        elif kind == b"PLTE":
            palette = chunk
        elif kind == b"tRNS":
            trns = chunk
        elif kind == b"IDAT":
            idat.extend(chunk)
        elif kind == b"IEND":
            break

    if bit_depth != 8 or interlace != 0:
        raise ValueError(f"Unsupported PNG format (bit_depth={bit_depth}, interlace={interlace}); install Pillow")
    channels_map = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}
    if color_type not in channels_map:
        raise ValueError(f"Unsupported PNG color type {color_type}; install Pillow")

    bpp = channels_map[color_type]
    stride = width * bpp
    raw = zlib.decompress(bytes(idat))
    if len(raw) != height * (stride + 1):
        raise ValueError(f"Unexpected PNG scanline length in {path}")

    prev = bytearray(stride)
    out = bytearray(width * height * 4)
    out_pos = 0
    in_pos = 0
    for _ in range(height):
        filt = raw[in_pos]
        in_pos += 1
        row = bytearray(raw[in_pos:in_pos + stride])
        in_pos += stride
        if filt == 1:
            for i in range(bpp, stride):
                row[i] = (row[i] + row[i - bpp]) & 0xFF
        elif filt == 2:
            for i in range(stride):
                row[i] = (row[i] + prev[i]) & 0xFF
        elif filt == 3:
            for i in range(stride):
                left = row[i - bpp] if i >= bpp else 0
                row[i] = (row[i] + ((left + prev[i]) >> 1)) & 0xFF
        elif filt == 4:
            for i in range(stride):
                left = row[i - bpp] if i >= bpp else 0
                up = prev[i]
                up_left = prev[i - bpp] if i >= bpp else 0
                row[i] = (row[i] + _paeth(left, up, up_left)) & 0xFF
        elif filt != 0:
            raise ValueError(f"Unsupported PNG filter {filt} in {path}")
        prev = row

        if color_type == 6:
            out[out_pos:out_pos + stride] = row
            out_pos += stride
        elif color_type == 2:
            for i in range(0, stride, 3):
                out[out_pos:out_pos + 4] = bytes((row[i], row[i + 1], row[i + 2], 255))
                out_pos += 4
        elif color_type == 4:
            for i in range(0, stride, 2):
                v = row[i]
                out[out_pos:out_pos + 4] = bytes((v, v, v, row[i + 1]))
                out_pos += 4
        elif color_type == 0:
            for v in row:
                out[out_pos:out_pos + 4] = bytes((v, v, v, 255))
                out_pos += 4
        else:  # indexed palette (color_type == 3)
            for idx in row:
                r = palette[idx * 3]
                g = palette[idx * 3 + 1]
                b = palette[idx * 3 + 2]
                a = trns[idx] if idx < len(trns) else 255
                out[out_pos:out_pos + 4] = bytes((r, g, b, a))
                out_pos += 4

    return width, height, bytes(out)


def _write_png_stdlib(path, width, height, rgba):
    """Write an 8-bit RGBA PNG using Python stdlib only."""
    def chunk(kind, payload):
        crc = zlib.crc32(kind + payload) & 0xFFFFFFFF
        return struct.pack(">I", len(payload)) + kind + payload + struct.pack(">I", crc)

    stride = width * 4
    scanlines = bytearray(height * (stride + 1))
    src = memoryview(rgba)
    dst = memoryview(scanlines)
    for y in range(height):
        dst_off = y * (stride + 1)
        scanlines[dst_off] = 0
        dst[dst_off + 1:dst_off + 1 + stride] = src[y * stride:(y + 1) * stride]

    ihdr = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    compressed = zlib.compress(bytes(scanlines), 6)
    Path(path).write_bytes(_PNG_SIGNATURE + chunk(b"IHDR", ihdr) + chunk(b"IDAT", compressed) + chunk(b"IEND", b""))


def pack_sprite_sheet(frame_paths, png_path, columns=0, padding=0, use_pillow=True):
    """Pack `frame_paths` into a single RGBA sprite sheet PNG and return layout info."""
    if not frame_paths:
        raise ValueError("No rendered frames to pack")
    if padding < 0:
        raise ValueError("Padding must be >= 0")

    count = len(frame_paths)
    cols = columns if columns > 0 else math.ceil(math.sqrt(count))
    cols = max(1, min(cols, count))
    rows = math.ceil(count / cols)

    pil_image = None
    if use_pillow:
        try:
            from PIL import Image as pil_image  # type: ignore
        except ImportError:
            pil_image = None

    positions = []
    if pil_image is not None:
        first = pil_image.open(frame_paths[0]).convert("RGBA")
        frame_w, frame_h = first.size
        sheet_w = cols * frame_w + max(0, cols - 1) * padding
        sheet_h = rows * frame_h + max(0, rows - 1) * padding
        sheet = pil_image.new("RGBA", (sheet_w, sheet_h), (0, 0, 0, 0))
        for idx, frame_path in enumerate(frame_paths):
            img = first if idx == 0 else pil_image.open(frame_path).convert("RGBA")
            if img.size != (frame_w, frame_h):
                raise ValueError(f"Frame {frame_path} has size {img.size}, expected {(frame_w, frame_h)}")
            col = idx % cols
            row = idx // cols
            x = col * (frame_w + padding)
            y = row * (frame_h + padding)
            sheet.paste(img, (x, y))
            positions.append((x, y, frame_w, frame_h))
        sheet.save(png_path, "PNG")
    else:
        frame_w, frame_h, first_rgba = _read_png_stdlib(frame_paths[0])
        sheet_w = cols * frame_w + max(0, cols - 1) * padding
        sheet_h = rows * frame_h + max(0, rows - 1) * padding
        sheet_rgba = bytearray(sheet_w * sheet_h * 4)
        sheet_stride = sheet_w * 4
        frame_stride = frame_w * 4
        for idx, frame_path in enumerate(frame_paths):
            if idx == 0:
                w, h, rgba = frame_w, frame_h, first_rgba
            else:
                w, h, rgba = _read_png_stdlib(frame_path)
            if (w, h) != (frame_w, frame_h):
                raise ValueError(f"Frame {frame_path} has size {(w, h)}, expected {(frame_w, frame_h)}")
            col = idx % cols
            row = idx // cols
            x = col * (frame_w + padding)
            y = row * (frame_h + padding)
            for fy in range(frame_h):
                dst_start = (y + fy) * sheet_stride + x * 4
                src_start = fy * frame_stride
                sheet_rgba[dst_start:dst_start + frame_stride] = rgba[src_start:src_start + frame_stride]
            positions.append((x, y, frame_w, frame_h))
        _write_png_stdlib(png_path, sheet_w, sheet_h, sheet_rgba)

    return {
        "columns": cols,
        "rows": rows,
        "frame_width": frame_w,
        "frame_height": frame_h,
        "sheet_width": sheet_w,
        "sheet_height": sheet_h,
        "positions": positions,
    }


def _sorted_frame_files(folder, stem):
    pattern = re.compile(rf"^{re.escape(stem)}(?:\.(\d+))?\.png$", re.IGNORECASE)
    found = []
    for item in Path(folder).iterdir():
        match = pattern.match(item.name)
        if match:
            order = int(match.group(1)) if match.group(1) is not None else 0
            found.append((order, item))
    found.sort(key=lambda pair: pair[0])
    return [item for _, item in found]


def render_sequence(scene_path, out_dir, options, renderer=None):
    """Render frames of `scene_path` via lullaby-render and return ordered PNG paths."""
    if options.end_frame < options.start_frame:
        raise ValueError("End frame must be greater than or equal to start frame")
    if options.step < 1:
        raise ValueError("Frame step must be at least 1")

    exe = renderer or find_renderer()
    out_prefix = Path(out_dir) / "frame.png"
    cmd = [exe, "-t", "png"]
    if options.width > 0:
        cmd.extend(["-w", str(options.width)])
    if options.height > 0:
        cmd.extend(["-h", str(options.height)])
    if options.start_frame == options.end_frame:
        cmd.extend(["--time", f"{options.start_frame}f"])
    else:
        cmd.extend(["--start-time", f"{options.start_frame}f", "--end-time", f"{options.end_frame}f"])
    cmd.extend([str(scene_path), "-o", str(out_prefix)])

    env = {**os.environ, "LC_ALL": "C"}
    result = subprocess.run(cmd, capture_output=True, encoding="utf-8", errors="replace", env=env)
    if result.returncode != 0:
        detail = (result.stderr or result.stdout or "").strip()
        raise RuntimeError(f"lullaby-render failed (exit {result.returncode}): {detail}")

    rendered = _sorted_frame_files(out_dir, "frame")
    if not rendered:
        raise RuntimeError("lullaby-render produced no PNG frames")
    return rendered[::options.step]


def build_metadata(png_name, anim_name, layout, fps, options):
    """Build Godot/Unity-compatible TexturePacker/Aseprite JSON hash + grid metadata."""
    effective_fps = fps / options.step if options.step > 0 else fps
    duration_ms = max(1, round(1000.0 / effective_fps)) if effective_fps > 0 else 42
    frames = {}
    for idx, (x, y, w, h) in enumerate(layout["positions"]):
        key = f"{anim_name}_{idx:04d}"
        frames[key] = {
            "frame": {"x": x, "y": y, "w": w, "h": h},
            "rotated": False,
            "trimmed": False,
            "spriteSourceSize": {"x": 0, "y": 0, "w": w, "h": h},
            "sourceSize": {"w": w, "h": h},
            "duration": duration_ms,
        }
    frame_count = len(layout["positions"])
    return {
        "frames": frames,
        "meta": {
            "app": "Lullaby",
            "format": "RGBA8888",
            "image": png_name,
            "size": {"w": layout["sheet_width"], "h": layout["sheet_height"]},
            "scale": "1",
            "fps": round(effective_fps, 6),
            "frameSize": {"w": layout["frame_width"], "h": layout["frame_height"]},
            "frameCount": frame_count,
            "columns": layout["columns"],
            "rows": layout["rows"],
            "padding": options.padding,
            "startFrame": options.start_frame,
            "endFrame": options.end_frame,
            "step": options.step,
            "frameTags": [
                {"name": anim_name, "from": 0, "to": max(0, frame_count - 1), "direction": "forward"}
            ],
        },
    }


def resolve_output_paths(target_path):
    """Return (png_path, json_path) for any user-chosen .png, .json, or extensionless path."""
    target = Path(target_path)
    suffix = target.suffix.lower()
    if suffix == ".json":
        return target.with_suffix(".png"), target
    if suffix == ".png":
        return target, target.with_suffix(".json")
    return Path(f"{target}.png"), Path(f"{target}.json")


def export_sprite_sheet(scene, target_path, options=None, renderer=None, use_pillow=True):
    """Render `scene` and write both the PNG sprite sheet and JSON metadata."""
    opts = options or SheetOptions(start_frame=scene.frame(scene.begin), end_frame=scene.frame(scene.end))
    png_path, json_path = resolve_output_paths(target_path)
    png_path.parent.mkdir(parents=True, exist_ok=True)
    json_path.parent.mkdir(parents=True, exist_ok=True)

    with tempfile.TemporaryDirectory(prefix="lullaby-spritesheet-") as tmp:
        tmp_path = Path(tmp)
        source_path = scene.path
        if source_path is None or not Path(source_path).is_file():
            source_path = tmp_path / "scene.sif"
            scene.save(source_path)
        frame_files = render_sequence(source_path, tmp_path, opts, renderer=renderer)
        layout = pack_sprite_sheet(frame_files, png_path, columns=opts.columns, padding=opts.padding,
                                   use_pillow=use_pillow)

    metadata = build_metadata(png_path.name, png_path.stem, layout, scene.fps, opts)
    json_path.write_text(json.dumps(metadata, indent=2) + "\n", encoding="utf-8")

    return SheetReport(
        png_path=png_path,
        json_path=json_path,
        frame_count=len(layout["positions"]),
        columns=layout["columns"],
        rows=layout["rows"],
        frame_width=layout["frame_width"],
        frame_height=layout["frame_height"],
        sheet_width=layout["sheet_width"],
        sheet_height=layout["sheet_height"],
    )


def _read_options(scene, context):
    default_start = scene.frame(scene.begin)
    default_end = scene.frame(scene.end)
    fields = [
        Number("start_frame", tr("Start frame", "Quadro inicial"), int(default_start)),
        Number("end_frame", tr("End frame", "Quadro final"), int(default_end)),
        Number("step", tr("Frame step (1 = every frame, 2 = on 2s)", "Passo de quadros (1 = todos, 2 = em 2s)"), 1, minimum=1),
        Number("columns", tr("Columns (0 = automatic grid)", "Colunas (0 = grade automática)"), 0, minimum=0),
        Number("padding", tr("Padding between frames (px)", "Espaçamento entre quadros (px)"), 0, minimum=0),
        Number("width", tr("Frame width (0 = scene width)", "Largura do quadro (0 = largura da cena)"), 0, minimum=0),
        Number("height", tr("Frame height (0 = scene height)", "Altura do quadro (0 = altura da cena)"), 0, minimum=0),
    ]
    if context.dialog:
        answers = {}
        try:
            for item in fields:
                raw = context.dialog.get(item.key)
                answers[item.key] = item.default if raw is None else item.parse(str(raw))
        except ValueError as error:
            raise PluginError(str(error)) from None
    else:
        answers = ask(tr("Export Sprite Sheet", "Exportar sprite sheet"), fields)

    if answers["end_frame"] < answers["start_frame"]:
        raise PluginError(tr("End frame must be >= start frame.", "O quadro final deve ser maior ou igual ao inicial."))

    return SheetOptions(
        start_frame=answers["start_frame"],
        end_frame=answers["end_frame"],
        step=answers["step"],
        columns=answers["columns"],
        padding=answers["padding"],
        width=answers["width"],
        height=answers["height"],
    )


def main(scene, target_path, context):
    options = _read_options(scene, context)
    try:
        export_sprite_sheet(scene, target_path, options=options)
    except (FileNotFoundError, OSError, RuntimeError, ValueError) as error:
        raise PluginError(str(error)) from None


if __name__ == "__main__":
    run_exporter(main)
