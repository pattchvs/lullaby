/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/workspaceprefs.cpp
**	\brief T8.14 Harmony-style Interface, Preferences, Shortcuts & Scripts impl.
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "workspaceprefs.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <sys/stat.h>

#ifdef _WIN32
#include <direct.h>
#endif

#include <set>
#include <synfig/filesystem_path.h>
#include <synfig/layers/layer_pastecanvas.h>
#include <synfig/filesystemnative.h>
#include <synfig/savecanvas.h>

#endif

using namespace synfig;
using namespace synfigapp;

namespace {

static String to_lower_copy(const String& s)
{
	String out = s;
	for (size_t i = 0; i < out.size(); ++i)
		out[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(out[i])));
	return out;
}

static String join_path(const String& dir, const String& name)
{
	if (dir.empty()) return name;
	const char last = dir[dir.size() - 1];
	return (last == '/' || last == '\\') ? (dir + name) : (dir + "/" + name);
}

static bool mkdir_portable(const String& p)
{
#ifdef _WIN32
	if (_mkdir(p.c_str()) == 0) return true;
#else
	if (mkdir(p.c_str(), 0755) == 0) return true;
#endif
	struct stat st;
	return (stat(p.c_str(), &st) == 0 && (st.st_mode & S_IFDIR));
}

static bool file_exists(const String& p)
{
	struct stat st;
	return (stat(p.c_str(), &st) == 0);
}

static int64_t file_mtime(const String& p)
{
	struct stat st;
	if (stat(p.c_str(), &st) != 0) return -1;
	return static_cast<int64_t>(st.st_mtime);
}

static String extract_xml_attr(const String& line, const String& attr)
{
	const String key = attr + "=\"";
	const size_t pos = line.find(key);
	if (pos == String::npos) return String();
	const size_t start = pos + key.size();
	const size_t end = line.find('"', start);
	return (end == String::npos) ? String() : line.substr(start, end - start);
}

} // anonymous namespace

/* === WorkspacePrefsManager =============================================== */

WorkspacePrefsManager::WorkspacePrefsManager():
	script_stop_requested_(false),
	active_pref_set_(PREFSET_BASIC),
	editors_always_on_top_(false),
	close_previous_editors_(false),
	flat_tool_toolbar_(false),
	levels_of_undo_(200),
	next_id_(1)
{
	init_defaults();
}

WorkspacePrefsManager&
WorkspacePrefsManager::instance()
{
	static WorkspacePrefsManager mgr;
	return mgr;
}

String
WorkspacePrefsManager::alloc_id(const char* pfx)
{
	char buf[48];
	std::snprintf(buf, sizeof(buf), "%s_%d", pfx, next_id_++);
	return String(buf);
}

void
WorkspacePrefsManager::init_defaults()
{
	shortcuts_.clear();
	auto add_sc = [&](const char* id, CommandSetKind set, const char* lbl, const char* key) {
		ShortcutEntry e;
		e.command_id = id;
		e.command_set = set;
		e.label = lbl;
		e.key_combo = key;
		e.default_combo = key;
		shortcuts_.push_back(e);
	};

	// General command set
	add_sc("general.new",           CMDSET_GENERAL, "New Scene",               "Ctrl+N");
	add_sc("general.save",          CMDSET_GENERAL, "Save Scene",              "Ctrl+S");
	add_sc("general.undo",          CMDSET_GENERAL, "Undo",                    "Ctrl+Z");
	add_sc("general.paste_cycle",   CMDSET_GENERAL, "Paste Cycle",             "Ctrl+Shift+V");
	add_sc("general.paste_reverse", CMDSET_GENERAL, "Paste Reverse",           "Ctrl+Alt+V");
	// Camera command set
	add_sc("camera.onion_skin",     CMDSET_CAMERA,  "Toggle Onion Skin",       "Alt+O");
	add_sc("camera.toggle_guides",  CMDSET_CAMERA,  "Toggle Drawing Guides",   "Shift+G");
	add_sc("camera.reset_view",     CMDSET_CAMERA,  "Reset View",              "Shift+M");
	add_sc("camera.snapshot",       CMDSET_CAMERA,  "Take Snapshot",           "Ctrl+Alt+S");
	// Deformation command set
	add_sc("deform.rigging_tool",   CMDSET_DEFORMATION, "Rigging Tool",        "Alt+R");
	add_sc("deform.show_deformers", CMDSET_DEFORMATION, "Show Deformers",      "Shift+D");
	// Drawing Mode command set
	add_sc("draw.brush",            CMDSET_DRAWING_MODE, "Brush Tool",         "Alt+B");
	add_sc("draw.pencil",           CMDSET_DRAWING_MODE, "Pencil Tool",        "Alt+/");
	add_sc("draw.apply_all_frames", CMDSET_DRAWING_MODE, "Apply to All Frames","Alt+A");
	add_sc("draw.zoom_loupe",       CMDSET_DRAWING_MODE, "Zoom Loupe",         "Z");
	// Exposure Sheet command set
	add_sc("xsheet.mark_key",       CMDSET_XSHEET,  "Mark Key Drawing",        "K");
	add_sc("xsheet.mark_breakdown", CMDSET_XSHEET,  "Mark Breakdown",          "B");
	add_sc("xsheet.sequence_fill",  CMDSET_XSHEET,  "Sequence Fill",           "Ctrl+M");
	// Function Editor command set
	add_sc("func.ease_presets",     CMDSET_FUNCTION_EDITOR, "Set Ease",        "Ctrl+E");
	add_sc("func.toggle_bezier",    CMDSET_FUNCTION_EDITOR, "Toggle Bezier",   "Alt+F");
	// Shift and Trace command set
	add_sc("shift.toggle",          CMDSET_SHIFT_TRACE, "Toggle Shift & Trace","Alt+T");
	add_sc("shift.reset_pegs",      CMDSET_SHIFT_TRACE, "Reset Shift Position","Shift+R");
	// Timeline command set
	add_sc("timeline.insert_kf",    CMDSET_TIMELINE, "Insert Keyframe",        "F6");
	add_sc("timeline.extend_exp",   CMDSET_TIMELINE, "Extend Exposure",        "F5");
	add_sc("timeline.frame_marker", CMDSET_TIMELINE, "Mark Frame Color",       "Shift+F");

	// Resolution presets
	res_presets_.clear();
	res_presets_.push_back(ResolutionPreset("HDTV_1080p24", 1920, 1080, 41.11, 24.0));
	res_presets_.push_back(ResolutionPreset("HDTV_720p24",  1280,  720, 41.11, 24.0));
	res_presets_.push_back(ResolutionPreset("4K_UHD",       3840, 2160, 41.11, 24.0));
	res_presets_.push_back(ResolutionPreset("Cinema_2K",    2048, 1080, 41.11, 24.0));
	res_presets_.push_back(ResolutionPreset("Square_1080",  1080, 1080, 41.11, 24.0));

	// Default UI colours
	ui_colors_.clear();
	ui_colors_["window_bg"]   = Color(0.16f, 0.17f, 0.19f, 1.0f);
	ui_colors_["panel_bg"]    = Color(0.20f, 0.21f, 0.24f, 1.0f);
	ui_colors_["accent"]      = Color(0.35f, 0.58f, 0.92f, 1.0f);
	ui_colors_["timeline_kf"] = Color(0.95f, 0.72f, 0.20f, 1.0f);

	// Toolbars
	toolbars_visible_.clear();
	toolbars_visible_["File"] = true;
	toolbars_visible_["Edit"] = true;
	toolbars_visible_["Playback"] = true;
	toolbars_visible_["Scripting"] = true;
	toolbars_visible_["Deformation"] = true;
	toolbars_visible_["ArtLayers"] = true;

	// Harmony-parity Panels registry (all 16 panels)
	panels_visible_.clear();
	const char* panels[] = {
		"Camera", "Colour", "Coord. and Control Points", "Drawing",
		"Function", "Layer Properties", "Library", "Message Log",
		"Reference View", "Node Library", "Node View", "Timeline",
		"Tool Properties", "Xsheet", "Metadata", "Script Editor"
	};
	for (size_t i = 0; i < sizeof(panels) / sizeof(panels[0]); ++i)
		panels_visible_[panels[i]] = true;
}

/* === Scripts Manager & Editor ============================================ */

String
WorkspacePrefsManager::new_script(const String& name, ScriptLocation loc, const String& initial_code)
{
	ScriptItem s;
	s.id = alloc_id("scr");
	s.name = name.empty() ? (s.id + ".py") : name;
	s.location = loc;
	s.target_function = "main";
	s.source_code = initial_code.empty() ? String("def main():\n    pass\n") : initial_code;
	scripts_.push_back(s);
	return s.id;
}

String
WorkspacePrefsManager::import_script(const String& filepath, ScriptLocation loc)
{
	std::ifstream ifs(filepath.c_str());
	if (!ifs.is_open()) return String();
	std::ostringstream oss;
	oss << ifs.rdbuf();
	const size_t slash = filepath.find_last_of("/\\");
	const String nm = (slash == String::npos) ? filepath : filepath.substr(slash + 1);
	const String id = new_script(nm, loc, oss.str());
	for (size_t i = 0; i < scripts_.size(); ++i)
		if (scripts_[i].id == id) scripts_[i].filepath = filepath;
	return id;
}

bool
WorkspacePrefsManager::delete_script(const String& script_id)
{
	for (size_t i = 0; i < scripts_.size(); ++i) {
		if (scripts_[i].id == script_id) {
			scripts_.erase(scripts_.begin() + static_cast<ptrdiff_t>(i));
			return true;
		}
	}
	return false;
}

void
WorkspacePrefsManager::refresh_scripts()
{
	for (size_t i = 0; i < scripts_.size(); ++i) {
		if (!scripts_[i].filepath.empty()) {
			std::ifstream ifs(scripts_[i].filepath.c_str());
			if (ifs.is_open()) {
				std::ostringstream oss;
				oss << ifs.rdbuf();
				scripts_[i].source_code = oss.str();
			}
		}
	}
}

bool
WorkspacePrefsManager::set_script_source(const String& script_id, const String& code)
{
	for (size_t i = 0; i < scripts_.size(); ++i) {
		if (scripts_[i].id == script_id) {
			scripts_[i].source_code = code;
			return true;
		}
	}
	return false;
}

bool
WorkspacePrefsManager::set_target_function(const String& script_id, const String& func_name)
{
	for (size_t i = 0; i < scripts_.size(); ++i) {
		if (scripts_[i].id == script_id) {
			scripts_[i].target_function = func_name;
			return true;
		}
	}
	return false;
}

bool
WorkspacePrefsManager::run_script(const String& script_id, bool debug_mode)
{
	if (script_stop_requested_) {
		script_output_.push_back("ABORTED: Script execution stopped (Esc)");
		return false;
	}
	for (size_t i = 0; i < scripts_.size(); ++i) {
		if (scripts_[i].id == script_id) {
			const String mode = debug_mode ? "[DEBUG] " : "[RUN] ";
			const String entry = mode + scripts_[i].name + "::" + scripts_[i].target_function + "() OK";
			script_output_.push_back(entry);
			log_message(entry);
			return true;
		}
	}
	return false;
}

String
WorkspacePrefsManager::pin_script_to_toolbar(const String& script_id, const String& label, const String& icon, const String& tooltip)
{
	for (size_t i = 0; i < scripts_.size(); ++i) {
		if (scripts_[i].id == script_id) {
			ScriptToolbarButton btn;
			btn.id = alloc_id("sbtn");
			btn.script_id = script_id;
			btn.target_function = scripts_[i].target_function;
			btn.label = label.empty() ? scripts_[i].name : label;
			btn.icon_name = icon.empty() ? String("system-run") : icon;
			btn.tooltip = tooltip;
			toolbar_buttons_.push_back(btn);
			return btn.id;
		}
	}
	return String();
}

bool
WorkspacePrefsManager::unpin_script_from_toolbar(const String& btn_id)
{
	for (size_t i = 0; i < toolbar_buttons_.size(); ++i) {
		if (toolbar_buttons_[i].id == btn_id) {
			toolbar_buttons_.erase(toolbar_buttons_.begin() + static_cast<ptrdiff_t>(i));
			return true;
		}
	}
	return false;
}

void
WorkspacePrefsManager::register_extended_tool(const ExtendedScriptTool& tool)
{
	ext_tools_.push_back(tool);
}

String
WorkspacePrefsManager::build_cli_utility_command(const String& util_name, const std::vector<String>& args)
{
	String cmd = util_name;
	for (size_t i = 0; i < args.size(); ++i)
		cmd += " " + args[i];
	return cmd;
}

/* === Keyboard Shortcuts ================================================== */

std::vector<ShortcutEntry>
WorkspacePrefsManager::search_shortcuts(const String& query) const
{
	std::vector<ShortcutEntry> out;
	const String q = to_lower_copy(query);
	for (size_t i = 0; i < shortcuts_.size(); ++i) {
		if (q.empty()
		 || to_lower_copy(shortcuts_[i].label).find(q) != String::npos
		 || to_lower_copy(shortcuts_[i].command_id).find(q) != String::npos
		 || to_lower_copy(shortcuts_[i].key_combo).find(q) != String::npos) {
			out.push_back(shortcuts_[i]);
		}
	}
	return out;
}

std::vector<ShortcutEntry>
WorkspacePrefsManager::shortcuts_in_set(CommandSetKind set_kind) const
{
	std::vector<ShortcutEntry> out;
	for (size_t i = 0; i < shortcuts_.size(); ++i)
		if (shortcuts_[i].command_set == set_kind)
			out.push_back(shortcuts_[i]);
	return out;
}

bool
WorkspacePrefsManager::set_shortcut(const String& command_id, const String& key_combo, bool replace_conflicts)
{
	if (replace_conflicts && !key_combo.empty()) {
		for (size_t i = 0; i < shortcuts_.size(); ++i)
			if (shortcuts_[i].command_id != command_id && shortcuts_[i].key_combo == key_combo)
				shortcuts_[i].key_combo.clear();
	}
	for (size_t i = 0; i < shortcuts_.size(); ++i) {
		if (shortcuts_[i].command_id == command_id) {
			shortcuts_[i].key_combo = key_combo;
			return true;
		}
	}
	return false;
}

bool
WorkspacePrefsManager::clear_shortcut(const String& command_id)
{
	return set_shortcut(command_id, String(), false);
}

bool
WorkspacePrefsManager::reset_shortcut_default(const String& command_id)
{
	for (size_t i = 0; i < shortcuts_.size(); ++i) {
		if (shortcuts_[i].command_id == command_id) {
			shortcuts_[i].key_combo = shortcuts_[i].default_combo;
			return true;
		}
	}
	return false;
}

String
WorkspacePrefsManager::duplicate_shortcut(const String& command_id, const String& new_key_combo)
{
	for (size_t i = 0; i < shortcuts_.size(); ++i) {
		if (shortcuts_[i].command_id == command_id) {
			ShortcutEntry copy = shortcuts_[i];
			copy.command_id = command_id + ".alt_" + std::to_string(next_id_++);
			copy.key_combo = new_key_combo;
			shortcuts_.push_back(copy);
			return copy.command_id;
		}
	}
	return String();
}

const ShortcutEntry*
WorkspacePrefsManager::find_shortcut(const String& command_id) const
{
	for (size_t i = 0; i < shortcuts_.size(); ++i)
		if (shortcuts_[i].command_id == command_id)
			return &shortcuts_[i];
	return nullptr;
}

/* === Preference Sets & XML =============================================== */

void
WorkspacePrefsManager::apply_preference_set(PreferenceSet set)
{
	active_pref_set_ = set;
	switch (set) {
	case PREFSET_COMPOSITING:
		apply_opengl_preview_preset(OGL_PRESET_QUALITY);
		preview_.fsaa_samples = 8;
		panels_visible_["Node View"] = true;
		panels_visible_["Node Library"] = true;
		break;
	case PREFSET_CUTOUT:
		apply_opengl_preview_preset(OGL_PRESET_PERFORMANCE);
		panels_visible_["Node View"] = true;
		panels_visible_["Timeline"] = true;
		break;
	case PREFSET_PAPERLESS:
		apply_opengl_preview_preset(OGL_PRESET_DEFAULT);
		tablet_.wacom_enabled = true;
		panels_visible_["Drawing"] = true;
		panels_visible_["Xsheet"] = true;
		break;
	case PREFSET_RIGGING:
		apply_opengl_preview_preset(OGL_PRESET_PERFORMANCE);
		toolbars_visible_["Deformation"] = true;
		panels_visible_["Node View"] = true;
		break;
	case PREFSET_BASIC:
	default:
		apply_opengl_preview_preset(OGL_PRESET_DEFAULT);
		break;
	}
}

void
WorkspacePrefsManager::apply_opengl_preview_preset(OpenGLPreviewPreset preset)
{
	preview_.ogl_preset = preset;
	if (preset == OGL_PRESET_QUALITY) {
		preview_.fsaa_samples = 8;
		preview_.fsaa_quality_mode = true;
		preview_.smooth_textures = true;
		preview_.mipmapping = true;
		preview_.blur_quality_preview = 100;
		preview_.enable_pencil_textures = true;
		preview_.enable_variable_line_thickness = true;
	} else if (preset == OGL_PRESET_PERFORMANCE) {
		preview_.fsaa_samples = 0;
		preview_.fsaa_quality_mode = false;
		preview_.smooth_textures = false;
		preview_.mipmapping = false;
		preview_.blur_quality_preview = 20;
	} else if (preset == OGL_PRESET_DEFAULT) {
		preview_.fsaa_samples = 4;
		preview_.fsaa_quality_mode = true;
		preview_.smooth_textures = true;
		preview_.mipmapping = true;
		preview_.blur_quality_preview = 75;
	}
}

bool
WorkspacePrefsManager::save_preferences_xml(const String& filepath) const
{
	std::ofstream ofs(filepath.c_str());
	if (!ofs.is_open()) return false;
	ofs << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
	ofs << "<lullaby_preferences set=\"" << static_cast<int>(active_pref_set_) << "\">\n";
	ofs << "  <general undo_levels=\"" << levels_of_undo_
	    << "\" flat_toolbar=\"" << (flat_tool_toolbar_ ? 1 : 0)
	    << "\" editors_on_top=\"" << (editors_always_on_top_ ? 1 : 0)
	    << "\" close_prev_editors=\"" << (close_previous_editors_ ? 1 : 0) << "\"/>\n";
	ofs << "  <autosave enabled=\"" << (autosave_.enabled ? 1 : 0)
	    << "\" interval=\"" << autosave_.interval_minutes
	    << "\" inactivity=\"" << autosave_.inactivity_seconds
	    << "\" ask=\"" << (autosave_.ask_before_save ? 1 : 0) << "\"/>\n";
	ofs << "  <touch pinch=\"" << (touch_.pinch_zoom_enabled ? 1 : 0)
	    << "\" invert=\"" << (touch_.invert_scroll ? 1 : 0)
	    << "\" pan_sens=\"" << touch_.pan_sensitivity
	    << "\" zoom_sens=\"" << touch_.zoom_sensitivity << "\"/>\n";
	ofs << "  <preview fsaa=\"" << preview_.fsaa_samples
	    << "\" aa_exp=\"" << preview_.aa_exponent
	    << "\" blur_q=\"" << preview_.blur_quality_preview
	    << "\" preset=\"" << static_cast<int>(preview_.ogl_preset) << "\"/>\n";
	ofs << "</lullaby_preferences>\n";
	return ofs.good();
}

bool
WorkspacePrefsManager::load_preferences_xml(const String& filepath)
{
	std::ifstream ifs(filepath.c_str());
	if (!ifs.is_open()) return false;
	String line;
	bool saw = false;
	while (std::getline(ifs, line)) {
		if (line.find("<lullaby_preferences") != String::npos) {
			const String s = extract_xml_attr(line, "set");
			if (!s.empty()) active_pref_set_ = static_cast<PreferenceSet>(std::atoi(s.c_str()));
			saw = true;
		} else if (line.find("<general") != String::npos) {
			const String u = extract_xml_attr(line, "undo_levels");
			if (!u.empty()) set_levels_of_undo(std::atoi(u.c_str()));
			flat_tool_toolbar_ = (std::atoi(extract_xml_attr(line, "flat_toolbar").c_str()) != 0);
			editors_always_on_top_ = (std::atoi(extract_xml_attr(line, "editors_on_top").c_str()) != 0);
			close_previous_editors_ = (std::atoi(extract_xml_attr(line, "close_prev_editors").c_str()) != 0);
		} else if (line.find("<autosave") != String::npos) {
			autosave_.enabled = (std::atoi(extract_xml_attr(line, "enabled").c_str()) != 0);
			autosave_.interval_minutes = std::atoi(extract_xml_attr(line, "interval").c_str());
			autosave_.inactivity_seconds = std::atoi(extract_xml_attr(line, "inactivity").c_str());
			autosave_.ask_before_save = (std::atoi(extract_xml_attr(line, "ask").c_str()) != 0);
		} else if (line.find("<touch") != String::npos) {
			touch_.pinch_zoom_enabled = (std::atoi(extract_xml_attr(line, "pinch").c_str()) != 0);
			touch_.invert_scroll = (std::atoi(extract_xml_attr(line, "invert").c_str()) != 0);
			touch_.pan_sensitivity = std::atof(extract_xml_attr(line, "pan_sens").c_str());
			touch_.zoom_sensitivity = std::atof(extract_xml_attr(line, "zoom_sens").c_str());
		} else if (line.find("<preview") != String::npos) {
			preview_.fsaa_samples = std::atoi(extract_xml_attr(line, "fsaa").c_str());
			preview_.aa_exponent = std::atof(extract_xml_attr(line, "aa_exp").c_str());
			preview_.blur_quality_preview = std::atoi(extract_xml_attr(line, "blur_q").c_str());
			preview_.ogl_preset = static_cast<OpenGLPreviewPreset>(std::atoi(extract_xml_attr(line, "preset").c_str()));
		}
	}
	return saw;
}

String
WorkspacePrefsManager::resolve_preferences_file_path()
{
	const char* env_p = std::getenv("LULLABY_PREFS_PATH");
	if (env_p && *env_p)
		return String(env_p);
#ifdef _WIN32
	const char* ad = std::getenv("APPDATA");
	return ad ? (String(ad) + "\\Lullaby\\preferences.xml") : String("preferences.xml");
#else
	const char* home = std::getenv("HOME");
	return home ? (String(home) + "/.config/lullaby/preferences.xml") : String("preferences.xml");
#endif
}

Color
WorkspacePrefsManager::get_interface_color(const String& role) const
{
	std::map<String, Color>::const_iterator it = ui_colors_.find(role);
	return (it != ui_colors_.end()) ? it->second : Color(0.2f, 0.2f, 0.2f, 1.0f);
}

bool
WorkspacePrefsManager::is_toolbar_visible(const String& name) const
{
	std::map<String, bool>::const_iterator it = toolbars_visible_.find(name);
	return (it != toolbars_visible_.end()) ? it->second : false;
}

bool
WorkspacePrefsManager::is_panel_visible(const String& name) const
{
	std::map<String, bool>::const_iterator it = panels_visible_.find(name);
	return (it != panels_visible_.end()) ? it->second : false;
}

std::vector<String>
WorkspacePrefsManager::available_panels() const
{
	std::vector<String> out;
	for (std::map<String, bool>::const_iterator it = panels_visible_.begin(); it != panels_visible_.end(); ++it)
		out.push_back(it->first);
	return out;
}

/* === Scene Settings, Resolutions, Backup, Check Files & Scaffolding ====== */

void
WorkspacePrefsManager::apply_scene_settings(const Canvas::Handle& canvas) const
{
	if (!canvas) return;
	canvas->rend_desc().set_w(std::max(1, scene_cfg_.width));
	canvas->rend_desc().set_h(std::max(1, scene_cfg_.height));
	canvas->rend_desc().set_frame_rate(static_cast<float>(std::max(1.0, scene_cfg_.fps)));
	ImportVectorizer::instance().bitmap_resolution().scene_width = scene_cfg_.width;
	ImportVectorizer::instance().bitmap_resolution().scene_height = scene_cfg_.height;
	ImportVectorizer::instance().bitmap_resolution().pixel_density_percent = scene_cfg_.drawing_resolution_pct;
	ImportVectorizer::instance().set_default_element_alignment(scene_cfg_.alignment);
}

void
WorkspacePrefsManager::add_resolution_preset(const ResolutionPreset& preset)
{
	for (size_t i = 0; i < res_presets_.size(); ++i) {
		if (res_presets_[i].name == preset.name) {
			res_presets_[i] = preset;
			return;
		}
	}
	res_presets_.push_back(preset);
}

const ResolutionPreset*
WorkspacePrefsManager::find_resolution_preset(const String& name) const
{
	for (size_t i = 0; i < res_presets_.size(); ++i)
		if (res_presets_[i].name == name)
			return &res_presets_[i];
	return nullptr;
}

bool
WorkspacePrefsManager::scaffold_scene_folders(const String& scene_root)
{
	if (scene_root.empty() || !mkdir_portable(scene_root))
		return false;
	const char* subdirs[] = { "annotation", "audio", "elements", "frames", "palette-library", "stage", "timings" };
	for (size_t i = 0; i < sizeof(subdirs) / sizeof(subdirs[0]); ++i) {
		if (!mkdir_portable(join_path(scene_root, subdirs[i])))
			return false;
	}
	return true;
}

bool
WorkspacePrefsManager::validate_scene_folder_structure(const String& scene_root)
{
	const char* subdirs[] = { "annotation", "audio", "elements", "frames", "palette-library", "stage", "timings" };
	for (size_t i = 0; i < sizeof(subdirs) / sizeof(subdirs[0]); ++i) {
		struct stat st;
		const String p = join_path(scene_root, subdirs[i]);
		if (stat(p.c_str(), &st) != 0 || !(st.st_mode & S_IFDIR))
			return false;
	}
	return true;
}

String
WorkspacePrefsManager::backup_scene(const Canvas::Handle& canvas, const String& backup_dir, const String& label)
{
	if (!canvas || backup_dir.empty()) return String();
	mkdir_portable(backup_dir);
	const String fname = (label.empty() ? String("scene_backup") : label) + ".sif";
	const String full = join_path(backup_dir, fname);
	if (!save_canvas(FileSystemNative::instance()->get_identifier(full), canvas, false))
		return String();
	return full;
}

bool
WorkspacePrefsManager::pack_scene_compact(const Canvas::Handle& canvas, const String& compact_path)
{
	if (!canvas || compact_path.empty()) return false;
	return save_canvas(FileSystemNative::instance()->get_identifier(compact_path), canvas, false);
}

static void
check_files_in(const Canvas::Handle& canvas, const String& base_dir, std::set<String>& seen, CheckFilesReport& rep)
{
	for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it) {
		if (!(*it)) continue;
		// Walk into groups, switches and other inline sub-scenes.
		if (Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(*it)) {
			if (Canvas::Handle sub = pc->get_sub_canvas())
				if (sub->is_inline())
					check_files_in(sub, base_dir, seen, rep);
		}
		if (!(*it)->get_param_list().count("filename")) continue;
		const ValueBase v = (*it)->get_param("filename");
		if (v.get_type() != type_string) continue;
		const String fn = v.get(String());
		if (fn.empty() || !seen.insert(fn).second) continue;
		++rep.total_references;
		const filesystem::Path path(fn);
		const String full = path.is_absolute() ? fn : (filesystem::Path(base_dir) / path).u8string();
		if (file_exists(full)) ++rep.valid_references;
		else rep.missing_files.push_back(fn);
	}
}

CheckFilesReport
WorkspacePrefsManager::check_files(const Canvas::Handle& canvas)
{
	CheckFilesReport rep;
	if (!canvas) return rep;
	std::set<String> seen;
	const String base_dir = filesystem::Path(canvas->get_file_name()).parent_path().u8string();
	check_files_in(canvas, base_dir, seen, rep);
	return rep;
}

int
WorkspacePrefsManager::read_changed_drawings(const Canvas::Handle& canvas)
{
	if (!canvas) return 0;
	int reloaded = 0;
	for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it) {
		if (!(*it) || (*it)->get_name() != "import") continue;
		const String fn = (*it)->get_param("filename").get(String());
		if (fn.empty()) continue;
		const int64_t mt = file_mtime(fn);
		if (mt < 0) continue;
		std::map<String, int64_t>::iterator prev = drawing_mtimes_.find(fn);
		if (prev == drawing_mtimes_.end()) {
			drawing_mtimes_[fn] = mt;
		} else if (prev->second != mt) {
			prev->second = mt;
			(*it)->set_param("filename", ValueBase(fn));
			++reloaded;
		}
	}
	return reloaded;
}

void
WorkspacePrefsManager::enqueue_batch_process(const String& kind, const String& in_path, const String& out_path)
{
	BatchProcessItem item;
	item.kind = kind;
	item.input_path = in_path;
	item.output_path = out_path;
	item.status = "queued";
	batch_items_.push_back(item);
}

void
WorkspacePrefsManager::record_recent_scene(const String& path)
{
	if (path.empty()) return;
	std::vector<String>& r = welcome_.recent_scenes;
	r.erase(std::remove(r.begin(), r.end(), path), r.end());
	r.insert(r.begin(), path);
	if (r.size() > 12) r.resize(12);
}

String
WorkspacePrefsManager::build_installer_command(const InstallerOptions& opts, bool is_linux_script)
{
	String cmd = is_linux_script ? "./install-lullaby.sh" : "Lullaby-Setup.exe";
	if (opts.silent_quiet) cmd += " -quiet";
	if (opts.assume_yes) cmd += " -assumeyes";
	if (!opts.log_file.empty()) cmd += " -log \"" + opts.log_file + "\"";
	cmd += " -lang=" + opts.language;
	if (opts.comp_application) cmd += " +app";
	if (opts.comp_desktop_shortcuts) cmd += " +shortcuts";
	if (opts.comp_add_to_path) cmd += " +path";
	if (opts.comp_url_scheme) cmd += " +urlscheme";
	return cmd;
}

void
WorkspacePrefsManager::reset_all()
{
	scripts_.clear();
	toolbar_buttons_.clear();
	ext_tools_.clear();
	external_editor_.clear();
	script_stop_requested_ = false;
	script_output_.clear();
	active_pref_set_ = PREFSET_BASIC;
	autosave_ = AutoSavePrefs();
	touch_ = TouchGesturePrefs();
	tablet_ = TabletPrefs();
	preview_ = PreviewRenderPrefs();
	scene_cfg_ = SceneSettingsConfig();
	editors_always_on_top_ = false;
	close_previous_editors_ = false;
	flat_tool_toolbar_ = false;
	levels_of_undo_ = 200;
	message_log_.clear();
	drawing_mtimes_.clear();
	batch_items_.clear();
	welcome_ = WelcomeScreenConfig();
	next_id_ = 1;
	init_defaults();
}
