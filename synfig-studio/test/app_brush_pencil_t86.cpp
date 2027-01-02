/* === L U L L A B Y ======================================================= */
/*!	\file app_brush_pencil_t86.cpp
**	\brief Deterministic test suite for T8.6 Brush & Pencil parity (46 items).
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
#include <list>
#include <sstream>
#include <vector>

#include <brushlib.h>

#include <synfig/angle.h>
#include <synfig/blinepoint.h>
#include <synfig/canvas.h>
#include <synfig/context.h>
#include <synfig/layer.h>
#include <synfig/main.h>
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/software/surfacesw.h>
#include <synfig/renddesc.h>
#include <synfig/surface.h>
#include <synfig/time.h>

#include <synfigapp/brushmanager.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>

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

static Surface render_canvas(const Canvas::Handle& canvas, const Time& t, int w = 96, int h = 96)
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

static double surface_alpha_sum(const Surface& s)
{
	double sum = 0.0;
	for (int y = 0; y < s.get_h(); ++y)
		for (int x = 0; x < s.get_w(); ++x)
			sum += s[y][x].get_a();
	return sum;
}

static double surface_diff(const Surface& a, const Surface& b)
{
	double diff = 0.0;
	for (int y = 0; y < a.get_h(); ++y) {
		for (int x = 0; x < a.get_w(); ++x) {
			const Color& ca = a[y][x];
			const Color& cb = b[y][x];
			diff += std::fabs(ca.get_r() - cb.get_r())
			      + std::fabs(ca.get_g() - cb.get_g())
			      + std::fabs(ca.get_b() - cb.get_b())
			      + std::fabs(ca.get_a() - cb.get_a());
		}
	}
	return diff;
}

static Layer::Handle make_textured_layer(const Canvas::Handle& canvas)
{
	Layer::Handle layer = Layer::create("lullaby_textured_outline");
	if (!layer)
		return Layer::Handle();
	std::vector<BLinePoint> pts(4);
	for (int i = 0; i < 4; ++i) {
		const Real x = -2.0 + (4.0 * i) / 3.0;
		pts[i].set_vertex(Point(x, 0.0));
		pts[i].set_tangent(Vector(1.0, 0.0));
		pts[i].set_width(1.0f);
	}
	ValueBase bline;
	bline.set_list_of(pts);
	layer->set_param("bline", bline);
	layer->set_param("color", Color(0.1f, 0.1f, 0.1f, 1.0f));
	layer->set_param("width", Real(0.45));
	layer->set_param("spacing", Real(0.18));
	layer->set_param("seed", int(42));
	canvas->push_front(layer);
	return layer;
}

} // anonymous namespace

int main(int argc, char* argv[])
{
	(void)argc;
	synfigapp::Main synfigapp_main(exe_root_path(argv[0]));

	// 1. Pen Stabilizer (Off, Average, Weighted; distance 0..100)
	{
		std::vector<StrokeSample> noisy;
		for (int i = 0; i < 20; ++i) {
			const Real x = i * 0.2;
			const Real y = ((i % 2) == 0) ? 0.5 : -0.5;
			noisy.push_back(StrokeSample(Point(x, y), 0.7f, 0.2f, -0.1f, 30.0f));
		}

		PenStabilizer stab;
		stab.mode = STABILIZER_OFF;
		stab.distance = 80.0;
		std::vector<StrokeSample> off_out = stab.stabilize_stroke(noisy);
		CHECK(off_out.size() == noisy.size());
		CHECK(std::fabs(off_out[5].pos[1] - noisy[5].pos[1]) < 1e-6);

		auto y_energy = [](const std::vector<StrokeSample>& v) {
			double e = 0.0;
			for (size_t i = 2; i < v.size(); ++i)
				e += std::fabs(v[i].pos[1]);
			return e;
		};

		stab.mode = STABILIZER_AVERAGE;
		stab.distance = 60.0;
		std::vector<StrokeSample> avg_out = stab.stabilize_stroke(noisy);
		CHECK(y_energy(avg_out) < y_energy(noisy) * 0.4);

		stab.mode = STABILIZER_WEIGHTED;
		stab.distance = 85.0;
		std::vector<StrokeSample> w_out = stab.stabilize_stroke(noisy);
		CHECK(y_energy(w_out) < y_energy(noisy) * 0.5);

		// Pulled String: the tip stays while the string is slack, then trails the pen by its length
		stab.mode = STABILIZER_PULLED_STRING;
		stab.distance = 50.0; // a string of 0.4 units
		std::vector<StrokeSample> line;
		for (int i = 0; i <= 10; ++i)
			line.push_back(StrokeSample(Point(i * 0.1, 0.0), 0.5f));
		std::vector<StrokeSample> s_out = stab.stabilize_stroke(line);
		CHECK(s_out.size() == line.size());
		CHECK(std::fabs(s_out[3].pos[0]) < 1e-9);           // 0.3 away: still slack
		CHECK(std::fabs(s_out[10].pos[0] - 0.6) < 1e-9);    // 1.0 - 0.4
		CHECK(std::fabs(s_out[10].pressure - 0.5f) < 1e-6f);
		CHECK(std::fabs(s_out[10].pos[1]) < 1e-9);
	}

	// 2. Pen Pressure Feel curve (Linear, Soft, Hard, Custom)
	{
		PressureCurve pc;
		pc.apply_preset(PRESSURE_CURVE_LINEAR);
		const float lin50 = pc.evaluate(0.5f);
		CHECK(std::fabs(lin50 - 0.5f) < 0.02f);

		pc.apply_preset(PRESSURE_CURVE_SOFT);
		const float soft50 = pc.evaluate(0.5f);
		CHECK(soft50 > lin50 + 0.12f);

		pc.apply_preset(PRESSURE_CURVE_HARD);
		const float hard50 = pc.evaluate(0.5f);
		CHECK(hard50 < lin50 - 0.12f);

		pc.min_output = 0.2;
		pc.max_output = 0.8;
		CHECK(pc.evaluate(0.0f) >= 0.19f && pc.evaluate(1.0f) <= 0.81f);
	}

	// 3. Separate Centerline & Contour Smoothing + Pencil Stencils
	{
		std::list<Point> pts;
		std::list<Real> ws;
		for (int i = 0; i < 12; ++i) {
			pts.push_back(Point(i * 0.3, (i % 2 == 0) ? 0.4 : -0.4));
			ws.push_back((i % 2 == 0) ? 0.9 : 0.2);
		}
		StrokeSmoother::smooth_centerline(pts, 75.0);
		StrokeSmoother::smooth_contour(ws, 75.0);

		double max_mid_y = 0.0;
		int idx = 0;
		for (std::list<Point>::const_iterator it = pts.begin(); it != pts.end(); ++it, ++idx) {
			if (idx >= 3 && idx <= 8)
				max_mid_y = std::max(max_mid_y, std::fabs((*it)[1]));
		}
		CHECK(max_mid_y < 0.25);

		std::vector<Real> wv(ws.begin(), ws.end());
		CHECK(std::fabs(wv[5] - wv[6]) < 0.25);

		std::vector<BLinePoint> bl(5);
		StrokeSmoother::apply_pencil_stencil(bl, STENCIL_TAPER_BOTH, 0.1, 1.0);
		CHECK(bl[0].get_width() < 0.2f && bl[2].get_width() > 0.9f && bl[4].get_width() < 0.2f);
		StrokeSmoother::apply_pencil_stencil(bl, STENCIL_TAPER_START, 0.1, 1.0);
		CHECK(bl[0].get_width() < 0.2f && bl[4].get_width() > 0.95f);
		StrokeSmoother::apply_pencil_stencil(bl, STENCIL_TAPER_END, 0.1, 1.0);
		CHECK(bl[0].get_width() > 0.95f && bl[4].get_width() < 0.2f);
	}

	// 4. Layer_LullabyTexturedOutline new T8.6 params & rendering
	{
		Canvas::Handle canvas = Canvas::create();
		canvas->rend_desc().set_frame_rate(24.0f);
		Layer::Handle layer = make_textured_layer(canvas);
		CHECK(layer);

		// Baseline render
		Surface s_base = render_canvas(canvas, Time(0.0));
		CHECK(surface_alpha_sum(s_base) > 30.0);

		// Roundness & Angle & Angle Function & Tilt Sensitivity
		layer->set_param("roundness", Real(0.25));
		layer->set_param("angle", Angle::deg(45.0));
		layer->set_param("angle_function", int(0)); // Constant
		Surface s_flat = render_canvas(canvas, Time(0.0));
		CHECK(surface_diff(s_base, s_flat) > 10.0);

		layer->set_param("roundness", Real(1.0));
		layer->set_param("pen_tilt_sensitivity", Real(0.9));
		layer->set_param("pen_tilt_x", Real(0.8));
		layer->set_param("pen_tilt_y", Real(0.4));
		layer->set_param("angle_function", int(2)); // Azimuth
		Surface s_tilt = render_canvas(canvas, Time(0.0));
		CHECK(surface_diff(s_base, s_tilt) > 5.0);

		layer->set_param("angle_function", int(3)); // Twist
		layer->set_param("pen_rotation", Real(90.0));
		Surface s_twist = render_canvas(canvas, Time(0.0));
		CHECK(surface_alpha_sum(s_twist) > 10.0);

		// Paper texture (Scale, Additive, Aligned)
		layer->set_param("pen_tilt_sensitivity", Real(0.0));
		layer->set_param("paper_texture_filename", String("paper:canvas"));
		layer->set_param("paper_scale", Real(3.0));
		layer->set_param("paper_additive", false);
		layer->set_param("paper_aligned", true);
		Surface s_paper_mul = render_canvas(canvas, Time(0.0));
		CHECK(surface_diff(s_base, s_paper_mul) > 5.0);

		layer->set_param("paper_additive", true);
		layer->set_param("paper_aligned", false);
		Surface s_paper_add = render_canvas(canvas, Time(0.0));
		CHECK(surface_diff(s_paper_mul, s_paper_add) > 5.0);

		// Dual tip
		layer->set_param("paper_texture_filename", String());
		layer->set_param("dual_tip_enabled", true);
		layer->set_param("dual_tip_scale", Real(1.5));
		Surface s_dual = render_canvas(canvas, Time(0.0));
		CHECK(surface_diff(s_base, s_dual) > 5.0);
		layer->set_param("dual_tip_enabled", false);

		// Antialiasing toggle
		layer->set_param("antialiasing", true);
		Surface s_aa_on = render_canvas(canvas, Time(0.0));
		layer->set_param("antialiasing", false);
		Surface s_aa_off = render_canvas(canvas, Time(0.0));
		CHECK(surface_diff(s_aa_on, s_aa_off) > 0.5);
		layer->set_param("antialiasing", true);

		// Flow, Count, Spacing Jitter, Offset
		layer->set_param("flow", Real(0.25));
		Surface s_low_flow = render_canvas(canvas, Time(0.0));
		CHECK(surface_alpha_sum(s_low_flow) < surface_alpha_sum(s_base));
		layer->set_param("flow", Real(1.0));
		layer->set_param("count_per_stamp", int(3));
		layer->set_param("spacing_jitter", Real(0.4));
		layer->set_param("offset_y", Real(0.25));
		Surface s_multi = render_canvas(canvas, Time(0.0));
		CHECK(surface_diff(s_base, s_multi) > 10.0);

		// Animate Pencil Line Texture: off => zero flicker across frames; on => varies per frame
		layer->set_param("count_per_stamp", int(1));
		layer->set_param("offset_y", Real(0.0));
		layer->set_param("animate_texture", false);
		Surface s_f0 = render_canvas(canvas, Time(0.0));
		Surface s_f5 = render_canvas(canvas, Time(5.0 / 24.0));
		CHECK(surface_diff(s_f0, s_f5) < 1e-6);

		layer->set_param("animate_texture", true);
		layer->set_param("texture_offset_type", int(2)); // Random Seed
		Surface s_af0 = render_canvas(canvas, Time(0.0));
		Surface s_af5 = render_canvas(canvas, Time(5.0 / 24.0));
		CHECK(surface_diff(s_af0, s_af5) > 1.0);
	}

	// 5. BrushManager Presets, Eraser Presets, Tip/Texture Library, .myb v3, Persistence
	{
		BrushManager& bm = BrushManager::instance();
		bm.reset_defaults();

		// Supported texture import formats (PNG, TGA, TIF, PSD, SGI)
		CHECK(BrushManager::is_supported_texture_extension("grain.png"));
		CHECK(BrushManager::is_supported_texture_extension("grain.TGA"));
		CHECK(BrushManager::is_supported_texture_extension("grain.tif"));
		CHECK(BrushManager::is_supported_texture_extension("grain.tiff"));
		CHECK(BrushManager::is_supported_texture_extension("grain.psd"));
		CHECK(BrushManager::is_supported_texture_extension("grain.sgi"));
		CHECK(!BrushManager::is_supported_texture_extension("notes.txt"));

		const String tmp_dir = "lullaby_t86_brush_lib";
		// Create a dummy PNG file and import it into Pencil Texture library
		const String src_tex = "lullaby_t86_dummy.png";
		{
			std::ofstream f(src_tex.c_str(), std::ios::binary | std::ios::trunc);
			f << "\x89PNG\r\n\x1a\nDUMMY";
		}
		String tip_id = bm.import_texture_file(src_tex, tmp_dir, "Studio Graphite", true);
		CHECK(!tip_id.empty());
		CHECK(bm.find_tip(tip_id) != nullptr);
		CHECK(bm.rename_tip(tip_id, "Studio Graphite v2"));
		CHECK(bm.find_tip(tip_id)->name == "Studio Graphite v2");
		CHECK(bm.export_tip(tip_id, tmp_dir + "/exported_tip.png"));
		bm.set_selected_pencil_texture_id(tip_id);
		CHECK(bm.get_selected_pencil_texture_id() == tip_id);

		// Create, update, rename, delete Pencil & Eraser presets
		BrushPreset custom_p;
		custom_p.name = "Hero Line";
		custom_p.category = PRESET_PENCIL;
		custom_p.roundness = 0.7;
		custom_p.paper_texture_filename = "paper:watercolor";
		custom_p.paper_scale = 2.5;
		custom_p.opacity_by_pressure = true;
		String pid = bm.create_preset(custom_p);
		CHECK(!pid.empty());
		custom_p.roundness = 0.55;
		CHECK(bm.update_preset(pid, custom_p));
		CHECK(bm.rename_preset(pid, "Hero Line Pro"));
		CHECK(bm.find_preset(pid)->name == "Hero Line Pro");

		BrushPreset custom_e;
		custom_e.name = "Chisel Eraser";
		custom_e.category = PRESET_ERASER;
		custom_e.roundness = 0.4;
		custom_e.angle_deg = 35.0;
		custom_e.myb_settings[BRUSH_RADIUS_LOGARITHMIC] = 2.4f;
		custom_e.myb_settings[BRUSH_ELLIPTICAL_DAB_RATIO] = 2.5f;
		custom_e.myb_settings[BRUSH_ELLIPTICAL_DAB_ANGLE] = 35.0f;
		String eid = bm.create_preset(custom_e);
		CHECK(!eid.empty());

		// Write genuine libmypaint v3 .myb JSON and verify libmypaint parses it!
		const String myb_file = tmp_dir + "/chisel_eraser.myb";
		bm.set_default_texture_pixel_density(2.0);
		bm.set_auto_save_pencil_styles(true);
		bm.set_default_pencil_opacity(0.85);
		bm.set_default_bitmap_canvas_percent(150.0);
		bm.set_display_mode(DISPLAY_STROKE_VIEW);
		bm.set_draw_option(DRAW_BEHIND);
		CHECK(bm.save_library_to_dir(tmp_dir));
		CHECK(BrushManager::write_myb_v3_file(myb_file, custom_e.myb_settings, true));

		std::ifstream mf(myb_file.c_str());
		CHECK(mf.is_open());
		std::stringstream buf;
		buf << mf.rdbuf();
		MyPaintBrush* mp = mypaint_brush_new();
		CHECK(mypaint_brush_from_string(mp, buf.str().c_str()));
		CHECK(std::fabs(mypaint_brush_get_base_value(mp, MYPAINT_BRUSH_SETTING_ERASER) - 1.0f) < 1e-4f);
		CHECK(std::fabs(mypaint_brush_get_base_value(mp, MYPAINT_BRUSH_SETTING_ELLIPTICAL_DAB_ANGLE) - 35.0f) < 1e-3f);
		mypaint_brush_unref(mp);

		// Reload library from disk and confirm everything persisted
		bm.reset_defaults();
		CHECK(bm.load_library_from_dir(tmp_dir));
		CHECK(bm.find_preset(pid) != nullptr && bm.find_preset(pid)->name == "Hero Line Pro");
		CHECK(bm.find_preset(eid) != nullptr && bm.find_preset(eid)->name == "Chisel Eraser");
		CHECK(bm.find_tip(tip_id) != nullptr && bm.find_tip(tip_id)->name == "Studio Graphite v2");
		CHECK(std::fabs(bm.get_default_texture_pixel_density() - 2.0) < 1e-6);
		CHECK(std::fabs(bm.get_default_pencil_opacity() - 0.85) < 1e-6);
		CHECK(std::fabs(bm.get_default_bitmap_canvas_percent() - 150.0) < 1e-6);
		CHECK(bm.get_display_mode() == DISPLAY_STROKE_VIEW);
		CHECK(bm.get_draw_option() == DRAW_BEHIND);

		CHECK(bm.delete_preset(eid));
		CHECK(bm.find_preset(eid) == nullptr);
		CHECK(bm.delete_tip(tip_id));
		CHECK(bm.find_tip(tip_id) == nullptr);
		std::remove(src_tex.c_str());
	}

	// 6. PencilEditEngine: Batch Edit, Retouch (Increase/Decrease/Replace/Smooth + CP Smoothing),
	//    Pump/Deflate Pressure, and Envelope/Perspective Distortion of Textured Strokes!
	{
		Canvas::Handle canvas = Canvas::create();
		etl::handle<Instance> inst = Instance::create(canvas, nullptr);
		etl::handle<CanvasInterface> ci = inst->find_canvas_interface(canvas);
		CHECK(ci);

		Layer::Handle l1 = make_textured_layer(canvas);
		Layer::Handle l2 = make_textured_layer(canvas);
		CHECK(l1 && l2);

		// Batch Edit Pencil Lines
		EditPencilLinesParams ep;
		ep.set_width = true; ep.width = 0.60;
		ep.set_opacity = true; ep.opacity = 0.75;
		ep.set_stencil = true; ep.stencil = STENCIL_TAPER_BOTH;
		ep.set_paper_texture = true; ep.paper_texture = "paper:rough"; ep.paper_scale = 2.0;
		ep.set_animate_texture = true; ep.animate_texture = true; ep.texture_offset_type = 1; ep.texture_seed = 777;
		std::vector<Layer::Handle> batch_layers;
		batch_layers.push_back(l1);
		batch_layers.push_back(l2);
		CHECK(PencilEditEngine::batch_edit_pencil_lines(ci, batch_layers, ep) == 2);
		CHECK(std::fabs(l1->get_param("width").get(Real()) - 0.60) < 1e-4);
		CHECK(std::fabs(l2->get_param("amount").get(Real()) - 0.75) < 1e-4);
		CHECK(l1->get_param("animate_texture").get(bool()) == true);

		// Pencil Retouch: Increase, Decrease, Replace, Smooth + Control Points Smoothing
		CHECK(PencilEditEngine::retouch_bline_layer(ci, l1, Point(0.0, 0.0), 3.0, RETOUCH_REPLACE, 1.0, 1.5, 0.0, 1.0));
		auto get_w = [&](const Layer::Handle& l, size_t idx) -> float {
			ValueBase vb = l->dynamic_param_list().count("bline")
				? (*l->dynamic_param_list().at("bline"))(Time(0))
				: l->get_param("bline");
			std::vector<BLinePoint> pts = vb.get_list_of(BLinePoint());
			return pts[idx].get_width();
		};
		const float w_rep = get_w(l1, 1);
		CHECK(w_rep > 1.0f);

		CHECK(PencilEditEngine::retouch_bline_layer(ci, l1, Point(0.0, 0.0), 3.0, RETOUCH_INCREASE, 0.5, 1.0, 0.0, 1.0));
		CHECK(get_w(l1, 1) > w_rep);
		const float w_inc = get_w(l1, 1);

		CHECK(PencilEditEngine::retouch_bline_layer(ci, l1, Point(0.0, 0.0), 3.0, RETOUCH_DECREASE, 0.5, 1.0, 0.0, 1.0));
		CHECK(get_w(l1, 1) < w_inc);

		CHECK(PencilEditEngine::retouch_bline_layer(ci, l1, Point(0.0, 0.0), 3.0, RETOUCH_SMOOTH, 0.8, 1.0, 0.5, 1.0));

		// Pump / Deflate Pencil Pressure
		const float w_before_pump = get_w(l1, 1);
		CHECK(PencilEditEngine::pump_deflate_pencil_pressure(ci, l1, 1.5));
		const float w_pumped = get_w(l1, 1);
		CHECK(w_pumped > w_before_pump * 1.4f);

		CHECK(PencilEditEngine::pump_deflate_pencil_pressure(ci, l1, 0.5));
		CHECK(get_w(l1, 1) < w_pumped * 0.6f);

		// Distort Textured Stroke via Perspective & Envelope quad
		l2->set_param("animate_texture", false);
		Surface s_before_dist = render_canvas(canvas, Time(0.0));
		Point src_q[4] = { Point(-2, 2), Point(2, 2), Point(2, -2), Point(-2, -2) };
		Point dst_q[4] = { Point(-1.5, 2.5), Point(2.2, 1.0), Point(1.8, -2.2), Point(-2.4, -1.2) };
		CHECK(PencilEditEngine::distort_stroke_quad(ci, l2, src_q, dst_q, true));
		Surface s_after_persp = render_canvas(canvas, Time(0.0));
		CHECK(surface_diff(s_before_dist, s_after_persp) > 5.0);

		CHECK(PencilEditEngine::distort_stroke_quad(ci, l2, dst_q, src_q, false)); // Envelope bilinear
	}

	std::cout << "test_app_brush_pencil_t86: ALL PASSED" << std::endl;
	return EXIT_SUCCESS;
}
