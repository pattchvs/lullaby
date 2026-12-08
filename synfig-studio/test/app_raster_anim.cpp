/* === L U L L A B Y ======================================================= */
/*!	\file test/app_raster_anim.cpp
**	\brief End-to-end tests for T3.1 Raster Animation layer (lullaby_raster_anim):
**	       24-frame painting, hold semantics, Xsheet integration, .sfg ZIP
**	       save/reopen fidelity, and random-order Cobra render determinism.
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
#include <iostream>
#include <string>
#include <vector>

#include <synfig/canvas.h>
#include <synfig/canvasfilenaming.h>
#include <synfig/context.h>
#include <synfig/filesystemnative.h>
#include <synfig/filesystemtemporary.h>
#include <synfig/layer.h>
#include <synfig/layers/layer_bitmap.h>
#include <synfig/loadcanvas.h>
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/software/surfacesw.h>
#include <synfig/rendering/surface.h>

#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>
#include <synfigapp/xsheetmodel.h>

using namespace synfig;
using namespace synfigapp;

static int g_failures = 0;

#define CHECK(cond, msg) do { \
	if (!(cond)) { \
		std::cerr << "FAIL [" << __LINE__ << "]: " << (msg) << std::endl; \
		++g_failures; \
	} \
} while (0)

static std::vector<Color> render_frame(const Canvas::Handle& canvas, int frame, int w, int h)
{
	const float fps = canvas->rend_desc().get_frame_rate();
	const Time t(static_cast<double>(frame) / static_cast<double>(fps));
	canvas->set_time(t);

	RendDesc rd = canvas->rend_desc();
	rd.set_wh(w, h);
	rendering::Task::Handle task = canvas->build_rendering_task(ContextParams());
	std::vector<Color> pixels(static_cast<size_t>(w) * h, Color(0, 0, 0, 0));
	if (!task)
		return pixels;

	rendering::SurfaceResource::Handle surf = new rendering::SurfaceResource();
	surf->create(w, h);
	task->target_surface = surf;
	task->target_rect = RectInt(0, 0, w, h);
	task->source_rect = Rect(rd.get_tl(), rd.get_br());

	rendering::Renderer::Handle renderer = rendering::Renderer::get_renderer("software");
	rendering::Task::List list;
	list.push_back(task);
	renderer->run(list);

	rendering::SurfaceResource::LockReadBase lock(surf);
	if (lock.convert(rendering::Surface::Token::Handle(), false, true)) {
		lock.get_surface()->get_pixels(&pixels[0]);
	}
	return pixels;
}

static bool images_close(const std::vector<Color>& a, const std::vector<Color>& b, float tol = 0.02f)
{
	if (a.size() != b.size()) return false;
	for (size_t i = 0; i < a.size(); ++i) {
		if (std::fabs(a[i].get_r() - b[i].get_r()) > tol
		 || std::fabs(a[i].get_g() - b[i].get_g()) > tol
		 || std::fabs(a[i].get_b() - b[i].get_b()) > tol
		 || std::fabs(a[i].get_a() - b[i].get_a()) > tol)
		{
			return false;
		}
	}
	return true;
}

int main(int /*argc*/, const char* argv[])
{
#ifdef _WIN32
	const std::string root_path = synfig::filesystem::Path::absolute_path(std::string(argv[0]) + "/../../");
#else
	const std::string root_path = synfig::filesystem::Path::absolute_path(std::string(argv[0]) + "/../../../");
#endif
	synfigapp::Main main_app(root_path);

	const int W = 64, H = 64;
	const float FPS = 24.0f;

	// Create canvas backed by a temporary filesystem (just like Studio new document)
	Canvas::Handle canvas = Canvas::create();
	canvas->set_id("RasterAnimTest");
	RendDesc rd;
	rd.set_wh(W, H);
	rd.set_tl(Point(-2.0, 2.0));
	rd.set_br(Point(2.0, -2.0));
	rd.set_frame_rate(FPS);
	rd.set_time_start(Time(0.0));
	rd.set_time_end(Time(24.0 / FPS));
	canvas->rend_desc() = rd;

	FileSystem::Handle container = CanvasFileNaming::make_filesystem_container("untitled.sif", 0, true);
	FileSystem::Handle fs = CanvasFileNaming::make_filesystem(container);
	FileSystemTemporary::Handle tmp_fs = new FileSystemTemporary("raster_test", FileSystemTemporary::get_system_temporary_directory(), fs);
	canvas->set_identifier(tmp_fs->get_identifier(CanvasFileNaming::project_file("untitled.sif")));
	canvas->set_file_name("untitled.sif");

	// Create lullaby_raster_anim layer
	Layer::Handle raw_layer = Layer::create("lullaby_raster_anim");
	CHECK(bool(raw_layer), "lullaby_raster_anim layer created from mod_lullaby_raster");
	if (!raw_layer) return 1;
	raw_layer->set_description("RoughSketch");
	canvas->push_back(raw_layer);

	Layer_Bitmap::Handle raster = Layer_Bitmap::Handle::cast_dynamic(raw_layer);
	CHECK(bool(raster) && raster->is_animated_raster(), "layer inherits Layer_Bitmap with is_animated_raster() == true");
	if (!raster) return 1;

	etl::handle<Instance> instance = Instance::create(canvas, container);
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);
	CHECK(bool(ci), "CanvasInterface ready");

	// 1. Paint 24 distinct frames (0..23) using the exact Brush Tool auto-frame workflow
	std::vector<std::vector<Color> > expected_frames(24);
	for (int f = 0; f < 24; ++f) {
		const Time t(static_cast<double>(f) / FPS);
		const String cel = XsheetModel::prepare_raster_frame_for_paint(ci, raster, t);
		CHECK(!cel.empty(), "prepare_raster_frame_for_paint allocated a cel");
		CHECK(bool(raster->rendering_surface), "cel surface allocated");

		// Paint a distinctive 8x8 colored marker moving across X for each frame
		{
			rendering::SurfaceResource::LockWrite<rendering::SurfaceSW> lock(raster->rendering_surface);
			CHECK(bool(lock), "locked cel surface for painting");
			Surface& s = lock->get_surface();
			const Color c(
				static_cast<float>(f) / 23.0f,
				1.0f - static_cast<float>(f) / 23.0f,
				0.35f + 0.5f * ((f % 4) / 3.0f),
				1.0f );
			const int x0 = 4 + (f * 2);
			const int y0 = 24;
			for (int y = y0; y < y0 + 8 && y < H; ++y)
				for (int x = x0; x < x0 + 8 && x < W; ++x)
					s[y][x] = c;
		}
		raster->commit_active_surface_to_cel();
	}

	CHECK(raster->list_cel_names().size() == 24, "24 distinct cels registered in layer");
	CHECK(raster->is_surface_modified(), "dirty cels tracked before save");

	// Capture rendered pixels for all 24 frames BEFORE saving
	for (int f = 0; f < 24; ++f) {
		expected_frames[f] = render_frame(canvas, f, W, H);
		// Verify frame is non-empty and differs from previous frame
		bool any_opaque = false;
		for (size_t i = 0; i < expected_frames[f].size(); ++i)
			if (expected_frames[f][i].get_a() > 0.5f) { any_opaque = true; break; }
		CHECK(any_opaque, "painted frame has visible pixels");
		if (f > 0)
			CHECK(!images_close(expected_frames[f], expected_frames[f - 1], 0.05f), "consecutive frames differ");
	}

	// 2. Verify Xsheet integration: RoughSketch appears as a raster column, supports hold & Undo!
	XsheetModel xsheet(ci);
	xsheet.refresh();
	CHECK(xsheet.column_count() == 1, "lullaby_raster_anim appears as 1 Xsheet column");
	CHECK(xsheet.columns()[0].is_raster_anim, "column marked as is_raster_anim");
	CHECK(xsheet.columns()[0].name == "RoughSketch", "column name matches layer description");
	CHECK(xsheet.columns()[0].available_drawings.size() == 24, "Xsheet lists all 24 cels");
	CHECK(xsheet.cell_at(0, 5).drawing == "0006" && xsheet.cell_at(0, 5).is_key, "frame 5 exposes cel 0006");

	// Extend hold from frame 5 through frame 7
	CHECK(xsheet.extend_hold(0, 5, 7), "Xsheet extend_hold works on raster anim column");
	CHECK(xsheet.cell_at(0, 6).drawing == "0006" && !xsheet.cell_at(0, 6).is_key, "frame 6 holds cel 0006");
	CHECK(xsheet.cell_at(0, 7).drawing == "0006" && !xsheet.cell_at(0, 7).is_key, "frame 7 holds cel 0006");
	CHECK(xsheet.cell_at(0, 8).drawing == "0009" && xsheet.cell_at(0, 8).is_key, "frame 8 preserved as cel 0009");
	CHECK(images_close(render_frame(canvas, 6, W, H), expected_frames[5]), "rendered held frame 6 matches frame 5");

	// Undo extend_hold so all 24 frames are restored before saving .sfg
	CHECK(instance->undo(), "Undo restores original frame 6 & 7 keys");
	CHECK(xsheet.cell_at(0, 6).drawing == "0007" && xsheet.cell_at(0, 6).is_key, "frame 6 restored to 0007");

	// 3. Save entire 24-frame animation into a real .sfg ZIP container!
	const filesystem::Path tmp_sfg = FileSystemTemporary::generate_system_temporary_filename("lullaby_raster_t31") + filesystem::Path(".sfg");
	CHECK(instance->save_as(tmp_sfg.u8string()), "save_as(.sfg) succeeded");
	CHECK(!raster->is_surface_modified(), "dirty cels cleared after save");

	// 4. Reopen the .sfg from disk into a brand-new Canvas and verify random-order determinism!
	String errors, warnings;
	Canvas::Handle reopened = open_canvas_as(
		FileSystemNative::instance()->get_identifier(tmp_sfg.u8string()),
		tmp_sfg.u8string(),
		errors,
		warnings );
	CHECK(bool(reopened), "reopened .sfg canvas successfully");
	if (reopened) {
		// Render frames OUT OF ORDER (simulating distributed render farm)
		const int check_order[] = { 23, 0, 12, 5, 19, 1, 14, 8, 22, 3 };
		const int ncheck = static_cast<int>(sizeof(check_order) / sizeof(check_order[0]));
		for (int i = 0; i < ncheck; ++i) {
			const int f = check_order[i];
			const std::vector<Color> got = render_frame(reopened, f, W, H);
			if (!images_close(got, expected_frames[f], 0.02f)) {
				float maxd = 0.0f;
				size_t bad_idx = 0;
				for (size_t k = 0; k < got.size(); ++k) {
					float d = std::max(std::max(std::fabs(got[k].get_r() - expected_frames[f][k].get_r()),
					                            std::fabs(got[k].get_g() - expected_frames[f][k].get_g())),
					                   std::max(std::fabs(got[k].get_b() - expected_frames[f][k].get_b()),
					                            std::fabs(got[k].get_a() - expected_frames[f][k].get_a())));
					if (d > maxd) { maxd = d; bad_idx = k; }
				}
				std::cerr << "  frame " << f << " maxd=" << maxd
				          << " got=(" << got[bad_idx].get_r() << "," << got[bad_idx].get_g() << "," << got[bad_idx].get_b() << "," << got[bad_idx].get_a() << ")"
				          << " exp=(" << expected_frames[f][bad_idx].get_r() << "," << expected_frames[f][bad_idx].get_g() << "," << expected_frames[f][bad_idx].get_b() << "," << expected_frames[f][bad_idx].get_a() << ")"
				          << std::endl;
			}
			CHECK(images_close(got, expected_frames[f], 0.02f),
				"reopened .sfg frame matches original painted pixels in random render order");
		}
	}

	// Clean up temp .sfg
	FileSystemNative::instance()->file_remove(tmp_sfg.u8string());

	if (g_failures == 0) {
		std::cout << "ALL T3.1 Raster Animation (24-frame .sfg + Xsheet + determinism) tests passed!" << std::endl;
		return 0;
	}
	std::cerr << g_failures << " test(s) FAILED." << std::endl;
	return 1;
}
