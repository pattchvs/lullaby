/* === L U L L A B Y ======================================================= */
/*!	\file test/app_stack_to_nodes.cpp
**	\brief Tests for T4.5 Stack <-> Node View Converter:
**	       multi-layer stack conversion with duplicate descriptions,
**	       reverse flatten Nodes -> Stack + Ctrl+Z Undo, AND converting
**	       the real Sita reference scene (bench/scenes/sita/sita.sif) to
**	       Node View with frame-by-frame pixel-identical Cobra output.
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#include <cmath>
#include <iostream>
#include <vector>

#include <synfig/canvas.h>
#include <synfig/context.h>
#include <synfig/filesystem_path.h>
#include <synfig/filesystemnative.h>
#include <synfig/layer.h>
#include <synfig/layers/layer_pastecanvas.h>
#include <synfig/loadcanvas.h>
#include <synfig/rendering/common/task/tasktransformation.h>
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/surface.h>
#include <synfig/transformation.h>

#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>
#include <synfigapp/nodeviewmodel.h>

using namespace synfig;
using namespace synfigapp;

static int g_failures = 0;

#define CHECK(cond, msg) do { \
	if (!(cond)) { \
		std::cerr << "FAIL [" << __LINE__ << "]: " << (msg) << std::endl; \
		++g_failures; \
	} \
} while (0)

static std::vector<Color> render_at_time(const Canvas::Handle& canvas, Time t, int w, int h)
{
	RendDesc rd = canvas->rend_desc();
	rd.set_wh(w, h);
	canvas->set_time(t);

	rendering::Task::Handle task = canvas->build_rendering_task(ContextParams());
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
	rendering::Task::List list;
	list.push_back(task);
	renderer->run(list);

	rendering::SurfaceResource::LockReadBase lock(surf);
	if (lock.convert(rendering::Surface::Token::Handle(), false, true)) {
		lock.get_surface()->get_pixels(&pixels[0]);
	}
	return pixels;
}

static double max_pixel_diff(const std::vector<Color>& a, const std::vector<Color>& b)
{
	if (a.size() != b.size())
		return 1e9;
	double mx = 0.0;
	for (size_t i = 0; i < a.size(); ++i) {
		mx = std::max(mx, static_cast<double>(std::fabs(a[i].get_r() - b[i].get_r())));
		mx = std::max(mx, static_cast<double>(std::fabs(a[i].get_g() - b[i].get_g())));
		mx = std::max(mx, static_cast<double>(std::fabs(a[i].get_b() - b[i].get_b())));
		mx = std::max(mx, static_cast<double>(std::fabs(a[i].get_a() - b[i].get_a())));
	}
	return mx;
}

static size_t count_non_transparent(const std::vector<Color>& img)
{
	size_t n = 0;
	for (size_t i = 0; i < img.size(); ++i)
		if (img[i].get_a() > 0.05f)
			++n;
	return n;
}

int main(int /*argc*/, const char* argv[])
{
#ifdef _WIN32
	const std::string root_path = filesystem::Path::absolute_path(std::string(argv[0]) + "/../../");
#else
	const std::string root_path = filesystem::Path::absolute_path(std::string(argv[0]) + "/../../../");
#endif
	synfigapp::Main main_app(root_path);

	// 1. Multi-layer stack with duplicate names, group transform, and semi-transparency:
	//    Stack -> Node View -> Flatten to Stack -> Undo -> Undo
	{
		const int W = 96, H = 96;
		Canvas::Handle canvas = Canvas::create();
		RendDesc rd;
		rd.set_wh(W, H);
		rd.set_tl(Point(-2.0, 2.0));
		rd.set_br(Point(2.0, -2.0));
		rd.set_frame_rate(24.0f);
		canvas->rend_desc() = rd;

		// Back layer (depth 2): blue rectangle
		Layer::Handle bg = Layer::create("rectangle");
		bg->set_description("Part");
		bg->set_param("point1", Point(-1.5, -1.5));
		bg->set_param("point2", Point(1.5, 1.5));
		bg->set_param("color", Color(0.2f, 0.4f, 0.9f, 1.0f));

		// Middle layer (depth 1): transformed Group with red rectangle (duplicate name "Part"!)
		Layer::Handle mid_grp = Layer::create("group");
		mid_grp->set_description("Part");
		Transformation tr;
		tr.offset = Vector(0.35, 0.25);
		mid_grp->set_param("transformation", ValueBase(tr));
		{
			Canvas::Handle sc = Canvas::create_inline(canvas);
			Layer::Handle r = Layer::create("rectangle");
			r->set_param("point1", Point(-0.8, -0.8));
			r->set_param("point2", Point(0.8, 0.8));
			r->set_param("color", Color(0.9f, 0.2f, 0.2f, 1.0f));
			sc->push_back(r);
			Layer_PasteCanvas::Handle::cast_dynamic(mid_grp)->set_sub_canvas(sc);
		}

		// Top layer (depth 0): semi-transparent yellow accent
		Layer::Handle fg = Layer::create("rectangle");
		fg->set_description("Accent");
		fg->set_param("point1", Point(-0.5, -0.5));
		fg->set_param("point2", Point(0.9, 0.9));
		fg->set_param("color", Color(0.95f, 0.85f, 0.15f, 1.0f));
		fg->set_param("amount", Real(0.55));

		canvas->push_back(fg);
		canvas->push_back(mid_grp);
		canvas->push_back(bg);

		const std::vector<Color> img_before = render_at_time(canvas, Time(0.0), W, H);
		CHECK(count_non_transparent(img_before) > 1000, "multi-layer stack renders visibly before conversion");

		etl::handle<Instance> instance = Instance::create(canvas, FileSystem::Handle());
		etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);
		NodeViewModel model(ci);

		Layer::Handle ng = model.convert_stack_to_node_graph("Converted");
		CHECK(bool(ng), "convert_stack_to_node_graph succeeded");
		CHECK(canvas->size() == 1 && canvas->front()->get_name() == "lullaby_node_graph",
		      "root canvas now holds single lullaby_node_graph layer");
		// 3 Drawing nodes + Composite + Display = 5 nodes
		CHECK(model.graph().nodes.size() == 5, "converted graph has 3 Drawings + Composite + Display");

		const std::vector<Color> img_after = render_at_time(canvas, Time(0.0), W, H);
		const double diff_conv = max_pixel_diff(img_before, img_after);
		std::cout << "Stack->NodeView test1 max pixel diff: " << diff_conv << std::endl;
		if (diff_conv >= 1e-4) {
			for (size_t i = 0; i < img_before.size(); ++i) {
				double d = std::max(
					std::max(std::fabs(img_before[i].get_r() - img_after[i].get_r()),
					         std::fabs(img_before[i].get_g() - img_after[i].get_g())),
					std::max(std::fabs(img_before[i].get_b() - img_after[i].get_b()),
					         std::fabs(img_before[i].get_a() - img_after[i].get_a())));
				if (d >= 1e-4) {
					std::cerr << "First mismatch at (" << (i % W) << "," << (i / W) << "): before=("
					          << img_before[i].get_r() << "," << img_before[i].get_g() << ","
					          << img_before[i].get_b() << "," << img_before[i].get_a() << ") after=("
					          << img_after[i].get_r() << "," << img_after[i].get_g() << ","
					          << img_after[i].get_b() << "," << img_after[i].get_a() << ")" << std::endl;
					break;
				}
			}
		}
		CHECK(diff_conv < 1e-4, "Stack -> Node View renders pixel-identically (diff < 1e-4)");

		// Reverse: Flatten Node View -> Stack
		CHECK(model.flatten_node_graph_to_stack(), "flatten_node_graph_to_stack succeeded");
		CHECK(canvas->size() == 3, "flattened canvas restored all 3 stack layers");
		const std::vector<Color> img_flat = render_at_time(canvas, Time(0.0), W, H);
		CHECK(max_pixel_diff(img_before, img_flat) < 1e-4, "Nodes -> Stack renders pixel-identically");

		// Undo flatten -> Node View returns; Undo convert -> original stack returns!
		CHECK(instance->undo(), "Undo flatten succeeded");
		CHECK(canvas->size() == 1 && canvas->front()->get_name() == "lullaby_node_graph",
		      "Undo flatten restored lullaby_node_graph");
		CHECK(instance->undo(), "Undo convert succeeded");
		CHECK(canvas->size() == 3, "Undo convert restored original 3-layer stack");
		const std::vector<Color> img_undone = render_at_time(canvas, Time(0.0), W, H);
		CHECK(max_pixel_diff(img_before, img_undone) < 1e-4, "Undo restored identical stack pixels");
	}

	// 2. Real reference scene (bench/scenes/sita/sita.sif) -> Node View frame-by-frame identity!
#ifdef LULLABY_SOURCE_DIR
	{
		const std::string sita_path = std::string(LULLABY_SOURCE_DIR) + "/bench/scenes/sita/sita.sif";
		if (FileSystemNative::instance()->is_file(sita_path)) {
			String errors, warnings;
			Canvas::Handle sita = open_canvas_as(
				FileSystemNative::instance()->get_identifier(sita_path),
				sita_path, errors, warnings );
			CHECK(bool(sita), "opened bench/scenes/sita/sita.sif reference scene");
			if (sita) {
				const int SW = 160, SH = 120;
				const std::vector<Color> f0_before  = render_at_time(sita, Time(0.0), SW, SH);
				const std::vector<Color> f10_before = render_at_time(sita, Time(10.0 / 24.0), SW, SH);
				CHECK(count_non_transparent(f0_before) > 1000, "Sita frame 0 renders non-empty character");

				etl::handle<Instance> inst = Instance::create(sita, FileSystem::Handle());
				etl::handle<CanvasInterface> ci = inst->find_canvas_interface(sita);
				NodeViewModel model(ci);

				Layer::Handle ng = model.convert_stack_to_node_graph("Sita Node Graph");
				CHECK(bool(ng), "converted Sita reference scene to Node View");
				// Sita has 21 limb groups inside (stk) -> all 21 become individual Drawing nodes + Composite + Display!
				CHECK(model.graph().nodes.size() >= 23, "Sita Node View exposes all 21 limb groups as Drawing nodes");

				const std::vector<Color> f0_after  = render_at_time(sita, Time(0.0), SW, SH);
				const std::vector<Color> f10_after = render_at_time(sita, Time(10.0 / 24.0), SW, SH);
				const double d0  = max_pixel_diff(f0_before, f0_after);
				const double d10 = max_pixel_diff(f10_before, f10_after);
				std::cout << "Sita Stack->NodeView max pixel diff: frame0=" << d0
				          << " frame10=" << d10 << " nodes=" << model.graph().nodes.size() << std::endl;
				CHECK(d0 < 1e-4, "Sita frame 0 is pixel-identical after Stack -> Node View conversion");
				CHECK(d10 < 1e-4, "Sita frame 10 is pixel-identical after Stack -> Node View conversion");
			}
		}
	}
#endif

	if (g_failures > 0) {
		std::cerr << g_failures << " test(s) FAILED." << std::endl;
		return 1;
	}
	std::cout << "ALL T4.5 Stack <-> Node View Converter tests passed!" << std::endl;
	return 0;
}
