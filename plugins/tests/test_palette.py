import pytest
from lullaby_sif import (Palette, PaletteEntry, Ref, Scene, Waypoint, animated, export_names, link_palette, load_palette,
                         swap_palette)

DAY_GPL = """GIMP Palette
Name: Lullaby Day
Columns: 4
# Brand colors
115 167 179\tSky
229 150 196 Pink
 31  58  66 Ink
"""

NIGHT_GPL = """GIMP Palette
Name: Lullaby Night
# Cooler night version
 28  44  68 Sky
120  80 128 Pink
 12  18  28 Ink
"""

SUNSET_GPL = """GIMP Palette
Name: Lullaby Sunset
230 140 100 Sky
210 110 130 Pink
 48  24  38 Ink
"""

DAY_SPAL = """SYNFIGPAL1.0
Lullaby Day SPAL
Sky
0.450980
0.654902
0.701961
1.000000
Pink
0.898039
0.588235
0.768627
1.000000
Ink
0.121569
0.227451
0.258824
1.000000
Ink Shadow
0.121569
0.227451
0.258824
0.500000
"""


def test_load_gpl(tmp_path):
    path = tmp_path / "day.gpl"
    path.write_bytes(("\ufeff\r\n" + DAY_GPL.replace("\n", "\r\n")).encode("utf-8"))
    palette = load_palette(path)
    assert palette.name == "Lullaby Day"
    assert [entry.name for entry in palette.entries] == ["Sky", "Pink", "Ink"]
    assert palette.entries[0].color == pytest.approx((115 / 255, 167 / 255, 179 / 255, 1.0))


def test_load_spal(tmp_path):
    path = tmp_path / "day.spal"
    path.write_text(DAY_SPAL + "\n\n", encoding="utf-8")
    palette = load_palette(path)
    assert palette.name == "Lullaby Day SPAL"
    assert [entry.name for entry in palette.entries] == ["Sky", "Pink", "Ink", "Ink Shadow"]
    assert palette.entries[3].color == pytest.approx((0.121569, 0.227451, 0.258824, 0.5))


def test_load_spal_single_line_channels(tmp_path):
    path = tmp_path / "compact.spal"
    path.write_text("SYNFIGPAL1.0\nCompact\nRed\n1 0 0 1\n", encoding="utf-8")
    palette = load_palette(path)
    assert palette.entries[0] == PaletteEntry("Red", (1.0, 0.0, 0.0, 1.0))


@pytest.mark.parametrize("name, content, message", [
    ("bad.txt", "hello\n", "unsupported palette"),
    ("bad.gpl", "Not a palette\n", "valid GIMP palette"),
    ("empty.gpl", "GIMP Palette\nName: Empty\n# only comments\n", "no colors"),
    ("range.gpl", "GIMP Palette\n300 0 0 TooBright\n", "between 0 and 255"),
    ("line.gpl", "GIMP Palette\nred green blue\n", "invalid color entry"),
    ("bad.spal", "WRONG\nName\n", "valid Synfig/Lullaby palette"),
    ("short.spal", "SYNFIGPAL1.0\n", "no colors"),
    ("empty.spal", "SYNFIGPAL1.0\nEmpty\n", "no colors"),
    ("cut.spal", "SYNFIGPAL1.0\nCut\nRed\n1.0\n0.0\n", "incomplete color"),
    ("nan.spal", "SYNFIGPAL1.0\nBad\nRed\n1.0\noops\n0.0\n1.0\n", "expected a color number"),
])
def test_load_palette_errors(tmp_path, name, content, message):
    path = tmp_path / name
    path.write_text(content, encoding="utf-8")
    with pytest.raises(ValueError, match=message):
        load_palette(path)


def test_load_missing_file(tmp_path):
    with pytest.raises(ValueError, match="not found"):
        load_palette(tmp_path / "missing.gpl")


def test_export_names_sanitizes_and_deduplicates():
    palette = Palette("Test", (
        PaletteEntry("", (1, 0, 0, 1)),
        PaletteEntry("Untitled", (0, 1, 0, 1)),
        PaletteEntry("1st Shadow", (0, 0, 1, 1)),
        PaletteEntry("Shadow", (0.1, 0.1, 0.1, 1)),
        PaletteEntry("Shadow", (0.2, 0.2, 0.2, 1)),
    ))
    names = [name for name, _ in export_names(palette)]
    assert names == ["color_1", "color_2", "_1st_Shadow", "Shadow", "Shadow_2"]
    prefixed = [name for name, _ in export_names(palette, prefix="Hero")]
    assert prefixed == ["Hero_color_1", "Hero_color_2", "Hero_1st_Shadow", "Hero_Shadow", "Hero_Shadow_2"]


def test_link_palette_gpl_tolerance_and_alpha(palette_scene, tmp_path):
    gpl = tmp_path / "day.gpl"
    gpl.write_text(DAY_GPL, encoding="utf-8")
    day = load_palette(gpl)

    # Zero tolerance links exact matches only (Cheek is slightly off, Shadow has alpha 0.5).
    strict = Scene.open(palette_scene)
    report = link_palette(strict, day, tolerance=0.0)
    assert report.exported == ("Sky", "Pink", "Ink")
    assert report.linked == 3
    assert strict.find("Sky").param("color").ref == Ref("Sky")
    assert strict.find("Character/Body Fill").param("color").ref == Ref("Pink")
    assert strict.find("Character/Body Line").param("color").ref == Ref("Ink")
    assert strict.find("Character/Cheek").param("color").ref is None
    assert strict.find("Character/Shadow").param("color").ref is None
    assert strict.find("Character/Accent").param("color").ref is None

    # 2% tolerance also links Cheek to Pink, while still protecting Shadow's 0.5 alpha.
    scene = Scene.open(palette_scene)
    report = link_palette(scene, day, tolerance=0.02)
    assert report.linked == 4
    assert scene.find("Character/Cheek").param("color").ref == Ref("Pink")
    assert scene.find("Character/Shadow").param("color").ref is None


def test_link_palette_spal_matches_alpha(palette_scene, tmp_path):
    spal = tmp_path / "day.spal"
    spal.write_text(DAY_SPAL, encoding="utf-8")
    scene = Scene.open(palette_scene)
    report = link_palette(scene, load_palette(spal), tolerance=0.02)
    assert report.exported == ("Sky", "Pink", "Ink", "Ink_Shadow")
    assert report.linked == 5
    assert scene.find("Character/Shadow").param("color").ref == Ref("Ink_Shadow")


def test_link_palette_selection_scope_and_idempotence(palette_scene, tmp_path):
    gpl = tmp_path / "day.gpl"
    gpl.write_text(DAY_GPL, encoding="utf-8")
    day = load_palette(gpl)

    scene = Scene.open(palette_scene)
    character = scene.find("Character")
    first = link_palette(scene, day, tolerance=0.02, prefix="Hero", layers=[character])
    assert first.exported == ("Hero_Sky", "Hero_Pink", "Hero_Ink")
    assert first.linked == 3
    assert scene.find("Sky").param("color").ref is None
    assert scene.find("Character/Body Fill").param("color").ref == Ref("Hero_Pink")

    # Add a new drawing with the same color and link again: reuses exports, links only the new layer.
    extra = character.canvas.add_layer("circle", "Ear", {"color": (229 / 255, 150 / 255, 196 / 255, 1.0), "radius": 0.1})
    second = link_palette(scene, day, tolerance=0.02, prefix="Hero", layers=[character])
    assert second.exported == ()
    assert second.reused == ("Hero_Sky", "Hero_Pink", "Hero_Ink")
    assert second.linked == 1
    assert extra.param("color").ref == Ref("Hero_Pink")


def test_link_palette_leaves_animated_colors_and_checks_collisions(palette_scene, tmp_path):
    gpl = tmp_path / "day.gpl"
    gpl.write_text(DAY_GPL, encoding="utf-8")
    day = load_palette(gpl)

    scene = Scene.open(palette_scene)
    scene.find("Character/Accent").set("color", animated("color", [
        Waypoint(0, (229 / 255, 150 / 255, 196 / 255, 1.0)),
        Waypoint(1, (1.0, 1.0, 1.0, 1.0)),
    ]))
    link_palette(scene, day, tolerance=0.02)
    assert scene.find("Character/Accent").param("color").is_animated
    assert scene.find("Character/Accent").param("color").ref is None

    collision = Scene.open(palette_scene)
    collision.export("Sky", 1.0)
    with pytest.raises(ValueError, match="non-color"):
        link_palette(collision, day)
    assert "Pink" not in collision.library()

    with pytest.raises(ValueError, match="tolerance"):
        link_palette(scene, day, tolerance=1.5)


def test_swap_palette_roundtrip_and_non_constant_protection(palette_scene, tmp_path):
    day_path, night_path, sunset_path = tmp_path / "day.gpl", tmp_path / "night.gpl", tmp_path / "sunset.gpl"
    day_path.write_text(DAY_GPL, encoding="utf-8")
    night_path.write_text(NIGHT_GPL, encoding="utf-8")
    sunset_path.write_text(SUNSET_GPL, encoding="utf-8")
    day, night, sunset = map(load_palette, (day_path, night_path, sunset_path))

    scene = Scene.open(palette_scene)
    link_palette(scene, day, tolerance=0.02)
    baseline = tmp_path / "baseline.sif"
    scene.save(baseline)
    baseline_bytes = baseline.read_bytes()

    # Swap twice, then back to day: XML must match the original linked scene byte for byte.
    r1 = swap_palette(scene, night)
    assert r1.updated == ("Sky", "Pink", "Ink")
    assert r1.missing == ()
    assert scene.exported("Pink").get() == pytest.approx((120 / 255, 80 / 255, 128 / 255, 1.0), abs=1e-6)

    r2 = swap_palette(scene, sunset)
    assert r2.updated == ("Sky", "Pink", "Ink")
    assert scene.exported("Sky").get() == pytest.approx((230 / 255, 140 / 255, 100 / 255, 1.0), abs=1e-6)

    r3 = swap_palette(scene, day)
    assert r3.updated == ("Sky", "Pink", "Ink")
    after = tmp_path / "after.sif"
    scene.save(after)
    assert after.read_bytes() == baseline_bytes

    # Animated exported color is skipped instead of overwritten.
    scene.exported("Sky").set_waypoint(0.5, (0.0, 0.0, 0.0, 1.0))
    r4 = swap_palette(scene, night)
    assert r4.skipped == ("Sky",)
    assert r4.updated == ("Pink", "Ink")
    assert scene.exported("Sky").is_animated
