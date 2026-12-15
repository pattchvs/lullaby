/* === L U L L A B Y ======================================================= */
/*!	\file test/app_outputs_cache_t610.cpp
**	\brief Tests for T6.10 Outputs, Cache & Performance (Multi-Display & Display All,
**	       Write & Multi-Layer Write single-command pass export, Chunks & Farm manifests,
**	       Scale-Output presets & custom resolution, Composite Preview Cache,
**	       Per-Node Performance Report, Preview Resolution 1:1..1:32,
**	       Progressive Render Preview, Playback Caching & RAM/Disk Image Cache).
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**
**	This file is part of Lullaby (a fork of Synfig).
**
**	Lullaby is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 2 of the License, or
**	(at your option) any later version.
**
**	Lullaby is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with Lullaby.  If not, see <https://www.gnu.org/licenses/>.
**	\endlegal
*/
/* ========================================================================= */

#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <vector>

#include <synfig/canvas.h>
#include <synfig/context.h>
#include <synfig/filesystemnative.h>
#include <synfig/layer.h>
#include <synfig/layers/layer_pastecanvas.h>
#include <synfig/rendering/common/task/tasktransformation.h>
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/surface.h>

#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>
#include <synfigapp/nodeviewmodel.h>
#include <synfigapp/previewcache.h>

using namespace synfig;
using namespace synfigapp;

#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			std::cerr << "FAIL at line " << __LINE__ << ": " #cond << std::endl; \
			return 1; \
		} \
	} while (0)

namespace {

std::vector<Color> render_canvas(const Canvas::Handle& canvas, int w = 64, int h = 64, Time t = Time(0))
{
	RendDesc rd = canvas->rend_desc();
	rd.set_wh(w, h);
	rd.set_tl(Point(-4.0, 4.0));
	rd.set_br(Point(4.0, -4.0));
	canvas->rend_desc() = rd;
	canvas->set_time(t);

	ContextParams cp;
	cp.render_excluded_contexts = false;
	rendering::Task::Handle task = canvas->build_rendering_task(cp);
	std::vector<Color> pixels(static_cast<size_t>(w) * h, Color(0, 0, 0, 0));
	if (!task)
		return pixels;

	Vector p0 = rd.get_tl();
	Vector p1 = rd.get_br();
	if (p0[0] > p1[0] || p0[1] > p1[1]) {
		Matrix m;
		if (p0[0] > p1[0]) { m.m00 = -1.0; m.m20 = p0[0] + p1[0]; std::swap(p0[0], p1[0]); }
		if (p0[1] > p1[1]) { m.m11 = -1.0; m.m21 = p0[1] + p1[1]; std::swap(p0[1], p1[1]); }
		rendering::TaskTransformationAffine::Handle tr(new rendering::TaskTransformationAffine());
		tr->transformation->matrix = m;
		tr->sub_task() = task;
		task = tr;
	}

	rendering::SurfaceResource::Handle surf = new rendering::SurfaceResource();
	surf->create(w, h);
	task->target_surface = surf;
	task->target_rect = RectInt(0, 0, w, h);
	task->source_rect = Rect(p0, p1);

	rendering::Renderer::Handle renderer = rendering::Renderer::get_renderer("software");
	if (renderer)
		renderer->run(rendering::Task::List(1, task));

	rendering::SurfaceResource::LockReadBase lock(surf);
	if (lock.convert(rendering::Surface::Token::Handle(), false, true))
		lock.get_surface()->get_pixels(&pixels[0]);
	return pixels;
}

int count_color(const std::vector<Color>& s, float min_r, float max_r, float min_b, float max_b)
{
	int cnt = 0;
	for (size_t i = 0; i < s.size(); ++i)
		if (s[i].get_a() > 0.2f && s[i].get_r() >= min_r && s[i].get_r() <= max_r
		 && s[i].get_b() >= min_b && s[i].get_b() <= max_b)
			++cnt;
	return cnt;
}

void add_circle_to_drawing(NodeViewModel& model, const String& drw_id, const Point& center, const Color& color, Real radius = 0.8)
{
	Layer::Handle drw_layer = model.find_layer_for_node(drw_id);
	Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(drw_layer);
	if (!pc || !pc->get_sub_canvas() || pc->get_sub_canvas()->empty())
		return;
	Layer::Handle exp1 = *pc->get_sub_canvas()->begin();
	Layer_PasteCanvas::Handle exp_pc = Layer_PasteCanvas::Handle::cast_dynamic(exp1);
	if (!exp_pc || !exp_pc->get_sub_canvas())
		return;
	Canvas::Handle target_c = exp_pc->get_sub_canvas();
	for (const Layer::Handle& art : *target_c) {
		if (art && art->get_description() == "ColorArt") {
			if (Layer_PasteCanvas::Handle apc = Layer_PasteCanvas::Handle::cast_dynamic(art))
				if (apc->get_sub_canvas()) {
					target_c = apc->get_sub_canvas();
					break;
				}
		}
	}
	Layer::Handle circle = Layer::create("circle");
	circle->set_param("radius", ValueBase(radius));
	circle->set_param("color", ValueBase(color));
	circle->set_param("origin", ValueBase(center));
	circle->set_param("feather", ValueBase(Real(0.0)));
	target_c->push_front(circle);
}

bool is_valid_png_file(const String& path)
{
	std::ifstream ifs(path.c_str(), std::ios::binary);
	if (!ifs.is_open()) return false;
	unsigned char sig[8] = { 0 };
	ifs.read(reinterpret_cast<char*>(sig), 8);
	return ifs.good() && sig[0] == 137 && sig[1] == 80 && sig[2] == 78 && sig[3] == 71;
}

int test_displays_writes_scale_and_perf()
{
	Canvas::Handle canvas = Canvas::create();
	canvas->set_id("T610Canvas");
	canvas->rend_desc().set_w(64);
	canvas->rend_desc().set_h(64);
	canvas->rend_desc().set_frame_rate(24.0f);
	canvas->rend_desc().set_time_start(Time(0));
	canvas->rend_desc().set_time_end(Time(1.0 / 24.0));
	auto instance = Instance::create(canvas, nullptr);
	auto ci = instance->find_canvas_interface(canvas);
	CHECK(ci);

	NodeViewModel model;
	model.set_canvas_interface(ci);
	Layer::Handle gl = model.create_node_graph_layer("T610Graph");
	CHECK(gl);

	// Verify all 4 Output nodes exist in Node Library catalog
	bool has_disp = false, has_w = false, has_mlw = false, has_sc = false;
	const auto cat = NodeViewModel::node_catalog();
	for (size_t i = 0; i < cat.size(); ++i) {
		if (cat[i].type == "display") has_disp = true;
		if (cat[i].type == "write") has_w = true;
		if (cat[i].type == "multi_layer_write") has_mlw = true;
		if (cat[i].type == "scale_output") has_sc = true;
	}
	CHECK(has_disp && has_w && has_mlw && has_sc);

	// Create two characters / passes: Red Character (-1.5, 0) and Blue Shadow (+1.5, 0)
	const String char_id = model.add_node("drawing", "Character", -120.0, 0.0);
	const String shad_id = model.add_node("drawing", "Shadow",     120.0, 0.0);
	add_circle_to_drawing(model, char_id, Point(-1.5, 0.0), Color(1.0f, 0.1f, 0.1f, 1.0f), 0.9);
	add_circle_to_drawing(model, shad_id, Point( 1.5, 0.0), Color(0.1f, 0.2f, 1.0f, 1.0f), 0.9);

	// 1. Multiple Displays + Display All
	const String d_char = model.add_display_node("Display_Char", -120.0, 200.0);
	const String d_shad = model.add_display_node("Display_Shadow", 120.0, 200.0);
	CHECK(model.connect_ports(char_id, 0, d_char, 0, "image"));
	CHECK(model.connect_ports(shad_id, 0, d_shad, 0, "image"));
	CHECK(model.list_display_nodes().size() >= 3); // default Display + Display_Char + Display_Shadow

	CHECK(model.set_active_display(d_char));
	{
		const auto img = render_canvas(canvas, 64, 64);
		CHECK(count_color(img, 0.6f, 1.1f, 0.0f, 0.4f) > 20); // Red Character visible
		CHECK(count_color(img, 0.0f, 0.4f, 0.6f, 1.1f) == 0); // Blue Shadow hidden
	}
	CHECK(model.set_active_display(d_shad));
	{
		const auto img = render_canvas(canvas, 64, 64);
		CHECK(count_color(img, 0.6f, 1.1f, 0.0f, 0.4f) == 0);
		CHECK(count_color(img, 0.0f, 0.4f, 0.6f, 1.1f) > 20);
	}
	CHECK(model.set_active_display("__ALL__"));
	{
		const auto img = render_canvas(canvas, 64, 64);
		CHECK(count_color(img, 0.6f, 1.1f, 0.0f, 0.4f) > 20);
		CHECK(count_color(img, 0.0f, 0.4f, 0.6f, 1.1f) > 20);
	}

	// 2. PLAN.md Acceptance: One command renders Character and Shadow in separate sequences
	//    via Write AND Multi-Layer Write nodes (plus Chunks & Farm job manifests)!
	const String w_char = model.add_write_node("Write_Char", "char_pass", "char_", 0, -120.0, 280.0, false);
	const String w_shad = model.add_write_node("Write_Shadow", "shadow_pass", "shadow_", 0, 120.0, 280.0, false);
	const String mlw = model.add_write_node("MultiPass", "mlw_pass", "shot_", 0, 0.0, 340.0, true);
	CHECK(model.connect_ports(char_id, 0, w_char, 0, "image"));
	CHECK(model.connect_ports(shad_id, 0, w_shad, 0, "image"));
	CHECK(model.connect_ports(char_id, 0, mlw, 0, "image"));
	CHECK(model.connect_ports(shad_id, 0, mlw, 1, "image"));
	if (Layer::Handle mpl = model.find_layer_for_node(mlw))
		mpl->set_param("pass_names", ValueBase(String("Hero;CastShadow")));

	const String out_root = "lullaby_t610_write_test";
	const auto local_rep = model.render_write_nodes(0, 0, 1, 1, out_root);
	CHECK(local_rep.ok);
	// 2 frames * (Write_Char + Write_Shadow + MultiPass.Hero + MultiPass.CastShadow) = 8 PNG files!
	CHECK(local_rep.files_written == 8);
	for (size_t i = 0; i < local_rep.output_files.size(); ++i)
		CHECK(is_valid_png_file(local_rep.output_files[i]));

	const auto chunk_rep = model.render_write_nodes(1, 0, 1, 2, out_root);
	CHECK(chunk_rep.ok && !chunk_rep.manifest_path.empty());
	const auto farm_rep = model.render_write_nodes(2, 0, 1, 4, out_root);
	CHECK(farm_rep.ok && !farm_rep.manifest_path.empty());

	// Cleanup temporary output files
	for (size_t i = 0; i < local_rep.output_files.size(); ++i)
		std::remove(local_rep.output_files[i].c_str());
	std::remove(chunk_rep.manifest_path.c_str());
	std::remove(farm_rep.manifest_path.c_str());

	// 3. Scale-Output node (Resolution Name preset vs Custom Resolution)
	const String sc_id = model.add_node("scale_output", "ScaleHalf", -240.0, 140.0);
	const String d_sc = model.add_display_node("Display_Scaled", -240.0, 220.0);
	CHECK(model.connect_ports(char_id, 0, sc_id, 0, "image"));
	CHECK(model.connect_ports(sc_id, 0, d_sc, 0, "image"));
	CHECK(model.set_active_display(d_sc));
	Layer::Handle sc_pl = model.find_layer_for_node(sc_id);
	CHECK(sc_pl);
	sc_pl->set_param("resolution_name", ValueBase(0)); // Scene Default (64x64 -> 1.0x)
	const int full_red = count_color(render_canvas(canvas, 64, 64), 0.6f, 1.1f, 0.0f, 0.4f);
	sc_pl->set_param("resolution_name", ValueBase(8)); // Custom Resolution
	sc_pl->set_param("custom_width", ValueBase(32));
	sc_pl->set_param("custom_height", ValueBase(32));
	const int half_red = count_color(render_canvas(canvas, 64, 64), 0.6f, 1.1f, 0.0f, 0.4f);
	CHECK(full_red > 20 && half_red > 3 && half_red < full_red / 2);

	// 4. Composite Preview Cache + Per-Node Performance Report + >24 fps playback!
	CHECK(model.set_active_display("__ALL__"));
	CHECK(model.set_composite_preview_cache(true));
	CHECK(model.flush_composite_preview_cache());
	gl->set_param("preview_mode", ValueBase(true));
	gl->set_param("profile_enabled", ValueBase(true));

	// Build a Composite uniting both characters and profile 1st (miss) vs 2nd (cache hit!)
	const String comp_id = model.add_node("composite", "TwoCharsComp", 0.0, 120.0);
	const String d_comp = model.add_display_node("Display_TwoChars", 0.0, 220.0);
	CHECK(model.connect_ports(char_id, 0, comp_id, 0, "image"));
	CHECK(model.connect_ports(shad_id, 0, comp_id, 1, "image"));
	CHECK(model.connect_ports(comp_id, 0, d_comp, 0, "image"));
	CHECK(model.set_active_display(d_comp));

	const auto perf1 = model.get_performance_report(true);
	CHECK(!perf1.empty());
	const auto perf2 = model.get_performance_report(true);
	bool comp_hit = false;
	for (size_t i = 0; i < perf2.size(); ++i)
		if (perf2[i].id == comp_id && perf2[i].cache_hit)
			comp_hit = true;
	CHECK(comp_hit);

	// 24-frame playback benchmark with Preview Cache enabled -> must exceed 24 fps easily!
	const auto t_start = std::chrono::steady_clock::now();
	for (int f = 0; f < 24; ++f) {
		render_canvas(canvas, 64, 64, Time(Real(f % 4) / 24.0));
	}
	const double elapsed_s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t_start).count();
	CHECK(elapsed_s < 1.0); // > 24 fps!

	return 0;
}

int test_preview_playback_and_disk_cache_manager()
{
	auto& pcm = PreviewCacheManager::instance();
	pcm.clear_all();

	// Preview Resolution (1:1 up to 1:32)
	const int divs[6] = { 1, 2, 4, 8, 16, 32 };
	for (int i = 0; i < 6; ++i) {
		pcm.set_preview_resolution(divs[i]);
		CHECK(pcm.preview_resolution() == divs[i]);
		int sw = 0, sh = 0;
		pcm.scaled_dimensions(1920, 1080, sw, sh);
		CHECK(sw == (1920 + divs[i] - 1) / divs[i]);
		CHECK(sh == (1080 + divs[i] - 1) / divs[i]);
	}

	// Progressive Render Preview ladder
	pcm.set_preview_resolution(1);
	pcm.set_progressive_preview(true);
	const auto passes = pcm.progressive_pass_divisors();
	CHECK(passes.size() == 4 && passes.front() == 8 && passes.back() == 1);
	pcm.set_progressive_preview(false);
	CHECK(pcm.progressive_pass_divisors().size() == 1);

	// Playback Caching (Enable + size) & Render View Image Cache (RAM % + Disk Path)
	pcm.set_playback_cache_enabled(true);
	pcm.set_playback_cache_max_mb(64);
	pcm.set_ram_percent(35);
	CHECK(pcm.ram_percent() == 35);
	const String disk_dir = "lullaby_t610_disk_cache";
	pcm.set_disk_cache_path(disk_dir);

	std::vector<Color> frame(16 * 16, Color(0.8f, 0.4f, 0.2f, 1.0f));
	pcm.put_frame("shot1:disp0:f12:1", 16, 16, frame);
	CHECK(pcm.cached_frame_count() == 1);

	int ow = 0, oh = 0;
	std::vector<Color> got;
	CHECK(pcm.get_frame("shot1:disp0:f12:1", ow, oh, got));
	CHECK(ow == 16 && oh == 16 && got.size() == 256);
	CHECK(std::fabs(got[0].get_r() - 0.8f) < 0.02f);

	// Clear RAM LRU -> disk cache still serves the frame!
	pcm.clear_all();
	CHECK(pcm.cached_frame_count() == 0);
	got.clear();
	CHECK(pcm.get_frame("shot1:disp0:f12:1", ow, oh, got));
	CHECK(ow == 16 && oh == 16 && std::fabs(got[0].get_r() - 0.8f) < 0.02f);

	pcm.set_disk_cache_path("");
	pcm.clear_all();
	return 0;
}

} // anonymous namespace

int main(int /*argc*/, const char* argv[])
{
#ifdef _WIN32
	const String root = filesystem::Path::absolute_path(String(argv[0]) + "/../../");
#else
	const String root = filesystem::Path::absolute_path(String(argv[0]) + "/../../../");
#endif
	synfigapp::Main main_app(root);

	if (test_displays_writes_scale_and_perf() != 0)
		return 1;
	if (test_preview_playback_and_disk_cache_manager() != 0)
		return 1;

	std::cout << "test_app_outputs_cache_t610: ALL PASSED" << std::endl;
	return 0;
}
