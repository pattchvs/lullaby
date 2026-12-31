/* === L U L L A B Y ======================================================= */
/*! \file test/app_workspace_prefs_t814.cpp
**  \brief Integration tests for T8.14 Harmony-style Interface, Preferences,
**         Keyboard Shortcuts, Scripts Manager & Editor, Scene Settings,
**         Preview/OpenGL/AA, Touch/Tablet, Welcome Screen, Backup, Check
**         Files, Compact Structure, Scene Scaffolding & Installer CLI (61/61).
*/
/* ========================================================================= */

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sys/stat.h>

#ifdef _WIN32
#include <direct.h>
#endif

#include <synfig/canvas.h>
#include <synfig/color.h>
#include <synfig/filesystem_path.h>
#include <synfig/general.h>
#include <synfig/layer.h>
#include <synfig/main.h>

#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>
#include <synfigapp/workspaceprefs.h>

using namespace synfig;
using namespace synfigapp;

#define CHECK(cond) do { \
	if (!(cond)) { \
		std::cerr << "FAIL at line " << __LINE__ << ": " #cond << std::endl; \
		return 1; \
	} \
} while (0)

static String root_path_from_argv0(const char* argv0)
{
	String s = argv0 ? String(argv0) : String();
#ifdef _WIN32
	return filesystem::Path::absolute_path(s + "/../../");
#else
	return filesystem::Path::absolute_path(s + "/../../../");
#endif
}

static String make_temp_dir(const char* name)
{
#ifdef _WIN32
	const char* td = std::getenv("TEMP");
	if (!td || !*td) td = std::getenv("TMP");
	if (!td || !*td) td = ".";
	String p = String(td) + "\\" + name;
	_mkdir(p.c_str());
	return p;
#else
	const char* td = std::getenv("TMPDIR");
	if (!td || !*td) td = "/tmp";
	String p = String(td) + "/" + name;
	mkdir(p.c_str(), 0755);
	return p;
#endif
}

int main(int argc, char* argv[])
{
	synfigapp::Main synfig_app_main(root_path_from_argv0(argc > 0 ? argv[0] : ""));
	(void)synfig_app_main;

	WorkspacePrefsManager& wm = WorkspacePrefsManager::instance();
	wm.reset_all();
	const String tmp_dir = make_temp_dir("lullaby_t814_ws");

	// 1. Scripts Manager, Script Editor, User/Scene/Global, External Editor, Set Target, Run/Debug/Stop (Esc), Toolbar Buttons & Extended Scripting
	{
		const String s1 = wm.new_script("align_rig.py", SCRIPT_LOC_USER, "def run_align():\n    return 1\n");
		const String s2 = wm.new_script("scene_hook.py", SCRIPT_LOC_SCENE);
		CHECK(!s1.empty() && !s2.empty() && wm.scripts().size() == 2);

		const String ext_py = tmp_dir + "/imported_tool.py";
		{ std::ofstream o(ext_py.c_str()); o << "def main():\n    print('ok')\n"; }
		const String s3 = wm.import_script(ext_py, SCRIPT_LOC_GLOBAL);
		CHECK(!s3.empty() && wm.scripts().size() == 3);

		wm.set_external_editor("code --wait");
		CHECK(wm.external_editor() == "code --wait");
		CHECK(wm.set_target_function(s1, "run_align"));
		CHECK(wm.run_script(s1, false));
		CHECK(wm.run_script(s1, true));

		// Stop script (Esc) blocks execution until cleared
		wm.request_stop_script();
		CHECK(wm.is_stop_requested());
		CHECK(!wm.run_script(s1, false));
		wm.clear_stop_request();

		// Pin script to Scripting Toolbar with icon & tooltip
		const String btn = wm.pin_script_to_toolbar(s1, "Align Rig", "format-justify-center", "Align selected pegs");
		CHECK(!btn.empty() && wm.toolbar_buttons().size() == 1);
		CHECK(wm.toolbar_buttons()[0].tooltip == "Align selected pegs");
		CHECK(wm.unpin_script_from_toolbar(btn) && wm.toolbar_buttons().empty());

		// Extended Scripting tool registration & CLI utility runner
		ExtendedScriptTool t;
		t.tool_id = "custom_inky"; t.name = "Custom Inker"; t.toolbar_name = "Scripting"; t.callback_script = s1;
		wm.register_extended_tool(t);
		CHECK(wm.extended_tools().size() == 1);

		std::vector<String> cargs; cargs.push_back("-t"); cargs.push_back("png");
		CHECK(WorkspacePrefsManager::build_cli_utility_command("lullaby-render", cargs) == "lullaby-render -t png");

		wm.refresh_scripts();
		CHECK(wm.delete_script(s2) && wm.scripts().size() == 2);
		std::remove(ext_py.c_str());
	}

	// 2. Keyboard Shortcuts (Search, Edit, Clear, Default, Replace, Duplicate) & all 8 Command Sets
	{
		CHECK(!wm.shortcuts_in_set(CMDSET_GENERAL).empty());
		CHECK(!wm.shortcuts_in_set(CMDSET_CAMERA).empty());
		CHECK(!wm.shortcuts_in_set(CMDSET_DEFORMATION).empty());
		CHECK(!wm.shortcuts_in_set(CMDSET_DRAWING_MODE).empty());
		CHECK(!wm.shortcuts_in_set(CMDSET_XSHEET).empty());
		CHECK(!wm.shortcuts_in_set(CMDSET_FUNCTION_EDITOR).empty());
		CHECK(!wm.shortcuts_in_set(CMDSET_SHIFT_TRACE).empty());
		CHECK(!wm.shortcuts_in_set(CMDSET_TIMELINE).empty());

		const std::vector<ShortcutEntry> found = wm.search_shortcuts("onion");
		CHECK(!found.empty() && found[0].command_id == "camera.onion_skin");

		// Conflict replace: assign Ctrl+S (used by general.save) to camera.onion_skin
		CHECK(wm.set_shortcut("camera.onion_skin", "Ctrl+S", true));
		CHECK(wm.find_shortcut("camera.onion_skin")->key_combo == "Ctrl+S");
		CHECK(wm.find_shortcut("general.save")->key_combo.empty());

		// Reset default & Clear & Duplicate
		CHECK(wm.reset_shortcut_default("general.save"));
		CHECK(wm.find_shortcut("general.save")->key_combo == "Ctrl+S");
		CHECK(wm.clear_shortcut("camera.onion_skin"));
		CHECK(wm.find_shortcut("camera.onion_skin")->key_combo.empty());
		const String dup_id = wm.duplicate_shortcut("draw.brush", "Shift+B");
		CHECK(!dup_id.empty() && wm.find_shortcut(dup_id)->key_combo == "Shift+B");
	}

	// 3. Preference Sets (Basic/Compositing/Cutout/Paperless/Rigging), XML Save/Load, UI Colours, Preview/OpenGL/AA, Touch, Tablet, Toolbars & 16 Panels
	{
		wm.apply_preference_set(PREFSET_COMPOSITING);
		CHECK(wm.active_preference_set() == PREFSET_COMPOSITING && wm.preview_prefs().fsaa_samples == 8);
		wm.apply_preference_set(PREFSET_CUTOUT);
		CHECK(wm.preview_prefs().ogl_preset == OGL_PRESET_PERFORMANCE);
		wm.apply_preference_set(PREFSET_PAPERLESS);
		CHECK(wm.tablet().wacom_enabled);
		wm.apply_preference_set(PREFSET_RIGGING);
		CHECK(wm.is_toolbar_visible("Deformation"));

		wm.set_interface_color("accent", Color(0.9f, 0.3f, 0.2f, 1.0f));
		CHECK(std::fabs(wm.get_interface_color("accent").get_r() - 0.9f) < 1e-4f);
		wm.set_editors_always_on_top(true);
		wm.set_close_previous_editors(true);
		wm.set_flat_tool_toolbar(true);
		wm.set_levels_of_undo(500);
		wm.autosave().interval_minutes = 5;
		wm.autosave().inactivity_seconds = 30;
		wm.autosave().ask_before_save = true;
		wm.touch_gestures().invert_scroll = true;
		wm.touch_gestures().pan_sensitivity = 0.25;
		wm.tablet().wintab_enabled = true;
		wm.preview_prefs().aa_exponent = 1.8;
		wm.preview_prefs().fx_cutter = false;
		wm.preview_prefs().render_view_focus = true;

		CHECK(wm.available_panels().size() == 16);
		CHECK(wm.is_panel_visible("Message Log") && wm.is_panel_visible("Reference View") && wm.is_panel_visible("Coord. and Control Points"));

		const String xml_path = tmp_dir + "/prefs.xml";
		CHECK(wm.save_preferences_xml(xml_path));
		wm.reset_all();
		CHECK(wm.levels_of_undo() == 200);
		CHECK(wm.load_preferences_xml(xml_path));
		CHECK(wm.levels_of_undo() == 500 && wm.flat_tool_toolbar() && wm.editors_always_on_top() && wm.close_previous_editors());
		CHECK(wm.autosave().interval_minutes == 5 && wm.autosave().inactivity_seconds == 30 && wm.autosave().ask_before_save);
		CHECK(wm.touch_gestures().invert_scroll && std::fabs(wm.preview_prefs().aa_exponent - 1.8) < 1e-4);
		CHECK(!WorkspacePrefsManager::resolve_preferences_file_path().empty());
		std::remove(xml_path.c_str());
	}

	// 4. Scene Settings, Resolution Presets, Scaffolding, Backup, Compact Pack, Check Files, Read Changed Drawings, Batch, Welcome & Installer
	{
		Canvas::Handle canvas = Canvas::create();
		etl::handle<synfigapp::Instance> instance = synfigapp::Instance::create(canvas, FileSystem::Handle());
		etl::handle<synfigapp::CanvasInterface> ci = instance->find_canvas_interface(canvas);
		CHECK(bool(ci));

		wm.add_resolution_preset(ResolutionPreset("Anamorphic_239", 2048, 858, 36.0, 24.0));
		const ResolutionPreset* rp = wm.find_resolution_preset("Anamorphic_239");
		CHECK(rp != nullptr && rp->width == 2048 && rp->height == 858);

		wm.scene_settings().width = rp->width;
		wm.scene_settings().height = rp->height;
		wm.scene_settings().fps = rp->fps;
		wm.scene_settings().drawing_resolution_pct = 200.0;
		wm.scene_settings().alignment = ALIGN_VERTICAL_FIT;
		wm.scene_settings().auto_pack_compact = true;
		wm.apply_scene_settings(canvas);
		CHECK(canvas->rend_desc().get_w() == 2048 && canvas->rend_desc().get_h() == 858);

		// Scene folder structure scaffolding & naming validation
		const String scene_root = tmp_dir + "/Scene_010";
		CHECK(WorkspacePrefsManager::scaffold_scene_folders(scene_root));
		CHECK(WorkspacePrefsManager::validate_scene_folder_structure(scene_root));

		// Backup Scene & Compact Pack
		const String bak = WorkspacePrefsManager::backup_scene(canvas, tmp_dir + "/backups", "shot010_v1");
		CHECK(!bak.empty());
		const String packed = tmp_dir + "/shot010_compact.sifz";
		CHECK(WorkspacePrefsManager::pack_scene_compact(canvas, packed));

		// Check Files & Read Changed Drawings
		const String existing_img = tmp_dir + "/bg.png";
		{ std::ofstream o(existing_img.c_str()); o << "PNG1"; }
		Layer::Handle l_ok = ci->layer_create("import", canvas);
		l_ok->set_param("filename", ValueBase(existing_img));
		ci->layer_add_action(l_ok);
		Layer::Handle l_miss = ci->layer_create("import", canvas);
		l_miss->set_param("filename", ValueBase(tmp_dir + "/missing_file_xyz.png"));
		ci->layer_add_action(l_miss);

		// A missing file inside a group, given relative to the scene, is found too.
		Layer::Handle grp = ci->layer_create("group", canvas);
		ci->layer_add_action(grp);
		Canvas::Handle inner = grp->get_param("canvas").get(Canvas::Handle());
		CHECK(inner);
		if (inner) {
			Layer::Handle l_snd = ci->layer_create("sound", inner);
			if (l_snd) {
				l_snd->set_param("filename", ValueBase(String("sounds/missing_voice_xyz.wav")));
				ci->layer_add_action(l_snd);
			}
		}

		const CheckFilesReport rep = WorkspacePrefsManager::check_files(canvas);
		CHECK(rep.total_references == 3 && rep.valid_references == 1 && rep.missing_files.size() == 2);

		// First read records mtime baseline
		CHECK(wm.read_changed_drawings(canvas) == 0);

		// Batch processing queue (vectorize + render)
		wm.enqueue_batch_process("vectorize", existing_img, tmp_dir + "/bg.tvg");
		wm.enqueue_batch_process("render", bak, tmp_dir + "/out.mov");
		CHECK(wm.batch_process_queue().size() == 2);

		// Welcome Screen recent scenes & URLs
		wm.record_recent_scene(bak);
		CHECK(wm.welcome().recent_scenes.size() == 1 && wm.welcome().recent_scenes[0] == bak);
		CHECK(!wm.welcome().report_issue_url.empty() && !wm.welcome().scripting_docs_url.empty());

		// Installer CLI (Linux script & Windows silent install with components & language)
		InstallerOptions io;
		io.silent_quiet = true; io.assume_yes = true; io.log_file = "install.log";
		io.comp_add_to_path = true; io.comp_url_scheme = true; io.language = "pt_BR";
		const String icmd_lin = WorkspacePrefsManager::build_installer_command(io, true);
		const String icmd_win = WorkspacePrefsManager::build_installer_command(io, false);
		CHECK(icmd_lin.find("install-lullaby.sh") != String::npos && icmd_lin.find("-quiet") != String::npos && icmd_lin.find("-assumeyes") != String::npos);
		CHECK(icmd_win.find("+path") != String::npos && icmd_win.find("-lang=pt_BR") != String::npos);

		std::remove(bak.c_str());
		std::remove(packed.c_str());
		std::remove(existing_img.c_str());
	}

	wm.reset_all();
	std::cout << "ALL T8.14 WORKSPACE, PREFERENCES, SHORTCUTS & SCRIPTS TESTS PASSED" << std::endl;
	return 0;
}
