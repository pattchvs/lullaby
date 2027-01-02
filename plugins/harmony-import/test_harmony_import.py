import os
from pathlib import Path
import stat
import struct
import subprocess
import sys
import xml.etree.ElementTree as ET
import zlib

import pytest
from lullaby_sif import Ref, Scene, export_xsheet

PLUGIN_DIR = Path(__file__).resolve().parent
sys.path.insert(0, str(PLUGIN_DIR))

import harmony_import  # noqa: E402
import harmony_palette  # noqa: E402
import harmony_tvg  # noqa: E402

PLUGIN = PLUGIN_DIR / "harmony_import.py"

_SAMPLE_XSTAGE = """<?xml version="1.0" encoding="UTF-8"?>
<project source="Harmony Premium version 21.0.0" version="2100" build="17367" creator="harmony">
  <elements>
    <element id="1" elementName="Body" elementFolder="Body" rootFolder="elements">
      <drawings>
        <dwg name="1"/>
        <dwg name="2"/>
      </drawings>
    </element>
    <element id="2" elementName="Head" elementFolder="Head" rootFolder="elements">
      <drawings>
        <dwg name="1"/>
      </drawings>
    </element>
    <element id="3" elementName="Mouth" elementFolder="Mouth" rootFolder="elements">
      <drawings>
        <dwg name="A"/>
        <dwg name="B"/>
      </drawings>
    </element>
  </elements>
  <options>
    <metrics unitAspectRatioX="4" unitAspectRatioY="3" numberOfUnitsX="24" numberOfUnitsY="24" numberOfUnitsZ="12"/>
    <resolution name="HDTV_720p24" size="320,180" fovFit="VerticalFitFov"/>
    <framerate val="24"/>
  </options>
  <scenes>
    <scene name="Top" id="scene1" nbframes="24">
      <columns>
        <column type="0" name="ATV-Body" id="1">
          <elementSeq exposures="1-12" val="1" id="1"/>
          <elementSeq exposures="13-24" val="2" id="1"/>
        </column>
        <column type="0" name="ATV-Head" id="2">
          <elementSeq exposures="1-24" val="1" id="2"/>
        </column>
        <column type="0" name="ATV-Mouth" id="3">
          <elementSeq exposures="1-6" val="A" id="3"/>
          <elementSeq exposures="7-12" val="B" id="3"/>
          <elementSeq exposures="19-24" val="A" id="3"/>
        </column>
        <column type="3" name="ATV-CharPosX">
          <points version="2">
            <pt constSeg="false" x="1" y="-4.0"/>
            <pt constSeg="false" x="13" y="4.0"/>
          </points>
        </column>
        <column type="3" name="ATV-HeadRotZ">
          <points version="2">
            <pt constSeg="true" x="1" y="0.0"/>
            <pt constSeg="false" x="13" y="25.0"/>
          </points>
        </column>
      </columns>
      <rootgroup name="Top">
        <nodeslist>
          <module type="PEG" name="Character-P">
            <attrs>
              <position>
                <separate val="true"/>
                <x val="0" col="ATV-CharPosX"/>
                <y val="1.0"/>
              </position>
              <scale>
                <separate val="true"/>
                <x val="1.0"/>
                <y val="1.0"/>
              </scale>
              <rotation>
                <anglez val="0"/>
              </rotation>
              <pivot>
                <x val="0"/>
                <y val="0"/>
              </pivot>
            </attrs>
          </module>
          <module type="PEG" name="Head-P">
            <attrs>
              <position>
                <x val="0"/>
                <y val="2.0"/>
              </position>
              <rotation>
                <anglez val="0" col="ATV-HeadRotZ"/>
              </rotation>
            </attrs>
          </module>
          <module type="READ" name="Body">
            <attrs>
              <drawing>
                <element col="ATV-Body"/>
              </drawing>
            </attrs>
          </module>
          <module type="READ" name="Head">
            <attrs>
              <drawing>
                <element col="ATV-Head"/>
              </drawing>
            </attrs>
          </module>
          <module type="READ" name="Mouth">
            <attrs>
              <drawing>
                <element col="ATV-Mouth"/>
              </drawing>
            </attrs>
          </module>
          <module type="CurveModule" name="Curve_Arm"/>
          <module type="GLOW" name="RimGlow"/>
          <module type="CUTTER" name="EyeCutter"/>
          <module type="MasterController" name="HeadGrid_MC"/>
          <module type="COMPOSITE" name="Composite"/>
          <module type="DISPLAY" name="Display"/>
          <module type="WRITE" name="Write"/>
        </nodeslist>
        <linkedlist>
          <link out="Character-P" in="Body"/>
          <link out="Character-P" in="Head-P"/>
          <link out="Head-P" in="Head"/>
          <link out="Head-P" in="Mouth"/>
          <link out="Body" in="Composite" inport="0"/>
          <link out="Head" in="Composite" inport="1"/>
          <link out="Mouth" in="Composite" inport="2"/>
          <link out="Composite" in="Display"/>
          <link out="Composite" in="Write"/>
        </linkedlist>
      </rootgroup>
    </scene>
  </scenes>
</project>
"""

_SAMPLE_PLT = """ToonBoomAnimationInc PaletteFile 2
Solid Skin       09a0000000000001 230 185 150 255
Solid Outline    09a0000000000002  25  20  30 255
Solid Shirt_Blue 09a0000000000003  40 110 210 255
Linear Highlight 09a0000000000004 255 255 255 255
"""


def _make_harmony_scene_folder(root):
    root.mkdir(parents=True, exist_ok=True)
    xstage = root / "PilotShot.xstage"
    xstage.write_text(_SAMPLE_XSTAGE, encoding="utf-8")

    pal_dir = root / "palette-library"
    pal_dir.mkdir(exist_ok=True)
    (pal_dir / "Hero.plt").write_text(_SAMPLE_PLT, encoding="utf-8")

    for folder, name in (("Body", "Body-1.tvg"), ("Body", "Body-2.tvg"),
                         ("Head", "Head-1.tvg"), ("Mouth", "Mouth-A.tvg"), ("Mouth", "Mouth-B.tvg")):
        d = root / "elements" / folder
        d.mkdir(parents=True, exist_ok=True)
        (d / name).write_bytes(b"TVG-MOCK-" + name.encode("ascii"))

    return xstage


def _make_executable_script(tmp_path, name, python_body):
    py_file = tmp_path / f"{name}.py"
    py_file.write_text(python_body, encoding="utf-8")
    if sys.platform == "win32":
        wrapper = tmp_path / f"{name}.bat"
        wrapper.write_text(f'@"{sys.executable}" "{py_file}" %*\r\n', encoding="utf-8")
    else:
        wrapper = tmp_path / f"{name}.sh"
        wrapper.write_text(f'#!/bin/sh\nexec "{sys.executable}" "{py_file}" "$@"\n', encoding="utf-8")
        wrapper.chmod(wrapper.stat().st_mode | stat.S_IXUSR)
    return wrapper


def test_harmony21_three_columns_timing_pegs_palette_and_report(tmp_path, monkeypatch):
    monkeypatch.delenv("LULLABY_TVG_DECODER", raising=False)
    xstage = _make_harmony_scene_folder(tmp_path / "HarmonyShot")
    report_path = tmp_path / "PilotShot_harmony_report.txt"

    scene, report = harmony_import.import_harmony_scene(xstage, report_path=report_path, decoder="")

    assert (scene.width, scene.height) == (320, 180)
    assert scene.fps == pytest.approx(24.0)
    assert scene.frame_count == 24

    # Palette colors exported to Library matching T1.1.
    lib = scene.library()
    assert {"Skin", "Outline", "Shirt_Blue"}.issubset(lib.keys())
    assert lib["Skin"].get() == pytest.approx((230 / 255, 185 / 255, 150 / 255, 1.0), abs=1e-6)

    # Root Node Graph layer preserves Harmony's full compositing & transform DAG!
    ng = scene.find("Node Graph")
    assert ng.type == "lullaby_node_graph"
    graph_xml = ng.param("graph_xml").get()
    assert 'type="cutter"' in graph_xml and 'name="EyeCutter"' in graph_xml
    assert 'type="display"' in graph_xml and 'output="Display"' in graph_xml

    # Peg hierarchy and compositing order inside Node Graph (back-to-front: Body behind Head-P; Head behind Mouth).
    char_peg = scene.find("Node Graph/Character-P")
    assert char_peg.type == "group"
    assert [child.name for child in char_peg.canvas.children] == ["Body", "Head-P"]
    head_peg = scene.find("Node Graph/Character-P/Head-P")
    assert [child.name for child in head_peg.canvas.children] == ["Head", "Mouth"]

    # Check timing on all 3 Switch Group columns via T1.4 Xsheet export!
    body_sw = scene.find("Node Graph/Character-P/Body")
    mouth_sw = scene.find("Node Graph/Character-P/Head-P/Mouth")
    assert [(scene.frame(w.time), w.value, w.before, w.after) for w in body_sw.param("layer_name").waypoints()] == [
        (0, "1", "constant", "constant"),
        (12, "2", "constant", "constant"),
    ]
    assert [(scene.frame(w.time), w.value) for w in mouth_sw.param("layer_name").waypoints()] == [
        (0, "A"),
        (6, "B"),
        (12, ""),   # frames 13-18 blank in Harmony -> 12-17 empty in Lullaby
        (18, "A"),
    ]
    csv_text = export_xsheet(scene)
    assert "Body" in csv_text and "Head" in csv_text and "Mouth" in csv_text

    # Peg animation preserves constSeg="true" as constant interpolation on Head-P angle.
    head_rot = head_peg.param("transformation").node.find("angle/animated")
    assert head_rot is not None
    rot_wps = head_rot.findall("waypoint")
    assert len(rot_wps) == 2
    assert rot_wps[0].get("after") == "constant"
    assert rot_wps[1].get("before") == "constant"

    # Placeholder empty layers created for drawings when decoder is absent.
    assert [layer.name for layer in body_sw.canvas.children] == ["1", "2"]
    assert [layer.name for layer in mouth_sw.canvas.children] == ["A", "B"]

    # Companion report lists truly untranslated nodes and skipped gradient swatch (CUTTER, GLOW & MasterController are now native!).
    text = report_path.read_text(encoding="utf-8")
    assert "Curve_Arm (CurveModule)" in text
    assert "RimGlow (GLOW)" not in text
    assert "EyeCutter (CUTTER)" not in text
    assert "HeadGrid_MC (MasterController)" not in text
    assert 'type="master_controller"' in graph_xml
    assert "Linear swatch 'Highlight'" in text
    assert len(report.placeholder_drawings) == 5


@pytest.mark.parametrize("mode", ["json", "svg"])
def test_tvg_decoder_modes_link_palette_and_render(tmp_path, mode):
    xstage = _make_harmony_scene_folder(tmp_path / f"Harmony_{mode}")

    if mode == "json":
        script = _make_executable_script(tmp_path, "tvg_json", """
import json, pathlib, sys
name = pathlib.Path(sys.argv[1]).stem
if name.endswith("-2") or name.endswith("-B"):
    pts = [[-2.0, -2.0], [2.0, -2.0], [2.5, 2.0], [-2.5, 2.0]]
    col_id = "09a0000000000003"
else:
    pts = [[-1.5, -1.5], [1.5, -1.5], [0.0, 2.0]]
    col_id = "09a0000000000001"
payload = {
    "fills": [{"name": "Shape", "color_id": col_id, "points": pts, "closed": True}],
    "strokes": [{
        "name": "Line",
        "color_id": "09a0000000000002",
        "points": pts,
        "width": 0.4,
        "widths": [{"position": 0.0, "width": 0.5}, {"position": 0.5, "width": 1.6}, {"position": 1.0, "width": 0.5}],
        "closed": True,
    }],
}
print(json.dumps(payload))
""")
    else:
        script = _make_executable_script(tmp_path, "tvg_svg", """
import pathlib, sys
name = pathlib.Path(sys.argv[1]).stem
fill = "#286ed2" if (name.endswith("-2") or name.endswith("-B")) else "#e6b996"
d = "M 60 40 L 260 40 L 260 140 L 60 140 Z" if name.endswith("-2") else "M 100 30 C 160 10 220 10 220 140 L 100 140 Z"
print(f'<svg viewBox="0 0 320 180"><path id="Shape" d="{d}" fill="{fill}" stroke="#19141e" stroke-width="6"/></svg>')
""")

    scene, report = harmony_import.import_harmony_scene(xstage, decoder=str(script))
    assert len(report.decoded_drawings) == 5
    assert not report.placeholder_drawings

    body_1 = scene.find("Node Graph/Character-P/Body/1")
    regions = [l for l in body_1.canvas.children if l.type == "region"]
    outlines = [l for l in body_1.canvas.children if l.type == "advanced_outline"]
    assert len(regions) == 1
    assert len(outlines) == 1
    # Both fill and stroke linked directly to exported Library palette colors!
    assert regions[0].param("color").ref == Ref("Skin")
    assert outlines[0].param("color").ref == Ref("Outline")
    if mode == "json":
        # Drawings are not animated point by point: plain lists, no value nodes
        assert outlines[0].element.find("param[@name='wplist']/list/width_point") is not None
        assert regions[0].element.find("param[@name='bline']/list/bline_point") is not None

    out_sif = tmp_path / f"imported_{mode}.sif"
    scene.save(out_sif)

    if "LULLABY_RENDER" in os.environ:
        frames_png = []
        for frame in (0, 12):
            png = tmp_path / f"render_{mode}_{frame}.png"
            res = subprocess.run(
                [os.environ["LULLABY_RENDER"], "-t", "png", "--time", f"{frame}f", str(out_sif), "-o", str(png)],
                capture_output=True, encoding="utf-8", errors="replace", env={**os.environ, "LC_ALL": "C"}, check=True,
            )
            errs = [line for line in (res.stdout + res.stderr).splitlines() if "error" in line.lower()]
            assert not errs, "\n".join(errs)
            frames_png.append(png.read_bytes())
        # Frame 0 and Frame 12 differ because Peg moves AND Body/Mouth switch drawings!
        assert frames_png[0] != frames_png[1]


def test_importer_cli_writes_sif_and_companion_report(tmp_path):
    xstage = _make_harmony_scene_folder(tmp_path / "CliScene")
    out_sif = tmp_path / "out" / "shot.sif"
    out_sif.parent.mkdir()
    env = {k: v for k, v in os.environ.items() if k != "LULLABY_TVG_DECODER"}
    res = subprocess.run([sys.executable, PLUGIN, xstage, out_sif], capture_output=True, text=True, env=env)
    assert res.returncode == 0, res.stderr
    assert out_sif.is_file()
    report_file = out_sif.parent / "shot_harmony_report.txt"
    assert report_file.is_file()
    assert "Curve_Arm" in report_file.read_text(encoding="utf-8")

    opened = Scene.open(out_sif)
    assert opened.find("Node Graph/Character-P/Body").type == "switch"

    # Missing file fails cleanly without traceback.
    bad = subprocess.run([sys.executable, PLUGIN, tmp_path / "missing.xstage", out_sif],
                         capture_output=True, text=True, env=env)
    assert bad.returncode != 0
    assert "Traceback" not in bad.stderr


def _build_synthetic_otvg(fill_cid, stroke_cid, fill_rgba=(200, 120, 40, 255), stroke_rgba=(20, 20, 25, 255),
                          with_hole=True, with_overlay_only=False, harmony25=False):
    """Build a minimal valid OTVGfull binary .tvg with TPAL, ZLIB art layer, fill (+hole), and pencil stroke."""
    def _chunk(tag, payload):
        if harmony25:
            size = b"\x01" + bytes([len(payload)]) if len(payload) < 256 else b"\x03" + struct.pack("<H", len(payload))
            return tag + size + payload
        return tag + struct.pack("<I", len(payload)) + payload

    def _tgco(cid_int):
        # 1 byte + 6 float64s (49 bytes) + uint64 color_id + 9 trailing bytes = 66 bytes.
        co = b"\x01" + (b"\x00" * 48) + struct.pack("<Q", cid_int) + (b"\x00" * 9)
        return b"\x01\xcd\x00" + _chunk(b"TGCO", co)

    def _tgbp(points, mask_bits):
        n = len(points)
        mb = bytearray((n + 7) // 8)
        for k, bit in enumerate(mask_bits):
            if bit:
                mb[k // 8] |= (1 << (k % 8))
        pts_bytes = b"".join(struct.pack("<ff", x, y) for x, y in points)
        return b"\x01" + _chunk(b"TGBP", struct.pack("<I", n) + bytes(mb) + pts_bytes)

    def _tpal_entry(name, cid_int, rgba):
        name_u16 = name.encode("utf-16le")
        tcsc = _chunk(b"TCSC", bytes(rgba))
        tcid = _chunk(b"TCID", struct.pack("<I", len(name)) + name_u16 + struct.pack("<Q", cid_int) + struct.pack("<I", 0))
        return tcsc + tcid

    tpal = struct.pack("<I", 2) + _tpal_entry("Fill Swatch", fill_cid, fill_rgba) + _tpal_entry("Vectorized Line", stroke_cid, stroke_rgba)

    # Outer CCW square (-400..400) split into 2 multi-segment edges to test edge chaining!
    # Object #1 = TGCO(fill_cid), #2 = TGBP(outer edge 1), #3 = TGBP(outer edge 2).
    e1 = _chunk(b"TGSD", b"\x00" + _tgco(fill_cid) + b"\x00" + struct.pack("<I", 0)) + _tgbp(
        [(-400.0, -400.0), (400.0, -400.0), (400.0, 400.0)], [1, 1, 1]
    )
    e2 = _chunk(b"TGSD", b"\x00\x00" + struct.pack("<I", 1) + b"\x00" + struct.pack("<I", 0)) + _tgbp(
        [(400.0, 400.0), (-400.0, 400.0), (-400.0, -400.0)], [1, 1, 1]
    )
    vs_list = [_chunk(b"TGVS", e1), _chunk(b"TGVS", e2)]
    if with_hole:
        # Hole square (-150..150) with fill on RIGHT side (R=ref 1, L=0) -> reversed into CW hole!
        h1 = _chunk(b"TGSD", b"\x00\x00" + struct.pack("<I", 0) + b"\x00" + struct.pack("<I", 1)) + _tgbp(
            [(-150.0, -150.0), (150.0, -150.0), (150.0, 150.0), (-150.0, 150.0), (-150.0, -150.0)],
            [1, 1, 1, 1, 1],
        )
        vs_list.append(_chunk(b"TGVS", h1))

    tgly_fill = _chunk(b"TGLY", struct.pack("<HI", 1, len(vs_list)) + b"".join(vs_list))

    # Pencil stroke referencing TGBP #2 (unified 1-based object table!) with thickness=8.0 px.
    p_sd = struct.pack("<BfQ", 0x04, 8.0, stroke_cid) + b"\x00" + struct.pack("<I", 0) + b"\x00" + struct.pack("<I", 0)
    p_vs = _chunk(b"TGVS", _chunk(b"TGSD", p_sd) + b"\x00" + struct.pack("<I", 2))
    tgly_pencil = _chunk(b"TGLY", struct.pack("<HI", 4, 1) + p_vs)

    art_payload = b"\x00\x01" + tgly_fill + tgly_pencil + _chunk(b"TGRV", struct.pack("<d", 0.288))

    def _sec(tag, raw, compress=False):
        if harmony25:
            data = struct.pack("<Q", len(raw)) + zlib.compress(raw) if compress else raw
            return tag + (b"ZLIB" if compress else b"UNCO") + struct.pack("<Q", len(data)) + data
        if compress:
            comp = zlib.compress(raw)
            return tag + b"ZLIB" + struct.pack("<II", len(comp) + 4, len(raw)) + comp
        return tag + b"UNCO" + struct.pack("<I", len(raw)) + raw

    body = (
        _sec(b"TVCI", b"", False)
        + _sec(b"CREA", b"", False)
        + _sec(b"tUAA", b"", False)
        + _sec(b"tCAA", b"" if with_overlay_only else art_payload, compress=not with_overlay_only)
        + _sec(b"tLAA", b"", False)
        + _sec(b"tOAA", art_payload if with_overlay_only else b"", compress=with_overlay_only)
        + _sec(b"TPAL", tpal, False)
    )
    start = b"OTVGfull" + struct.pack("<III", 0x03F1, 2, 1) + b"ENDT" + struct.pack("<I", 0) + b"UNCO"
    if harmony25:
        index = b"TTOC" + struct.pack("<II", 0, 7) + b"".join(
            tag + struct.pack("<Q", 0) for tag in (b"TVCI", b"CREA", b"tUAA", b"tCAA", b"tLAA", b"tOAA", b"TPAL"))
        return start + struct.pack("<I", 0) + index + b"UNCO" + struct.pack("<Q", len(body)) + body + struct.pack("<I", 1) + b"SIGN"
    return start + struct.pack("<I", len(body)) + body


def test_native_otvg_decoder_holes_real_plt_groups_deformers_cutter_and_tpl(tmp_path, monkeypatch):
    monkeypatch.delenv("LULLABY_TVG_DECODER", raising=False)
    tpl_dir = tmp_path / "HeroRig.tpl"
    tpl_dir.mkdir()

    # Real-style Harmony .plt with 0x hex prefix, quoted names with spaces, and Gradient swatch.
    pal_dir = tpl_dir / "palette-library"
    pal_dir.mkdir()
    (pal_dir / "Hero.plt").write_text(
        'ToonBoomAnimationInc PaletteFile 2\n'
        'Solid    "Vectorized Line"   0x0000000000000003   20  20  25 255\n'
        'Solid    Hero_Orange         0x098ccf7b21707626  200 120  40 255\n'
        'Gradient "Sky Grad"          0x098ccf7b21709999  0 0 0 255\n',
        encoding="utf-8",
    )

    # Create genuine synthetic OTVGfull .tvg files (main shape with hole, clipped pupil, eyebrow overlay, pure matte).
    for folder, fname, overlay_only in (
        ("Body", "Body-1.tvg", False),
        ("Pupil", "Pupil-1.tvg", False),
        ("Brow", "Brow-1.tvg", True),
        ("MatteHelper", "MatteHelper-1.tvg", False),
    ):
        d = tpl_dir / "elements" / folder
        d.mkdir(parents=True, exist_ok=True)
        (d / fname).write_bytes(
            _build_synthetic_otvg(
                0x098CCF7B21707626,
                0x0000000000000003,
                with_hole=(folder == "Body"),
                with_overlay_only=overlay_only,
            )
        )

    # Dummy audio file for Harmony sound column (type="1").
    audio_dir = tpl_dir / "audio"
    audio_dir.mkdir()
    (audio_dir / "voice.wav").write_bytes(b"RIFF\x00\x00\x00\x00WAVE")

    # Real-style Harmony .xstage inside a .tpl folder:
    # - nested <group> with MULTIPORT_IN / MULTIPORT_OUT
    # - compressed curve <pt x="1,4-6,10" y="..."/>
    # - 3D path column (type="2") + sound column (type="1")
    # - deformer chain PEG -> OffsetModule -> CurveModule -> READ
    # - CUTTER (inverted=true) clipping Pupil onto Body
    # - OVERLAY routing on Brow (with cutter matte branch)
    # - matte-only MatteHelper (disabled)
    # - non-zero pivot on Character-P (origin + transformation.offset must both include pivot)
    (tpl_dir / "scene.xstage").write_text("""<?xml version="1.0" encoding="UTF-8"?>
<project source="Harmony Premium version 22.0.0">
  <elements>
    <element id="1" elementName="Body" elementFolder="Body" rootFolder="elements"><drawings><dwg name="1"/></drawings></element>
    <element id="2" elementName="Pupil" elementFolder="Pupil" rootFolder="elements"><drawings><dwg name="1"/></drawings></element>
    <element id="3" elementName="Brow" elementFolder="Brow" rootFolder="elements"><drawings><dwg name="1"/></drawings></element>
    <element id="4" elementName="MatteHelper" elementFolder="MatteHelper" rootFolder="elements"><drawings><dwg name="1"/></drawings></element>
  </elements>
  <options>
    <metrics unitAspectRatioX="4" unitAspectRatioY="3" numberOfUnitsX="24" numberOfUnitsY="24" numberOfUnitsZ="12"/>
    <resolution size="320,180" fovFit="VerticalFitFov"/>
    <framerate val="24"/>
    <pixelPerModelUnitForVectorLayers val="0.288"/>
  </options>
  <scenes>
    <scene name="Top" nbframes="12">
      <columns>
        <column type="0" name="Col-Body" id="1"><elementSeq exposures="1-12" val="1" id="1"/></column>
        <column type="0" name="Col-Pupil" id="2"><elementSeq exposures="1-12" val="1" id="2"/></column>
        <column type="0" name="Col-Brow" id="3"><elementSeq exposures="1-12" val="1" id="3"/></column>
        <column type="0" name="Col-Matte" id="4"><elementSeq exposures="1-12" val="1" id="4"/></column>
        <column type="1" name="Voice">
          <soundSequence startFrame="2" stopFrame="12" name="voice.wav"/>
        </column>
        <column type="2" name="Path-Root">
          <path3D><points><pt val="1.0,2.0,0" lockedInTime="1"/><pt val="3.0,2.0,0" lockedInTime="12"/></points></path3D>
        </column>
        <column type="3" name="Rot-Compressed">
          <points version="2">
            <pt constSeg="true" x="1,4-6,10" y="15.0"/>
            <pt constSeg="false" x="12" y="30.0"/>
          </points>
        </column>
      </columns>
      <rootgroup name="Top">
        <nodeslist>
          <module type="PEG" name="Master-P">
            <attrs>
              <position><separate val="false"/><attr3dpath col="Path-Root"/></position>
              <pivot><x val="2.0"/><y val="-4.0"/></pivot>
              <rotation><anglez val="0" col="Rot-Compressed"/></rotation>
            </attrs>
          </module>
          <group name="Rig-G">
            <nodeslist>
              <module type="MULTIPORT_IN" name="Multi-Port-In"/>
              <module type="MULTIPORT_OUT" name="Multi-Port-Out"/>
              <module type="PEG" name="Inner-P"/>
              <module type="OffsetModule" name="Off_1"><attrs>
                <offset><x val="4"/><y val="0"/></offset><restingoffset><x val="4"/><y val="0"/></restingoffset>
              </attrs></module>
              <module type="CurveModule" name="Crv_1"><attrs>
                <offset><x val="4"/><y val="8"/></offset><restingoffset><x val="8"/><y val="0"/></restingoffset>
                <orientation0 val="90"/><restingorientation0 val="0"/>
                <orientation1 val="0" col="Rot-Compressed"/><restingorientation1 val="0"/>
                <length0 val="2"/><restlength0 val="1"/><length1 val="1"/><restlength1 val="1"/>
              </attrs></module>
              <module type="READ" name="Body"><attrs><drawing><element col="Col-Body"/></drawing></attrs></module>
              <module type="READ" name="Pupil"><attrs><drawing><element col="Col-Pupil"/></drawing></attrs></module>
              <module type="READ" name="Brow"><attrs><drawing><element col="Col-Brow"/></drawing></attrs></module>
              <module type="READ" name="MatteHelper"><attrs><drawing><element col="Col-Matte"/></drawing></attrs></module>
              <module type="CUTTER" name="Clip_Pupil"><attrs><inverted val="true"/></attrs></module>
              <module type="CUTTER" name="Cut_Brow"><attrs><inverted val="false"/></attrs></module>
              <module type="OVERLAY" name="Overlay_Brow"/>
              <module type="COMPOSITE" name="Rig_Comp"/>
            </nodeslist>
            <linkedlist>
              <link out="Multi-Port-In" outport="0" in="Inner-P" inport="0"/>
              <link out="Inner-P" in="Off_1"/>
              <link out="Off_1" in="Crv_1"/>
              <link out="Crv_1" in="Body"/>
              <link out="Inner-P" in="Pupil"/>
              <link out="Inner-P" in="Brow"/>
              <link out="Inner-P" in="MatteHelper"/>
              <link out="Body" in="Rig_Comp" inport="0"/>
              <link out="Pupil" in="Clip_Pupil" inport="0"/>
              <link out="Body" in="Clip_Pupil" inport="1"/>
              <link out="Clip_Pupil" in="Rig_Comp" inport="1"/>
              <link out="Brow" in="Overlay_Brow" inport="0"/>
              <link out="Brow" in="Cut_Brow" inport="1"/>
              <link out="MatteHelper" in="Cut_Brow" inport="1"/>
              <link out="Overlay_Brow" in="Rig_Comp" inport="2"/>
              <link out="Rig_Comp" in="Multi-Port-Out" inport="0"/>
            </linkedlist>
          </group>
          <module type="COMPOSITE" name="Composite"/>
          <module type="DISPLAY" name="Display"/>
        </nodeslist>
        <linkedlist>
          <link out="Master-P" in="Rig-G" inport="0"/>
          <link out="Rig-G" outport="0" in="Composite" inport="0"/>
          <link out="Composite" in="Display"/>
        </linkedlist>
      </rootgroup>
    </scene>
  </scenes>
</project>
""", encoding="utf-8")

    # Import directly from the .tpl directory with NO external decoder!
    scene, report = harmony_import.import_harmony_scene(tpl_dir, decoder="")

    assert not report.placeholder_drawings
    assert len(report.decoded_drawings) == 4
    assert len(report.sounds_imported) == 1
    assert any("Gradient swatch 'Sky Grad'" in s for s in report.skipped_swatches)

    # 0x hex IDs + quoted swatch names exported to Library.
    lib = scene.library()
    assert "Vectorized_Line" in lib and "Hero_Orange" in lib

    # Group MULTIPORT_IN wired Master-P -> Inner-P, and deformer pass-through kept Body inside Inner-P!
    ng = scene.find("Node Graph")
    assert ng.type == "lullaby_node_graph"
    graph_xml = ng.param("graph_xml").get()
    assert 'id="Rig-G/Clip_Pupil"' in graph_xml and 'inverted="true"' in graph_xml
    assert 'id="Rig-G/Cut_Brow"' in graph_xml and 'inverted="false"' in graph_xml
    assert 'id="Rig-G/Overlay_Brow"' in graph_xml and 'art="overlay"' in graph_xml
    assert 'from="Master-P"' in graph_xml and 'to="Rig-G/Inner-P"' in graph_xml and 'kind="transform"' in graph_xml

    master = scene.find("Node Graph/Master-P")
    inner = scene.find("Node Graph/Master-P/Inner-P")
    body_sw = scene.find("Node Graph/Master-P/Inner-P/Body")
    pupil_sw = scene.find("Node Graph/Master-P/Inner-P/Pupil")
    brow_sw = scene.find("Node Graph/Master-P/Inner-P/Brow")
    matte_sw = scene.find("Node Graph/Master-P/Inner-P/MatteHelper")

    # Pivot math: origin = (2.0 * 0.25, -4.0 * 0.1875) = (0.5, -0.75) in 4:3 fields.
    assert master.param("origin").get() == pytest.approx((0.5, -0.75), abs=1e-5)
    # MatteHelper stays active so Layer_LullabyNodeGraph can evaluate its alpha matte (it is NOT wired to Display).
    assert matte_sw.active is True
    assert brow_sw.active is True

    # Offset + Curve become one deformer between the Peg and the drawing, with rest and animated splines.
    assert report.deformers_imported == ["Rig-G/Crv_1"]
    assert 'id="Rig-G/Crv_1"' in graph_xml and 'type="deformer"' in graph_xml
    assert 'from="Rig-G/Inner-P" from_port="0" to="Rig-G/Crv_1"' in graph_xml
    assert 'from="Rig-G/Crv_1" from_port="0" to="Rig-G/Body"' in graph_xml
    deform = inner.canvas.find("Crv_1")
    assert deform.type == "lullaby_curve_deform"
    rest = deform.element.find("param[@name='rest_bline']/bline")
    posed = deform.element.find("param[@name='deform_bline']/bline")
    assert len(rest.findall("entry")) == len(posed.findall("entry")) == 2
    # Handle of 2 fields pointing up: 2 * 0.1875 units, times 3 for a Synfig tangent.
    handle = posed.find("entry/composite/t2/radial_composite")
    assert float(handle.find("radius/real").get("value")) == pytest.approx(1.125, abs=1e-5)
    assert float(handle.find("theta/angle").get("value")) == pytest.approx(90.0, abs=1e-4)
    assert posed.find(".//theta/animated") is not None and rest.find(".//animated") is None

    # Native OTVGfull decoded Body's fill+hole into its named ColorArt sub-group with BLEND_ALPHA_OVER (19) + Library colors!
    body_dwg = body_sw.canvas.find("1")
    color_art = body_dwg.canvas.find("ColorArt")
    hole_groups = [l for l in color_art.canvas.children if l.type == "group"]
    pencils = [l for l in color_art.canvas.children if l.type == "advanced_outline"]
    assert len(hole_groups) == 1
    assert len(pencils) == 1
    outer_reg, hole_reg = hole_groups[0].canvas.children
    assert outer_reg.param("color").ref == Ref("Hero_Orange")
    assert hole_reg.param("blend_method").get() == 19
    assert pencils[0].param("color").ref == Ref("Vectorized_Line")

    # Sound track imported as native Synfig sound layer.
    snd = scene.find("Voice")
    assert snd.type == "sound"

    out_sif = tmp_path / "native_otvg.sif"
    scene.save(out_sif)
    if "LULLABY_RENDER" in os.environ:
        png = tmp_path / "native_otvg.png"
        res = subprocess.run(
            [os.environ["LULLABY_RENDER"], "-t", "png", "--time", "0f", str(out_sif), "-o", str(png)],
            capture_output=True, encoding="utf-8", errors="replace", env={**os.environ, "LC_ALL": "C"}, check=True,
        )
        errs = [line for line in (res.stdout + res.stderr).splitlines() if "error" in line.lower()]
        assert not errs, "\n".join(errs)
        assert png.stat().st_size > 200


def test_xstage_reconstructs_full_t45_effect_network(tmp_path):
    """T4.5: .xstage scenes with Pegs, Apply-Peg-Transformation, Cutter, Tone, Highlight,
    Shadow, Glow, Colour-Override and Composite reconstruct the full Node View graph."""
    import xml.etree.ElementTree as ET

    folder = tmp_path / "HarmonyEffects"
    folder.mkdir()
    xstage = folder / "HarmonyEffects.xstage"
    xstage.write_text("""<?xml version="1.0" encoding="UTF-8"?>
<project source="Harmony Premium">
  <elements>
    <element id="1" elementName="Hero" elementFolder="Hero" pixmapFormat="2">
      <drawings><dwg name="1"/></drawings>
    </element>
    <element id="2" elementName="Matte" elementFolder="Matte" pixmapFormat="2">
      <drawings><dwg name="1"/></drawings>
    </element>
  </elements>
  <options>
    <metrics unitAspectRatioX="4" unitAspectRatioY="3" numberOfUnits="24"/>
    <resolution name="HDTV" size="640,360"/>
    <framerate val="24"/>
  </options>
  <scenes>
    <scene name="Top" nbframes="12">
      <columns>
        <column type="0" name="ATV-Hero" elementId="1" displayOrder="1">
          <elementSeq exposures="1-12" val="1" id="1"/>
        </column>
        <column type="0" name="ATV-Matte" elementId="2" displayOrder="2">
          <elementSeq exposures="1-12" val="1" id="2"/>
        </column>
      </columns>
      <rootgroup name="Top">
        <nodeslist>
          <module type="PEG" name="Master-P" pos="0,-300,0"/>
          <module type="READ" name="Hero" pos="-100,-180,0">
            <attrs><drawing><element col="ATV-Hero"/></drawing></attrs>
          </module>
          <module type="READ" name="Matte" pos="140,-180,0">
            <attrs><drawing><element col="ATV-Matte"/></drawing></attrs>
          </module>
          <module type="COLOR_OVERRIDE" name="ColOv" pos="-100,-110,0">
            <attrs>
              <colorOverrides><override from="#FF0000" to="#00CCFF"/></colorOverrides>
            </attrs>
          </module>
          <module type="TONE" name="CelTone" pos="-100,-40,0">
            <attrs>
              <radius val="4"/>
              <color><red val="20"/><green val="30"/><blue val="60"/><alpha val="140"/></color>
            </attrs>
          </module>
          <module type="HIGHLIGHT" name="CelHL" pos="-100,30,0">
            <attrs>
              <radius val="3"/>
              <color><red val="255"/><green val="250"/><blue val="220"/><alpha val="160"/></color>
            </attrs>
          </module>
          <module type="CUTTER" name="HeroCut" pos="-100,100,0">
            <attrs><inverted val="true"/></attrs>
          </module>
          <module type="SHADOW" name="HeroShadow" pos="-100,170,0">
            <attrs><radius val="5"/><offsetX val="0.2"/><offsetY val="-0.2"/></attrs>
          </module>
          <module type="GLOW" name="HeroGlow" pos="-100,240,0">
            <attrs><radius val="6"/><intensity val="0.9"/><useSourceColor val="true"/></attrs>
          </module>
          <module type="APPLY_PEG_TRANSFORMATION" name="ApplyMaster" pos="-100,310,0"/>
          <module type="COMPOSITE" name="Composite" pos="0,390,0">
            <attrs><compositeMode val="compositePassthrough"/></attrs>
          </module>
          <module type="DISPLAY" name="Display" pos="0,460,0"/>
        </nodeslist>
        <linkedlist>
          <link out="Hero" in="ColOv" inport="0"/>
          <link out="ColOv" in="CelTone" inport="0"/>
          <link out="Matte" in="CelTone" inport="1"/>
          <link out="CelTone" in="CelHL" inport="0"/>
          <link out="Matte" in="CelHL" inport="1"/>
          <link out="CelHL" in="HeroCut" inport="0"/>
          <link out="Matte" in="HeroCut" inport="1"/>
          <link out="HeroCut" in="HeroShadow" inport="0"/>
          <link out="HeroShadow" in="HeroGlow" inport="0"/>
          <link out="Master-P" in="ApplyMaster" inport="0"/>
          <link out="HeroGlow" in="ApplyMaster" inport="1"/>
          <link out="ApplyMaster" in="Composite" inport="0"/>
          <link out="Composite" in="Display" inport="0"/>
        </linkedlist>
      </rootgroup>
    </scene>
  </scenes>
</project>
""", encoding="utf-8")

    scene, report = harmony_import.import_harmony_scene(xstage)
    assert report.untranslated_nodes == []

    ng = scene.find("Node Graph")
    assert ng.type == "lullaby_node_graph"
    graph_xml = ng.param("graph_xml").get()
    root = ET.fromstring(graph_xml)

    nodes_by_id = {el.get("id"): el for el in root.findall("node")}
    assert nodes_by_id["ColOv"].get("effect_type") == "colour_override"
    assert nodes_by_id["CelTone"].get("effect_type") == "tone"
    assert nodes_by_id["CelHL"].get("effect_type") == "highlight"
    assert nodes_by_id["HeroCut"].get("type") == "cutter"
    assert nodes_by_id["HeroCut"].get("inverted") == "true"
    assert nodes_by_id["HeroShadow"].get("effect_type") == "drop_shadow"
    assert nodes_by_id["HeroGlow"].get("effect_type") == "glow"
    assert nodes_by_id["ApplyMaster"].get("type") == "apply_peg"
    assert nodes_by_id["Composite"].get("mode") == "passthrough"

    link_set = {(l.get("from"), l.get("to"), l.get("to_port"), l.get("kind")) for l in root.findall("link")}
    assert ("Master-P", "ApplyMaster", "0", "transform") in link_set
    assert ("HeroGlow", "ApplyMaster", "0", "image") in link_set
    assert ("Matte", "CelTone", "1", "image") in link_set
    assert ("Matte", "HeroCut", "1", "image") in link_set
    assert ("ApplyMaster", "Composite", "0", "image") in link_set
    assert ("Composite", "Display", "0", "image") in link_set


def test_harmony25_drawings_are_the_same_as_older_ones(tmp_path):
    """Harmony 25 writes an index, 64-bit sections and short chunk sizes."""
    layers = []
    for new in (False, True):
        path = tmp_path / f"drawing-{new}.tvg"
        path.write_bytes(_build_synthetic_otvg(0x11, 0x22, harmony25=new))
        scene = Scene.new(640, 360)
        created, error = harmony_tvg.decode_otvg_native(path, scene, None, scene.view_box)
        assert error is None and created == 3
        layers.append([ET.tostring(layer) for layer in scene.element.iter("layer")])
    assert layers[0] == layers[1]


@pytest.mark.parametrize("kind, passes", [
    ("CurveModule", True), ("DeformationCompositeModule", True), ("BendyBoneModule", True), ("PEG", False), ("COMPOSITE", False),
])
def test_deformers_hand_down_their_peg(kind, passes):
    assert harmony_import._passes_transform(kind) == passes


def test_harmony_effects_keep_their_animation(tmp_path):
    """T6.2: animated effects are imported as layers with the keyframes of Harmony."""
    xstage = tmp_path / "fx.xstage"
    xstage.write_text("""<?xml version="1.0" encoding="UTF-8"?>
<project source="Harmony Premium">
  <elements><element id="1" elementName="Hero" elementFolder="Hero"><drawings><dwg name="1"/></drawings></element></elements>
  <options>
    <metrics unitAspectRatioX="4" unitAspectRatioY="3" numberOfUnits="24"/>
    <resolution name="HDTV" size="640,360"/>
    <framerate val="24"/>
  </options>
  <scenes>
    <scene name="Top" nbframes="25">
      <columns>
        <column type="0" name="D" elementId="1"><elementSeq exposures="1-25" val="1" id="1"/></column>
        <column type="3" name="Rad"><points><pt constSeg="false" x="1" y="0"/><pt constSeg="false" x="13" y="8"/></points></column>
        <column type="3" name="Fade"><points><pt constSeg="true" x="1" y="0"/><pt constSeg="false" x="25" y="75"/></points></column>
        <column type="3" name="OffX"><points><pt constSeg="false" x="1" y="0"/><pt constSeg="false" x="13" y="1"/></points></column>
      </columns>
      <rootgroup name="Top">
        <nodeslist>
          <module type="READ" name="Hero"><attrs><drawing><element col="D"/></drawing></attrs></module>
          <module type="BLUR" name="Soft"><attrs><radius val="0" col="Rad"/></attrs></module>
          <module type="SHADOW" name="Cast"><attrs><offsetX val="0" col="OffX"/></attrs></module>
          <module type="FADE" name="Out"><attrs><transparency val="0" col="Fade"/></attrs></module>
          <module type="DISPLAY" name="Display"/>
        </nodeslist>
        <linkedlist>
          <link out="Hero" in="Soft" inport="0"/>
          <link out="Soft" in="Cast" inport="0"/>
          <link out="Cast" in="Out" inport="0"/>
          <link out="Out" in="Display" inport="0"/>
        </linkedlist>
      </rootgroup>
    </scene>
  </scenes>
</project>
""", encoding="utf-8")
    scene, _ = harmony_import.import_harmony_scene(xstage)
    scene.save(tmp_path / "fx.sif")
    scene = Scene.open(tmp_path / "fx.sif")

    fade = scene.find("Node Graph/Out")
    assert fade.type == "lullaby_node_params"
    assert fade.param("effect").get() == "transparency"
    keys = fade.param("opacity").waypoints()
    assert [(k.time, k.value) for k in keys] == [(0, pytest.approx(1.0)), (1, pytest.approx(0.25))]
    assert keys[0].after == "constant"
    radius = scene.find("Node Graph/Soft").param("radius").waypoints()
    assert [k.time for k in radius] == [0, 0.5]
    assert radius[0].value == 0 and radius[1].value > 0
    offset = scene.find("Node Graph/Cast").param("displacement").node
    assert len(offset.findall(".//waypoint")) == 2

    if "LULLABY_RENDER" in os.environ:
        scene.find("Node Graph/Hero/1").canvas.add_layer("circle", "Ball", {"radius": 1.0, "color": (1.0, 0.0, 0.0, 1.0)})
        scene.save(tmp_path / "fx.sif")
        pngs = []
        for frame in (0, 12, 24):
            png = tmp_path / f"fx_{frame}.png"
            subprocess.run([os.environ["LULLABY_RENDER"], "-t", "png", "--time", f"{frame}f",
                            str(tmp_path / "fx.sif"), "-o", str(png)], check=True, capture_output=True)
            pngs.append(png.read_bytes())
        assert len(set(pngs)) == 3


def test_harmony_import_preserves_group_positions_and_backdrops(tmp_path):
    """Harmony <group pos> and <backdrops> are preserved in <lullaby_graph> XML for clean Node View layout."""
    import xml.etree.ElementTree as ET
    xstage = tmp_path / "rig_backdrops.xstage"
    xstage.write_text("""<?xml version="1.0" encoding="UTF-8"?>
<project source="Harmony">
  <elements>
    <element id="1" elementName="Eye" elementFolder="Eye"/>
  </elements>
  <scenes>
    <scene name="Top">
      <resolution width="1920" height="1080" fov="41.112"/>
      <columns>
        <column type="0" name="ATV-Eye" elementId="1"/>
      </columns>
      <rootgroup name="Top">
        <nodeslist>
          <module type="COMPOSITE" name="Composite" pos="0,0,0"/>
          <module type="DISPLAY" name="Display" pos="50,50,0"/>
          <group name="Rig-G" pos="88,-149,5">
            <nodeslist>
              <module type="MULTIPORT_IN" name="Multi-Port-In" pos="0,-600,0"/>
              <module type="READ" name="Eye" pos="-200,-400,0">
                <attrs><drawing><element col="ATV-Eye"/></drawing></attrs>
              </module>
              <module type="MULTIPORT_OUT" name="Multi-Port-Out" pos="0,-200,0"/>
            </nodeslist>
            <linkedlist>
              <link out="Eye" in="Multi-Port-Out" inport="0"/>
            </linkedlist>
            <backdrops>
              <backdrop topLeft="-320,-500" bottomRight="-80,-300">
                <background color="#DCAA32FF"/>
                <title text="OLHOS "/>
                <description text="PALPEBRAS SEPARADAS "/>
              </backdrop>
            </backdrops>
          </group>
        </nodeslist>
        <linkedlist>
          <link out="Rig-G" in="Composite" inport="0"/>
          <link out="Composite" in="Display" inport="0"/>
        </linkedlist>
      </rootgroup>
    </scene>
  </scenes>
</project>
""", encoding="utf-8")

    scene, _ = harmony_import.import_harmony_scene(xstage)
    ng = scene.find("Node Graph")
    root = ET.fromstring(ng.param("graph_xml").get())

    gpos = {el.get("path"): (float(el.get("x")), float(el.get("y"))) for el in root.findall("group_pos")}
    assert gpos["Rig-G"] == (88.0, -149.0)

    bds = root.findall("backdrop")
    assert len(bds) == 1
    assert bds[0].get("group") == "Rig-G"
    assert bds[0].get("title") == "OLHOS"
    assert bds[0].get("description") == "PALPEBRAS SEPARADAS"
    assert bds[0].get("color") == "#DCAA32FF"
    assert float(bds[0].get("x")) == -320.0
    assert float(bds[0].get("y")) == -500.0
    assert float(bds[0].get("w")) == 240.0
    assert float(bds[0].get("h")) == 200.0


def test_drawing_layer_of_shared_element_and_thickness_profile(tmp_path):
    folder = tmp_path / "elements" / "Foot"
    folder.mkdir(parents=True)
    for name in ("Foot-1.tvg", "toe-1.tvg"):
        (folder / name).write_bytes(b"")
    info = {"name": "Foot", "folder": "Foot", "root_folder": "elements"}
    assert harmony_import._find_drawing_asset(tmp_path, info, "1").name == "Foot-1.tvg"
    assert harmony_import._find_drawing_asset(tmp_path, info, "1", "toe").name == "toe-1.tvg"

    def chunk(body):
        return b"tGTB" + struct.pack("<I", len(body)) + body

    def key(position, radius):
        return struct.pack("<11f", position, *([radius, 0.0, radius, 0.0, radius] * 2))

    # The first piece carries the profile of the whole line; the second one only refers to it.
    first = chunk(b"\x01" + struct.pack("<i", -1) + b"\xcf\x00" + struct.pack("<I", 2) + key(0.0, 6.0) + key(1.0, 0.0)
                  + struct.pack("<6f", 0.0, 0.0, 0.0, 0.5, 0.0, 0.0))
    second = chunk(b"\x00" + struct.pack("<i", -1) + b"\x00" + struct.pack("<6f", 0.5, 0.0, 0.0, 1.0, 0.0, 0.0))
    profiles = {}
    head = harmony_tvg._parse_thickness(first, profiles)
    tail = harmony_tvg._parse_thickness(second, profiles)
    assert head[0] == (0.0, pytest.approx(6.0)) and head[-1] == (1.0, pytest.approx(3.0))
    assert tail[0] == (0.0, pytest.approx(3.0)) and tail[-1] == (1.0, pytest.approx(0.0))
    assert harmony_tvg._parse_thickness(b"tGTB\xff", profiles) is None


def test_template_without_display_outputs_the_whole_character(tmp_path):
    (tmp_path / "scene.xstage").write_text("""<?xml version="1.0" encoding="UTF-8"?>
<project source="Harmony Premium version 22.0.0"><elements/><options/><scenes><scene name="Top" nbframes="1"><columns/>
<rootgroup name="Top"><nodeslist><group name="Rig"><nodeslist>
  <module type="READ" name="Arm"/><module type="READ" name="Eye"/><module type="READ" name="Lid"/>
  <module type="COMPOSITE" name="All"/><module type="COMPOSITE" name="Face"/>
  <module type="MULTIPORT_OUT" name="Multi-Port-Out"/>
</nodeslist><linkedlist>
  <link out="Eye" in="Face" inport="0"/><link out="Lid" in="Face" inport="1"/>
  <link out="Face" in="All" inport="0"/><link out="Arm" in="All" inport="1"/><link out="All" in="Multi-Port-Out"/>
</linkedlist></group></nodeslist><linkedlist/></rootgroup></scene></scenes></project>
""", encoding="utf-8")
    scene, _ = harmony_import.import_harmony_scene(tmp_path / "scene.xstage", decoder="")
    assert 'output="Rig/All"' in scene.find("Node Graph").param("graph_xml").get()


def test_weighted_deform_and_bone_import_zero_warnings(tmp_path):
    (tmp_path / "weighted.xstage").write_text("""<?xml version="1.0" encoding="UTF-8"?>
<project source="Harmony Premium version 22.0.0"><elements/><options/><scenes><scene name="Top" nbframes="1"><columns/>
<rootgroup name="Top"><nodeslist>
  <module type="PEG" name="Arm-P"/>
  <module type="BONEMODULE" name="Bone1"/>
  <module type="GAMEBONE" name="Bone2"/>
  <module type="WEIGHTEDDEFORM" name="Arm_WD"/>
  <module type="DEFORMATIONSWITCH" name="Arm_Switch"/>
  <module type="KINEMATICOUTPUTMODULE" name="Hand_Kin"/>
  <module type="GLUE" name="Elbow_Glue"/>
  <module type="READ" name="Arm"/>
  <module type="COMPOSITE" name="Comp"/>
  <module type="DISPLAY" name="Display"/>
</nodeslist><linkedlist>
  <link out="Arm-P" in="Bone1" inport="0"/>
  <link out="Arm-P" in="Bone2" inport="0"/>
  <link out="Bone1" in="Arm_WD" inport="0"/>
  <link out="Bone2" in="Arm_WD" inport="1"/>
  <link out="Arm_WD" in="Arm_Switch" inport="0"/>
  <link out="Arm_Switch" in="Arm" inport="0"/>
  <link out="Bone1" in="Hand_Kin" inport="0"/>
  <link out="Arm" in="Comp" inport="0"/>
  <link out="Comp" in="Display" inport="0"/>
</linkedlist></rootgroup></scene></scenes></project>
""", encoding="utf-8")
    scene, report = harmony_import.import_harmony_scene(tmp_path / "weighted.xstage", decoder="")
    assert report.untranslated_nodes == []
    gxml = scene.find("Node Graph").param("graph_xml").get()
    assert 'type="weighted_deform"' in gxml
    assert 'type="bone_deformer"' in gxml
    assert 'type="kinematic_output"' in gxml
    assert 'type="deformation_switch"' in gxml
    assert 'type="glue"' in gxml


def test_master_controller_import_zero_warnings(tmp_path):
    (tmp_path / "mc.xstage").write_text("""<?xml version="1.0" encoding="UTF-8"?>
<project source="Harmony Premium version 22.0.0"><elements/><options/><scenes><scene name="Top" nbframes="1"><columns/>
<rootgroup name="Top"><nodeslist>
  <module type="MASTERCONTROLLER" name="Head_MC"/>
  <module type="READ" name="Head"/>
  <module type="COMPOSITE" name="Comp"/>
  <module type="DISPLAY" name="Display"/>
</nodeslist><linkedlist>
  <link out="Head" in="Comp" inport="0"/>
  <link out="Comp" in="Display" inport="0"/>
</linkedlist></rootgroup></scene></scenes></project>
""", encoding="utf-8")
    scene, report = harmony_import.import_harmony_scene(tmp_path / "mc.xstage", decoder="")
    assert report.untranslated_nodes == []
    gxml = scene.find("Node Graph").param("graph_xml").get()
    assert 'type="master_controller"' in gxml
    assert 'Head_MC' in gxml


def test_write_and_scale_output_import_zero_warnings(tmp_path):
    (tmp_path / "outputs.xstage").write_text("""<?xml version="1.0" encoding="UTF-8"?>
<project source="Harmony Premium version 22.0.0"><elements/><options/><scenes><scene name="Top" nbframes="1"><columns/>
<rootgroup name="Top"><nodeslist>
  <module type="READ" name="Char"/>
  <module type="SCALEOUTPUT" name="Scale_720p"/>
  <module type="WRITE" name="Write_Char"/>
  <module type="MULTILAYERWRITE" name="MLW_Passes"/>
  <module type="DISPLAY" name="Display"/>
</nodeslist><linkedlist>
  <link out="Char" in="Scale_720p" inport="0"/>
  <link out="Scale_720p" in="Write_Char" inport="0"/>
  <link out="Char" in="MLW_Passes" inport="0"/>
  <link out="Char" in="Display" inport="0"/>
</linkedlist></rootgroup></scene></scenes></project>
""", encoding="utf-8")
    scene, report = harmony_import.import_harmony_scene(tmp_path / "outputs.xstage", decoder="")
    assert report.untranslated_nodes == []
    gxml = scene.find("Node Graph").param("graph_xml").get()
    assert 'type="write"' in gxml
    assert 'type="multi_layer_write"' in gxml
    assert 'type="scale_output"' in gxml


def test_harmony_25_chunks_without_a_size():
    # Harmony 25 writes a 2 and one more byte instead of a size for some paths and groups:
    # the path ends after its points, the group at the next group.
    from harmony_tvg import _Compact, _chunk_body, _parse_otvg_art_layer

    npts = 4
    path = struct.pack("<I", npts) + bytes([0b1001]) + b"".join(struct.pack("<ff", x, 0.0) for x in range(npts))
    data = _Compact(b"TGBP" + bytes([2, 1]) + path + b"tail")
    start, end = _chunk_body(data, 0)
    assert data[start:end] == path

    stroke_sd = b"TGSD" + bytes([1, 3]) + bytes([0, 0, 0])  # no pencil, no colours
    stroke = b"TGVS" + bytes([1, len(stroke_sd) + 1 + 4 + 2 + len(path)]) + stroke_sd + b"\x01TGBP" + bytes([2, 1]) + path
    group = struct.pack("<HI", 5, 1) + stroke
    layer = _Compact(b"TGLY" + bytes([2, 1]) + group + b"TGLY" + bytes([1, 6]) + struct.pack("<HI", 4, 0))
    groups, _ = _parse_otvg_art_layer(layer)
    assert len(groups) == 1 and len(groups[0]) == 1
    assert groups[0][0]["segments"][0][0] == (0.0, 0.0) and groups[0][0]["segments"][-1][-1] == (3.0, 0.0)


def test_static_constraint_hands_down_its_mirror(tmp_path):
    # The back limbs of a rig hang from a StaticConstraint that mirrors them: they used to come
    # out at the root, away from the body
    (tmp_path / "mirror.xstage").write_text("""<?xml version="1.0" encoding="UTF-8"?>
<project source="Harmony Premium version 22.0.0"><elements/><options/><scenes><scene name="Top" nbframes="1"><columns/>
<rootgroup name="Top"><nodeslist>
  <module type="PEG" name="Torso-P"/>
  <module type="StaticConstraint" name="Mirror"><attrs><translate><x val="-0.05"/></translate>
    <scale><separate val="true"/><x val="-1"/><y val="1"/></scale><inverted val="false"/></attrs></module>
  <module type="PEG" name="Arm-P_1"/>
  <module type="READ" name="Arm_1"/>
  <module type="COMPOSITE" name="Comp"/>
  <module type="DISPLAY" name="Display"/>
</nodeslist><linkedlist>
  <link out="Torso-P" in="Mirror"/><link out="Mirror" in="Arm-P_1"/><link out="Arm-P_1" in="Arm_1"/>
  <link out="Arm_1" in="Comp" inport="0"/><link out="Comp" in="Display" inport="0"/>
</linkedlist></rootgroup></scene></scenes></project>
""", encoding="utf-8")
    scene, report = harmony_import.import_harmony_scene(tmp_path / "mirror.xstage", decoder="")
    assert not any(kind == "StaticConstraint" for _, kind, _ in report.untranslated_nodes)

    root = scene.element
    chain = []

    def walk(e, path):
        for layer in e.findall("layer"):
            p = path + [layer.get("desc")]
            if layer.get("desc") == "Arm_1":
                chain.extend(p)
            for param in layer.findall("param"):
                for canvas in param.findall("canvas"):
                    walk(canvas, p)
    walk(root, [])
    assert chain[-4:] == ["Torso-P", "Mirror", "Arm-P_1", "Arm_1"]


def _module(kind, xml_text="<module/>"):
    return {"type": kind, "element": ET.fromstring(xml_text)}


_SWITCH = """<module><attrs><transformationnames><size val="2"/>
  <transformation1 val="1;0FF;"/><transformation2 val="2;cooked3;"/>
</transformationnames></attrs></module>"""


def test_transformation_switch_gives_each_drawing_its_deformer():
    modules = {
        "Peg": _module("PEG"),
        "A/Offset": _module("OffsetModule"), "A/Curve": _module("CurveModule"),
        "B/Offset": _module("OffsetModule"), "B/Curve": _module("CurveModule"),
        "B/Offset_1": _module("OffsetModule"), "B/Curve_1": _module("CurveModule"),
        "B/Composite": _module("DeformationCompositeModule"),
        "Switch": _module("TransformationSwitch", _SWITCH),
        "Drawing": _module("READ"),
    }
    in_edges = {
        "A/Curve": [("A/Offset", 0)],
        "B/Curve": [("B/Offset", 0)], "B/Curve_1": [("B/Offset_1", 0)],
        "B/Composite": [("B/Curve_1", 1), ("B/Curve", 0)],
        "Switch": [("Peg", 0), ("A/Curve", 1), ("B/Composite", 2)],
        "Drawing": [("Switch", 0)],
    }
    switch, units, ports = harmony_import._find_deformer_chains("Drawing", modules, in_edges)
    assert switch == "Switch"
    assert ports == {"1": 1, "0FF": 1, "2": 2, "cooked3": 2}
    assert units[1] == (None, [["A/Offset", "A/Curve"]])
    # A Deformation Composite joins two chains, in port order
    assert units[2] == ("B/Composite", [["B/Offset", "B/Curve"], ["B/Offset_1", "B/Curve_1"]])


def test_colour_selector_keeps_library_names():
    module = ET.fromstring("""<module><attrs><selectedcolors><val><![CDATA[[
      { "a" : 255, "colorId" : "0c0d770199e02d55", "name" : "Line", "r" : 119 },
      { "a" : 255, "colorId" : "ffff000000000001", "name" : "Mouth_Lip", "r" : 230 } \\]]]></val>
    </selectedcolors></attrs></module>""")
    palette = harmony_palette.HarmonyPaletteResult(
        {"0c0d770199e02d55": Ref("Line_2")}, {}, {}, (), ())
    assert harmony_import._selected_colour_names(module, palette) == ["Line_2", "Mouth_Lip"]


def test_node_turned_off_in_the_node_view_stays_off():
    """A READ turned off in Harmony's Node View (a sketch) keeps <options><disabled val="true"/>."""
    import xml.etree.ElementTree as ET
    off = ET.fromstring('<module type="READ" name="Drawing"><options><disabled val="true"/></options><attrs/></module>')
    on = ET.fromstring('<module type="READ" name="Drawing"><options><disabled val="false"/></options><attrs/></module>')
    plain = ET.fromstring('<module type="READ" name="Drawing"><attrs/></module>')
    hidden = ET.fromstring('<module type="READ" name="Drawing"><attrs><enable val="false"/></attrs></module>')
    assert not harmony_import._is_module_enabled(off)
    assert harmony_import._is_module_enabled(on)
    assert harmony_import._is_module_enabled(plain)
    assert not harmony_import._is_module_enabled(hidden)


def test_bitmap_drawing_keeps_its_proportion(tmp_path):
    """A .jpg reference image in an element folder comes in at the camera's height, not stretched."""
    import base64
    # 1x1 white baseline JPEG, then the same header with a 2000x1000 size
    jpg = base64.b64decode(
        "/9j/4AAQSkZJRgABAQEASABIAAD/2wBDAAMCAgICAgMCAgIDAwMDBAYEBAQEBAgGBgUGCQgKCgkICQkKDA8MCgsOCwkJDRENDg8QEBEQCgwSExIQEw8QEBD/"
        "wAALCAABAAEBAREA/8QAFAABAAAAAAAAAAAAAAAAAAAACf/EABQQAQAAAAAAAAAAAAAAAAAAAAD/2gAIAQEAAD8AKp//2Q==")
    sof = jpg.index(b"\xff\xc0")
    jpg = jpg[:sof + 5] + struct.pack(">HH", 1000, 2000) + jpg[sof + 9:]
    path = tmp_path / "ref-1.jpg"
    path.write_bytes(jpg)
    assert harmony_import._bitmap_size(path) == (2000, 1000)
    top_left, bottom_right = harmony_import._bitmap_corners(path, (-8.0, 4.5, 8.0, -4.5))
    assert top_left == pytest.approx((-9.0, 4.5))
    assert bottom_right == pytest.approx((9.0, -4.5))
    element = {"root_folder": "elements", "folder": "ref", "name": "ref"}
    (tmp_path / "elements" / "ref").mkdir(parents=True)
    path.rename(tmp_path / "elements" / "ref" / "ref-1.jpg")
    found = harmony_import._find_drawing_asset(tmp_path, element, "1")
    assert found is not None and found.name == "ref-1.jpg"
    assert harmony_import._bitmap_size(tmp_path / "missing.png") is None
