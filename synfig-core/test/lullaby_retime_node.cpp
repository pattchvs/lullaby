/* === L U L L A B Y ======================================================= */
/*!	\file test/lullaby_retime_node.cpp
**	\brief Tests of the Retime nodes of the Node Graph: the image is the same as the one of the other frame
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

#include <iostream>
#include <vector>

#include <synfig/canvas.h>
#include <synfig/context.h>
#include <synfig/filesystem_path.h>
#include <synfig/layer.h>
#include <synfig/layers/layer_pastecanvas.h>
#include <synfig/lullaby_node_graph.h>
#include <synfig/main.h>
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/surface.h>
#include <synfig/transformation.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/valuenodes/valuenode_composite.h>

using namespace synfig;

#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			std::cerr << "FAIL at line " << __LINE__ << ": " #cond << std::endl; \
			return 1; \
		} \
	} while (0)

namespace {

const float fps = 24.0f;
Time frame(Real f) { return Time(f)/fps; }

ValueNode_Animated::Handle
line(const ValueBase& from, const ValueBase& to, Real last)
{
	ValueNode_Animated::Handle node = ValueNode_Animated::create(from.get_type());
	for (int i = 0; i < 2; ++i) {
		ValueNode_Animated::WaypointList::iterator waypoint = node->new_waypoint(frame(i*last), i ? to : from);
		waypoint->set_before(INTERPOLATION_LINEAR);
		waypoint->set_after(INTERPOLATION_LINEAR);
	}
	return node;
}

std::vector<Color>
render(const Canvas::Handle& canvas, Real f)
{
	const int w = 96, h = 72;
	canvas->set_time(frame(f));
	canvas->load_resources(frame(f));
	std::vector<Color> pixels(size_t(w)*h);
	rendering::Task::Handle task = canvas->build_rendering_task(ContextParams());
	if (!task)
		return pixels;
	rendering::SurfaceResource::Handle surface(new rendering::SurfaceResource());
	surface->create(w, h);
	task->target_surface = surface;
	task->target_rect = RectInt(0, 0, w, h);
	task->source_rect = Rect(-4, -3, 4, 3);
	rendering::Renderer::get_renderer("software")->run(rendering::Task::List(1, task));
	rendering::SurfaceResource::LockReadBase lock(surface);
	if (lock.convert(rendering::Surface::Token::Handle(), false, true))
		lock.get_surface()->get_pixels(&pixels[0]);
	return pixels;
}

bool
is_empty(const std::vector<Color>& image)
{
	for (const Color& c : image)
		if (c.get_a() > 0.01f)
			return false;
	return true;
}

LullabyGraphNode
make_node(const String& type, const String& id, const String& layer, const String& effect = String())
{
	LullabyGraphNode node;
	node.id = node.name = id;
	node.type = type;
	node.layer = layer;
	node.effect_type = effect;
	return node;
}

Layer::Handle
make_timing(const Canvas::Handle& canvas, const String& name, const String& effect, ValueNode_Animated::Handle curve)
{
	Layer::Handle layer = Layer::create("lullaby_node_params");
	layer->set_description(name);
	layer->set_param("effect", ValueBase(effect));
	layer->connect_dynamic_param("source_time", ValueNode::LooseHandle(curve));
	canvas->push_back(layer);
	return layer;
}

} // END of anonymous namespace

int main(int /*argc*/, const char* argv[])
{
#ifdef _WIN32
	const std::string root_path = synfig::filesystem::Path::absolute_path(std::string(argv[0]) + "/../../");
#else
	const std::string root_path = synfig::filesystem::Path::absolute_path(std::string(argv[0]) + "/../../../");
#endif
	synfig::Main synfig_main(root_path);

	Canvas::Handle canvas = Canvas::create();
	canvas->rend_desc().set_frame_rate(fps);
	Layer::Handle graph_layer = Layer::create("lullaby_node_graph");
	CHECK(graph_layer && graph_layer->get_name() == "lullaby_node_graph");
	Canvas::Handle layers = Canvas::create_inline(canvas);
	Layer_PasteCanvas::Handle::cast_dynamic(graph_layer)->set_sub_canvas(layers);
	canvas->push_back(graph_layer);

	// A Peg that goes up, a drawing that goes right and grows, and one that stays in the normal time
	Layer::Handle peg = Layer::create("group");
	peg->set_description("Peg");
	Layer_PasteCanvas::Handle::cast_dynamic(peg)->set_sub_canvas(Canvas::create_inline(layers));
	LinkableValueNode::Handle placement = ValueNode_Composite::create(ValueBase(Transformation()));
	placement->set_link("offset", line(ValueBase(Vector(0, -1.5)), ValueBase(Vector(0, 1.5)), 24));
	peg->connect_dynamic_param("transformation", ValueNode::LooseHandle(placement));
	Layer::Handle ball = Layer::create("circle"), other = Layer::create("circle");
	ball->set_description("Ball");
	ball->connect_dynamic_param("origin", ValueNode::LooseHandle(ValueNode::Handle(line(ValueBase(Vector(-2, 0)), ValueBase(Vector(2, 0)), 24))));
	ball->connect_dynamic_param("radius", ValueNode::LooseHandle(ValueNode::Handle(line(ValueBase(Real(0.4)), ValueBase(Real(0.8)), 24))));
	other->set_description("Other");
	other->set_param("color", ValueBase(Color(0, 0, 1)));
	other->set_param("radius", ValueBase(Real(0.3)));
	other->connect_dynamic_param("origin", ValueNode::LooseHandle(ValueNode::Handle(line(ValueBase(Vector(3, -2)), ValueBase(Vector(3, 2)), 24))));
	layers->push_back(peg);
	layers->push_back(ball);
	layers->push_back(other);

	const auto show = [&](const LullabyNodeGraph& graph) { graph_layer->set_param("graph_xml", ValueBase(graph.to_xml())); };

	LullabyNodeGraph plain;
	plain.add_node(make_node("peg", "P", "Peg"));
	plain.add_node(make_node("drawing", "B", "Ball"));
	plain.add_node(make_node("display", "D", ""));
	plain.output_node_id = "D";
	LullabyNodeGraph retimed = plain, transform = plain;
	plain.add_link({ "P", 0, "B", 0, "transform" });
	plain.add_link({ "B", 0, "D", 0, "image" });
	show(plain);
	std::vector< std::vector<Color> > original;
	for (int f = 0; f <= 24; ++f)
		original.push_back(render(canvas, f));
	CHECK(!is_empty(original[0]) && original[0] != original[12] && original[12] != original[24]);

	// Twice as fast, then held: Peg and drawing show the other frame
	const Layer::Handle timing = make_timing(layers, "R", "retime", line(ValueBase(frame(0)), ValueBase(frame(24)), 12));
	retimed.add_node(make_node("effect", "R", "R", "retime"));
	retimed.add_link({ "P", 0, "B", 0, "transform" });
	retimed.add_link({ "B", 0, "R", 0, "image" });
	retimed.add_link({ "R", 0, "D", 0, "image" });
	show(retimed);
	for (int f : { 0, 3, 6, 12, 20 })
		CHECK(render(canvas, f) == original[std::min(24, 2*f)]);
	// In any order, and the layers are left in the frame of the scene
	CHECK(render(canvas, 3) == original[6]);
	CHECK(layers->get_time().is_equal(frame(3)) && (ball->get_param("origin").get(Vector()) - Vector(-1.5, 0)).mag() < 1e-6);

	// Disabled, the image goes through
	timing->set_param("enabled", ValueBase(false));
	CHECK(render(canvas, 6) == original[6]);
	timing->set_param("enabled", ValueBase(true));

	// Two in a row: the curve of the second is read in the time that the first asks for
	make_timing(layers, "R2", "retime", line(ValueBase(frame(0)), ValueBase(frame(12)), 24));
	LullabyNodeGraph twice = plain;
	twice.add_node(make_node("effect", "R", "R", "retime"));
	twice.add_node(make_node("effect", "R2", "R2", "retime"));
	twice.remove_link("B", 0, "D", 0, "image");
	twice.add_link({ "B", 0, "R2", 0, "image" });
	twice.add_link({ "R2", 0, "R", 0, "image" });
	twice.add_link({ "R", 0, "D", 0, "image" });
	show(twice);
	CHECK(render(canvas, 5) == original[5]);

	// Only what goes into the node changes its time
	const auto with_other = [](LullabyNodeGraph graph, const String& from) {
		graph.remove_link(from, 0, "D", 0, "image");
		graph.add_node(make_node("drawing", "O", "Other"));
		graph.add_node(make_node("composite", "C", ""));
		graph.add_link({ from, 0, "C", 0, "image" });
		graph.add_link({ "O", 0, "C", 1, "image" });
		graph.add_link({ "C", 0, "D", 0, "image" });
		return graph;
	};
	show(with_other(retimed, "R"));
	const std::vector<Color> both = render(canvas, 5);
	show(with_other(plain, "B"));
	const std::vector<Color> early = render(canvas, 5), late = render(canvas, 10);
	for (size_t i = 0; i < both.size(); ++i)
		CHECK(both[i] == (i%96 >= 78 ? early[i] : late[i]));

	// Retime Transformation: the Peg is in the other frame, the drawing in this one
	const Layer::Handle transform_timing = make_timing(layers, "T", "retime_transform", line(ValueBase(frame(0)), ValueBase(frame(24)), 12));
	transform.add_node(make_node("retime_transform", "T", "T"));
	transform.add_link({ "P", 0, "T", 0, "transform" });
	transform.add_link({ "T", 0, "B", 0, "transform" });
	transform.add_link({ "B", 0, "D", 0, "image" });
	show(transform);
	const std::vector<Color> moved = render(canvas, 6);
	CHECK(moved != original[6] && moved != original[12]);
	show(plain);
	ValueNode::Handle path = peg->dynamic_param_list().find("transformation")->second;
	peg->disconnect_dynamic_param("transformation");
	peg->set_param("transformation", (*path)(frame(12)));
	CHECK(render(canvas, 6) == moved);
	peg->connect_dynamic_param("transformation", ValueNode::LooseHandle(path));
	show(transform);
	transform_timing->set_param("enabled", ValueBase(false));
	CHECK(render(canvas, 6) == original[6]);

	// A graph with a node and no curve, or written by hand with a loop, still renders
	LullabyNodeGraph bare = retimed;
	bare.find_node("R")->layer = "";
	show(bare);
	CHECK(render(canvas, 7) == original[7]);
	String loop = retimed.to_xml();
	const String wire = "from=\"B\"";
	CHECK(loop.find(wire) != String::npos);
	loop.replace(loop.find(wire), wire.size(), "from=\"R\"");
	graph_layer->set_param("graph_xml", ValueBase(loop));
	render(canvas, 7);

	std::cout << "test_lullaby_retime_node: all checks passed" << std::endl;
	return 0;
}
