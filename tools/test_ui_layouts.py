"""Every workspace layout of the main window (the top-bar modes) names only panels that
exist in the other layouts, and every mode button has its layout and a Window menu entry."""
import re
from pathlib import Path

GUI = Path(__file__).resolve().parent.parent / "synfig-studio" / "src" / "gui"
SRC = (GUI / "mainwindow.cpp").read_text(encoding="utf-8")
APP = (GUI / "app.cpp").read_text(encoding="utf-8")


def layout(name):
    m = re.search(r"MainWindow::set_workspace_%s\(\)\n\{(.*?)\n\}" % name, SRC, re.S)
    assert m, name
    return m.group(1)


def books(body):
    ids = []
    for book in re.findall(r"\[book\|([a-z_|]+)\]", body):
        ids += book.split("|")
    return ids


def test_new_layouts_use_known_panels():
    known = set()
    for old in ("default", "hand_drawn", "compositing", "animating", "scripting"):
        known |= set(books(layout(old)))
    for new in ("rig", "sound"):
        ids = books(layout(new))
        assert ids and set(ids) <= known, (new, set(ids) - known)
        assert "[mainnotebook]" in layout(new)


def test_modes_have_layouts_and_menu_entries():
    modes = re.findall(r'\{ "([a-z]+)",\s+N_\("[^"]+"\),\s+N_\("[^"]+"\),\s+&MainWindow::set_workspace_([a-z_]+) \}', SRC)
    assert [m[0] for m in modes] == ["drawing", "animation", "rig", "compositing", "sound"]
    for _, fn in modes:
        assert "MainWindow::set_workspace_%s()" % fn in SRC
    for action in ("workspace-rig", "workspace-sound"):
        assert "<menuitem action='%s' />" % action in APP
        assert 'DEFINE_ACTION("%s"' % action in APP


def test_each_layout_marks_its_mode():
    for fn, mode in (("default", "animation"), ("hand_drawn", "drawing"), ("rig", "rig"),
                     ("compositing", "compositing"), ("sound", "sound")):
        assert 'sync_mode_buttons("%s")' % mode in layout(fn)


def test_animation_layout_is_stage_row_over_bottom_section():
    # Pérola Animation screen: stage row (stage, side panel, rail) on top, one bottom book
    body = layout("default")
    assert re.search(r'"\[vert\|%\d+y"\s*"\|\[mainnotebook\]"\s*"\|\[book\|timeline\|', body), body
    assert "[hor|" not in body


def test_stage_row_is_written_as_mainnotebook():
    dm = (GUI / "docks" / "dockmanager.cpp").read_text(encoding="utf-8")
    assert "widget == &App::main_window->stage_row()" in dm
    assert "Gtk::Box& row = App::main_window->stage_row();" in dm


def test_panels_outside_the_layout_open_in_the_side_panel():
    dockable = (GUI / "docks" / "dockable.cpp").read_text(encoding="utf-8")
    assert "App::main_window->show_side_panel(*this);" in dockable
    assert 'side_panel_->set_size_request(264, -1);' in SRC


def test_new_view_actions_have_placeholders_and_menu_entries():
    for action in ("toggle-light-table", "toggle-safe-area", "toggle-full-render", "reset-view",
                   "show-view-options", "show-onion-options", "show-morph-options", "show-workspace-options"):
        assert 'DEFINE_ACTION("%s"' % action in APP, action
        assert "action='%s'" % action in APP, action
