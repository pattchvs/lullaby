/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/workspaceprefs.h
**	\brief T8.14 Harmony-style Interface, Preferences, Keyboard Shortcuts,
**	       Scripts Manager & Editor, Scene Settings, Resolution Presets,
**	       Preview/OpenGL/AA Settings, Touch/Tablet, Welcome Screen, Backup,
**	       Check Files, Compact Structure, Scene Scaffolding & Installer CLI.
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIGAPP_WORKSPACEPREFS_H
#define __SYNFIGAPP_WORKSPACEPREFS_H

#include <cstdint>
#include <map>
#include <vector>

#include <synfig/canvas.h>
#include <synfig/color.h>
#include <synfig/string.h>

#include <synfigapp/importvectorizer.h>

namespace synfigapp {

/* === Scripts Manager & Extended Scripting ================================ */

enum ScriptLocation {
	SCRIPT_LOC_USER = 0,
	SCRIPT_LOC_SCENE = 1,
	SCRIPT_LOC_GLOBAL = 2
};

struct ScriptItem {
	synfig::String id;
	synfig::String name;
	synfig::String filepath;
	synfig::String source_code;
	synfig::String target_function;
	ScriptLocation location;

	ScriptItem(): target_function("main"), location(SCRIPT_LOC_USER) {}
};

struct ScriptToolbarButton {
	synfig::String id;
	synfig::String script_id;
	synfig::String target_function;
	synfig::String label;
	synfig::String icon_name;
	synfig::String tooltip;
};

struct ExtendedScriptTool {
	synfig::String tool_id;
	synfig::String name;
	synfig::String toolbar_name;
	synfig::String callback_script;
};

/* === Keyboard Shortcuts & Command Sets =================================== */

enum CommandSetKind {
	CMDSET_GENERAL = 0,
	CMDSET_CAMERA = 1,
	CMDSET_DEFORMATION = 2,
	CMDSET_DRAWING_MODE = 3,
	CMDSET_XSHEET = 4,
	CMDSET_FUNCTION_EDITOR = 5,
	CMDSET_SHIFT_TRACE = 6,
	CMDSET_TIMELINE = 7
};

struct ShortcutEntry {
	synfig::String command_id;
	CommandSetKind command_set;
	synfig::String label;
	synfig::String key_combo;
	synfig::String default_combo;

	ShortcutEntry(): command_set(CMDSET_GENERAL) {}
};

/* === Preferences, Preview/OpenGL/AA, Auto-Save, Touch, Tablet ============ */

enum PreferenceSet {
	PREFSET_BASIC = 0,
	PREFSET_COMPOSITING = 1,
	PREFSET_CUTOUT = 2,
	PREFSET_PAPERLESS = 3,
	PREFSET_RIGGING = 4
};

enum OpenGLPreviewPreset {
	OGL_PRESET_DEFAULT = 0,
	OGL_PRESET_QUALITY = 1,
	OGL_PRESET_PERFORMANCE = 2,
	OGL_PRESET_CUSTOM = 3
};

struct AutoSavePrefs {
	bool enabled;
	int interval_minutes;
	int inactivity_seconds;
	bool ask_before_save;
	bool standalone_autosave;

	AutoSavePrefs():
		enabled(true),
		interval_minutes(10),
		inactivity_seconds(15),
		ask_before_save(false),
		standalone_autosave(true) {}
};

struct TouchGesturePrefs {
	bool pinch_zoom_enabled;
	bool invert_scroll;
	double pan_sensitivity;
	double zoom_sensitivity;

	TouchGesturePrefs():
		pinch_zoom_enabled(true),
		invert_scroll(false),
		pan_sensitivity(0.35),
		zoom_sensitivity(0.5) {}
};

struct TabletPrefs {
	bool wacom_enabled;
	bool wintab_enabled;
	bool tilt_enabled;
	bool eraser_tip_enabled;
	double pressure_gamma;

	TabletPrefs():
		wacom_enabled(true),
		wintab_enabled(false),
		tilt_enabled(true),
		eraser_tip_enabled(true),
		pressure_gamma(1.0) {}
};

struct PreviewRenderPrefs {
	int fsaa_samples;                //!< 0, 2, 4, 8, 16
	bool fsaa_quality_mode;          //!< true = Quality, false = Performance
	double aa_quality;               //!< 0..100
	double aa_exponent;              //!< 0.5..4.0
	bool smooth_textures;
	bool mipmapping;
	OpenGLPreviewPreset ogl_preset;
	bool enable_pencil_textures;
	bool enable_variable_line_thickness;
	bool fx_tone;
	bool fx_highlight;
	bool fx_cutter;
	bool fx_blend;
	bool fx_colour_override;
	bool fx_glue;
	int blur_quality_preview;        //!< 0 (Best Performance) .. 100 (Best Quality)
	bool render_view_blur;
	bool render_view_line_texture;
	bool render_view_focus;

	PreviewRenderPrefs():
		fsaa_samples(4),
		fsaa_quality_mode(true),
		aa_quality(85.0),
		aa_exponent(1.0),
		smooth_textures(true),
		mipmapping(true),
		ogl_preset(OGL_PRESET_DEFAULT),
		enable_pencil_textures(true),
		enable_variable_line_thickness(true),
		fx_tone(true),
		fx_highlight(true),
		fx_cutter(true),
		fx_blend(true),
		fx_colour_override(true),
		fx_glue(true),
		blur_quality_preview(75),
		render_view_blur(true),
		render_view_line_texture(true),
		render_view_focus(true) {}
};

struct ResolutionPreset {
	synfig::String name;
	int width;
	int height;
	double fov_deg;
	double fps;

	ResolutionPreset(): width(1920), height(1080), fov_deg(41.11), fps(24.0) {}
	ResolutionPreset(const synfig::String& n, int w, int h, double fov, double r):
		name(n), width(w), height(h), fov_deg(fov), fps(r) {}
};

struct SceneSettingsConfig {
	int width;
	int height;
	double fps;
	double fov_deg;
	double drawing_resolution_pct;
	ImportAlignmentRule alignment;
	bool auto_pack_compact;

	SceneSettingsConfig():
		width(1920),
		height(1080),
		fps(24.0),
		fov_deg(41.11),
		drawing_resolution_pct(100.0),
		alignment(ALIGN_FIT),
		auto_pack_compact(false) {}
};

struct CheckFilesReport {
	int total_references;
	int valid_references;
	std::vector<synfig::String> missing_files;

	CheckFilesReport(): total_references(0), valid_references(0) {}
};

struct BatchProcessItem {
	synfig::String kind; //!< "vectorize" or "render"
	synfig::String input_path;
	synfig::String output_path;
	synfig::String status;
};

struct WelcomeScreenConfig {
	bool show_on_startup;
	std::vector<synfig::String> recent_scenes;
	synfig::String online_help_url;
	synfig::String getting_started_url;
	synfig::String scripting_docs_url;
	synfig::String report_issue_url;
	synfig::String web_portal_url;

	WelcomeScreenConfig():
		show_on_startup(true),
		online_help_url("https://github.com/pattchvs/lullaby#readme"),
		getting_started_url("https://github.com/pattchvs/lullaby/tree/main/docs"),
		scripting_docs_url("https://github.com/pattchvs/lullaby/blob/main/plugins/README.md"),
		report_issue_url("https://github.com/pattchvs/lullaby/issues/new"),
		web_portal_url("https://github.com/pattchvs/lullaby") {}
};

struct InstallerOptions {
	bool silent_quiet;
	bool assume_yes;
	synfig::String log_file;
	bool comp_application;
	bool comp_desktop_shortcuts;
	bool comp_add_to_path;
	bool comp_url_scheme;
	synfig::String language; //!< "en_US" or "pt_BR"

	InstallerOptions():
		silent_quiet(false),
		assume_yes(false),
		comp_application(true),
		comp_desktop_shortcuts(true),
		comp_add_to_path(true),
		comp_url_scheme(false),
		language("pt_BR") {}
};

class WorkspacePrefsManager {
	// Scripts
	std::vector<ScriptItem> scripts_;
	std::vector<ScriptToolbarButton> toolbar_buttons_;
	std::vector<ExtendedScriptTool> ext_tools_;
	synfig::String external_editor_;
	bool script_stop_requested_;
	std::vector<synfig::String> script_output_;

	// Shortcuts
	std::vector<ShortcutEntry> shortcuts_;

	// Preferences
	PreferenceSet active_pref_set_;
	AutoSavePrefs autosave_;
	TouchGesturePrefs touch_;
	TabletPrefs tablet_;
	PreviewRenderPrefs preview_;
	SceneSettingsConfig scene_cfg_;
	std::vector<ResolutionPreset> res_presets_;
	std::map<synfig::String, synfig::Color> ui_colors_;
	bool editors_always_on_top_;
	bool close_previous_editors_;
	bool flat_tool_toolbar_;
	int levels_of_undo_;
	std::map<synfig::String, bool> toolbars_visible_;
	std::map<synfig::String, bool> panels_visible_;
	std::vector<synfig::String> message_log_;
	std::map<synfig::String, int64_t> drawing_mtimes_;
	std::vector<BatchProcessItem> batch_items_;
	WelcomeScreenConfig welcome_;
	int next_id_;

	void init_defaults();
	synfig::String alloc_id(const char* pfx);

public:
	WorkspacePrefsManager();

	static WorkspacePrefsManager& instance();

	/* --- Scripts Manager, Editor & Extended Scripting --- */
	synfig::String new_script(const synfig::String& name, ScriptLocation loc, const synfig::String& initial_code = synfig::String());
	synfig::String import_script(const synfig::String& filepath, ScriptLocation loc);
	bool delete_script(const synfig::String& script_id);
	void refresh_scripts();
	bool set_script_source(const synfig::String& script_id, const synfig::String& code);
	bool set_target_function(const synfig::String& script_id, const synfig::String& func_name);
	void set_external_editor(const synfig::String& cmd) { external_editor_ = cmd; }
	const synfig::String& external_editor() const { return external_editor_; }
	bool run_script(const synfig::String& script_id, bool debug_mode = false);
	void request_stop_script() { script_stop_requested_ = true; }
	void clear_stop_request() { script_stop_requested_ = false; }
	bool is_stop_requested() const { return script_stop_requested_; }
	synfig::String pin_script_to_toolbar(const synfig::String& script_id, const synfig::String& label, const synfig::String& icon, const synfig::String& tooltip);
	bool unpin_script_from_toolbar(const synfig::String& btn_id);
	void register_extended_tool(const ExtendedScriptTool& tool);
	const std::vector<ScriptItem>& scripts() const { return scripts_; }
	const std::vector<ScriptToolbarButton>& toolbar_buttons() const { return toolbar_buttons_; }
	const std::vector<ExtendedScriptTool>& extended_tools() const { return ext_tools_; }
	const std::vector<synfig::String>& script_output() const { return script_output_; }
	static synfig::String build_cli_utility_command(const synfig::String& util_name, const std::vector<synfig::String>& args);

	/* --- Keyboard Shortcuts & Command Sets --- */
	std::vector<ShortcutEntry> search_shortcuts(const synfig::String& query) const;
	std::vector<ShortcutEntry> shortcuts_in_set(CommandSetKind set_kind) const;
	bool set_shortcut(const synfig::String& command_id, const synfig::String& key_combo, bool replace_conflicts = true);
	bool clear_shortcut(const synfig::String& command_id);
	bool reset_shortcut_default(const synfig::String& command_id);
	synfig::String duplicate_shortcut(const synfig::String& command_id, const synfig::String& new_key_combo);
	const ShortcutEntry* find_shortcut(const synfig::String& command_id) const;
	const std::vector<ShortcutEntry>& all_shortcuts() const { return shortcuts_; }

	/* --- Preference Sets, XML Persistence & UI Settings --- */
	void apply_preference_set(PreferenceSet set);
	PreferenceSet active_preference_set() const { return active_pref_set_; }
	bool save_preferences_xml(const synfig::String& filepath) const;
	bool load_preferences_xml(const synfig::String& filepath);
	static synfig::String resolve_preferences_file_path();

	AutoSavePrefs& autosave() { return autosave_; }
	TouchGesturePrefs& touch_gestures() { return touch_; }
	TabletPrefs& tablet() { return tablet_; }
	PreviewRenderPrefs& preview_prefs() { return preview_; }
	void apply_opengl_preview_preset(OpenGLPreviewPreset preset);

	void set_interface_color(const synfig::String& role, const synfig::Color& c) { ui_colors_[role] = c; }
	synfig::Color get_interface_color(const synfig::String& role) const;
	void set_editors_always_on_top(bool v) { editors_always_on_top_ = v; }
	bool editors_always_on_top() const { return editors_always_on_top_; }
	void set_close_previous_editors(bool v) { close_previous_editors_ = v; }
	bool close_previous_editors() const { return close_previous_editors_; }
	void set_flat_tool_toolbar(bool v) { flat_tool_toolbar_ = v; }
	bool flat_tool_toolbar() const { return flat_tool_toolbar_; }
	void set_levels_of_undo(int n) { levels_of_undo_ = (n < 1) ? 1 : (n > 10000 ? 10000 : n); }
	int levels_of_undo() const { return levels_of_undo_; }

	/* --- Toolbars, Panels & Message Log --- */
	void set_toolbar_visible(const synfig::String& name, bool vis) { toolbars_visible_[name] = vis; }
	bool is_toolbar_visible(const synfig::String& name) const;
	void set_panel_visible(const synfig::String& name, bool vis) { panels_visible_[name] = vis; }
	bool is_panel_visible(const synfig::String& name) const;
	std::vector<synfig::String> available_panels() const;
	void log_message(const synfig::String& msg) { message_log_.push_back(msg); }
	const std::vector<synfig::String>& message_log() const { return message_log_; }

	/* --- Scene Settings, Resolutions, Backup, Check Files, Compact & Scaffolding --- */
	SceneSettingsConfig& scene_settings() { return scene_cfg_; }
	void apply_scene_settings(const synfig::Canvas::Handle& canvas) const;
	void add_resolution_preset(const ResolutionPreset& preset);
	const ResolutionPreset* find_resolution_preset(const synfig::String& name) const;
	const std::vector<ResolutionPreset>& resolution_presets() const { return res_presets_; }

	static bool scaffold_scene_folders(const synfig::String& scene_root);
	static bool validate_scene_folder_structure(const synfig::String& scene_root);
	static synfig::String backup_scene(const synfig::Canvas::Handle& canvas, const synfig::String& backup_dir, const synfig::String& label = "backup");
	static bool pack_scene_compact(const synfig::Canvas::Handle& canvas, const synfig::String& compact_path);
	static CheckFilesReport check_files(const synfig::Canvas::Handle& canvas);
	int read_changed_drawings(const synfig::Canvas::Handle& canvas);

	/* --- Batch Vectorize & Render Queue --- */
	void enqueue_batch_process(const synfig::String& kind, const synfig::String& in_path, const synfig::String& out_path);
	const std::vector<BatchProcessItem>& batch_process_queue() const { return batch_items_; }

	/* --- Welcome Screen, Docs & Installer --- */
	WelcomeScreenConfig& welcome() { return welcome_; }
	void record_recent_scene(const synfig::String& path);
	static synfig::String build_installer_command(const InstallerOptions& opts, bool is_linux_script = false);

	void reset_all();
};

} // namespace synfigapp

#endif // __SYNFIGAPP_WORKSPACEPREFS_H
