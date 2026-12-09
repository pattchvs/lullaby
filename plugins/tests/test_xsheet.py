import pytest
from lullaby_sif import Scene, Waypoint, export_xsheet, export_xsheet_file, import_xsheet, import_xsheet_file, switch_columns


def _make_scene():
    scene = Scene.new(width=320, height=180, fps=24, frames=12)
    mouth = scene.add_switch("Mouth", "X")
    for shape in ("A", "B", "X"):
        mouth.canvas.add_group(shape)
    mouth.param("layer_name").set_waypoints([
        Waypoint(0.0, "X", "constant", "constant"),
        Waypoint(scene.seconds(3), "A", "constant", "constant"),
        Waypoint(scene.seconds(7), "B", "constant", "constant"),
        Waypoint(scene.seconds(10), "X", "constant", "constant"),
    ])
    eyes = scene.add_switch("Eyes", "Open")
    eyes.canvas.add_group("Open")
    eyes.canvas.add_group("Closed")
    return scene


def test_export_and_import_roundtrip_is_identical(tmp_path):
    scene = _make_scene()
    before = tmp_path / "before.sif"
    scene.save(before)

    csv_path = tmp_path / "shot.csv"
    export_xsheet_file(scene, csv_path)
    text = csv_path.read_text(encoding="utf-8")
    lines = text.splitlines()
    assert lines[0] == "Frame,Mouth,Eyes"
    assert lines[1] == "0,X,Open"
    assert lines[2] == "1,,"
    assert lines[4] == "3,A,"
    assert lines[8] == "7,B,"
    assert lines[11] == "10,X,"
    assert len(lines) == 13  # header + frames 0..11

    report = import_xsheet_file(scene, csv_path)
    assert report.updated == ("Mouth", "Eyes")
    assert report.ignored_columns == ()
    after = tmp_path / "after.sif"
    scene.save(after)
    assert after.read_bytes() == before.read_bytes()


def test_libreoffice_semicolon_bom_holds_and_notes_column():
    scene = _make_scene()
    # LibreOffice pt_BR often exports with ';', CRLF, BOM, repeated cells, and a Notes column.
    csv_text = (
        "Quadro;Mouth;Eyes;Notas\r\n"
        "0;X;Open;inicio\r\n"
        "1;;;\r\n"
        "2;A;Open;\r\n"
        "3;A;Closed;piscada\r\n"
        "5;B;Open;\r\n"
        "8;-;;esconde boca\r\n"
    )
    report = import_xsheet(scene, csv_text)
    assert report.updated == ("Mouth", "Eyes")
    assert report.ignored_columns == ("Notas",)

    mouth_wps = [(scene.frame(w.time), w.value, w.before, w.after) for w in scene.find("Mouth").param("layer_name").waypoints()]
    assert mouth_wps == [
        (0, "X", "constant", "constant"),
        (2, "A", "constant", "constant"),
        (5, "B", "constant", "constant"),
        (8, "", "constant", "constant"),
    ]
    eyes_wps = [(scene.frame(w.time), w.value, w.before, w.after) for w in scene.find("Eyes").param("layer_name").waypoints()]
    assert eyes_wps == [
        (0, "Open", "constant", "constant"),
        (3, "Closed", "constant", "constant"),
        (5, "Open", "constant", "constant"),
    ]


def test_duplicate_switch_names_disambiguated_by_path():
    scene = Scene.new(width=320, height=180, fps=24, frames=6)
    hero = scene.add_group("Hero")
    villain = scene.add_group("Villain")
    hero.canvas.add_switch("Mouth", "A")
    villain.canvas.add_switch("Mouth", "B")

    cols = [name for name, _ in switch_columns(scene)]
    assert cols == ["Hero/Mouth", "Villain/Mouth"]

    exported = export_xsheet(scene)
    assert exported.splitlines()[0] == "Frame,Hero/Mouth,Villain/Mouth"

    # Ambiguous short name fails cleanly.
    with pytest.raises(ValueError, match="multiple Switch Groups"):
        import_xsheet(scene, "Frame,Mouth\n0,A\n")


@pytest.mark.parametrize("bad_csv, message", [
    ("", "empty"),
    ("Frame\n0\n", "at least one"),
    ("Time,Mouth\n0,A\n", "First column"),
    ("Frame,Unknown\n0,A\n", "Unknown Switch Group"),
    ("Frame,Notes\n0,hi\n", "No Switch Group columns"),
    ("Frame,Mouth\nabc,A\n", "integer frame number"),
    ("Frame,Mouth\n", "no frame rows"),
])
def test_import_xsheet_errors(bad_csv, message):
    scene = _make_scene()
    with pytest.raises(ValueError, match=message):
        import_xsheet(scene, bad_csv)


def test_import_missing_file(tmp_path):
    with pytest.raises(ValueError, match="not found"):
        import_xsheet_file(_make_scene(), tmp_path / "nope.csv")


def test_drawing_clone_is_a_column():
    scene = Scene.new(width=320, height=180, fps=24, frames=6)
    scene.add_switch("Hand", "1")
    clone = scene.add_switch("Copy", "2")
    clone.element.set("type", "lullaby_drawing_clone")
    assert sorted(name for name, _ in switch_columns(scene)) == ["Copy", "Hand"]
    import_xsheet(scene, "Frame,Copy\n0,2\n3,1\n")
    assert [wp.value for wp in clone.param("layer_name").waypoints()] == ["2", "1"]
