/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/librarymanager.h
**	\brief T8.9 Harmony-style Library, Symbols, Editing Stack, Templates,
**	       Thumbnails, Node Categories & Skinning View Engine.
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIGAPP_LIBRARYMANAGER_H
#define __SYNFIGAPP_LIBRARYMANAGER_H

#include <cstdint>
#include <map>
#include <vector>

#include <synfig/canvas.h>
#include <synfig/layer.h>
#include <synfig/string.h>
#include <synfig/surface.h>
#include <synfig/vector.h>

namespace synfigapp {

class CanvasInterface;

enum LibraryViewMode {
	LIB_VIEW_LIST = 0,
	LIB_VIEW_THUMBNAILS = 1,
	LIB_VIEW_DETAILS = 2
};

enum LibraryItemKind {
	LIB_ITEM_TEMPLATE = 0, //!< .sif / .sifz / .sfg / .tpl
	LIB_ITEM_SYMBOL   = 1, //!< Scene symbol definition
	LIB_ITEM_IMAGE    = 2, //!< .png / .jpg / .bmp / .svg / .tga / .tif
	LIB_ITEM_SOUND    = 3, //!< .wav / .aiff / .mp3
	LIB_ITEM_FOLDER   = 4
};

enum TemplatePaletteMode {
	PALETTE_LINK_ORIGINAL = 0,
	PALETTE_COPY_TO_SCENE = 1,
	PALETTE_REUSE_EXISTING = 2
};

enum LibraryCommand {
	LIB_CMD_NEW_SYMBOL = 0,
	LIB_CMD_EDIT_SYMBOL = 1,
	LIB_CMD_LEAVE_SYMBOL = 2,
	LIB_CMD_DUPLICATE_SYMBOL = 3,
	LIB_CMD_EXPAND_SYMBOL = 4,
	LIB_CMD_REFRESH = 5,
	LIB_CMD_GENERATE_THUMBS = 6,
	LIB_CMD_DELETE_THUMBS = 7,
	LIB_CMD_CYCLE_VIEW_MODE = 8
};

struct TemplatePreferences {
	bool always_create_new_drawings;
	TemplatePaletteMode palette_mode;
	bool rename_conflicting_exports;
	bool show_drawing_layers_separate;

	TemplatePreferences():
		always_create_new_drawings(false),
		palette_mode(PALETTE_COPY_TO_SCENE),
		rename_conflicting_exports(true),
		show_drawing_layers_separate(false) {}
};

struct LibraryItem {
	synfig::String id;
	synfig::String name;
	synfig::String filepath;
	LibraryItemKind kind;
	uint64_t file_size_bytes;
	int frame_count;
	bool has_thumbnail;
	synfig::Surface thumbnail;

	LibraryItem():
		kind(LIB_ITEM_TEMPLATE),
		file_size_bytes(0),
		frame_count(1),
		has_thumbnail(false) {}
};

struct LibraryCatalog {
	synfig::String id;
	synfig::String name;
	synfig::String root_dir;
	bool read_only;
	std::vector<LibraryItem> items;

	LibraryCatalog(): read_only(false) {}
};

//! Reusable Symbol definition backed by a native Synfig child canvas
struct SymbolDef {
	synfig::String id;
	synfig::String name;
	synfig::Canvas::Handle canvas;
	std::vector<synfig::Layer::LooseHandle> instances;

	size_t live_instance_count() const;
};

struct EditingStackEntry {
	synfig::String symbol_id;
	synfig::String label;
	synfig::Canvas::Handle canvas;
};

//! Skin definition mapping Switch group names (or "*") to target drawing/layer names
struct SkinDef {
	synfig::String name;
	synfig::String default_layer_name;
	std::map<synfig::String, synfig::String> group_overrides; //!< switch description -> active layer_name
};

//! Custom Node Library category
struct NodeCategoryDef {
	synfig::String name;
	std::vector<synfig::String> node_types;
};

class LibraryManager {
	std::vector<LibraryCatalog> catalogs_;
	std::vector<SymbolDef> symbols_;
	std::vector<EditingStackEntry> editing_stack_;
	std::vector<SkinDef> skins_;
	std::vector<NodeCategoryDef> node_categories_;
	synfig::String active_global_skin_;
	std::map<synfig::String, synfig::String> active_group_skins_;
	LibraryViewMode view_mode_;
	TemplatePreferences template_prefs_;
	int next_id_;

	synfig::String alloc_id(const char* prefix);
	static LibraryItemKind classify_file(const synfig::String& path);
	static void scan_directory(const synfig::String& dir, std::vector<LibraryItem>& out);

public:
	LibraryManager(): view_mode_(LIB_VIEW_THUMBNAILS), next_id_(1) {}

	static LibraryManager& instance();

	// View mode & Template Preferences
	void set_view_mode(LibraryViewMode mode) { view_mode_ = mode; }
	LibraryViewMode view_mode() const { return view_mode_; }
	TemplatePreferences& template_preferences() { return template_prefs_; }
	const TemplatePreferences& template_preferences() const { return template_prefs_; }

	// Multi-Library catalog management (Open, Close, Refresh, New Folder, Rename Template, Search)
	synfig::String open_library(const synfig::String& name, const synfig::String& root_dir, bool read_only = false);
	bool close_library(const synfig::String& catalog_id);
	bool refresh_library(const synfig::String& catalog_id);
	void refresh_all_libraries();
	bool create_library_folder(const synfig::String& catalog_id, const synfig::String& folder_name);
	bool rename_template(const synfig::String& catalog_id, const synfig::String& old_name, const synfig::String& new_name);
	std::vector<LibraryItem> search_items(const synfig::String& query) const;
	LibraryCatalog* find_catalog(const synfig::String& catalog_id);
	const std::vector<LibraryCatalog>& catalogs() const { return catalogs_; }

	// Thumbnails & Preview Playback
	bool generate_thumbnail(const synfig::String& catalog_id, const synfig::String& item_name, int size = 64);
	int generate_all_thumbnails(const synfig::String& catalog_id, int size = 64);
	bool delete_thumbnail(const synfig::String& catalog_id, const synfig::String& item_name);
	int delete_all_thumbnails(const synfig::String& catalog_id);
	synfig::Surface preview_playback_frame(const synfig::String& catalog_id, const synfig::String& item_name, int frame, double fps = 24.0, int size = 64) const;

	// Symbols (Create Empty in Library, Create from Layers, Linked Instances, Duplicate, Expand, Convert to Template)
	synfig::String create_empty_symbol_in_library(const synfig::Canvas::Handle& root_canvas, const synfig::String& name);
	synfig::Layer::Handle create_empty_symbol(CanvasInterface& ci, const synfig::String& name, synfig::String* out_symbol_id = nullptr);
	synfig::Layer::Handle create_symbol_from_layers(
		CanvasInterface& ci,
		const std::vector<synfig::Layer::Handle>& layers,
		const synfig::String& name,
		synfig::String* out_symbol_id = nullptr);
	synfig::Layer::Handle instantiate_symbol(
		CanvasInterface& ci,
		const synfig::String& symbol_id,
		const synfig::String& instance_name = synfig::String(),
		const synfig::Point& origin = synfig::Point(0, 0),
		synfig::Real z_depth = 0.0);
	synfig::Layer::Handle duplicate_selected_symbol(
		CanvasInterface& ci,
		const synfig::Layer::Handle& symbol_layer,
		bool independent_copy = false);
	std::vector<synfig::Layer::Handle> expand_symbol(
		CanvasInterface& ci,
		const synfig::Layer::Handle& symbol_layer,
		bool wrap_in_group = false);
	synfig::String convert_symbol_to_template(
		const synfig::String& symbol_id,
		const synfig::String& catalog_id,
		const synfig::String& template_name);
	SymbolDef* find_symbol(const synfig::String& symbol_id);
	SymbolDef* find_symbol_for_layer(const synfig::Layer::Handle& layer);
	const std::vector<SymbolDef>& symbols() const { return symbols_; }

	// Edit Symbol (Enter / Leave) & Editing Stack breadcrumb
	bool enter_symbol(const synfig::Canvas::Handle& root_canvas, const synfig::String& symbol_id);
	bool leave_symbol();
	void leave_to_root();
	size_t editing_depth() const { return editing_stack_.size(); }
	synfig::String editing_breadcrumb() const;
	synfig::Canvas::Handle current_editing_canvas(const synfig::Canvas::Handle& fallback_root) const;
	const std::vector<EditingStackEntry>& editing_stack() const { return editing_stack_; }

	// Import files through Library (templates, images, sound) & Remove Unused Files
	synfig::Layer::Handle import_file_through_library(CanvasInterface& ci, const synfig::String& filepath);
	size_t remove_unused_symbols(const synfig::Canvas::Handle& root_canvas);
	//! Deletes, as one undoable step, the exported symbol canvases of the scene that no layer
	//! uses any more (in the main scene or inside other symbols). Returns how many.
	int remove_unused_symbol_canvases(CanvasInterface& ci);
	//! The symbol canvas a layer shows: a group whose canvas is exported in this scene's file.
	static synfig::Canvas::Handle symbol_canvas_of(const synfig::Layer::Handle& layer);

	// Skinning View (Global skins & per-group skins)
	void define_skin(const SkinDef& skin);
	int apply_global_skin(CanvasInterface& ci, const synfig::String& skin_name);
	int apply_group_skin(CanvasInterface& ci, const synfig::String& group_name, const synfig::String& skin_name);
	synfig::String active_global_skin() const { return active_global_skin_; }
	synfig::String active_group_skin(const synfig::String& group_name) const;
	const std::vector<SkinDef>& skins() const { return skins_; }

	// Node Library Categories (New / Rename / Remove Category, Add / Remove Node)
	bool new_node_category(const synfig::String& category_name);
	bool rename_node_category(const synfig::String& old_name, const synfig::String& new_name);
	bool remove_node_category(const synfig::String& category_name);
	bool add_node_to_category(const synfig::String& category_name, const synfig::String& node_type);
	bool remove_node_from_category(const synfig::String& category_name, const synfig::String& node_type);
	const std::vector<NodeCategoryDef>& node_categories() const { return node_categories_; }

	// Library Command Set dispatcher
	bool execute_command(
		LibraryCommand cmd,
		CanvasInterface& ci,
		const synfig::Layer::Handle& selected_layer = synfig::Layer::Handle(),
		const synfig::String& arg = synfig::String());

	void clear_all();
};

} // namespace synfigapp

#endif // __SYNFIGAPP_LIBRARYMANAGER_H
