"""Every workspace layout of the main window (the top-bar modes) names only panels that
exist in the other layouts, and every mode button has its layout and a Window menu entry."""
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
GUI = ROOT / "synfig-studio" / "src" / "gui"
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
    # the Pérola screens' own panels, and one the old Compositing layout had
    known |= {"node_props", "effects", "camera_props", "children", "depth_view", "mouths", "sound_props"}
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
    assert re.search(r'"\[vert\|%\d+y"\s*"\|\[mainnotebook\]"\s*"\|\[mesa\|\[book\|timeline\|xsheet\|node_view\|curves\|', body), body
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


def test_mesa_is_read_and_written_by_the_layout():
    dm = (GUI / "docks" / "dockmanager.cpp").read_text(encoding="utf-8")
    assert 'x.substr(0, 6) == "[mesa|"' in dm
    assert 'write_string(x, "[mesa|");' in dm


def test_mesa_has_the_twelve_tools_of_the_design():
    mesa = (GUI / "mesa.cpp").read_text(encoding="utf-8")
    tools = mesa[mesa.index("const ToolDef kTools[]"):mesa.index("const ToolDef kCompositingTools[]")]
    ids = re.findall(r'\{ "([a-z]+)",\s+N_\("[^"]+"\),\s+"[a-z_]+",\s+"tool-', tools)
    assert ids == ["select", "transform", "brush", "pencil", "eraser", "fill", "eyedrop",
                   "text", "shapes", "cut", "skeleton", "pivot"]
    assert '{"<Mod1>s",       "<Actions>/mainwindow/set-tool-select"}' in APP  # Harmony: Alt+S


def test_timeline_draws_the_perola_tracks():
    tl = (GUI / "docks" / "dock_timeline.cpp").read_text(encoding="utf-8")
    # one curve per layer through its keys, ease half moons, design row sizes
    assert "void draw_curve(" in tl and "INTERPOLATION_HALT" in tl
    assert "kRowH = 30, kSelRowH = 48" in tl
    # the classic toolbar is hidden; its commands live on the header menu
    assert "void show_header_menu(GdkEventButton* event)" in tl
    for cmd in ("Centre on Selection", "Sound in Playback", "Scrub Sound", "Expand All",
                "Collapse All", "Thumbnails", "Unused Drawings..."):
        assert '_("%s")' % cmd in tl, cmd
    assert '_("Opacity...")' in tl


def test_xsheet_is_drawn_like_the_perola_screen():
    xs = (GUI / "docks" / "dock_xsheet.cpp").read_text(encoding="utf-8")
    # cards in the header, a taller row for the current frame, columns of their own widths
    assert "constexpr int HEADER_H = 140;" in xs
    assert "int row_at(double content_y) const" in xs and "int col_at(double content_x) const" in xs
    assert "static bool is_mouth(const XsheetColumn& column)" in xs
    # the design's head: hold, clear and new column; the filter and insert mode move to menus
    for text in ('_("New Column")', '_("Filter Columns...")', '_("Insert Mode (Insert)")'):
        assert text in xs, text
    mesa = (GUI / "mesa.cpp").read_text(encoding="utf-8")
    # the Xsheet stands beside the stage and the mesa keeps only its two rows
    assert 'dock == "xsheet"' in mesa and "set_collapsed(true)" in mesa
    main = (GUI / "mainwindow.cpp").read_text(encoding="utf-8")
    assert 'dockable.get_name() == "xsheet"' in main


def test_wide_and_compact_sizes_of_the_design():
    main = (GUI / "mainwindow.cpp").read_text(encoding="utf-8")
    # the areas stand 8 px apart on the background colour, with rounded corners
    assert "round_corners(*main_dock_book_, 28)" in main and "round_corners(*side_panel_, 28)" in main
    assert "mesa_->set_wide(wide)" in main
    css = (GUI / "resources" / "css" / "lullaby.css").read_text(encoding="utf-8")
    assert ".lb-stage-row { background-color: @lb_fundo; }" in css
    assert ".lb-mesa.largo button.lb-ferramenta { min-width: 86px; min-height: 64px; }" in css
    assert ".lb-rail-btn.aberto .lb-rail-pill { background-color: @lb_azul_tom;" in css
    mesa = (GUI / "mesa.cpp").read_text(encoding="utf-8")
    for text in ('N_("Position X")', 'N_("Position Y")', '_("Mirror")', '_("Reset Pivot")'):
        assert text in mesa, text
    # beside the Xsheet the stage shows its toggles in one row at the top right
    cv = (GUI / "canvasview.cpp").read_text(encoding="utf-8")
    assert "signal_wide_panel().connect" in cv
    ruler = (GUI / "widgets" / "widget_ruler.cpp").read_text(encoding="utf-8")
    assert "themed ? 60.0 : 50.0" in ruler


def test_drawing_mode_is_the_focus_screen():
    main = (GUI / "mainwindow.cpp").read_text(encoding="utf-8")
    # Drawing: stage, the colours beside it and the drawing bar; Tab goes in and out
    assert "void\nMainWindow::set_drawing_focus(bool on)" in main
    assert "key_event->keyval == GDK_KEY_Tab" in main
    assert "palette_column_ = manage(new PaletteColumn());" in main
    mesa = (GUI / "mesa.cpp").read_text(encoding="utf-8")
    for text in ('N_("Size")', 'N_("Opacity")', '_("Show All")', '_("Onion skin")'):
        assert text in mesa, text
    assert 'for (const char* want : { "pencil", "brush", "eraser", "fill", "eyedrop" })' in mesa
    column = (GUI / "palettecolumn.cpp").read_text(encoding="utf-8")
    # the scalloped disc of the current colour comes from the design, read without the locale
    assert "double\nread_number(const char*& p)" in column and "std::strtod(" not in column
    palette = (GUI / "modules" / "mod_palette" / "dock_paledit.cpp").read_text(encoding="utf-8")
    assert '"#D94F45", "#F7E7CF", "#F0B035"' in palette
    work = (GUI / "workarea.cpp").read_text(encoding="utf-8")
    assert "WorkArea::set_focus_mode(bool focus)" in work


def test_rig_screen_has_nodes_stage_and_node_properties():
    main = (GUI / "mainwindow.cpp").read_text(encoding="utf-8")
    # Rig (screen 05): nodes on the left, the stage over Node Properties on the right
    assert '"|[book|node_view]"' in main and '"|[book|node_props]"' in main
    assert 'mode_ == "rig" && dockable.get_name() == "tool_options"' in main
    app = (GUI / "app.cpp").read_text(encoding="utf-8")
    assert "dock_manager->register_dockable(*dock_node_props);" in app
    props = (GUI / "docks" / "dock_nodeprops.cpp").read_text(encoding="utf-8")
    for text in ('N_("Position X")', 'N_("Position Z")', 'N_("Rotation")', 'N_("Scale Y")',
                 'N_("New Bone")', 'N_("Link Drawing")', 'N_("Reset pose")', '"ValueDescBoneLink"'):
        assert text in props, text
    # numbers are read without the locale
    assert "strtod(" not in props.replace("No strtod", "")
    mesa = (GUI / "mesa.cpp").read_text(encoding="utf-8")
    assert '_("Influence")' in mesa and "Mesa::set_rig(bool rig)" in mesa
    nodes = (GUI / "docks" / "dock_nodeview.cpp").read_text(encoding="utf-8")
    # the node view of the design: left to right, cards per kind, a head with filter and legend
    for text in ("static bool perola_nodes()", "bool draw_perola(", "void build_perola_head()",
                 '_("Filter nodes")', '_("Make nodes from the layers")', '_("Group, %d nodes")'):
        assert text in nodes, text


def test_rotation_limit_uses_synfig_range_node():
    props = (GUI / "docks" / "dock_nodeprops.cpp").read_text(encoding="utf-8")
    # the limit is Synfig's own Range node on the angle of a composite transformation,
    # so scenes with limits still open in Synfig 1.4
    assert 'convert(cv, synfigapp::ValueDesc(l, "transformation"), "composite")' in props
    assert '"angle")), "range")' in props
    assert '_("Rotation limit")' in props and '"ValueDescDisconnect"' in props


def test_compositing_screen_has_effects_camera_and_tools():
    main = (GUI / "mainwindow.cpp").read_text(encoding="utf-8")
    # Compositing (screen 10): the stage, then Effects and Camera beside it, the mesa below
    assert '"|[hor|%51x|[book|effects]|[book|camera_props]]"' in main
    assert 'mesa().set_compositing(mode == "compositing")' in main
    app = (GUI / "app.cpp").read_text(encoding="utf-8")
    assert "register_dockable(*dock_effects);" in app and "register_dockable(*dock_camera_props);" in app
    effects = (GUI / "docks" / "dock_effects.cpp").read_text(encoding="utf-8")
    for text in ('N_("Night Colour")', 'N_("Fog")', 'N_("Soft glow")', 'N_("Vignette")', '"lullaby_glow"',
                 'N_("Add up")', 'N_("Screen")', 'N_("Multiply")', '"LayerActivate"'):
        assert text in effects, text
    camera = (GUI / "docks" / "dock_cameraprops.cpp").read_text(encoding="utf-8")
    for text in ('N_("Field (FOV)")', 'N_("Tilt")', '"depth_of_field"', 'N_("Aperture")', '"lullaby_particles"',
                 'N_("Wind")'):
        assert text in camera, text
    mesa = (GUI / "mesa.cpp").read_text(encoding="utf-8")
    for text in ('"tool-camera"', '"tool-light"', '"tool-mask"', '"tool-particles"', '_("Preview quality")'):
        assert text in mesa, text
    # the slider row of the design is shared
    assert (GUI / "lullaby_slider.h").exists()


def test_compositing_depth_view_and_before_after_compare():
    main = (GUI / "mainwindow.cpp").read_text(encoding="utf-8")
    assert '"|[mesa|[book|depth_view|timeline|' in main
    depth = (GUI / "docks" / "dock_depthview.cpp").read_text(encoding="utf-8")
    # cards move on Z with a drag; a click puts the camera's focus on the plane
    for text in ('"z_depth"', '"focus_z"', "PassiveGrouper", "kMaxThumbs", "const double kZNear = 6, kZFar = -4;"):
        assert text in depth, text
    mesa = (GUI / "mesa.cpp").read_text(encoding="utf-8")
    assert '{ "depth_view", N_("Depth"),   "primeiro" },' in mesa
    compare = (GUI / "stage_compare.cpp").read_text(encoding="utf-8")
    for text in ('_("Without effects")', '_("With effects")', "Dock_Effects::is_effect", "kMaxWidth",
                 "get_background_pattern()"):
        assert text in compare, text
    # one render helper for previews in panels, software only (the same on every machine)
    render = (GUI / "lullaby_render.h").read_text(encoding="utf-8")
    assert 'get_renderer("software")' in render


def test_sound_screen_has_mouths_and_speech_panels():
    main = (GUI / "mainwindow.cpp").read_text(encoding="utf-8")
    assert '"|[hor|%51x|[book|mouths]|[book|sound_props]]"' in main
    assert 'split_beside("mouths", 540.0 / 1032.0, 340);' in main
    app = (GUI / "app.cpp").read_text(encoding="utf-8")
    assert "register_dockable(*dock_mouths);" in app and "register_dockable(*dock_sound_props);" in app
    mouths = (GUI / "docks" / "dock_mouths.cpp").read_text(encoding="utf-8")
    # a click changes the mouth of the stretch: its waypoint, without the animation mode
    assert '"WaypointSetSmart"' in mouths and "grid_->set_max_children_per_line(4);" in mouths
    # The mouth chart is found by name, not by whatever drawing is selected
    assert 'RigParts::of(l) == "mouth"' in mouths and "looks_like_mouth(up)" in mouths
    speech = (GUI / "docks" / "dock_soundprops.cpp").read_text(encoding="utf-8")
    for text in ('N_("Portuguese")', 'N_("English")', 'N_("Spanish")', '_("Detect Mouths")', '"pocketSphinx"',
                 '"phonetic"', '"--extendedShapes", "GHX"', '"LULLABY_RHUBARB"', "set_sound_scrubbing_enabled",
                 "INTERPOLATION_CONSTANT", '"ValueDescConnect"'):
        assert text in speech, text
    # fades are waypoints of the volume, and the sound layer plays them
    core = (ROOT / "synfig-core" / "src" / "synfig" / "layers" / "layer_sound.cpp").read_text(encoding="utf-8")
    assert "PlayOptions(delay + crop_start, volume, crop_start, crop_end, fade_in, fade_out)" in core


def test_rhubarb_lookup_matches_the_lip_sync_plugin():
    speech = (GUI / "docks" / "dock_soundprops.cpp").read_text(encoding="utf-8")
    plugin = (ROOT / "plugins" / "lipsync-audio" / "lipsync.py").read_text(encoding="utf-8")
    for folder in ('"windows", "win64", "win32"', '"macos", "darwin", "osx"', '"linux"'):
        assert folder in speech and folder.replace('"', '"') in plugin.replace("'", '"'), folder


def test_sound_screen_tracks_in_the_timeline():
    timeline = (GUI / "docks" / "dock_timeline.cpp").read_text(encoding="utf-8")
    # the speech, its mouths, then the other sounds; M mutes, S plays one alone
    for text in ("void add_sound_rows()", 'if (row.kind == 1) return wide() ? 104 : 78;',
                 'if (row.kind == 2) return wide() ? 74 : 56;', 'if (row.kind == 3) return wide() ? 44 : 34;',
                 '"#EE9A8D", "#7FB6DC", "#E8C173"', '"LayerActivate"', '_("Tracks")', 'mode == "sound"'):
        assert text in timeline, text
    # a switch has no delay: read it only where it is a time
    assert "dv.get_type() == type_time" in timeline


def test_sound_screen_mesa_tools():
    mesa = (GUI / "mesa.cpp").read_text(encoding="utf-8")
    # screen 11: Select, Cut, Trim, Volume, Fade, Marker, Record; Start, Length, Import Sound
    for text in ('"select"', '"cut"', '"trim"', '"volume"', '"fade"', '"marker"', '"record"',
                 'N_("Start")', 'N_("Sound length")', '_("Import Sound")', "Mesa::set_sound(bool on)",
                 '"KeyframeAdd"', "Gtk::FileChooserNative::create"):
        assert text in mesa, text
    icons = (GUI / "lullaby_icons.h").read_text(encoding="utf-8")
    for name in ("tool-trim", "tool-volume", "tool-fade", "tool-marker", "tool-record"):
        assert '"%s"' % name in icons, name
    main = (GUI / "mainwindow.cpp").read_text(encoding="utf-8")
    assert 'set_sound(mode == "sound")' in main
    # no Dialog::run(): GTK 4 ready
    assert ".run()" not in mesa


def test_sound_cut_and_trim_keep_the_file_format():
    props = (GUI / "docks" / "dock_soundprops.cpp").read_text(encoding="utf-8")
    # a cut is a second sound layer on the same file; each piece is silent outside its part
    for text in ("Dock_SoundProps::split(", "Dock_SoundProps::trim_end(", 'add_layer_to("sound"',
                 '"ValueDescConnect"', "INTERPOLATION_LINEAR"):
        assert text in props, text
    core = (ROOT / "synfig-core" / "src" / "synfig" / "layers" / "layer_sound.cpp").read_text(encoding="utf-8")
    assert "crop_start" in core
    # pieces of one file are one track in the timeline
    timeline = (GUI / "docks" / "dock_timeline.cpp").read_text(encoding="utf-8")
    assert "std::vector<Layer::Handle> parts;" in timeline


def test_sound_recorder_isolates_each_system():
    rec = (GUI / "sound_recorder.cpp").read_text(encoding="utf-8")
    # what differs per system lives in input_args(): PulseAudio, AVFoundation, DirectShow
    for text in ('"pulse"', '"avfoundation"', '"dshow"', "#if defined(_WIN32)", "#elif defined(__APPLE__)"):
        assert text in rec, text
    assert "sound_recorder.cpp" in (GUI / "CMakeLists.txt").read_text(encoding="utf-8")


def test_export_panel_matches_screen_07():
    panel = (GUI / "export_panel.cpp").read_text(encoding="utf-8")
    # four kinds, their formats, size, range, destination, sound, transparency, progress, ready
    for text in ('N_("Video")', 'N_("GIF")', 'N_("Sequence")', 'N_("Sprite sheet")',
                 '"mp4_h264"', '"mov_prores"', '"webm_alpha"', '"png_seq"', '"exr_seq"', '"tga_seq"',
                 '"tiff_seq"', '"psd_seq"', '"spritesheet"', "{ 1920, 1080 }, { 1280, 720 }, { 3840, 2160 }",
                 'N_("Size")', 'N_("Range")', 'N_("Destination")', 'N_("Include sound")', 'N_("Transparent background")',
                 '_("You can keep animating while it exports.")', '_("File ready")', '"prores_4444"',
                 "params.with_sound", "TARGET_ALPHA_MODE_FILL", "new AsyncRenderer(target, nullptr)"):
        assert text in panel, text
    # the sheet target keeps everything in memory: the panel checks its size first
    assert "pixels > 10000000.0" in panel
    main = (GUI / "mainwindow.cpp").read_text(encoding="utf-8")
    assert "show_export_panel(!export_panel_->get_visible())" in main and "mesa().show_tools(false);" in main
    css = (GUI / "resources" / "css" / "lullaby.css").read_text(encoding="utf-8")
    for text in (".lb-exportar {", "button.lb-exportar-tipo.ativo", ".lb-exportar-rodando", ".lb-exportar-pronto"):
        assert text in css, text
    assert ".run()" not in panel


def test_movie_target_can_leave_the_sound_out():
    core = ROOT / "synfig-core" / "src"
    assert "bool with_sound = true;" in (core / "synfig" / "targetparam.h").read_text(encoding="utf-8")
    ffmpeg = (core / "modules" / "mod_ffmpeg" / "trgt_ffmpeg.cpp").read_text(encoding="utf-8")
    assert "!with_sound_" in ffmpeg and '"yuva444p10le"' in ffmpeg


def test_whats_new_matches_screen_12():
    dialog = (GUI / "dialogs" / "dialog_whatsnew.cpp").read_text(encoding="utf-8")
    # banner art, version, name; tabs with counts; highlight cards; rows with badges and See; footer
    for text in ('get_image_path("whatsnew-banner.png")', '_("What\'s new in version %s")', '_("See")',
                 '_("Show at each version")', '_("Older versions")', '_("Start animating")',
                 '"#E596C4", "#73A7B3", "#9BD3AE"', "gtk_event_controller_key_new", "go_to(target)"):
        assert text in dialog, text
    assert ".run()" not in dialog
    assert (ROOT / "synfig-studio" / "images" / "lullaby" / "whatsnew-banner.png").is_file()
    import re
    version = re.search(r'set\(LULLABY_VERSION "([^"]+)"\)', (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")).group(1)
    for name in ("CHANGELOG.en.md", "CHANGELOG.pt_BR.md"):
        log = (ROOT / "docs" / "changelog" / name).read_text(encoding="utf-8")
        newest = log[log.index("\n## "):].split("\n## ")[1]
        assert newest.startswith(version + " "), name
        # the first heading holds the three highlight cards
        heads = [l for l in newest.splitlines() if l.startswith("### ")]
        first = newest.split("\n### ")[1].split("\n### ")[0]
        assert len(heads) == 4 and first.count("\n- {") == 3, name


def test_welcome_screen_matches_screen_01():
    welcome = (GUI / "welcome_screen.cpp").read_text(encoding="utf-8")
    # formats with their sizes, fps row, create; open and learn; recents with thumbnails; highlights; credit
    for text in ('N_("Full HD"), 1920, 1080', 'N_("4K"), 3840, 2160', 'N_("Cinema 2K"), 2048, 1080',
                 'N_("Vertical"), 1080, 1920', 'N_("Square"), 1080, 1080', '_("What shall we animate today?")',
                 '_("Create Project")', '_("Open File")', '_("Learn")', 'N_("Continue where you left off")',
                 'N_("New in this version")', '_("See All")', '_("Based on Synfig Studio. GPL-3.0 license.")',
                 "render_layers", "App::new_instance()"):
        assert text in welcome, text
    for image in ("welcome-art.png", "welcome-logo.png"):
        assert (ROOT / "synfig-studio" / "images" / "lullaby" / image).is_file()
    main = (GUI / "mainwindow.cpp").read_text(encoding="utf-8")
    assert 'root_stack_->add(*welcome_, "welcome")' in main
    assert "signal_instance_deleted().connect" in main
    # the app opens on the welcome screen instead of an empty scene
    app = (GUI / "app.cpp").read_text(encoding="utf-8")
    assert "main_window->show_welcome(true);" in app


def test_popovers_are_related_after_construction():
    # gtkmm 3.24's Popover(Widget&) keeps no reference of its own: closing a scene crashed
    import re
    for path in GUI.rglob("*"):
        if path.suffix not in (".cpp", ".h"):
            continue
        text = path.read_text(encoding="utf-8", errors="replace")
        assert "Gtk::Popover(relative_to)" not in text, path
        for member in re.findall(r"Gtk::Popover\s+(\w+_);", text):
            assert not re.search(r"\b" + member + r"\(\s*\*?\w+\s*\)\s*,?\n", text), (path, member)


def test_brand_uses_the_perola_logo_and_splash():
    brand = ROOT / "brand"
    for name in ("lullaby-app-icon.svg", "lullaby-symbol.svg", "lullaby-symbol-on-blue.svg",
                 "lullaby-symbol-on-dark.svg", "lullaby-logo.svg", "lullaby-logo-on-blue.svg",
                 "lullaby-logo-on-dark.svg"):
        assert (brand / name).is_file(), name
    # the cradle: cream moon and pink play on ink
    icon = (brand / "lullaby-app-icon.svg").read_text(encoding="utf-8")
    assert 'fill="#1F3A42"' in icon and "#FFF7EE" in icon and "#E596C4" in icon
    splash = (GUI / "splash.cpp").read_text(encoding="utf-8")
    for text in ("set_decorated(false)", '_("Version %s")', "WhatsNew::get_version()", "set_source_pixbuf"):
        assert text in splash, text
    app = (GUI / "app.cpp").read_text(encoding="utf-8")
    assert app.index("register_bundled_fonts();\n\n\tSplash splash_screen;") > 0


def test_xsheet_follows_the_playhead():
    xsheet = (GUI / "docks" / "dock_xsheet.cpp").read_text(encoding="utf-8")
    handler = xsheet[xsheet.index("void on_canvas_time_changed()"):]
    handler = handler[:handler.index("\n\t}\n")]
    assert "vadj_->set_value(" in handler and "frame_of_time" in handler


def test_curves_show_the_selected_layers_and_the_side_title_follows_the_tool():
    # The Animation mode has no Parameters panel: Curves falls back to the selected layers
    curves = (GUI / "docks" / "dock_curves.cpp").read_text(encoding="utf-8")
    assert "LayerKeys::animated_values(layer)" in curves
    assert "signal_layer_selection_changed().connect" in curves
    window = (GUI / "mainwindow.cpp").read_text(encoding="utf-8")
    assert window.count("follow_side_title(") >= 3
    assert "side_title_->set_text(dockable.get_local_name());" in window
    assert "side_title_connection_.disconnect();" in window


def test_mode_switches_stay_fast_on_big_rigs():
    # A 14 000 layer rig took seconds per mode switch: whole parameter lists were copied to
    # find one name, thumbnails of every row were drawn, the backup was written again unchanged
    import re
    for path in list(GUI.rglob("*.cpp")) + list((GUI.parent / "synfigapp").rglob("*.cpp")):
        text = path.read_text(encoding="utf-8", errors="replace")
        assert not re.search(r'get_param_list\(\)\.count\(', text), path
    timeline = (GUI / "docks" / "dock_timeline.cpp").read_text(encoding="utf-8")
    assert "Only the rows in view" in timeline and "layer_thumbs_.clear();" not in timeline
    instance = (GUI.parent / "synfigapp" / "instance.cpp").read_text(encoding="utf-8")
    assert "mark == backup_mark_" in instance
    shape = (ROOT / "synfig-core" / "src" / "synfig" / "layers" / "layer_shape.cpp").read_text(encoding="utf-8")
    assert "task_contour->contour = contour;" in shape and "own_contour();" in shape


def test_export_panel_fits_a_1440_window():
    panel = (GUI / "export_panel.cpp").read_text(encoding="utf-8")
    assert "set_size_request(narrow ? 480 : 600, -1);" in panel
    assert "new Gtk::Popover(*" not in panel
    css = (GUI / "resources" / "css" / "lullaby.css").read_text(encoding="utf-8")
    assert ".lb-exportar.estreito" in css and "menu.lb-mode-list" in css


def test_poses_panel_is_on_the_rail():
    app = (GUI / "app.cpp").read_text(encoding="utf-8")
    assert "register_dockable(*dock_poses);" in app
    # The rail opens it in the side panel, like Colour and Metadata
    assert '{ "poses",     N_("Poses"),' in SRC and '"poses"     },' in SRC
    poses = (GUI / "docks" / "dock_poses.cpp").read_text(encoding="utf-8")
    # grouped by the part marked on each piece, swapping through the Xsheet model
    assert "RigParts::of(c.layer)" in poses and "model_.swap_drawing(" in poses
    assert "substitutions.create_key" in poses


def test_animation_screens_record_keyframes():
    view = (GUI / "canvasview.cpp").read_text(encoding="utf-8")
    header = (GUI / "canvasview.h").read_text(encoding="utf-8")
    # Ctrl+Space works through an action: the old toolbar button is hidden in the Pérola layout
    assert '{"animate",             "animate_mode_off_icon", N_("Record Keyframes")' in view
    assert "<menuitem action='animate'/>" in (GUI / "app.cpp").read_text(encoding="utf-8")
    # Drawing and Rig edit the rest pose; the other screens record keyframes, without dirtying the scene
    assert 'return screen != "drawing" && screen != "rig";' in header
    assert "set_mode_quietly(" in view and "view->apply_screen(mode);" in SRC
