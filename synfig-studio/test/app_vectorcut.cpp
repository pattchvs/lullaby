/* === L U L L A B Y ======================================================= */
/*!	\file test/app_vectorcut.cpp
**	\brief Tests for T7.1: erase, cut and trim vector artwork
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#include <algorithm>
#include <cmath>
#include <functional>
#include <iostream>
#include <vector>

#include <synfig/blinepoint.h>
#include <synfig/canvas.h>
#include <synfig/context.h>
#include <synfig/filesystem_path.h>
#include <synfig/layers/layer_pastecanvas.h>
#include <synfig/rendering/common/task/tasktransformation.h>
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/surface.h>
#include <synfig/valuenodes/valuenode_const.h>

#include <synfigapp/artlayers.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>
#include <synfigapp/nodeviewmodel.h>
#include <synfigapp/vectorcut.h>

using namespace synfig;
using namespace synfigapp;

static int g_failures = 0;

#define CHECK(cond, msg) do { \
	if (!(cond)) { \
		std::cerr << "FAIL [" << __LINE__ << "]: " << (msg) << std::endl; \
		++g_failures; \
	} \
} while (0)

static std::vector<Color> render_canvas(const Canvas::Handle& canvas, int w, int h, const Time& time = Time(0.0))
{
	RendDesc rd = canvas->rend_desc();
	rd.set_wh(w, h);
	canvas->set_time(time);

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

static Color sample_world(const std::vector<Color>& img, int w, int h, const RendDesc& rd, const Point& p)
{
	const Real tlx = rd.get_tl()[0], tly = rd.get_tl()[1];
	const Real brx = rd.get_br()[0], bry = rd.get_br()[1];
	const int ix = std::max(0, std::min(w - 1, static_cast<int>((p[0] - tlx) / (brx - tlx) * w)));
	const int iy = std::max(0, std::min(h - 1, static_cast<int>((p[1] - tly) / (bry - tly) * h)));
	return img[static_cast<size_t>(iy) * w + ix];
}

const int SIZE = 400; // 0.01 for each pixel

struct Scene {
	Canvas::Handle canvas;
	etl::handle<Instance> instance;
	etl::handle<CanvasInterface> ci;

	Scene()
	{
		canvas = Canvas::create();
		canvas->rend_desc().set_tl(Point(-2.0, 2.0));
		canvas->rend_desc().set_br(Point(2.0, -2.0));
		instance = Instance::create(canvas, FileSystem::Handle());
		ci = instance->find_canvas_interface(canvas);
	}

	Layer::Handle add(const String& type, const std::vector<BLinePoint>& points = std::vector<BLinePoint>(), bool loop = false, Canvas::Handle where = Canvas::Handle())
	{
		Layer::Handle layer = Layer::create(type);
		if (!where)
			where = canvas;
		layer->set_canvas(where);
		if (!points.empty()) {
			ValueBase value;
			value.set_list_of(points);
			value.set_loop(loop);
			layer->set_param("bline", value);
		}
		layer->set_param("color", ValueBase(Color(1, 0, 0, 1)));
		where->push_front(layer);
		return layer;
	}

	std::vector<Color> render() const { return render_canvas(canvas, SIZE, SIZE); }
	VectorCut::TargetList all() const
		{ return VectorCut::targets_of_layers(std::list<Layer::Handle>(canvas->begin(), canvas->end()), canvas); }
};

static BLinePoint point(Real x, Real y, Real tx, Real ty, Real width = 1.0)
{
	BLinePoint p;
	p.set_vertex(Point(x, y));
	p.set_tangent(Vector(tx, ty));
	p.set_width(width);
	return p;
}

static Point place(size_t i)
{
	return Point(-2.0 + (i%SIZE + 0.5)*0.01, 2.0 - (i/SIZE + 0.5)*0.01);
}

//! Biggest change of alpha where `where` is true.
static float difference(const std::vector<Color>& a, const std::vector<Color>& b, const std::function<bool(const Point&)>& where)
{
	float worst = 0.f;
	for (size_t i = 0; i < a.size(); ++i)
		if (where(place(i)))
			worst = std::max(worst, std::fabs(a[i].get_a() - b[i].get_a()));
	return worst;
}

static double area(const std::vector<Color>& image, const std::function<bool(const Point&)>& where)
{
	double sum = 0.0;
	for (size_t i = 0; i < image.size(); ++i)
		if (where(place(i)))
			sum += image[i].get_a();
	return sum*0.0001;
}

static bool everywhere(const Point&) { return true; }

//! Erase the middle of a line whose width changes. The rest must not move.
static void test_erase_line()
{
	for (const char* type : { "outline", "advanced_outline", "lullaby_textured_outline" })
		for (int variant = 0; variant < 2; ++variant) {
			const String name = String(type) + (variant ? " by length" : "");
			Scene scene;
			std::vector<BLinePoint> points;
			points.push_back(point(-1.6, -0.4, 2.0, 2.5, 0.4));
			points.push_back(point(0.1, 0.5, 1.5, -0.5, 1.6));
			points.push_back(point(1.6, -0.5, 1.0, -3.0, 0.5));
			Layer::Handle line = scene.add(type, points);
			line->set_param("width", ValueBase(Real(0.2)));
			line->set_param("homogeneous_width", ValueBase(variant == 1));
			line->set_param("homogeneous", ValueBase(variant == 1));
			if (name.find("advanced") == 0) {
				std::vector<WidthPoint> widths;
				widths.push_back(WidthPoint(0.1, 0.5));
				widths.push_back(WidthPoint(0.35, 1.8));
				widths.push_back(WidthPoint(0.8, 0.6));
				ValueBase value;
				value.set_list_of(widths);
				line->set_param("wplist", value);
			}
			const std::vector<Color> before = scene.render();
			CHECK(area(before, everywhere) > 0.2, name + ": there is a line");

			VectorCut::Points stroke;
			stroke.push_back(Point(0.15, 1.2));
			stroke.push_back(Point(0.25, -0.5));
			const VectorCut::Shape shape = VectorCut::brush(stroke, std::vector<Real>(2, 0.2), 0.0025);
			const VectorCut::Result result = VectorCut::cut(*scene.ci, scene.all(), shape, VectorCut::ERASE_INSIDE);
			CHECK(result.changed == 1 && scene.canvas->size() == 2, name + ": two lines are left");
			const std::vector<Color> after = scene.render();
			const bool textured = name.find("lullaby") == 0; // its stamps start again at each piece
			if (!textured)
				CHECK(difference(before, after, [](const Point& p) { return p[0] < -0.15 || p[0] > 0.55; }) < 0.06f, name + ": the rest is the same");
			CHECK(area(after, [](const Point& p) { return std::fabs(p[0] - 0.18) < (0.08); }) < 0.001, name + ": the middle is gone");
			CHECK(area(after, everywhere) > 0.6*area(before, everywhere), name + ": the ends are there");
			CHECK(scene.instance->undo() && scene.canvas->size() == 1, name + ": one undo");
			CHECK(difference(before, scene.render(), everywhere) < 0.001f, name + ": undo brings the line back");
		}
}

static void test_erase_closed_line()
{
	Scene scene;
	std::vector<BLinePoint> points;
	const Real k = 1.656854; // circle of radius 1
	points.push_back(point(1, 0, 0, k));
	points.push_back(point(0, 1, -k, 0));
	points.push_back(point(-1, 0, 0, -k));
	points.push_back(point(0, -1, k, 0));
	for (const char* type : { "outline", "advanced_outline" })
		scene.add(type, points, true)->set_param("width", ValueBase(Real(0.1)));
	const std::vector<Color> before = scene.render();
	// Over the first point, where the line closes.
	const VectorCut::Shape shape = VectorCut::rectangle(Point(0.5, -0.3), Point(1.5, 0.3), 0.0025);
	VectorCut::cut(*scene.ci, scene.all(), shape, VectorCut::ERASE_INSIDE);
	CHECK(scene.canvas->size() == 2, "an open line is left of each closed line");
	const std::vector<Color> after = scene.render();
	CHECK(difference(before, after, [](const Point& p) { return std::fabs(p[1]) > 0.33 || p[0] < 0.4; }) < 0.03f, "the rest of the circle is the same");
	CHECK(area(after, [](const Point& p) { return p[0] > 0.5 && std::fabs(p[1]) < 0.27; }) < 0.0001, "the circle is open");
}

//! Areas lose exactly the shape, even with holes or when they cross themselves.
static void test_cut_areas()
{
	struct Case { const char* name; std::vector<BLinePoint> points; };
	std::vector<Case> cases(3);
	cases[0].name = "blob";
	cases[0].points = { point(-1.3, 0, 0, 3), point(0, 1.2, 2, -0.5), point(1.4, -0.1, -1, -3), point(0, -1.3, -2, 0) };
	cases[1].name = "eight";
	cases[1].points = { point(-1.4, -1, 0, 0), point(1.3, 1.1, 0, 0), point(1.4, -1, 0, 0), point(-1.2, 1.2, 0, 0) };
	cases[2].name = "two turns";
	cases[2].points = { point(1.4, 0, 0, 4), point(-1.4, 0, 0, -4), point(0.9, 0, 0, 2.6), point(-0.9, 0, 0, -2.6) };

	VectorCut::Points lasso;
	for (int i = 0; i < 40; ++i)
		lasso.push_back(Point(0.35 + 0.75*std::cos(i*0.157), 0.1 + (0.55 + 0.2*std::sin(i*0.471))*std::sin(i*0.157)));
	const VectorCut::Shape shapes[] = {
		VectorCut::rectangle(Point(0.013, -3.0), Point(3.0, 3.0), 0.0025),
		VectorCut::rectangle(Point(-0.3, -0.2), Point(0.3, 0.25), 0.0025),
		VectorCut::lasso(lasso, 0.0025) };

	for (const Case& c : cases)
		for (int s = 0; s < 3; ++s)
			for (int direction = 0; direction < 2; ++direction) {
				const String name = strprintf("%s, shape %d, direction %d", c.name, s, direction);
				std::vector<BLinePoint> points = c.points;
				if (direction) {
					std::reverse(points.begin(), points.end());
					for (BLinePoint& p : points)
						p.reverse();
				}
				Scene scene;
				scene.add("region", points, true);
				const std::vector<Color> before = scene.render();

				// What the shape covers, drawn by itself.
				Scene mask;
				for (const VectorCut::Points& loop : shapes[s].loops) {
					std::vector<BLinePoint> edge;
					for (const Point& p : loop)
						edge.push_back(point(p[0], p[1], 0, 0));
					mask.add("region", edge, true);
				}
				const std::vector<Color> covered = mask.render();

				for (VectorCut::Mode mode : { VectorCut::ERASE_INSIDE, VectorCut::ERASE_OUTSIDE }) {
					CHECK(VectorCut::cut(*scene.ci, scene.all(), shapes[s], mode).changed == 1, name + ": cut");
					const std::vector<Color> after = scene.render();
					int wrong = 0;
					for (size_t i = 0; i < after.size(); ++i) {
						const float part = mode == VectorCut::ERASE_INSIDE ? 1.f - covered[i].get_a() : covered[i].get_a();
						if (part < 0.01f || part > 0.99f)
							wrong += std::fabs(after[i].get_a() - before[i].get_a()*part) > 0.1f;
					}
					CHECK(wrong < 12, name + strprintf(": mode %d, %d wrong pixels", mode, wrong));
					CHECK(scene.instance->undo(), "undo");
				}
				CHECK(difference(before, scene.render(), everywhere) < 0.001f, name + ": undo");

				// Split and look at both parts together.
				const VectorCut::Result split = VectorCut::cut(*scene.ci, scene.all(), shapes[s], VectorCut::SPLIT);
				CHECK(!split.inside.empty(), name + ": the part inside");
				const double all = area(before, everywhere), both = area(scene.render(), everywhere);
				CHECK(std::fabs(both - all) < 0.02, name + strprintf(": both parts fill the same area: %f of %f", both, all));
				Matrix away;
				away.set_translate(Vector(50.0, 0.0));
				CHECK(!VectorCut::move(*scene.ci, split.inside, away).empty(), "move");
				CHECK(std::fabs(area(scene.render(), everywhere) - (all - area(before, [&](const Point& p) {
					return covered[size_t((2.0 - p[1])/0.01)*SIZE + size_t((p[0] + 2.0)/0.01)].get_a() > 0.5f; }))) < 0.04, name + ": the part inside moved away");
			}
}

static void test_other_shapes()
{
	Scene scene;
	Layer::Handle circle = scene.add("circle");
	circle->set_param("radius", ValueBase(Real(1.0)));
	circle->set_param("origin", ValueBase(Vector(0.2, 0.0)));
	ValueNode_Const::Handle color = ValueNode_Const::Handle::cast_dynamic(ValueNode_Const::create(Color(0, 0, 1, 1)));
	scene.canvas->add_value_node(color, "skin");
	circle->connect_dynamic_param("color", ValueNode::LooseHandle(color));
	VectorCut::cut(*scene.ci, scene.all(), VectorCut::rectangle(Point(0.2, -3), Point(3, 3), 0.0025), VectorCut::ERASE_INSIDE);
	const std::vector<Color> image = scene.render();
	CHECK(std::fabs(area(image, everywhere) - 3.14159265/2.0) < 0.02, "half a circle");
	CHECK(scene.canvas->size() == 1 && (*scene.canvas->begin())->dynamic_param_list().count("color")
		&& (*scene.canvas->begin())->dynamic_param_list().find("color")->second == color, "the color is still linked to the palette");

	// A copy of the top half, inside a group that moves it.
	{
		Scene other;
		Layer::Handle group = Layer::create("group");
		group->set_canvas(other.canvas);
		Canvas::Handle inner = Canvas::create_inline(other.canvas);
		group->set_param("canvas", ValueBase(inner));
		Transformation moved;
		moved.offset = Vector(0.5, 0.0);
		group->set_param("transformation", ValueBase(moved));
		other.canvas->push_front(group);
		Layer::Handle disk = other.add("circle", std::vector<BLinePoint>(), false, inner);
		disk->set_param("radius", ValueBase(Real(0.5)));
		const VectorCut::TargetList targets = VectorCut::targets_of_layers(std::list<Layer::Handle>(1, disk), other.canvas);
		const VectorCut::Result top = VectorCut::cut(*other.ci, VectorCut::duplicate(*other.ci, targets),
			VectorCut::rectangle(Point(-0.2, 0.0), Point(1.2, 1.0), 0.0025), VectorCut::ERASE_OUTSIDE);
		CHECK(top.inside.size() == 1 && inner->size() == 2, "copied half of the circle");
		Matrix away;
		away.set_translate(Vector(-1.5, 0.0));
		VectorCut::move(*other.ci, top.inside, away);
		const std::vector<Color> halves = other.render();
		CHECK(std::fabs(area(halves, [](const Point& p) { return p[0] < -0.25; }) - 0.3927) < 0.01, "the copy moved");
		CHECK(std::fabs(area(halves, [](const Point& p) { return p[0] > -0.25; }) - 0.7854) < 0.01, "the original is whole");
	}

	// Nothing in the way: nothing happens, and there is nothing to undo.
	CHECK(VectorCut::cut(*scene.ci, scene.all(), VectorCut::rectangle(Point(1.5, 1.5), Point(1.8, 1.8), 0.0025), VectorCut::ERASE_INSIDE).changed == 0, "far away");
	CHECK(scene.instance->undo() && !scene.instance->undo(), "only one action");
}

static void test_trim()
{
	Scene scene;
	auto line = [&](Real x0, Real y0, Real x1, Real y1) {
		const Vector t(x1 - x0, y1 - y0);
		scene.add("outline", { point(x0, y0, t[0], t[1]), point(x1, y1, t[0], t[1]) })->set_param("width", ValueBase(Real(0.04)));
	};
	line(-1, 0, 1.3, 0);
	line(1, -1, 1, 1);
	VectorCut::Points gesture;
	gesture.push_back(Point(1.15, 0.2));
	gesture.push_back(Point(1.2, -0.2));
	CHECK(VectorCut::trim(*scene.ci, scene.all(), gesture).changed == 1, "trimmed one line");
	const std::vector<Color> image = scene.render();
	CHECK(area(image, [](const Point& p) { return p[0] > 1.04; }) < 0.0001, "the end is gone");
	CHECK(area(image, [](const Point& p) { return p[0] < 0.95; }) > 0.07, "the rest is there");
	gesture[0] = Point(-1.5, 1.5);
	gesture[1] = Point(-1.6, 1.4);
	CHECK(VectorCut::trim(*scene.ci, scene.all(), gesture).changed == 0, "nothing under the gesture");

	// A circle drawn by hand, with both ends crossing.
	std::vector<BLinePoint> points;
	std::vector<WidthPoint> widths;
	for (int i = -1; i <= 13; ++i) {
		const Real a = i*0.5236, r = i < 0 ? 1.2 : i > 12 ? 1.25 : 1.0 + (i == 0 ? 0.03 : i == 12 ? -0.02 : 0.0);
		points.push_back(point(r*std::cos(a), r*std::sin(a), -0.52*std::sin(a), 0.52*std::cos(a)));
	}
	widths.push_back(WidthPoint(0.0, 0.2));
	widths.push_back(WidthPoint(1.0, 1.0));
	const size_t count = points.size();
	CHECK(VectorCut::trim_loop(points, widths, true), "the circle crosses itself");
	CHECK(points.size() < count && !widths.empty(), "its ends are gone");
	for (const BLinePoint& p : points)
		CHECK(p.get_vertex().mag() < 1.1, "no leftover");
	const Vector t1 = points[0].get_tangent1(), t2 = points[0].get_tangent2();
	CHECK(t1*t2 > 0.999*t1.mag()*t2.mag(), "smooth where it closes");
	CHECK(!VectorCut::trim_loop(points, widths, false), "nothing more to trim");
}

static void test_node_view_drawing()
{
	Scene scene;
	NodeViewModel model(scene.ci);
	model.create_node_graph_layer("Rig");
	Layer::Handle hand = model.find_layer_for_node(model.add_node("drawing", "Hand", 0.0, 0.0));
	ArtLayers::set_current(ArtLayers::AUTO);
	const std::vector<BLinePoint> square = { point(-1, -1, 0, 0), point(1, -1, 0, 0), point(1, 1, 0, 0), point(-1, 1, 0, 0) };
	for (const char* type : { "region", "outline" }) {
		Layer::Handle layer = scene.ci->add_drawn_layer(type, hand->get_canvas(), hand->get_depth());
		layer->disconnect_dynamic_param("bline");
		layer->disconnect_dynamic_param("width");
		ValueBase value;
		value.set_list_of(square);
		value.set_loop(true);
		layer->set_param("bline", value);
		layer->set_param("width", ValueBase(Real(0.1)));
	}
	CHECK(VectorCut::targets_of_drawing(hand, ArtLayers::AUTO, false).size() == 2, "line and color");
	const VectorCut::TargetList line = VectorCut::targets_of_drawing(hand, ArtLayers::LINE_ART, false);
	CHECK(line.size() == 1 && line[0].layer->get_name() == "outline", "only the line");
	const VectorCut::Shape shape = VectorCut::rectangle(Point(0, -3), Point(3, 3), 0.0025);
	VectorCut::cut(*scene.ci, line, shape, VectorCut::ERASE_INSIDE);
	std::vector<Color> image = scene.render();
	CHECK(area(image, [](const Point& p) { return p[0] > 0.1; }) > 1.7, "the color stays");
	VectorCut::cut(*scene.ci, VectorCut::targets_of_drawing(hand, ArtLayers::AUTO, true), shape, VectorCut::ERASE_INSIDE);
	image = scene.render();
	CHECK(area(image, [](const Point& p) { return p[0] > 0.02; }) < 0.001, "half of the drawing is gone");
	CHECK(area(image, [](const Point& p) { return p[0] < 0.0; }) > 1.9, "the other half stays");
}

int main(int /*argc*/, const char* argv[])
{
#ifdef _WIN32
	const std::string root_path = filesystem::Path::absolute_path(std::string(argv[0]) + "/../../");
#else
	const std::string root_path = filesystem::Path::absolute_path(std::string(argv[0]) + "/../../../");
#endif
	synfigapp::Main main_app(root_path);

	test_erase_line();
	test_erase_closed_line();
	test_cut_areas();
	test_other_shapes();
	test_trim();
	test_node_view_drawing();

	if (g_failures > 0) {
		std::cerr << g_failures << " test(s) FAILED." << std::endl;
		return 1;
	}
	std::cout << "ALL vector cut tests passed!" << std::endl;
	return 0;
}
