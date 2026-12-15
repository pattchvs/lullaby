/* === L U L L A B Y ======================================================= */
/*!	\file app_color_palettes_t85.cpp
**	\brief Deterministic test suite for T8.5 Colour & Palettes parity (43 items),
**	       including the Day -> Night cloned palette acceptance test.
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <vector>

#include <synfig/canvas.h>
#include <synfig/color.h>
#include <synfig/context.h>
#include <synfig/gradient.h>
#include <synfig/layer.h>
#include <synfig/main.h>
#include <synfig/renddesc.h>
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/software/surfacesw.h>
#include <synfig/surface.h>
#include <synfig/time.h>

#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>
#include <synfigapp/palettemanager.h>

using namespace synfig;
using namespace synfigapp;

#define CHECK(x) do { \
	if (!(x)) { \
		std::cerr << "FAILED line " << __LINE__ << ": " #x << std::endl; \
		return EXIT_FAILURE; \
	} \
} while (0)

namespace {

static String exe_root_path(const char* argv0)
{
	String s(argv0 ? argv0 : "");
#ifdef _WIN32
	return filesystem::Path::absolute_path(s + "/../../");
#else
	return filesystem::Path::absolute_path(s + "/../../../");
#endif
}

static Surface render_canvas(const Canvas::Handle& canvas, const Time& t, int w = 64, int h = 64)
{
	RendDesc desc = canvas->rend_desc();
	desc.set_w(w);
	desc.set_h(h);
	desc.set_tl(Point(-3.0, -3.0));
	desc.set_br(Point(3.0, 3.0));
	canvas->rend_desc() = desc;
	canvas->set_time(t);

	rendering::SurfaceResource::Handle sr = new rendering::SurfaceResource();
	sr->create(w, h);
	rendering::Task::Handle task = canvas->build_rendering_task(ContextParams());
	if (task) {
		task->target_surface = sr;
		task->target_rect = RectInt(0, 0, w, h);
		task->source_rect = Rect(Point(-3.0, -3.0), Point(3.0, 3.0));
		rendering::Renderer::Handle renderer = rendering::Renderer::get_renderer("software");
		if (renderer) {
			rendering::Task::List list;
			list.push_back(task);
			renderer->run(list);
		}
	}
	Surface out(w, h);
	out.clear();
	rendering::SurfaceResource::LockRead<rendering::SurfaceSW> lock(sr);
	if (lock && lock->get_surface().is_valid())
		out.copy(lock->get_surface());
	return out;
}

} // anonymous namespace

int main(int argc, char* argv[])
{
	(void)argc;
	synfigapp::Main synfigapp_main(exe_root_path(argv[0]));

	PaletteManager& pm = PaletteManager::instance();
	pm.reset_defaults();

	// 1. ACCEPTANCE TEST (docs/PLAN.md §T8.5):
	//    Switch a character from Day to Night using a cloned palette WITHOUT repainting!
	{
		Canvas::Handle canvas = Canvas::create();
		canvas->rend_desc().set_frame_rate(24.0f);
		etl::handle<Instance> inst = Instance::create(canvas, nullptr);
		etl::handle<CanvasInterface> ci = inst->find_canvas_interface(canvas);
		CHECK(ci);

		const Color day_skin(0.95f, 0.78f, 0.62f, 1.0f);
		const Color day_shirt(0.92f, 0.25f, 0.20f, 1.0f);

		// Build a 2-layer character (Head + Shirt)
		Layer::Handle head = ci->add_layer_to("circle", canvas, 0);
		CHECK(head);
		head->set_description("Char_Head");
		head->set_param("origin", ValueBase(Point(-1.0, 0.0)));
		head->set_param("radius", ValueBase(Real(1.0)));
		head->set_param("color", ValueBase(day_skin));

		Layer::Handle shirt = ci->add_layer_to("circle", canvas, 0);
		CHECK(shirt);
		shirt->set_description("Char_Shirt");
		shirt->set_param("origin", ValueBase(Point(1.0, 0.0)));
		shirt->set_param("radius", ValueBase(Real(1.0)));
		shirt->set_param("color", ValueBase(day_shirt));

		// Create Day palette from selection & bind Colour IDs
		std::vector<Layer::Handle> char_layers;
		char_layers.push_back(head);
		char_layers.push_back(shirt);
		String day_pal = pm.create_palette_from_selection(char_layers, "Hero_Day");
		CHECK(!day_pal.empty());
		CHECK(pm.set_master_palette(day_pal, true));
		CHECK(pm.bind_canvas_to_palette(ci, day_pal) == 2);

		Surface s_day = render_canvas(canvas, Time(0.0));
		const Color px_shirt_day = s_day[32][42]; // inside shirt circle at x=+1
		CHECK(px_shirt_day.get_r() > 0.8f && px_shirt_day.get_b() < 0.35f);

		// Clone Day -> Night (preserves Colour IDs!) & Tint to deep night blue
		String night_pal = pm.clone_palette(day_pal, "Hero_Night");
		CHECK(!night_pal.empty());
		const HarmonyPalette* p_day = pm.find_palette(day_pal);
		const HarmonyPalette* p_night = pm.find_palette(night_pal);
		CHECK(p_day && p_night && p_day->swatches.size() == 2 && p_night->swatches.size() == 2);
		CHECK(p_day->swatches[0].color_id == p_night->swatches[0].color_id);

		CHECK(pm.tint_palette(night_pal, Color(0.10f, 0.16f, 0.45f, 1.0f), TINT_BLEND, 0.85));

		// Apply Whole Palette Override at t=0 -> character switches to Night WITHOUT repainting!
		CHECK(pm.apply_palette_override(ci, night_pal, Time(0.0)) == 2);
		Surface s_night = render_canvas(canvas, Time(0.0));
		const Color px_shirt_night = s_night[32][42];
		CHECK(px_shirt_night.get_b() > px_shirt_night.get_r());
		CHECK(px_shirt_night.get_r() < 0.35f);

		// Animate Colour Fade: Day at t=0.0s -> Night at t=1.0s; verify midpoint at t=0.5s!
		CHECK(pm.fade_to_palette(ci, day_pal, night_pal, 0.0, Time(0.0)) == 2);
		CHECK(pm.fade_to_palette(ci, day_pal, night_pal, 1.0, Time(1.0)) == 2);
		Surface s_mid = render_canvas(canvas, Time(0.5));
		const Color px_mid = s_mid[32][42];
		CHECK(px_mid.get_r() > px_shirt_night.get_r() + 0.15f && px_mid.get_r() < px_shirt_day.get_r() - 0.15f);

		// Override & Fade individual colour
		const String cid0 = p_day->swatches[0].color_id;
		CHECK(pm.fade_individual_color(ci, cid0, Color(1, 0, 0, 1), Color(0, 1, 0, 1), 0.5, Time(2.0)));
		CHECK(pm.override_single_color(ci, cid0, Color(0, 1, 0, 1), Time(2.0)));

		// Orphan warning on delete & orphan recovery + Protect swatch
		CHECK(pm.count_color_id_references(canvas, cid0) == 1);
		CHECK(pm.set_swatch_protected(day_pal, cid0, true));
		CHECK(!pm.update_swatch_color(day_pal, cid0, Color::white())); // refused while protected!
		CHECK(!pm.delete_swatch(day_pal, cid0, canvas));               // refused while protected!
		CHECK(pm.set_swatch_protected(day_pal, cid0, false));

		int orphans = 0;
		CHECK(pm.delete_swatch(day_pal, cid0, canvas, &orphans));
		CHECK(orphans == 1);
		CHECK(pm.recover_orphan_color_id(day_pal, cid0, "Recovered_Skin", day_skin));

		// Optimize Colours (duplicate merge + unused removal) & Optimize Palettes
		pm.add_swatch(day_pal, "Dup_Skin", day_skin);
		pm.add_swatch(day_pal, "Unused_Magenta", Color(1.0f, 0.0f, 1.0f, 1.0f));
		CHECK(!pm.find_duplicate_colors(day_pal).empty());
		CHECK(!pm.find_unused_colors(canvas, day_pal).empty());
		ColorOptimizeReport rep = pm.optimize_colors(ci, day_pal, true, true);
		CHECK(rep.duplicates_merged >= 1 && rep.unused_removed >= 1);

		String extra_unused = pm.create_palette("Temp_Unused_Pal", PALETTE_COLOUR, PALETTE_LOC_SCENE);
		pm.add_swatch(extra_unused, "NeverUsed", Color(0.3f, 0.3f, 0.3f, 1.0f));
		ColorOptimizeReport prep = pm.optimize_palettes(ci, true, false);
		CHECK(prep.palettes_removed >= 1);
	}

	// 2. Duplicate (New IDs), Rename, Order, Locations (Element/Scene/Job/Env),
	//    Clipboard (Cut/Copy/Paste Values/New/Clone/ID), Storage Library,
	//    Gradient & Texture Swatches on Pencil Line, .lpal/.plt/.gpl I/O & Backup
	{
		pm.reset_defaults();
		String p1 = pm.create_palette("Element_Hero", PALETTE_COLOUR, PALETTE_LOC_ELEMENT, "elem_hero");
		String p2 = pm.create_palette("Job_BG", PALETTE_PENCIL_TEXTURE, PALETTE_LOC_JOB);
		String p3 = pm.create_palette("Env_Studio", PALETTE_COLOUR, PALETTE_LOC_ENVIRONMENT);
		CHECK(pm.list_element_palettes("elem_hero").size() == 1);
		CHECK(pm.list_palettes(PALETTE_FILTER_PENCIL_TEXTURE).size() == 1);
		CHECK(pm.move_palette_order(p3, -1));
		CHECK(pm.rename_palette(p3, "Env_Studio_Main"));
		CHECK(pm.find_palette(p3)->name == "Env_Studio_Main");

		String cid_a = pm.add_swatch(p1, "Gold", Color(0.95f, 0.78f, 0.15f, 1.0f));
		String cid_b = pm.add_swatch(p1, "Silver", Color(0.75f, 0.75f, 0.80f, 1.0f));

		// Duplicate generates brand-new color IDs (unlike Clone!)
		String dup_id = pm.duplicate_palette(p1, "Element_Hero_Dup");
		CHECK(pm.find_palette(dup_id)->swatches[0].color_id != cid_a);

		// Clipboard: Copy ID, Copy, Paste as New, Paste as Clone, Paste Values, Cut
		CHECK(pm.copy_color_id(p1, cid_a) == cid_a);
		CHECK(pm.copy_swatch(p1, cid_a, false));
		String pasted_new = pm.paste_swatch_as_new(p3);
		CHECK(!pasted_new.empty() && pasted_new != cid_a);
		String pasted_clone = pm.paste_swatch_as_clone(p3);
		CHECK(pasted_clone == cid_a);
		CHECK(pm.paste_swatch_values(p1, cid_b));
		CHECK(pm.find_palette(p1)->swatches[1].color.get_r() > 0.90f);

		// Colour Storage Library
		pm.add_to_storage_library(pm.find_palette(p1)->swatches[0]);
		CHECK(pm.list_storage_library().size() == 1);

		// Gradient (linear/radial) & Texture swatches on pencil line
		Gradient grad(Color(1, 0, 0, 1), Color(1, 1, 0, 1));
		String grad_cid = pm.add_swatch(p1, "FireGrad", Color::red(), SWATCH_LINEAR_GRADIENT, grad);
		String tex_cid  = pm.add_swatch(p2, "ChalkTex", Color::black(), SWATCH_TEXTURE, Gradient(), "chalk_tip.png");
		CHECK(pm.update_swatch_gradient(p1, grad_cid, grad, true));
		CHECK(pm.update_swatch_texture(p2, tex_cid, "graphite_tip.png"));

		Canvas::Handle c2 = Canvas::create();
		etl::handle<Instance> inst2 = Instance::create(c2, nullptr);
		etl::handle<CanvasInterface> ci2 = inst2->find_canvas_interface(c2);
		Layer::Handle line_l = ci2->add_layer_to("lullaby_textured_outline", c2, 0);
		CHECK(line_l);
		CHECK(pm.apply_swatch_to_pencil_line(ci2, line_l, p2, tex_cid));
		CHECK(line_l->get_param("tip_filename").get(String()) == "graphite_tip.png");
		CHECK(pm.apply_swatch_to_pencil_line(ci2, line_l, p1, grad_cid));

		// File I/O: .lpal, Harmony .plt, GIMP .gpl, Link External, Backup, Remove & Delete on Disk
		const String lpal = "lullaby_t85_test.lpal";
		const String plt  = "lullaby_t85_harmony.plt";
		const String gpl  = "lullaby_t85_gimp.gpl";
		CHECK(pm.save_palette_file(p1, lpal));
		String linked_lpal = pm.import_or_link_palette_file(lpal, true, PALETTE_LOC_JOB);
		CHECK(!linked_lpal.empty() && pm.find_palette(linked_lpal)->is_external_link);
		CHECK(pm.find_palette(linked_lpal)->swatches.size() == pm.find_palette(p1)->swatches.size());

		{
			std::ofstream f(plt.c_str(), std::ios::trunc);
			f << "ToonBoomAnimationInc PaletteFile 2\n"
			  << "Solid Hero_Red 0x091a2b3c4d5e6f01 255 40 30 255\n"
			  << "Solid Hero_Blue 0x091a2b3c4d5e6f02 20 80 240 255\n";
		}
		String imp_plt = pm.import_or_link_palette_file(plt, false, PALETTE_LOC_SCENE);
		CHECK(!imp_plt.empty() && pm.find_palette(imp_plt)->swatches.size() == 2);
		CHECK(pm.find_palette(imp_plt)->swatches[0].color_id == "0x091a2b3c4d5e6f01");

		{
			std::ofstream f(gpl.c_str(), std::ios::trunc);
			f << "GIMP Palette\nName: Studio GPL\n#\n10 20 30 DarkInk\n";
		}
		String imp_gpl = pm.import_or_link_palette_file(gpl, false, PALETTE_LOC_SCENE);
		CHECK(!imp_gpl.empty() && pm.find_palette(imp_gpl)->swatches.size() == 1);

		CHECK(pm.backup_palettes_to_dir("lullaby_t85_backup"));
		CHECK(pm.remove_palette(linked_lpal, true)); // deletes lpal on disk!
		std::ifstream chk_del(lpal.c_str());
		CHECK(!chk_del.is_open());
		std::remove(plt.c_str());
		std::remove(gpl.c_str());
	}

	// 3. Scene Colour Space Management (sRGB, Linear Rec.709, Rec.2020, ACEScg, Display P3; 8/16/32-bit)
	{
		Canvas::Handle c3 = Canvas::create();
		ColourSpaceManager::apply_to_canvas(c3, COLOR_SPACE_ACESCG, BIT_DEPTH_32);
		WorkingColorSpace out_cs = COLOR_SPACE_SRGB;
		SceneBitDepth out_bd = BIT_DEPTH_8;
		ColourSpaceManager::read_from_canvas(c3, out_cs, out_bd);
		CHECK(out_cs == COLOR_SPACE_ACESCG && out_bd == BIT_DEPTH_32);

		// Round-trip accuracy across sRGB <-> ACEScg, Rec.2020, Display P3
		const Color orig(0.75f, 0.42f, 0.25f, 1.0f);
		WorkingColorSpace spaces[] = {
			COLOR_SPACE_LINEAR_REC709, COLOR_SPACE_REC2020, COLOR_SPACE_ACESCG, COLOR_SPACE_DISPLAY_P3
		};
		for (int i = 0; i < 4; ++i) {
			Color ws = ColourSpaceManager::srgb_to_space(orig, spaces[i]);
			Color back = ColourSpaceManager::space_to_srgb(ws, spaces[i]);
			CHECK(std::fabs(back.get_r() - orig.get_r()) < 0.01f);
			CHECK(std::fabs(back.get_g() - orig.get_g()) < 0.01f);
			CHECK(std::fabs(back.get_b() - orig.get_b()) < 0.01f);
		}
	}

	std::cout << "test_app_color_palettes_t85: ALL PASSED" << std::endl;
	return EXIT_SUCCESS;
}
