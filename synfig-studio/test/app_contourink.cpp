/* === L U L L A B Y ======================================================= */
/*!	\file test/app_contourink.cpp
**	\brief Tests for synfigapp::ContourInk: outline and fill per stroke, joined or not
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

#include <cstdlib>
#include <iostream>

#include <synfig/blinepoint.h>
#include <synfig/canvas.h>
#include <synfig/filesystem_path.h>
#include <synfig/filesystemnative.h>
#include <synfig/transformation.h>
#include <synfig/layer.h>
#include <synfig/savecanvas.h>
#include <synfig/valuenodes/valuenode_bline.h>

#include <synfigapp/canvasinterface.h>
#include <synfigapp/contourink.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>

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

std::vector<BLinePoint> wave(double y0, double y1)
{
	std::vector<BLinePoint> pts;
	for (int i = 0; i < 3; ++i) {
		BLinePoint p;
		p.set_vertex(Point(-3 + 3 * i, i == 1 ? y1 : y0));
		p.set_tangent(Vector(3, 0));
		p.set_width(1);
		pts.push_back(p);
	}
	return pts;
}

//! A pencil stroke as the Pencil makes it: an advanced outline on a spline value node
Layer::Handle stroke(etl::handle<CanvasInterface> ci, const ContourInk::Target& t, double y0, double y1)
{
	Layer::Handle l = ci->add_layer_to("advanced_outline", t.lines, t.lines_depth);
	if (!l) return l;
	l->set_param("width", Real(0.6));
	l->set_param("color", Color::black());
	const std::vector<BLinePoint> pts = wave(y0, y1);
	ValueNode_BLine::Handle bl = ValueNode_BLine::create(ValueBase(ValueBase::List(pts.begin(), pts.end())));
	l->connect_dynamic_param("bline", ValueNode::Handle(bl));
	return l;
}

} // namespace

int main(int argc, char** argv)
{
#ifdef _WIN32
	const std::string rootpath = synfig::filesystem::Path::absolute_path(std::string(argc > 0 ? argv[0] : "") + "/../../");
#else
	const std::string rootpath = synfig::filesystem::Path::absolute_path(std::string(argc > 0 ? argv[0] : "") + "/../../../");
#endif
	synfigapp::Main app_main(rootpath);

	Canvas::Handle canvas = Canvas::create();
	canvas->rend_desc().set_tl(Point(-5, 3));
	canvas->rend_desc().set_br(Point(5, -3));
	canvas->rend_desc().set_w(480);
	canvas->rend_desc().set_h(288);
	etl::handle<Instance> instance = Instance::create(canvas, nullptr);
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);
	const Color white = Color::white();

	// 1. Joined: one Contour Ink group, every fill above every outline
	ContourInk::Target t;
	CHECK(ContourInk::target(ci, canvas, 0, Layer::Handle(), true, t));
	CHECK(canvas->size() == 1 && t.lines && t.fills && t.lines != t.fills);
	Layer::Handle group = *canvas->begin();
	Layer::Handle a = stroke(ci, t, 1.0, -1.0);
	CHECK(a);
	Layer::Handle fa = ContourInk::add_fill(ci, a, t, white, 0.1);
	CHECK(fa && fa->get_canvas() == t.fills);
	CHECK(std::abs(fa->get_param("width").get(Real()) - 0.4) < 1e-9);
	CHECK(fa->get_param("color").get(Color()) == white);
	// the fill follows its stroke's spline
	CHECK(fa->dynamic_param_list().count("bline") && fa->dynamic_param_list().find("bline")->second == a->dynamic_param_list().find("bline")->second);
	CHECK(ContourInk::group_of(a) == group && ContourInk::group_of(fa) == group && ContourInk::group_of(group) == group);

	// the next stroke finds the group from the last one
	ContourInk::Target t2;
	CHECK(ContourInk::target(ci, canvas, 0, fa, true, t2));
	CHECK(canvas->size() == 1 && t2.lines == t.lines && t2.fills == t.fills);
	Layer::Handle b = stroke(ci, t2, -1.0, 1.0);
	CHECK(ContourInk::add_fill(ci, b, t2, white, 0.1));
	CHECK(t.lines->size() == 2 && t.fills->size() == 2);

	// 2. Not joined: a pair per stroke, the fill right above its own outline
	Canvas::Handle loose = Canvas::create_inline(canvas);
	ContourInk::Target u;
	CHECK(ContourInk::target(ci, loose, 0, Layer::Handle(), false, u));
	Layer::Handle c = stroke(ci, u, 1.0, -1.0);
	Layer::Handle fc = ContourInk::add_fill(ci, c, u, white, 0.1);
	Layer::Handle d = stroke(ci, u, -1.0, 1.0);
	Layer::Handle fd = ContourInk::add_fill(ci, d, u, white, 0.1);
	CHECK(fc && fd && loose->size() == 4);
	CHECK(fd->get_depth() == 0 && d->get_depth() == 1 && fc->get_depth() == 2 && c->get_depth() == 3);
	CHECK(!ContourInk::group_of(c));

	// 3. Undo takes the whole joined group back
	while (instance->undo()) {}
	CHECK(canvas->size() == 0);
	while (instance->redo()) {}
	CHECK(canvas->size() == 1);

	// For a look at the two: LULLABY_CONTOUR_SIF=path writes the joined strokes
	if (const char* out = getenv("LULLABY_CONTOUR_SIF")) {
		Layer::Handle lg = Layer::create("group");
		lg->set_param("canvas", ValueBase(loose));
		lg->set_param("origin", Point(0, 0));
		lg->set_param("transformation", Transformation(Vector(0, -1.6), Angle::deg(0), Angle::deg(0), Vector(1, 1)));
		canvas->push_front(lg);
		save_canvas(FileSystemNative::instance()->get_identifier(out), canvas, false);
	}

	std::cout << "app_contourink: OK" << std::endl;
	return 0;
}
