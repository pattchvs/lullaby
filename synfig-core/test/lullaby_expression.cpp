/* === L U L L A B Y ======================================================= */
/*!	\file test/lullaby_expression.cpp
**	\brief Unit tests for expressions in text ("lullaby_expression")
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

#include <clocale>
#include <cmath>
#include <cstdio>
#include <iostream>

#include <synfig/canvas.h>
#include <synfig/filesystem_path.h>
#include <synfig/filesystemnative.h>
#include <synfig/layer.h>
#include <synfig/loadcanvas.h>
#include <synfig/lullaby_expression.h>
#include <synfig/main.h>
#include <synfig/savecanvas.h>
#include <synfig/valuenode_registry.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/valuenodes/valuenode_const.h>
#include <synfig/valuenodes/valuenode_lullaby_expression.h>

using namespace synfig;

#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			std::cerr << "FAIL at line " << __LINE__ << ": " #cond << std::endl; \
			return 1; \
		} \
	} while (0)

namespace {

struct TestEnvironment : public LullabyExpression::Environment
{
	TestEnvironment() { frame = 10; frames = 100; fps = 24; }
	//! Names give 100 * (index + 1) + frame; y adds 0.5
	Real read(int index, Real at, LullabyExpression::Component component) const override
		{ return 100*(index + 1) + at + (component == LullabyExpression::Y ? 0.5 : 0); }
};

bool
gives(const String& text, Real expected)
{
	Real result[2] = { 0, 0 };
	String error;
	if (!LullabyExpression::parse(text)->evaluate(TestEnvironment(), result, error)) {
		std::cerr << text << ": " << error << std::endl;
		return false;
	}
	if (std::fabs(result[0] - expected) > 1e-9)
		std::cerr << text << " = " << result[0] << std::endl;
	return std::fabs(result[0] - expected) <= 1e-9;
}

bool
fails(const String& text)
{
	Real result[2];
	String error;
	return !LullabyExpression::parse(text)->evaluate(TestEnvironment(), result, error) && !error.empty();
}

int
test_formulas()
{
	CHECK(gives("1 + 2 * 3", 7) && gives("(1 + 2) * 3", 9) && gives("10 - 4 - 3", 3) && gives("-2 * -3", 6));
	CHECK(gives("1.5e2 / .5", 300) && gives("7 % 3", 1) && gives("-1 % 12", 11) && gives("mod(-13, 12)", 11));
	CHECK(gives("currentFrame", 10) && gives("numFrames", 100) && gives("fps", 24));
	CHECK(gives("currentFrame >= 10 ? 1 : 2", 1) && gives("currentFrame > 10 ? 1 : currentFrame == 10 ? 5 : 2", 5));
	CHECK(gives("1 < 2 && 2 < 1 || !0", 1) && gives("1 != 1", 0) && gives("2 === 2", 1));
	CHECK(gives("Math.sin(Math.PI / 2)", 1) && gives("cos(0)", 1) && gives("sqrt(16) + pow(2, 3)", 12));
	CHECK(gives("max(1, 5, 3) - min(4, 2)", 3) && gives("clamp(12, 0, 10)", 10) && gives("lerp(10, 20, 0.25)", 12.5));
	CHECK(gives("round(2.5) + floor(-0.5) + sign(-3)", 1) && gives("degrees(PI)", 180) && gives("trunc(-1.5);", -1));

	// Other values
	CHECK(gives("value(\"a\")", 110) && gives("value('a', 3)", 103) && gives("value(column(\"a\"), currentFrame - 5)", 105));
	CHECK(gives("value('a').x + value('b', 0).y", 310.5) && gives("base(2)", 2) && gives("base", 10));
	const LullabyExpression::Handle two = LullabyExpression::parse("value('b') + value(\"a\") + value('b', 1)");
	CHECK(two->names().size() == 2 && two->names()[0] == "b" && !two->is_vector());
	CHECK(LullabyExpression::parse("base.x, base.y + 1")->is_vector());

	// The same seed always gives the same number, on every system
	CHECK(gives("random(1) == random(1)", 1) && gives("random(1) == random(2)", 0) && gives("random(1, 2) == random(1, 3)", 0));
	CHECK(gives("random(7) >= 0 && random(7) < 1", 1));

	// Mistakes
	for (const char* text : { "", "1 +", "(1", "1 2", "foo", "foo(1)", "sin()", "sin(1, 2)", "value(a)", "value('a", "value('')",
			"1..2", "2x", "1, 2, 3", "value('a').z", "1 / 0", "1 % 0", "sqrt(-1)", "log(0)", "a = 1", "@" })
		CHECK(fails(text));
	CHECK(LullabyExpression::parse("1 + foo")->error_position() == 4);
	CHECK(fails(String(5000, '(')) && fails(String(5000, '-') + "1"));
	CHECK(fails(String(10000, ' ') + "1"));

	// Renaming changes only the names inside value()
	CHECK(LullabyExpression::rename("value('a') + value(\"ab\") - value( \"a\" , 2)", "a", "n\"1") == "value(\"n\\\"1\") + value(\"ab\") - value( \"n\\\"1\" , 2)");
	CHECK(LullabyExpression::parse("value(\"n\\\"1\")")->names()[0] == "n\"1");
	return 0;
}

ValueNode_LullabyExpression::Handle
make_expression(const ValueBase& value, const String& text)
{
	ValueNode_LullabyExpression::Handle node = ValueNode_LullabyExpression::Handle::cast_dynamic(ValueNodeRegistry::create("lullaby_expression", value));
	if (node)
		node->set_link("expression", ValueNode_Const::create(text));
	return node;
}

bool
is_near(const ValueNode::Handle& node, Real frame, Real expected)
{
	const Real value = (*node)(Time(frame/24)).get(Real());
	if (std::fabs(value - expected) > 1e-6)
		std::cerr << "frame " << frame << " = " << value << ", not " << expected << std::endl;
	return std::fabs(value - expected) <= 1e-6;
}

int
test_value_node()
{
	Canvas::Handle canvas = Canvas::create();
	canvas->rend_desc().set_frame_rate(24);
	canvas->rend_desc().set_time_start(Time(0));
	canvas->rend_desc().set_time_end(Time(5));

	// 0 to 24 in 24 frames
	ValueNode_Animated::Handle curve = ValueNode_Animated::create(type_real);
	for (const int second : { 0, 1 }) {
		ValueNode_Animated::WaypointList::iterator waypoint = curve->new_waypoint(Time(second), ValueBase(Real(24*second)));
		waypoint->set_before(INTERPOLATION_LINEAR);
		waypoint->set_after(INTERPOLATION_LINEAR);
	}
	canvas->add_value_node(curve, "walk");

	Layer::Handle circle = Layer::create("circle");
	if (!circle)
		return 1;
	canvas->push_back(circle);
	ValueNode_LullabyExpression::Handle late = make_expression(Real(3), "value(\"walk\", currentFrame - 5) * 2 + base");
	CHECK(late);
	CHECK(circle->connect_dynamic_param("radius", ValueNode::LooseHandle(late)));
	CHECK(is_near(late, 5, 3) && is_near(late, 15, 23) && late->get_error(Time(0)).empty());
	CHECK(late->get_times().size() == 2);

	// Another text can be tried without changing the expression
	ValueBase tried;
	String error;
	CHECK(late->try_text("numFrames / 2", Time(0), tried, error) && tried.get(Real()) == 60);
	CHECK(!late->try_text("value(\"none\")", Time(0), tried, error) && !error.empty());
	CHECK(curve->is_child_of(late.get()) && is_near(late, 15, 23));

	// The scene
	late->set_link("expression", ValueNode_Const::create(String("numFrames + currentFrame / 100")));
	CHECK(is_near(late, 7, 120.07));

	// A change of the curve reaches what uses the expression
	late->set_link("expression", ValueNode_Const::create(String("value(\"walk\")")));
	CHECK(is_near(late, 12, 12) && curve->is_child_of(late.get()));
	const uint64_t serial = circle->get_change_serial();
	curve->editable_waypoint_list().back().set_value(ValueBase(Real(48)));
	curve->changed();
	CHECK(circle->get_change_serial() != serial && is_near(late, 12, 24));

	// Renaming and its undo keep the formula right; a removed value is an error and gives the base
	curve->set_id("run");
	CHECK(late->get_link("expression")->operator()(Time(0)).get(String()) == "value(\"run\")" && is_near(late, 12, 24));
	curve->set_id("walk");
	CHECK(is_near(late, 12, 24));
	canvas->remove_value_node(curve, true);
	CHECK(is_near(late, 12, 3) && !late->get_error(Time(0)).empty() && !curve->is_child_of(late.get()));
	canvas->add_value_node(curve, "walk");
	CHECK(is_near(late, 12, 24) && late->get_error(Time(0)).empty());

	// No loops: an expression cannot read itself, directly or through another one
	ValueNode_LullabyExpression::Handle one = make_expression(Real(1), "value(\"two\") + 1");
	ValueNode_LullabyExpression::Handle two = make_expression(Real(2), "value(\"one\") + 1");
	canvas->add_value_node(one, "one");
	canvas->add_value_node(two, "two");
	CHECK(is_near(one, 0, 3) && !two->get_error(Time(0)).empty());
	CHECK(is_near(two, 0, 2));
	two->changed();
	two->set_link("expression", ValueNode_Const::create(String("value(\"two\")")));
	CHECK(!two->get_error(Time(0)).empty() && is_near(two, 0, 2));
	two->set_link("expression", ValueNode_Const::create(String("value(\"walk\") / 2")));
	CHECK(is_near(one, 12, 13));

	// Types: degrees, frames and positions
	ValueNode_LullabyExpression::Handle angle = make_expression(ValueBase(Angle(Angle::deg(90))), "base / 2");
	CHECK(std::fabs(Angle::deg((*angle)(Time(0)).get(Angle())).get() - 45) < 1e-6);
	ValueNode_LullabyExpression::Handle time = make_expression(ValueBase(Time(1)), "base + currentFrame * 2");
	CHECK(std::fabs(Real((*time)(Time(1)).get(Time())) - 3) < 1e-6);
	ValueNode_LullabyExpression::Handle position = make_expression(ValueBase(Vector(1, 2)), "base.y, base.x + 1");
	CHECK(((*position)(Time(0)).get(Vector()) - Vector(2, 2)).mag() < 1e-9);
	position->set_link("expression", ValueNode_Const::create(String("base.x")));
	CHECK(!position->get_error(Time(0)).empty() && ((*position)(Time(0)).get(Vector()) - Vector(1, 2)).mag() < 1e-9);
	ValueNode_LullabyExpression::Handle whole = make_expression(ValueBase(int(4)), "base + 0.6");
	CHECK((*whole)(Time(0)).get(int()) == 5);
	ValueNode_LullabyExpression::Handle flag = make_expression(ValueBase(false), "currentFrame % 2 == 1");
	CHECK(!(*flag)(Time(0)).get(bool()) && (*flag)(Time(1.0/24)).get(bool()));
	CHECK(!ValueNodeRegistry::create("lullaby_expression", ValueBase(Color::black())));

	// Save and load; the expression comes before the value it reads
	one->set_link("expression", ValueNode_Const::create(String("value(\"two\") < 100 && 1 > 0 ? value('two') + 1 : 0")));
	const String file = "lullaby_expression_test.sif";
	CHECK(save_canvas(FileSystemNative::instance()->get_identifier(file), canvas));
	String errors, warnings;
	Canvas::Handle copy = open_canvas_as(FileSystemNative::instance()->get_identifier(file), file, errors, warnings);
	std::remove(file.c_str());
	CHECK(copy && errors.empty());
	const ValueNode::Handle copied_one = copy->find_value_node("one", false);
	CHECK(is_near(copied_one, 12, 13));
	copy->set_time(Time(0.5));
	CHECK(std::fabs((*copy->begin())->get_param("radius").get(Real()) - 24) < 1e-6);

	// A copy has its own references
	const ValueNode::Handle clone = late->clone(canvas, GUID());
	CHECK(clone != ValueNode::Handle(late) && is_near(clone, 12, 24));
	return 0;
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
	// Formulas keep the decimal point in languages that use a comma
	std::setlocale(LC_NUMERIC, "pt_BR.UTF-8");

	if (test_formulas() != 0)
		return 1;
	std::setlocale(LC_NUMERIC, "C");
	if (test_value_node() != 0)
		return 1;
	std::cout << "test_lullaby_expression: all checks passed" << std::endl;
	return 0;
}
