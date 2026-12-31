/* === L U L L A B Y ======================================================= */
/*! \file test/app_library_symbols_t89.cpp
**  \brief Integration tests for T8.9 Harmony-style Library, Symbols, Editing
**         Stack, Templates, Thumbnails, Preview Playback, Node Categories &
**         Skinning View (all 26 items).
*/
/* ========================================================================= */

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

#include <synfigapp/action.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/librarymanager.h>
#include <synfigapp/main.h>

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

	Canvas::Handle canvas = Canvas::create();
	canvas->rend_desc().set_w(128);
	canvas->rend_desc().set_h(128);
	canvas->rend_desc().set_frame_rate(24.0f);
	etl::handle<synfigapp::Instance> instance = synfigapp::Instance::create(canvas, FileSystem::Handle());
	etl::handle<synfigapp::CanvasInterface> ci = instance->find_canvas_interface(canvas);
	CHECK(bool(ci));

	LibraryManager& lm = LibraryManager::instance();
	lm.clear_all();

	const String lib_dir = make_temp_dir("lullaby_t89_lib");

	// 1. Open/Close/Refresh Library, Create Folder, Rename Template, Search, View Modes, Template Preferences
	const String lib_id = lm.open_library("Props", lib_dir, false);
	CHECK(!lib_id.empty());
	CHECK(lm.catalogs().size() == 1);
	lm.create_library_folder(lib_id, "Characters"); // may already exist on repeat stress runs
	CHECK(lm.refresh_library(lib_id));

	lm.set_view_mode(LIB_VIEW_DETAILS);
	CHECK(lm.view_mode() == LIB_VIEW_DETAILS);
	lm.execute_command(LIB_CMD_CYCLE_VIEW_MODE, *ci);
	CHECK(lm.view_mode() == LIB_VIEW_LIST);

	lm.template_preferences().always_create_new_drawings = true;
	lm.template_preferences().palette_mode = PALETTE_LINK_ORIGINAL;
	lm.template_preferences().show_drawing_layers_separate = true;
	CHECK(lm.template_preferences().always_create_new_drawings);
	CHECK(lm.template_preferences().palette_mode == PALETTE_LINK_ORIGINAL);

	// 2. Symbols: Create Empty in Library, Create from Layers, Linked Instances, Duplicate, Expand (flat & in group)
	const String empty_sym_id = lm.create_empty_symbol_in_library(canvas, "UnusedEmpty");
	CHECK(!empty_sym_id.empty());

	// Create two circles and turn them into a Symbol
	Layer::Handle c1 = ci->layer_create("circle", canvas);
	c1->set_description("HeroCircle");
	c1->set_param("radius", ValueBase(Real(1.2)));
	c1->set_param("color", ValueBase(Color(1.0f, 0.2f, 0.2f, 1.0f)));
	ci->layer_add_action(c1);

	Layer::Handle c2 = ci->layer_create("circle", canvas);
	c2->set_description("HeroEye");
	c2->set_param("radius", ValueBase(Real(0.4)));
	c2->set_param("color", ValueBase(Color(1.0f, 1.0f, 1.0f, 1.0f)));
	ci->layer_add_action(c2);

	std::vector<Layer::Handle> sel;
	sel.push_back(c1);
	sel.push_back(c2);
	String hero_sym_id;
	Layer::Handle inst1 = lm.create_symbol_from_layers(*ci, sel, "HeroRig", &hero_sym_id);
	CHECK(bool(inst1) && !hero_sym_id.empty());
	CHECK(canvas->size() == 1); // 2 circles replaced by 1 symbol instance

	// Linked instance for reused set pieces
	Layer::Handle inst2 = lm.instantiate_symbol(*ci, hero_sym_id, "HeroRig_B", Point(2.0, 0.0), Real(1.0));
	CHECK(bool(inst2));
	CHECK(canvas->size() == 2);
	// Both instances share the exact same symbol child canvas!
	CHECK(inst1->get_param("canvas").get(Canvas::Handle()) == inst2->get_param("canvas").get(Canvas::Handle()));

	// Duplicate Selected Symbol (linked vs independent)
	Layer::Handle inst3_linked = lm.duplicate_selected_symbol(*ci, inst1, false);
	Layer::Handle inst4_indep  = lm.duplicate_selected_symbol(*ci, inst1, true);
	CHECK(bool(inst3_linked) && bool(inst4_indep));
	CHECK(inst3_linked->get_param("canvas").get(Canvas::Handle()) == inst1->get_param("canvas").get(Canvas::Handle()));
	CHECK(inst4_indep->get_param("canvas").get(Canvas::Handle()) != inst1->get_param("canvas").get(Canvas::Handle()));

	// 3. Edit Symbol (Enter / Leave) & Editing Stack breadcrumb
	CHECK(lm.editing_breadcrumb() == "Top");
	CHECK(lm.enter_symbol(canvas, hero_sym_id));
	CHECK(lm.editing_depth() == 2);
	CHECK(lm.editing_breadcrumb() == "Top > HeroRig");
	CHECK(lm.current_editing_canvas(canvas) == lm.find_symbol(hero_sym_id)->canvas);
	// Edit inside the symbol canvas (add a 3rd circle) => automatically reflected in ALL linked instances!
	Layer::Handle inner_add = Layer::create("circle");
	CHECK(bool(inner_add));
	lm.current_editing_canvas(canvas)->push_back(inner_add);
	CHECK(inst2->get_param("canvas").get(Canvas::Handle())->size() == 3);
	CHECK(lm.leave_symbol());
	CHECK(lm.editing_depth() == 0 && lm.editing_breadcrumb() == "Top");

	// 4. Convert Symbol to Template (.sif), Thumbnails, Preview Playback, Rename Template & Import through Library
	const String tpl_path = lm.convert_symbol_to_template(hero_sym_id, lib_id, "hero_rig.sif");
	CHECK(!tpl_path.empty());
	CHECK(lm.generate_all_thumbnails(lib_id, 32) >= 1);
	const Surface prev_f0 = lm.preview_playback_frame(lib_id, "hero_rig.sif", 0, 24.0, 32);
	CHECK(prev_f0.get_w() == 32 && prev_f0.get_h() == 32);
	CHECK(lm.delete_thumbnail(lib_id, "hero_rig.sif"));
	CHECK(lm.generate_thumbnail(lib_id, "hero_rig.sif", 32));

	// Rename template on disk & search
	std::remove((lib_dir + "/hero_rig_v2.sif").c_str());
	CHECK(lm.rename_template(lib_id, "hero_rig.sif", "hero_rig_v2.sif"));
	const std::vector<LibraryItem> found = lm.search_items("hero_rig_v2");
	CHECK(!found.empty() && found[0].name == "hero_rig_v2.sif");

	// Import template & sound through Library
	const size_t before_imp = canvas->size();
	Layer::Handle imported_tpl = lm.import_file_through_library(*ci, lib_dir + "/hero_rig_v2.sif");
	CHECK(bool(imported_tpl) && imported_tpl->get_name() == "group");
	CHECK(canvas->size() == before_imp + 1);

	const String dummy_wav = lib_dir + "/fx.wav";
	{ std::ofstream ofs(dummy_wav.c_str(), std::ios::binary); ofs << "RIFF"; }
	Layer::Handle imported_snd = lm.import_file_through_library(*ci, dummy_wav);
	CHECK(bool(imported_snd) && imported_snd->get_name() == "sound");

	// 5. Expand Symbol (in a Group AND flat into parent canvas)
	const std::vector<Layer::Handle> exp_grp = lm.expand_symbol(*ci, inst3_linked, true);
	CHECK(exp_grp.size() == 1 && exp_grp[0]->get_name() == "group");
	CHECK(lm.find_symbol_for_layer(exp_grp[0]) == nullptr); // no longer linked to symbol

	const std::vector<Layer::Handle> exp_flat = lm.expand_symbol(*ci, inst2, false);
	CHECK(exp_flat.size() == 3); // 3 circles unpacked into parent canvas

	// Remove unused symbols removes `UnusedEmpty` (0 instances), keeps `HeroRig`
	const size_t removed_unused = lm.remove_unused_symbols(canvas);
	CHECK(removed_unused >= 1);
	CHECK(lm.find_symbol(empty_sym_id) == nullptr);
	CHECK(lm.find_symbol(hero_sym_id) != nullptr);

	// 6. Skinning View: Global skin & Per-Group skin driving Switch layers
	Layer::Handle sw_head = ci->layer_create("switch", canvas);
	sw_head->set_description("Head");
	sw_head->set_param("layer_name", ValueBase(String("Default")));
	ci->layer_add_action(sw_head);

	Layer::Handle sw_outfit = ci->layer_create("switch", canvas);
	sw_outfit->set_description("Outfit");
	sw_outfit->set_param("layer_name", ValueBase(String("Default")));
	ci->layer_add_action(sw_outfit);

	SkinDef winter;
	winter.name = "Winter";
	winter.default_layer_name = "WinterDefault";
	winter.group_overrides["Head"] = "WinterHat";
	winter.group_overrides["Outfit"] = "WinterCoat";
	lm.define_skin(winter);

	CHECK(lm.apply_global_skin(*ci, "Winter") == 2);
	CHECK(sw_head->get_param("layer_name").get(String()) == "WinterHat");
	CHECK(sw_outfit->get_param("layer_name").get(String()) == "WinterCoat");
	CHECK(lm.active_global_skin() == "Winter");

	// Per-group skin overrides only Outfit
	CHECK(lm.apply_group_skin(*ci, "Outfit", "SummerTee") == 1);
	CHECK(sw_head->get_param("layer_name").get(String()) == "WinterHat");
	CHECK(sw_outfit->get_param("layer_name").get(String()) == "SummerTee");
	CHECK(lm.active_group_skin("Outfit") == "SummerTee");

	// Undo restores Outfit to WinterCoat
	CHECK(instance->undo());
	CHECK(sw_outfit->get_param("layer_name").get(String()) == "WinterCoat");

	// 7. Node Library Categories (New / Rename / Remove Category, Add / Remove Node)
	CHECK(lm.new_node_category("FX"));
	CHECK(lm.add_node_to_category("FX", "lullaby_particles"));
	CHECK(lm.add_node_to_category("FX", "blur"));
	CHECK(lm.rename_node_category("FX", "StudioFX"));
	CHECK(lm.remove_node_from_category("StudioFX", "blur"));
	CHECK(lm.node_categories().size() == 1 && lm.node_categories()[0].name == "StudioFX");
	CHECK(lm.node_categories()[0].node_types.size() == 1 && lm.node_categories()[0].node_types[0] == "lullaby_particles");
	CHECK(lm.remove_node_category("StudioFX"));
	CHECK(lm.node_categories().empty());

	// Close Library
	CHECK(lm.close_library(lib_id));
	CHECK(lm.catalogs().empty());

	// Symbols stored in the file: undoable, known again without the in-memory list,
	// and unused ones really leave the scene.
	{
		Canvas::Handle sc = Canvas::create();
		sc->rend_desc().set_w(64);
		sc->rend_desc().set_h(64);
		etl::handle<synfigapp::Instance> inst = synfigapp::Instance::create(sc, FileSystem::Handle());
		etl::handle<synfigapp::CanvasInterface> sci = inst->find_canvas_interface(sc);
		Layer::Handle a = sci->layer_create("circle", sc);
		sci->layer_add_action(a);
		Layer::Handle b = sci->layer_create("circle", sc);
		sci->layer_add_action(b);
		std::vector<Layer::Handle> ab{a, b};
		String sid;
		Layer::Handle copy1 = lm.create_symbol_from_layers(*sci, ab, "Tree 1", &sid);
		CHECK(bool(copy1));
		CHECK(sc->size() == 1 && sc->children().size() == 1);
		CHECK(sid == "Tree_1");
		Canvas::Handle sym_canvas = LibraryManager::symbol_canvas_of(copy1);
		CHECK(bool(sym_canvas) && sym_canvas->size() == 2);

		// Undo brings the two circles back and takes the symbol out of the file; redo restores it.
		CHECK(inst->undo());
		CHECK(sc->size() == 2 && sc->children().empty());
		CHECK(inst->redo());
		CHECK(sc->size() == 1 && sc->children().size() == 1);

		// After reopening, the list of symbols is empty: the group is still known as a symbol.
		lm.clear_all();
		Layer::Handle again = *sc->begin();
		CHECK(lm.find_symbol_for_layer(again) != nullptr);
		Layer::Handle copy2 = lm.duplicate_selected_symbol(*sci, again, false);
		CHECK(bool(copy2) && LibraryManager::symbol_canvas_of(copy2) == LibraryManager::symbol_canvas_of(again));

		// An empty symbol nobody uses any more is removed from the file, undoably.
		Layer::Handle empty = lm.create_empty_symbol(*sci, "Spare");
		CHECK(bool(empty) && sc->children().size() == 2);
		{
			synfigapp::Action::Handle rm = synfigapp::Action::create("LayerRemove");
			rm->set_param("canvas", sc);
			rm->set_param("canvas_interface", sci);
			rm->set_param("layer", empty);
			CHECK(inst->perform_action(rm));
		}
		CHECK(lm.remove_unused_symbol_canvases(*sci) == 1);
		CHECK(sc->children().size() == 1);
		CHECK(lm.remove_unused_symbol_canvases(*sci) == 0);
		CHECK(inst->undo());
		CHECK(sc->children().size() == 2);
	}

	std::remove((lib_dir + "/hero_rig_v2.sif").c_str());
	std::remove(dummy_wav.c_str());
	lm.clear_all();

	std::cout << "ALL T8.9 LIBRARY, SYMBOLS & SKINNING TESTS PASSED" << std::endl;
	return 0;
}
