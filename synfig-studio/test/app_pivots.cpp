/* === L U L L A B Y ======================================================= */
/*!	\file test/app_pivots.cpp
**	\brief Tests for pivots of layers and drawings
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#include <cmath>
#include <cstdio>
#include <iostream>

#include <synfig/canvas.h>
#include <synfig/canvasfilenaming.h>
#include <synfig/filesystem_path.h>
#include <synfig/filesystemnative.h>
#include <synfig/layers/layer_pastecanvas.h>
#include <synfig/layers/layer_switch.h>
#include <synfig/loadcanvas.h>
#include <synfig/savecanvas.h>
#include <synfig/transformation.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/valuenodes/valuenode_composite.h>

#include <synfigapp/action.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>
#include <synfigapp/pivots.h>
#include <synfigapp/xsheetmodel.h>

using namespace synfig;
using namespace synfigapp;

static int g_failures = 0;

#define CHECK(cond, msg) \
	do { \
		if (!(cond)) { \
			std::cerr << "FAIL [" << __LINE__ << "]: " << msg << std::endl; \
			++g_failures; \
		} \
	} while (0)

struct Scene {
	Canvas::Handle canvas;
	Layer::Handle peg, hand;
	etl::handle<Instance> instance;
	etl::handle<CanvasInterface> ci;

	static Layer::Handle add_group(const String& type, const String& name, const Canvas::Handle& canvas)
	{
		Layer::Handle layer = Layer::create(type);
		layer->set_canvas(canvas);
		layer->set_description(name);
		layer->set_param("canvas", ValueBase(Canvas::create_inline(canvas)));
		canvas->push_back(layer);
		return layer;
	}

	static Canvas::Handle inside(const Layer::Handle& layer) { return Layer_PasteCanvas::Handle::cast_dynamic(layer)->get_sub_canvas(); }

	Scene()
	{
		canvas = Canvas::create();
		canvas->rend_desc().set_frame_rate(24.0);
		canvas->rend_desc().set_time_start(Time(0));
		canvas->rend_desc().set_time_end(Time(2));
		peg = add_group("group", "Hand-P", canvas);
		hand = add_group("switch", "Hand", inside(peg));
		add_group("group", "open", inside(hand));
		add_group("group", "closed", inside(hand));
		hand->set_param("layer_name", ValueBase(String("open")));
		instance = Instance::create(canvas, FileSystemNative::instance());
		ci = instance->find_canvas_interface(canvas);
	}
};

//! Turn from 0 to 90 degrees in 2 seconds, with X and Y in separate curves.
static void animate(const Layer::Handle& layer, const Vector& offset)
{
	ValueNode_Composite::Handle node = ValueNode_Composite::create(ValueBase(Transformation()));
	ValueNode_Animated::Handle angle = ValueNode_Animated::create(type_angle);
	angle->new_waypoint(Time(0), ValueBase(Angle(Angle::deg(0.0))));
	angle->new_waypoint(Time(2), ValueBase(Angle(Angle::deg(90.0))));
	for (const Waypoint& waypoint : angle->waypoint_list()) {
		const_cast<Waypoint&>(waypoint).set_before(INTERPOLATION_LINEAR);
		const_cast<Waypoint&>(waypoint).set_after(INTERPOLATION_LINEAR);
	}
	node->set_link("angle", angle);
	ValueNode_Composite::Handle position = ValueNode_Composite::create(ValueBase(offset));
	ValueNode_Animated::Handle x = ValueNode_Animated::create(type_real);
	x->new_waypoint(Time(0), ValueBase(offset[0]));
	x->new_waypoint(Time(2), ValueBase(offset[0] + 1.0));
	position->set_link("x", x);
	node->set_link("offset", position);
	layer->connect_dynamic_param("transformation", ValueNode::LooseHandle(node));
}

//! Where a point of a layer is at a time.
static Point place(const Canvas::Handle& canvas, const Layer::Handle& layer, const Point& point, const Time& time)
{
	canvas->set_time(time);
	Point p = point;
	for (Layer_PasteCanvas::Handle group = Layer_PasteCanvas::Handle::cast_dynamic(layer); group; group = Layer_PasteCanvas::Handle::cast_dynamic(Layer::Handle(group->get_parent_paste_canvas_layer())))
		p = group->get_summary_transformation().transform(p);
	return p;
}

static bool near(const Point& a, const Point& b) { return (a - b).mag() < 1e-6; }

//! Two hands turn around their own pivots in the same animation.
static void test_drawing_pivots(Pivots::Use use)
{
	Scene s;
	const Layer::Handle target = use == Pivots::ON_PEG ? s.peg : s.hand;
	animate(target, Vector(0.0, 0.0));
	const Point before = place(s.canvas, s.hand, Point(0.7, 0.2), Time(1.5));

	Pivots::Map pivots;
	pivots["open"] = Point(1.0, 0.0);
	pivots["closed"] = Point(0.0, -2.5);
	CHECK(Pivots::set_drawing_pivots(*s.ci, s.hand, pivots, use), "set");
	CHECK(Pivots::get_drawing_pivots(s.hand) == pivots && Pivots::get_use(s.hand) == use, "read back");

	XsheetModel model(s.ci);
	CHECK(model.swap_drawing(0, 24, "closed", true), "swap at 1 s");

	auto check = [&](const Canvas::Handle& canvas, const Layer::Handle& hand) {
		// The pivot moves only with the position.
		CHECK(near(place(canvas, hand, Point(1.0, 0.0), Time(0)), Point(1.0, 0.0)), "open, start");
		CHECK(near(place(canvas, hand, Point(1.0, 0.0), Time(0.5)), Point(1.0, 0.0) + Vector(place(canvas, hand, Point(1.0, 0.0), Time(0.5))[0] - 1.0, 0.0)), "open turns around its pivot");
		const Point a = place(canvas, hand, Point(1.0, 0.0), Time(0.5)), b = place(canvas, hand, Point(2.0, 0.0), Time(0.5));
		CHECK(std::fabs((b - a).mag() - 1.0) < 1e-6 && std::fabs(Angle::deg((b - a).angle()).get() - 22.5) < 1e-4, "open is turned");
		CHECK(near(place(canvas, hand, Point(0.0, -2.5), Time(2)), Point(1.0, -2.5)), "closed turns around its pivot");
		CHECK(near(place(canvas, hand, Point(1.0, -2.5), Time(2)), Point(1.0, -1.5)), "closed is turned");
	};
	check(s.canvas, s.hand);

	// The swap moves in time: the pivot goes with it.
	ValueNode_Animated::Handle name = ValueNode_Animated::Handle::cast_dynamic(s.hand->dynamic_param_list().find("layer_name")->second);
	CHECK(name, "animated name");
	const Waypoint swap = *name->find(Time(1));
	name->find(Time(1))->set_time(Time(0.5));
	name->changed();
	CHECK(std::fabs(place(s.canvas, s.hand, Point(0.0, -2.5), Time(0.75))[1] + 2.5) < 1e-6, "closed, from the new time");
	CHECK(std::fabs(place(s.canvas, s.hand, Point(1.0, 0.0), Time(0.25))[1]) < 1e-6, "open, before it");
	name->find(Time(0.5))->set_time(swap.get_time());
	name->changed();

	// Names and pivots stay together.
	CHECK(model.rename_drawing(0, "closed", "a fist 2"), "rename");
	check(s.canvas, s.hand);
	CHECK(Pivots::get_drawing_pivots(s.hand).count("a fist 2"), "renamed pivot");

	// A copy of the Peg has its own drawings and pivots, still linked to each other.
	{
		synfigapp::Action::Handle action(synfigapp::Action::create("LayerDuplicate"));
		action->set_param("canvas", s.canvas);
		action->set_param("canvas_interface", etl::loose_handle<CanvasInterface>(s.ci));
		action->set_param("layer", s.peg);
		CHECK(action->is_ready() && s.instance->perform_action(action), "duplicate the Peg");
		const Layer::Handle peg = *s.canvas->begin() == s.peg ? *(++s.canvas->begin()) : *s.canvas->begin();
		const Layer::Handle hand = *Scene::inside(peg)->begin();
		CHECK(hand != s.hand && Pivots::get_drawing_pivots(hand) == Pivots::get_drawing_pivots(s.hand) && Pivots::get_use(hand) == use, "pivots of the copy");
		check(s.canvas, hand);
		CHECK(Pivots::set_drawing_pivots(*s.ci, hand, Pivots::Map(), use), "remove from the copy");
		check(s.canvas, s.hand);
		CHECK(s.instance->undo() && s.instance->undo(), "undo the copy");
	}

	// Save and open.
	{
		const String file = use == Pivots::ON_PEG ? "pivots_peg.sif" : "pivots_drawing.sif";
		const FileSystem::Identifier identifier = FileSystemNative::instance()->get_identifier(file);
		String errors, warnings;
		CHECK(save_canvas(identifier, s.canvas, false), "save");
		const Canvas::Handle loaded = open_canvas_as(identifier, file, errors, warnings);
		CHECK(loaded && errors.empty(), "open " << errors);
		if (loaded) {
			const Layer::Handle hand = *Scene::inside(*loaded->begin())->begin();
			CHECK(Pivots::get_drawing_pivots(hand) == Pivots::get_drawing_pivots(s.hand), "pivots in the file");
			check(loaded, hand);
			// The name must still be shared.
			etl::handle<Instance> instance = Instance::create(loaded, FileSystemNative::instance());
			XsheetModel other(instance->find_canvas_interface(loaded));
			CHECK(other.swap_drawing(0, 24, "open", true), "swap in the opened scene");
			CHECK(near(place(loaded, hand, Point(1.0, 0.0), Time(2)), Point(2.0, 0.0)), "the pivot follows in the opened scene");
		}
		std::remove(file.c_str());
	}

	// The other place, then none.
	const Pivots::Use other = use == Pivots::ON_PEG ? Pivots::ON_DRAWING : Pivots::ON_PEG;
	CHECK(Pivots::set_drawing_pivots(*s.ci, s.hand, Pivots::get_drawing_pivots(s.hand), other) && Pivots::get_use(s.hand) == other, "other place");
	CHECK(near(place(s.canvas, s.hand, Point(0.7, 0.2), Time(1.5)), before), "the layer left is as it was");
	CHECK(Pivots::set_drawing_pivots(*s.ci, s.hand, Pivots::Map(), other), "remove");
	CHECK(Pivots::get_drawing_pivots(s.hand).empty() && near(place(s.canvas, s.hand, Point(0.7, 0.2), Time(1.5)), before), "removed");
	while (s.instance->undo()) { }
	CHECK(near(place(s.canvas, s.hand, Point(0.7, 0.2), Time(1.5)), before) && Pivots::get_drawing_pivots(s.hand).empty(), "undo");
}

static void test_layer_pivot()
{
	for (int animated = 0; animated < 2; ++animated) {
		Scene s;
		const Point points[] = { Point(0.0, 0.0), Point(1.0, 2.0), Point(-3.0, 0.5) };
		if (animated) {
			animate(s.peg, Vector(0.5, 0.25));
		} else {
			Transformation t;
			t.offset = Vector(0.5, 0.25);
			t.angle = Angle::deg(30.0);
			t.scale = Vector(2.0, 0.5);
			t.skew_angle = Angle::deg(10.0);
			s.peg->set_param("transformation", ValueBase(t));
		}
		std::vector<Point> old;
		for (const Point& p : points)
			for (double t : { 0.0, 2.0 })
				old.push_back(place(s.canvas, s.peg, p, Time(t)));
		s.canvas->set_time(s.ci->get_time());
		const Point stage = place(s.canvas, s.peg, Point(1.0, 2.0), s.ci->get_time());
		CHECK(near(Pivots::from_stage(s.peg, stage), Point(1.0, 2.0)), "from the stage");
		CHECK(Pivots::set_layer_pivot(*s.ci, s.peg, Point(1.0, 2.0), true), "keep poses");
		CHECK(near(Pivots::get_on_stage(s.peg), stage), "the pivot is where it was put");
		size_t i = 0;
		for (const Point& p : points)
			for (double t : { 0.0, 2.0 })
				CHECK(near(place(s.canvas, s.peg, p, Time(t)), old[i++]), "the keys look the same");
		CHECK(s.instance->undo() && !s.instance->undo(), "one action");
		i = 0;
		for (const Point& p : points)
			for (double t : { 0.0, 2.0 })
				CHECK(near(place(s.canvas, s.peg, p, Time(t)), old[i++]), "undo");

		CHECK(Pivots::set_layer_pivot(*s.ci, s.peg, Point(1.0, 2.0), false), "move the drawing");
		CHECK(near(place(s.canvas, s.peg, Point(1.0, 2.0), Time(0)), Point(1.5, 2.25)), "turns around the new pivot");
	}
}

int main(int /*argc*/, const char* argv[])
{
#ifdef _WIN32
	const std::string root_path = filesystem::Path::absolute_path(std::string(argv[0]) + "/../../");
#else
	const std::string root_path = filesystem::Path::absolute_path(std::string(argv[0]) + "/../../../");
#endif
	synfigapp::Main main_app(root_path);

	test_drawing_pivots(Pivots::ON_DRAWING);
	test_drawing_pivots(Pivots::ON_PEG);
	test_layer_pivot();

	if (g_failures > 0) {
		std::cerr << g_failures << " test(s) FAILED." << std::endl;
		return 1;
	}
	std::cout << "ALL pivot tests passed!" << std::endl;
	return 0;
}
