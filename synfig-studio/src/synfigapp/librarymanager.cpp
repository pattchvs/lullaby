/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/librarymanager.cpp
**	\brief T8.9 Harmony-style Library, Symbols, Editing Stack, Templates,
**	       Thumbnails, Node Categories & Skinning View implementation.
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

#include "librarymanager.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <sys/stat.h>

#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#else
#include <dirent.h>
#endif

#include <set>
#include <synfig/context.h>
#include <synfig/layers/layer_pastecanvas.h>
#include <synfig/filesystemnative.h>
#include <synfig/loadcanvas.h>
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/surface.h>
#include <synfig/rendering/software/surfacesw.h>
#include <synfig/savecanvas.h>

#include <synfigapp/action.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/localization.h>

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

static String lower_ext(const String& path)
{
	const size_t dot = path.find_last_of('.');
	if (dot == String::npos) return String();
	return to_lower_copy(path.substr(dot));
}

static String basename_of(const String& path)
{
	const size_t pos = path.find_last_of("/\\");
	return (pos == String::npos) ? path : path.substr(pos + 1);
}

static String join_path(const String& dir, const String& name)
{
	if (dir.empty()) return name;
	const char last = dir[dir.size() - 1];
	if (last == '/' || last == '\\')
		return dir + name;
	return dir + "/" + name;
}

static bool make_dir_portable(const String& path)
{
#ifdef _WIN32
	return _mkdir(path.c_str()) == 0;
#else
	return mkdir(path.c_str(), 0755) == 0;
#endif
}

static Surface make_icon_thumb(int size, const Color& bg, const Color& fg)
{
	Surface s(size, size);
	for (int y = 0; y < size; ++y) {
		for (int x = 0; x < size; ++x) {
			const bool border = (x < 2 || y < 2 || x >= size - 2 || y >= size - 2);
			const bool inner = (x >= size / 4 && x < (3 * size) / 4 && y >= size / 4 && y < (3 * size) / 4);
			s[y][x] = border ? fg : (inner ? fg : bg);
		}
	}
	return s;
}

static Surface render_canvas_thumb(const Canvas::Handle& canvas, Time t, int size)
{
	if (!canvas || size <= 0)
		return make_icon_thumb(std::max(8, size), Color(0.2f, 0.2f, 0.25f, 1.0f), Color(0.7f, 0.75f, 0.9f, 1.0f));
	RendDesc desc = canvas->rend_desc();
	canvas->set_time(t);
	rendering::Renderer::Handle renderer = rendering::Renderer::get_renderer("software");
	if (!renderer)
		renderer = rendering::Renderer::get_renderer("");
	rendering::Task::Handle task = canvas->get_context(ContextParams()).build_rendering_task();
	if (!task || !renderer)
		return make_icon_thumb(size, Color(0.2f, 0.2f, 0.25f, 1.0f), Color(0.7f, 0.75f, 0.9f, 1.0f));
	rendering::SurfaceResource::Handle sr = new rendering::SurfaceResource();
	sr->create(size, size);
	task->target_surface = sr;
	task->target_rect = RectInt(0, 0, size, size);
	task->source_rect = Rect(desc.get_tl(), desc.get_br());
	rendering::Task::List list;
	list.push_back(task);
	renderer->run(list);
	rendering::SurfaceResource::LockRead<rendering::SurfaceSW> lock(sr);
	if (lock)
		return lock->get_surface();
	return make_icon_thumb(size, Color(0.2f, 0.2f, 0.25f, 1.0f), Color(0.7f, 0.75f, 0.9f, 1.0f));
}

static bool remove_layer_action(CanvasInterface& ci, const Layer::Handle& layer)
{
	if (!layer || !ci.get_canvas() || !ci.get_instance())
		return false;
	Action::Handle act = Action::create("LayerRemove");
	if (!act) return false;
	act->set_param("canvas", ci.get_canvas());
	act->set_param("canvas_interface", etl::loose_handle<CanvasInterface>(&ci));
	act->set_param("layer", layer);
	return ci.get_instance()->perform_action(act);
}

static void collect_switch_layers_recursive(
	const Canvas::Handle& canvas,
	const String& parent_group_name,
	std::vector<std::pair<String, Layer::Handle> >& out)
{
	if (!canvas) return;
	for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it) {
		Layer::Handle l = *it;
		if (!l) continue;
		const String nm = l->get_name();
		if (nm == "switch") {
			const String key = !l->get_description().empty() ? l->get_description() : parent_group_name;
			out.push_back(std::make_pair(key, l));
		}
		if (nm == "group" || nm == "switch") {
			Canvas::Handle sub = l->get_param("canvas").get(Canvas::Handle());
			if (sub) {
				const String gname = !l->get_description().empty() ? l->get_description() : parent_group_name;
				collect_switch_layers_recursive(sub, gname, out);
			}
		}
	}
}

} // anonymous namespace

/* === SymbolDef =========================================================== */

size_t
SymbolDef::live_instance_count() const
{
	size_t n = 0;
	for (size_t i = 0; i < instances.size(); ++i)
		if (instances[i] && instances[i]->get_canvas())
			++n;
	return n;
}

/* === LibraryManager ====================================================== */

LibraryManager&
LibraryManager::instance()
{
	static LibraryManager mgr;
	return mgr;
}

String
LibraryManager::alloc_id(const char* prefix)
{
	char buf[48];
	std::snprintf(buf, sizeof(buf), "%s_%d", prefix, next_id_++);
	return String(buf);
}

LibraryItemKind
LibraryManager::classify_file(const String& path)
{
	const String ext = lower_ext(path);
	if (ext == ".sif" || ext == ".sifz" || ext == ".sfg" || ext == ".tpl")
		return LIB_ITEM_TEMPLATE;
	if (ext == ".wav" || ext == ".aif" || ext == ".aiff" || ext == ".aifc" || ext == ".mp3")
		return LIB_ITEM_SOUND;
	if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp" || ext == ".svg" || ext == ".tga" || ext == ".tif" || ext == ".tiff")
		return LIB_ITEM_IMAGE;
	return LIB_ITEM_TEMPLATE;
}

void
LibraryManager::scan_directory(const String& dir, std::vector<LibraryItem>& out)
{
	out.clear();
	if (dir.empty()) return;

#ifdef _WIN32
	WIN32_FIND_DATAA fd;
	const String pattern = join_path(dir, "*");
	HANDLE h = FindFirstFileA(pattern.c_str(), &fd);
	if (h == INVALID_HANDLE_VALUE) return;
	do {
		const String nm(fd.cFileName);
		if (nm == "." || nm == "..") continue;
		LibraryItem item;
		item.name = nm;
		item.filepath = join_path(dir, nm);
		item.id = item.filepath;
		if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
			item.kind = LIB_ITEM_FOLDER;
		} else {
			item.kind = classify_file(nm);
			item.file_size_bytes = (uint64_t(fd.nFileSizeHigh) << 32) | uint64_t(fd.nFileSizeLow);
		}
		out.push_back(item);
	} while (FindNextFileA(h, &fd));
	FindClose(h);
#else
	DIR* dp = opendir(dir.c_str());
	if (!dp) return;
	struct dirent* ent = nullptr;
	while ((ent = readdir(dp)) != nullptr) {
		const String nm(ent->d_name);
		if (nm == "." || nm == "..") continue;
		LibraryItem item;
		item.name = nm;
		item.filepath = join_path(dir, nm);
		item.id = item.filepath;
		struct stat st;
		if (stat(item.filepath.c_str(), &st) == 0) {
			if (S_ISDIR(st.st_mode)) {
				item.kind = LIB_ITEM_FOLDER;
			} else {
				item.kind = classify_file(nm);
				item.file_size_bytes = static_cast<uint64_t>(st.st_size);
			}
		} else {
			item.kind = classify_file(nm);
		}
		out.push_back(item);
	}
	closedir(dp);
#endif

	std::sort(out.begin(), out.end(), [](const LibraryItem& a, const LibraryItem& b) {
		if (a.kind == LIB_ITEM_FOLDER && b.kind != LIB_ITEM_FOLDER) return true;
		if (a.kind != LIB_ITEM_FOLDER && b.kind == LIB_ITEM_FOLDER) return false;
		return a.name < b.name;
	});
}

String
LibraryManager::open_library(const String& name, const String& root_dir, bool read_only)
{
	LibraryCatalog cat;
	cat.id = alloc_id("lib");
	cat.name = name.empty() ? basename_of(root_dir) : name;
	cat.root_dir = root_dir;
	cat.read_only = read_only;
	scan_directory(root_dir, cat.items);
	catalogs_.push_back(cat);
	return cat.id;
}

bool
LibraryManager::close_library(const String& catalog_id)
{
	for (size_t i = 0; i < catalogs_.size(); ++i) {
		if (catalogs_[i].id == catalog_id) {
			catalogs_.erase(catalogs_.begin() + static_cast<ptrdiff_t>(i));
			return true;
		}
	}
	return false;
}

bool
LibraryManager::refresh_library(const String& catalog_id)
{
	LibraryCatalog* cat = find_catalog(catalog_id);
	if (!cat) return false;
	scan_directory(cat->root_dir, cat->items);
	return true;
}

void
LibraryManager::refresh_all_libraries()
{
	for (size_t i = 0; i < catalogs_.size(); ++i)
		scan_directory(catalogs_[i].root_dir, catalogs_[i].items);
}

bool
LibraryManager::create_library_folder(const String& catalog_id, const String& folder_name)
{
	LibraryCatalog* cat = find_catalog(catalog_id);
	if (!cat || cat->read_only || folder_name.empty())
		return false;
	const String full = join_path(cat->root_dir, folder_name);
	if (!make_dir_portable(full))
		return false;
	refresh_library(catalog_id);
	return true;
}

bool
LibraryManager::rename_template(const String& catalog_id, const String& old_name, const String& new_name)
{
	LibraryCatalog* cat = find_catalog(catalog_id);
	if (!cat || cat->read_only || old_name.empty() || new_name.empty())
		return false;
	const String old_path = join_path(cat->root_dir, old_name);
	const String new_path = join_path(cat->root_dir, new_name);
	if (std::rename(old_path.c_str(), new_path.c_str()) != 0)
		return false;
	refresh_library(catalog_id);
	return true;
}

std::vector<LibraryItem>
LibraryManager::search_items(const String& query) const
{
	std::vector<LibraryItem> results;
	const String q = to_lower_copy(query);
	for (size_t c = 0; c < catalogs_.size(); ++c) {
		for (size_t i = 0; i < catalogs_[c].items.size(); ++i) {
			const LibraryItem& it = catalogs_[c].items[i];
			if (q.empty() || to_lower_copy(it.name).find(q) != String::npos)
				results.push_back(it);
		}
	}
	// Also include scene symbols matching query
	for (size_t s = 0; s < symbols_.size(); ++s) {
		if (q.empty() || to_lower_copy(symbols_[s].name).find(q) != String::npos) {
			LibraryItem it;
			it.id = symbols_[s].id;
			it.name = symbols_[s].name;
			it.kind = LIB_ITEM_SYMBOL;
			results.push_back(it);
		}
	}
	return results;
}

LibraryCatalog*
LibraryManager::find_catalog(const String& catalog_id)
{
	for (size_t i = 0; i < catalogs_.size(); ++i)
		if (catalogs_[i].id == catalog_id)
			return &catalogs_[i];
	return nullptr;
}

bool
LibraryManager::generate_thumbnail(const String& catalog_id, const String& item_name, int size)
{
	LibraryCatalog* cat = find_catalog(catalog_id);
	if (!cat) return false;
	for (size_t i = 0; i < cat->items.size(); ++i) {
		LibraryItem& it = cat->items[i];
		if (it.name != item_name) continue;
		if (it.kind == LIB_ITEM_TEMPLATE) {
			String errors, warnings;
			Canvas::Handle loaded = open_canvas_as(
				FileSystemNative::instance()->get_identifier(it.filepath),
				it.filepath, errors, warnings);
			if (loaded) {
				it.thumbnail = render_canvas_thumb(loaded, Time(0.0), size);
				const double fps = std::max(1.0, double(loaded->rend_desc().get_frame_rate()));
				const double dur = std::max(0.0, double(loaded->rend_desc().get_time_end() - loaded->rend_desc().get_time_start()));
				it.frame_count = std::max(1, static_cast<int>(std::round(dur * fps)) + 1);
				it.has_thumbnail = true;
				return true;
			}
		}
		const Color bg = (it.kind == LIB_ITEM_SOUND) ? Color(0.15f, 0.35f, 0.25f, 1.0f)
		               : (it.kind == LIB_ITEM_FOLDER) ? Color(0.45f, 0.38f, 0.15f, 1.0f)
		                                              : Color(0.22f, 0.28f, 0.42f, 1.0f);
		it.thumbnail = make_icon_thumb(size, bg, Color(0.9f, 0.92f, 0.96f, 1.0f));
		it.has_thumbnail = true;
		return true;
	}
	return false;
}

int
LibraryManager::generate_all_thumbnails(const String& catalog_id, int size)
{
	LibraryCatalog* cat = find_catalog(catalog_id);
	if (!cat) return 0;
	int count = 0;
	for (size_t i = 0; i < cat->items.size(); ++i)
		if (generate_thumbnail(catalog_id, cat->items[i].name, size))
			++count;
	return count;
}

bool
LibraryManager::delete_thumbnail(const String& catalog_id, const String& item_name)
{
	LibraryCatalog* cat = find_catalog(catalog_id);
	if (!cat) return false;
	for (size_t i = 0; i < cat->items.size(); ++i) {
		if (cat->items[i].name == item_name) {
			cat->items[i].has_thumbnail = false;
			cat->items[i].thumbnail = Surface();
			return true;
		}
	}
	return false;
}

int
LibraryManager::delete_all_thumbnails(const String& catalog_id)
{
	LibraryCatalog* cat = find_catalog(catalog_id);
	if (!cat) return 0;
	int count = 0;
	for (size_t i = 0; i < cat->items.size(); ++i) {
		if (cat->items[i].has_thumbnail) {
			cat->items[i].has_thumbnail = false;
			cat->items[i].thumbnail = Surface();
			++count;
		}
	}
	return count;
}

Surface
LibraryManager::preview_playback_frame(const String& catalog_id, const String& item_name, int frame, double fps, int size) const
{
	for (size_t c = 0; c < catalogs_.size(); ++c) {
		if (catalogs_[c].id != catalog_id) continue;
		for (size_t i = 0; i < catalogs_[c].items.size(); ++i) {
			const LibraryItem& it = catalogs_[c].items[i];
			if (it.name != item_name) continue;
			if (it.kind == LIB_ITEM_TEMPLATE) {
				String errors, warnings;
				Canvas::Handle loaded = open_canvas_as(
					FileSystemNative::instance()->get_identifier(it.filepath),
					it.filepath, errors, warnings);
				if (loaded)
					return render_canvas_thumb(loaded, Time(double(frame) / std::max(1.0, fps)), size);
			}
			return it.has_thumbnail ? it.thumbnail : make_icon_thumb(size, Color(0.2f, 0.2f, 0.25f, 1.0f), Color(0.8f, 0.8f, 0.85f, 1.0f));
		}
	}
	return make_icon_thumb(size, Color(0.15f, 0.15f, 0.18f, 1.0f), Color(0.5f, 0.5f, 0.55f, 1.0f));
}

/* === Symbols & Editing Stack ============================================= */

String
LibraryManager::create_empty_symbol_in_library(const Canvas::Handle& root_canvas, const String& name)
{
	if (!root_canvas) return String();
	SymbolDef sym;
	sym.id = alloc_id("sym");
	sym.name = name.empty() ? sym.id : name;
	sym.canvas = root_canvas->new_child_canvas(sym.id);
	if (!sym.canvas) return String();
	sym.canvas->set_name(sym.name);
	symbols_.push_back(sym);
	return sym.id;
}

// An id for an exported canvas: letters, digits and '_' only, unique in the scene.
static String
unique_symbol_id(const Canvas::Handle& root, const String& name)
{
	String base;
	for (char c : name)
		base += (std::isalnum(static_cast<unsigned char>(c)) || c == '_') ? c : '_';
	if (base.empty() || std::isdigit(static_cast<unsigned char>(base[0])))
		base = "symbol_" + base;
	auto taken = [&root](const String& id) {
		for (const Canvas::Handle& child : root->children())
			if (child && child->get_id() == id) return true;
		return false;
	};
	String id = base;
	for (int n = 2; taken(id); ++n)
		id = base + "_" + std::to_string(n);
	return id;
}

Layer::Handle
LibraryManager::create_empty_symbol(CanvasInterface& ci, const String& name, String* out_symbol_id)
{
	Canvas::Handle canvas = ci.get_canvas();
	if (!canvas || !ci.get_instance()) return Layer::Handle();

	Action::PassiveGrouper group(ci.get_instance().get(), _("Create Symbol"));
	Layer::Handle grp = ci.layer_create("group", canvas);
	if (!grp) return Layer::Handle();
	grp->set_description(name);
	if (!ci.layer_add_action(grp)) return Layer::Handle();

	Action::Handle exp = Action::create("ValueDescExport");
	if (!exp) return Layer::Handle();
	exp->set_param("canvas", canvas);
	exp->set_param("canvas_interface", etl::loose_handle<CanvasInterface>(&ci));
	exp->set_param("value_desc", ValueDesc(grp, "canvas"));
	exp->set_param("name", unique_symbol_id(canvas->get_root(), name));
	if (!exp->is_ready() || !ci.get_instance()->perform_action(exp))
		return Layer::Handle();

	SymbolDef* sym = find_symbol_for_layer(grp);
	if (!sym) return Layer::Handle();
	sym->name = name.empty() ? sym->id : name;
	if (out_symbol_id) *out_symbol_id = sym->id;
	return grp;
}

Layer::Handle
LibraryManager::create_symbol_from_layers(
	CanvasInterface& ci,
	const std::vector<Layer::Handle>& layers,
	const String& name,
	String* out_symbol_id)
{
	Canvas::Handle canvas = ci.get_canvas();
	if (!canvas || !ci.get_instance() || layers.empty() || !layers[0] || !layers[0]->get_canvas())
		return Layer::Handle();

	// Group the layers, then store the group's content once in the file (export its
	// canvas). Both are ordinary actions, so the whole step undoes and redoes cleanly.
	Action::PassiveGrouper group(ci.get_instance().get(), _("Create Symbol"));
	const Canvas::Handle parent = layers[0]->get_canvas();
	const std::set<Layer::Handle> before(parent->begin(), parent->end());

	Action::Handle enc = Action::create("LayerEncapsulate");
	if (!enc) return Layer::Handle();
	enc->set_param("canvas", parent);
	enc->set_param("canvas_interface", etl::loose_handle<CanvasInterface>(&ci));
	for (const Layer::Handle& l : layers)
		if (l && l->get_canvas() == parent)
			enc->set_param("layer", l);
	enc->set_param("description", name);
	if (!enc->is_ready() || !ci.get_instance()->perform_action(enc))
		return Layer::Handle();

	Layer::Handle grp;
	for (Canvas::const_iterator it = parent->begin(); it != parent->end(); ++it)
		if (!before.count(*it)) { grp = *it; break; }
	if (!grp) return Layer::Handle();

	const String id = unique_symbol_id(canvas->get_root(), name);
	Action::Handle exp = Action::create("ValueDescExport");
	if (!exp) return Layer::Handle();
	exp->set_param("canvas", canvas);
	exp->set_param("canvas_interface", etl::loose_handle<CanvasInterface>(&ci));
	exp->set_param("value_desc", ValueDesc(grp, "canvas"));
	exp->set_param("name", id);
	if (!exp->is_ready() || !ci.get_instance()->perform_action(exp))
		return Layer::Handle();

	Canvas::Handle sub = symbol_canvas_of(grp);
	if (!sub) return Layer::Handle();
	SymbolDef sym;
	sym.id = sub->get_id();
	sym.name = name.empty() ? sym.id : name;
	sym.canvas = sub;
	sym.instances.push_back(Layer::LooseHandle(grp));
	symbols_.push_back(sym);
	if (out_symbol_id) *out_symbol_id = sym.id;
	return grp;
}

Layer::Handle
LibraryManager::instantiate_symbol(
	CanvasInterface& ci,
	const String& symbol_id,
	const String& instance_name,
	const Point& origin,
	Real z_depth)
{
	Canvas::Handle canvas = ci.get_canvas();
	SymbolDef* sym = find_symbol(symbol_id);
	if (!canvas || !ci.get_instance() || !sym || !sym->canvas)
		return Layer::Handle();

	Action::PassiveGrouper group(ci.get_instance().get(), _("Instantiate Symbol"));

	Layer::Handle grp = ci.layer_create("group", canvas);
	if (!grp) return Layer::Handle();
	grp->set_description(instance_name.empty() ? ("Symbol: " + sym->name) : instance_name);
	// Bind to the shared exported child canvas (owned by root_canvas + SymbolDef::canvas!)
	grp->set_param("canvas", ValueBase(sym->canvas));
	grp->set_param("origin", ValueBase(origin));
	grp->set_param("z_depth", ValueBase(z_depth));
	ci.layer_add_action(grp);

	sym->instances.push_back(Layer::LooseHandle(grp));
	return grp;
}

Layer::Handle
LibraryManager::duplicate_selected_symbol(CanvasInterface& ci, const Layer::Handle& symbol_layer, bool independent_copy)
{
	Canvas::Handle canvas = ci.get_canvas();
	SymbolDef* sym = find_symbol_for_layer(symbol_layer);
	if (!canvas || !ci.get_instance() || !sym || !sym->canvas)
		return Layer::Handle();

	if (!independent_copy) {
		// Linked duplicate: new instance pointing to the exact same SymbolDef canvas
		return instantiate_symbol(ci, sym->id, sym->name + " (Instance)");
	}

	// Independent duplicate: save values before pushing to symbols_ (avoids iterator/pointer invalidation)
	const Canvas::Handle src_canvas = sym->canvas;
	const String src_name = sym->name;
	Action::PassiveGrouper group(ci.get_instance().get(), _("Duplicate Symbol"));
	const String new_sid = create_empty_symbol_in_library(canvas, src_name + " Copy");
	SymbolDef* copy_sym = find_symbol(new_sid);
	if (!copy_sym || !copy_sym->canvas) return Layer::Handle();

	for (Canvas::const_iterator it = src_canvas->begin(); it != src_canvas->end(); ++it) {
		if (*it) {
			Layer::Handle cloned = (*it)->clone(copy_sym->canvas);
			if (cloned) copy_sym->canvas->push_back(cloned);
		}
	}
	return instantiate_symbol(ci, new_sid, copy_sym->name);
}

std::vector<Layer::Handle>
LibraryManager::expand_symbol(CanvasInterface& ci, const Layer::Handle& symbol_layer, bool wrap_in_group)
{
	std::vector<Layer::Handle> expanded;
	Canvas::Handle canvas = ci.get_canvas();
	if (!canvas || !ci.get_instance() || !symbol_layer)
		return expanded;

	Canvas::Handle sym_canvas = symbol_layer->get_param("canvas").get(Canvas::Handle());
	if (!sym_canvas) return expanded;

	Action::PassiveGrouper group(ci.get_instance().get(), _("Expand Symbol"));

	if (wrap_in_group) {
		// Replace symbol instance with an independent non-symbol Group layer containing cloned children
		Layer::Handle grp = ci.layer_create("group", canvas);
		if (!grp) return expanded;
		grp->set_description(symbol_layer->get_description() + " (Expanded)");
		Canvas::Handle inner = grp->get_param("canvas").get(Canvas::Handle());
		if (inner) {
			for (Canvas::const_iterator it = sym_canvas->begin(); it != sym_canvas->end(); ++it) {
				if (*it) {
					Layer::Handle cloned = (*it)->clone(inner);
					if (cloned) inner->push_back(cloned);
				}
			}
		}
		ci.layer_add_action(grp);
		remove_layer_action(ci, symbol_layer);
		expanded.push_back(grp);
		return expanded;
	}

	// Unpack all layers directly into the parent canvas and remove the symbol instance
	for (Canvas::const_iterator it = sym_canvas->begin(); it != sym_canvas->end(); ++it) {
		if (!(*it)) continue;
		Layer::Handle cloned = (*it)->clone(canvas);
		if (cloned) {
			ci.layer_add_action(cloned);
			expanded.push_back(cloned);
		}
	}
	remove_layer_action(ci, symbol_layer);
	return expanded;
}

String
LibraryManager::convert_symbol_to_template(const String& symbol_id, const String& catalog_id, const String& template_name)
{
	SymbolDef* sym = find_symbol(symbol_id);
	LibraryCatalog* cat = find_catalog(catalog_id);
	if (!sym || !sym->canvas || !cat || cat->read_only)
		return String();

	String fname = template_name.empty() ? sym->name : template_name;
	if (lower_ext(fname) != ".sif")
		fname += ".sif";
	const String full_path = join_path(cat->root_dir, fname);
	if (!save_canvas(FileSystemNative::instance()->get_identifier(full_path), sym->canvas, false))
		return String();
	refresh_library(catalog_id);
	return full_path;
}

SymbolDef*
LibraryManager::find_symbol(const String& symbol_id)
{
	for (size_t i = 0; i < symbols_.size(); ++i)
		if (symbols_[i].id == symbol_id)
			return &symbols_[i];
	return nullptr;
}

SymbolDef*
LibraryManager::find_symbol_for_layer(const Layer::Handle& layer)
{
	if (!layer || layer->get_name() != "group") return nullptr;
	Canvas::Handle sub = layer->get_param("canvas").get(Canvas::Handle());
	if (!sub) return nullptr;
	for (size_t i = 0; i < symbols_.size(); ++i)
		if (symbols_[i].canvas == sub)
			return &symbols_[i];
	// A symbol saved in the file (an exported canvas) is known again after reopening it.
	if (Canvas::Handle exported = symbol_canvas_of(layer)) {
		SymbolDef sym;
		sym.id = exported->get_id();
		sym.name = exported->get_name().empty() ? exported->get_id() : exported->get_name();
		sym.canvas = exported;
		sym.instances.push_back(Layer::LooseHandle(layer));
		symbols_.push_back(sym);
		return &symbols_.back();
	}
	return nullptr;
}

Canvas::Handle
LibraryManager::symbol_canvas_of(const Layer::Handle& layer)
{
	Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(layer);
	if (!pc) return Canvas::Handle();
	Canvas::Handle sub = pc->get_sub_canvas();
	if (!sub || sub->is_inline() || sub->is_root() || !layer->get_canvas())
		return Canvas::Handle();
	// Only canvases of this scene, not other files the scene imports.
	if (sub->get_root() != layer->get_canvas()->get_root())
		return Canvas::Handle();
	return sub;
}

static void
collect_used_canvases(const Canvas::Handle& canvas, std::set<Canvas::Handle>& used)
{
	for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it) {
		Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(*it);
		if (!pc) continue;
		Canvas::Handle sub = pc->get_sub_canvas();
		if (!sub) continue;
		if (sub->is_inline())
			collect_used_canvases(sub, used);
		else if (used.insert(sub).second)
			collect_used_canvases(sub, used);
	}
}

int
LibraryManager::remove_unused_symbol_canvases(CanvasInterface& ci)
{
	Canvas::Handle root = ci.get_canvas() ? Canvas::Handle(ci.get_canvas()->get_root()) : Canvas::Handle();
	if (!root || !ci.get_instance()) return 0;
	std::set<Canvas::Handle> used;
	collect_used_canvases(root, used);
	std::vector<Canvas::Handle> unused;
	for (const Canvas::Handle& child : root->children())
		if (child && !used.count(child))
			unused.push_back(child);
	if (unused.empty()) return 0;

	Action::PassiveGrouper group(ci.get_instance().get(), _("Remove Unused Symbols"));
	int removed = 0;
	for (const Canvas::Handle& child : unused) {
		Action::Handle action = Action::create("CanvasRemove");
		if (!action) break;
		action->set_param("canvas", child);
		action->set_param("canvas_interface", etl::loose_handle<CanvasInterface>(&ci));
		if (action->is_ready() && ci.get_instance()->perform_action(action))
			++removed;
		symbols_.erase(std::remove_if(symbols_.begin(), symbols_.end(),
			[&child](const SymbolDef& s) { return s.canvas == child; }), symbols_.end());
	}
	return removed;
}

bool
LibraryManager::enter_symbol(const Canvas::Handle& root_canvas, const String& symbol_id)
{
	SymbolDef* sym = find_symbol(symbol_id);
	if (!sym || !sym->canvas) return false;
	if (editing_stack_.empty() && root_canvas) {
		EditingStackEntry root_e;
		root_e.symbol_id = "__root__";
		root_e.label = "Top";
		root_e.canvas = root_canvas;
		editing_stack_.push_back(root_e);
	}
	EditingStackEntry entry;
	entry.symbol_id = sym->id;
	entry.label = sym->name;
	entry.canvas = sym->canvas;
	editing_stack_.push_back(entry);
	return true;
}

bool
LibraryManager::leave_symbol()
{
	if (editing_stack_.size() <= 1) {
		editing_stack_.clear();
		return false;
	}
	editing_stack_.pop_back();
	if (editing_stack_.size() == 1 && editing_stack_[0].symbol_id == "__root__")
		editing_stack_.clear();
	return true;
}

void
LibraryManager::leave_to_root()
{
	editing_stack_.clear();
}

String
LibraryManager::editing_breadcrumb() const
{
	if (editing_stack_.empty())
		return "Top";
	String out;
	for (size_t i = 0; i < editing_stack_.size(); ++i) {
		if (i > 0) out += " > ";
		out += editing_stack_[i].label;
	}
	return out;
}

Canvas::Handle
LibraryManager::current_editing_canvas(const Canvas::Handle& fallback_root) const
{
	return editing_stack_.empty() ? fallback_root : editing_stack_.back().canvas;
}

/* === Import through Library & Remove Unused ============================== */

Layer::Handle
LibraryManager::import_file_through_library(CanvasInterface& ci, const String& filepath)
{
	Canvas::Handle canvas = ci.get_canvas();
	if (!canvas || !ci.get_instance() || filepath.empty())
		return Layer::Handle();

	Action::PassiveGrouper group(ci.get_instance().get(), _("Import From Library"));
	const LibraryItemKind kind = classify_file(filepath);

	if (kind == LIB_ITEM_SOUND) {
		Layer::Handle snd = ci.layer_create("sound", canvas);
		if (!snd) return Layer::Handle();
		snd->set_description(basename_of(filepath));
		snd->set_param("filename", ValueBase(filepath));
		ci.layer_add_action(snd);
		return snd;
	}

	if (kind == LIB_ITEM_TEMPLATE) {
		String errors, warnings;
		Canvas::Handle tpl = open_canvas_as(
			FileSystemNative::instance()->get_identifier(filepath),
			filepath, errors, warnings);
		if (!tpl) return Layer::Handle();

		Layer::Handle grp = ci.layer_create("group", canvas);
		if (!grp) return Layer::Handle();
		grp->set_description(basename_of(filepath));
		Canvas::Handle inner = grp->get_param("canvas").get(Canvas::Handle());
		if (inner) {
			for (Canvas::const_iterator it = tpl->begin(); it != tpl->end(); ++it) {
				if (*it) {
					Layer::Handle cloned = (*it)->clone(inner);
					if (cloned) inner->push_back(cloned);
				}
			}
		}
		ci.layer_add_action(grp);
		return grp;
	}

	// Image file: create native `import` layer
	Layer::Handle img = ci.layer_create("import", canvas);
	if (!img) return Layer::Handle();
	img->set_description(basename_of(filepath));
	img->set_param("filename", ValueBase(filepath));
	ci.layer_add_action(img);
	return img;
}

size_t
LibraryManager::remove_unused_symbols(const Canvas::Handle& root_canvas)
{
	size_t removed = 0;
	std::vector<SymbolDef> kept;
	for (size_t i = 0; i < symbols_.size(); ++i) {
		bool used = false;
		if (root_canvas) {
			for (Canvas::const_iterator it = root_canvas->begin(); it != root_canvas->end(); ++it) {
				if (*it && (*it)->get_name() == "group") {
					Canvas::Handle sub = (*it)->get_param("canvas").get(Canvas::Handle());
					if (sub == symbols_[i].canvas) {
						used = true;
						break;
					}
				}
			}
		}
		if (used) {
			kept.push_back(symbols_[i]);
		} else {
			++removed;
		}
	}
	symbols_.swap(kept);
	return removed;
}

/* === Skinning View (Global & Per-Group Skins) ============================ */

void
LibraryManager::define_skin(const SkinDef& skin)
{
	for (size_t i = 0; i < skins_.size(); ++i) {
		if (skins_[i].name == skin.name) {
			skins_[i] = skin;
			return;
		}
	}
	skins_.push_back(skin);
}

int
LibraryManager::apply_global_skin(CanvasInterface& ci, const String& skin_name)
{
	Canvas::Handle canvas = ci.get_canvas();
	if (!canvas || !ci.get_instance()) return 0;

	const SkinDef* def = nullptr;
	for (size_t i = 0; i < skins_.size(); ++i)
		if (skins_[i].name == skin_name) { def = &skins_[i]; break; }

	Action::PassiveGrouper group(ci.get_instance().get(), _("Apply Global Skin"));

	std::vector<std::pair<String, Layer::Handle> > switches;
	collect_switch_layers_recursive(canvas, "", switches);

	int updated = 0;
	for (size_t i = 0; i < switches.size(); ++i) {
		String target = skin_name;
		if (def) {
			std::map<String, String>::const_iterator ov = def->group_overrides.find(switches[i].first);
			if (ov != def->group_overrides.end())
				target = ov->second;
			else if (!def->default_layer_name.empty())
				target = def->default_layer_name;
		}
		ci.change_value(ValueDesc(switches[i].second, "layer_name"), ValueBase(target));
		++updated;
	}
	active_global_skin_ = skin_name;
	return updated;
}

int
LibraryManager::apply_group_skin(CanvasInterface& ci, const String& group_name, const String& skin_name)
{
	Canvas::Handle canvas = ci.get_canvas();
	if (!canvas || !ci.get_instance() || group_name.empty()) return 0;

	const SkinDef* def = nullptr;
	for (size_t i = 0; i < skins_.size(); ++i)
		if (skins_[i].name == skin_name) { def = &skins_[i]; break; }

	Action::PassiveGrouper group(ci.get_instance().get(), _("Apply Group Skin"));

	std::vector<std::pair<String, Layer::Handle> > switches;
	collect_switch_layers_recursive(canvas, "", switches);

	int updated = 0;
	for (size_t i = 0; i < switches.size(); ++i) {
		if (switches[i].first != group_name) continue;
		String target = skin_name;
		if (def) {
			std::map<String, String>::const_iterator ov = def->group_overrides.find(group_name);
			if (ov != def->group_overrides.end())
				target = ov->second;
			else if (!def->default_layer_name.empty())
				target = def->default_layer_name;
		}
		ci.change_value(ValueDesc(switches[i].second, "layer_name"), ValueBase(target));
		++updated;
	}
	active_group_skins_[group_name] = skin_name;
	return updated;
}

String
LibraryManager::active_group_skin(const String& group_name) const
{
	std::map<String, String>::const_iterator it = active_group_skins_.find(group_name);
	return (it != active_group_skins_.end()) ? it->second : active_global_skin_;
}

/* === Node Library Categories ============================================= */

bool
LibraryManager::new_node_category(const String& category_name)
{
	if (category_name.empty()) return false;
	for (size_t i = 0; i < node_categories_.size(); ++i)
		if (node_categories_[i].name == category_name)
			return false;
	NodeCategoryDef cat;
	cat.name = category_name;
	node_categories_.push_back(cat);
	return true;
}

bool
LibraryManager::rename_node_category(const String& old_name, const String& new_name)
{
	if (old_name.empty() || new_name.empty()) return false;
	for (size_t i = 0; i < node_categories_.size(); ++i) {
		if (node_categories_[i].name == old_name) {
			node_categories_[i].name = new_name;
			return true;
		}
	}
	return false;
}

bool
LibraryManager::remove_node_category(const String& category_name)
{
	for (size_t i = 0; i < node_categories_.size(); ++i) {
		if (node_categories_[i].name == category_name) {
			node_categories_.erase(node_categories_.begin() + static_cast<ptrdiff_t>(i));
			return true;
		}
	}
	return false;
}

bool
LibraryManager::add_node_to_category(const String& category_name, const String& node_type)
{
	for (size_t i = 0; i < node_categories_.size(); ++i) {
		if (node_categories_[i].name == category_name) {
			std::vector<String>& list = node_categories_[i].node_types;
			if (std::find(list.begin(), list.end(), node_type) == list.end())
				list.push_back(node_type);
			return true;
		}
	}
	return false;
}

bool
LibraryManager::remove_node_from_category(const String& category_name, const String& node_type)
{
	for (size_t i = 0; i < node_categories_.size(); ++i) {
		if (node_categories_[i].name == category_name) {
			std::vector<String>& list = node_categories_[i].node_types;
			std::vector<String>::iterator it = std::find(list.begin(), list.end(), node_type);
			if (it != list.end()) {
				list.erase(it);
				return true;
			}
			return false;
		}
	}
	return false;
}

/* === Library Command Set ================================================= */

bool
LibraryManager::execute_command(
	LibraryCommand cmd,
	CanvasInterface& ci,
	const Layer::Handle& selected_layer,
	const String& arg)
{
	switch (cmd) {
	case LIB_CMD_NEW_SYMBOL:
		return bool(create_empty_symbol(ci, arg.empty() ? String("Symbol") : arg));
	case LIB_CMD_EDIT_SYMBOL:
		if (SymbolDef* sym = find_symbol_for_layer(selected_layer))
			return enter_symbol(ci.get_canvas(), sym->id);
		return !arg.empty() && enter_symbol(ci.get_canvas(), arg);
	case LIB_CMD_LEAVE_SYMBOL:
		return leave_symbol();
	case LIB_CMD_DUPLICATE_SYMBOL:
		return bool(duplicate_selected_symbol(ci, selected_layer, false));
	case LIB_CMD_EXPAND_SYMBOL:
		return !expand_symbol(ci, selected_layer, false).empty();
	case LIB_CMD_REFRESH:
		refresh_all_libraries();
		return true;
	case LIB_CMD_GENERATE_THUMBS:
		for (size_t i = 0; i < catalogs_.size(); ++i)
			generate_all_thumbnails(catalogs_[i].id);
		return true;
	case LIB_CMD_DELETE_THUMBS:
		for (size_t i = 0; i < catalogs_.size(); ++i)
			delete_all_thumbnails(catalogs_[i].id);
		return true;
	case LIB_CMD_CYCLE_VIEW_MODE:
		view_mode_ = static_cast<LibraryViewMode>((static_cast<int>(view_mode_) + 1) % 3);
		return true;
	}
	return false;
}

void
LibraryManager::clear_all()
{
	catalogs_.clear();
	symbols_.clear();
	editing_stack_.clear();
	skins_.clear();
	node_categories_.clear();
	active_global_skin_.clear();
	active_group_skins_.clear();
	view_mode_ = LIB_VIEW_THUMBNAILS;
	template_prefs_ = TemplatePreferences();
	next_id_ = 1;
}
