import os
from pathlib import Path
import stat
import subprocess
import sys

import pytest
from lullaby_sif import Ref, Scene, export_xsheet

PLUGIN_DIR = Path(__file__).resolve().parent
sys.path.insert(0, str(PLUGIN_DIR))

import harmony_import  # noqa: E402
import harmony_palette  # noqa: E402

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
          <link out="Mouth" in="Composite" inport="0"/>
          <link out="Head" in="Composite" inport="1"/>
          <link out="Body" in="Composite" inport="2"/>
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

    # Peg hierarchy and compositing order (back-to-front: Body behind Head-P; Head behind Mouth).
    char_peg = scene.find("Character-P")
    assert char_peg.type == "group"
    assert [child.name for child in char_peg.canvas.children] == ["Body", "Head-P"]
    head_peg = scene.find("Character-P/Head-P")
    assert [child.name for child in head_peg.canvas.children] == ["Head", "Mouth"]

    # Check timing on all 3 Switch Group columns via T1.4 Xsheet export!
    body_sw = scene.find("Character-P/Body")
    mouth_sw = scene.find("Character-P/Head-P/Mouth")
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

    # Companion report lists every untranslated node and skipped gradient swatch.
    text = report_path.read_text(encoding="utf-8")
    assert "Curve_Arm (CurveModule)" in text
    assert "RimGlow (GLOW)" in text
    assert "EyeCutter (CUTTER)" in text
    assert "HeadGrid_MC (MasterController)" in text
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

    body_1 = scene.find("Character-P/Body/1")
    regions = [l for l in body_1.canvas.children if l.type == "region"]
    outlines = [l for l in body_1.canvas.children if l.type == "advanced_outline"]
    assert len(regions) == 1
    assert len(outlines) == 1
    # Both fill and stroke linked directly to exported Library palette colors!
    assert regions[0].param("color").ref == Ref("Skin")
    assert outlines[0].param("color").ref == Ref("Outline")
    if mode == "json":
        assert outlines[0].element.find("param[@name='wplist']/wplist") is not None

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
    assert opened.find("Character-P/Body").type == "switch"

    # Missing file fails cleanly without traceback.
    bad = subprocess.run([sys.executable, PLUGIN, tmp_path / "missing.xstage", out_sif],
                         capture_output=True, text=True, env=env)
    assert bad.returncode != 0
    assert "Traceback" not in bad.stderr
