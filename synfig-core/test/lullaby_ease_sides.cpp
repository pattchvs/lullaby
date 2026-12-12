/* === L U L L A B Y ======================================================= */
/*!	\file test/lullaby_ease_sides.cpp
**	\brief Separate ease-in and ease-out of a waypoint: file format and interpolation.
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

#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>

#include <synfig/canvas.h>
#include <synfig/filesystemnative.h>
#include <synfig/loadcanvas.h>
#include <synfig/main.h>
#include <synfig/savecanvas.h>
#include <synfig/valuenodes/valuenode_animated.h>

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

String
read_file(const String& path)
{
	std::ifstream in(path);
	std::stringstream text;
	text << in.rdbuf();
	return text.str();
}

//! A value going 0 -> 10 -> 0 at frames 0, 24 and 48, at constant speed
ValueNode_Animated::Handle
make_value()
{
	ValueNode_Animated::Handle node = ValueNode_Animated::create(type_real);
	const Real values[] = { 0, 10, 0 };
	for (int i = 0; i < 3; ++i) {
		auto w = node->new_waypoint(Time(i * 24) / fps, ValueBase(values[i]));
		w->set_before(INTERPOLATION_LINEAR);
		w->set_after(INTERPOLATION_LINEAR);
	}
	node->changed();
	return node;
}

Real
at(ValueNode_Animated::Handle node, int frame)
{
	return (*node)(Time(frame) / fps).get(Real());
}

Waypoint&
middle(ValueNode_Animated::Handle node)
{
	return *node->find(Time(24) / fps);
}

int
test_interpolation()
{
	ValueNode_Animated::Handle plain = make_value();
	CHECK(std::fabs(at(plain, 20) - at(plain, 28)) < 1e-6);

	// The setter for both sides behaves as before: symmetric
	ValueNode_Animated::Handle both = make_value();
	middle(both).set_temporal_tension(1);
	both->changed();
	CHECK(middle(both).get_temporal_tension_in() == 1);
	CHECK(at(both, 20) > at(plain, 20) + 0.1);
	CHECK(std::fabs(at(both, 20) - at(both, 28)) < 1e-6);

	// Ease-in only: the curve arriving changes, the one leaving does not
	ValueNode_Animated::Handle in = make_value();
	middle(in).set_temporal_tension_in(1);
	in->changed();
	CHECK(std::fabs(at(in, 20) - at(both, 20)) < 1e-9);
	CHECK(std::fabs(at(in, 28) - at(plain, 28)) < 1e-9);

	// Ease-out only: the opposite
	ValueNode_Animated::Handle out = make_value();
	middle(out).set_temporal_tension_out(1);
	out->changed();
	CHECK(std::fabs(at(out, 20) - at(plain, 20)) < 1e-9);
	CHECK(std::fabs(at(out, 28) - at(both, 28)) < 1e-9);
	return 0;
}

int
test_roundtrip(Real ease_in, Real ease_out, bool expect_in, bool expect_out)
{
	Canvas::Handle canvas = Canvas::create();
	canvas->rend_desc().set_frame_rate(fps);
	canvas->rend_desc().set_time_end(Time(48) / fps);
	ValueNode_Animated::Handle node = make_value();
	middle(node).set_temporal_tension_in(ease_in);
	middle(node).set_temporal_tension_out(ease_out);
	node->changed();
	canvas->add_value_node(node, "eased");

	const String file = "lullaby_ease_sides_test.sif";
	CHECK(save_canvas(FileSystemNative::instance()->get_identifier(file), canvas));
	const String text = read_file(file);
	// Scenes whose sides are equal do not get the new attribute
	CHECK((text.find(" lullaby_temporal_tension_in=") != String::npos) == expect_in);
	CHECK((text.find(" temporal-tension=") != String::npos) == expect_out);

	String errors, warnings;
	Canvas::Handle loaded = open_canvas_as(FileSystemNative::instance()->get_identifier(file), file, errors, warnings);
	std::remove(file.c_str());
	CHECK(loaded);
	ValueNode_Animated::Handle copy = ValueNode_Animated::Handle::cast_dynamic(loaded->find_value_node("eased", false));
	CHECK(copy && copy->waypoint_list().size() == 3);
	CHECK(std::fabs(middle(copy).get_temporal_tension_in() - ease_in) < 1e-6);
	CHECK(std::fabs(middle(copy).get_temporal_tension() - ease_out) < 1e-6);
	for (int f = 0; f <= 48; ++f)
		CHECK(std::fabs(at(copy, f) - at(node, f)) < 1e-4);
	return 0;
}

} // anonymous namespace

int main(int /*argc*/, const char* argv[])
{
#ifdef _WIN32
	const std::string root_path = synfig::filesystem::Path::absolute_path(std::string(argv[0]) + "/../../");
#else
	const std::string root_path = synfig::filesystem::Path::absolute_path(std::string(argv[0]) + "/../../../");
#endif
	synfig::Main synfig_main(root_path);

	if (test_interpolation() != 0
	 || test_roundtrip(0, 0, false, false) != 0
	 || test_roundtrip(0.6, 0.6, false, true) != 0
	 || test_roundtrip(0.3, 1.0, true, true) != 0
	 || test_roundtrip(1.0, 0, true, false) != 0
	 || test_roundtrip(0, 1.0, true, true) != 0)
		return 1;
	std::cout << "test_lullaby_ease_sides: all checks passed" << std::endl;
	return 0;
}
