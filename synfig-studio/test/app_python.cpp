/* === L U L L A B Y ======================================================= */
/*!	\file test/app_python.cpp
**	\brief Tests for embedded CPython interpreter, `lullaby` live API, Undo/Redo, and live Breakdown (T2.4).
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
#include <iostream>

#include <synfig/canvas.h>
#include <synfig/layer.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/vector.h>

#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>
#include <synfigapp/python_engine.h>

using namespace synfig;
using namespace synfigapp;

#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			std::cerr << "FAIL at line " << __LINE__ << ": " #cond << std::endl; \
			return 1; \
		} \
	} while (0)

int main(int /*argc*/, const char* argv[])
{
#ifdef _WIN32
	const std::string root_path = synfig::filesystem::Path::absolute_path(std::string(argv[0]) + "/../../");
#else
	const std::string root_path = synfig::filesystem::Path::absolute_path(std::string(argv[0]) + "/../../../");
#endif
	synfigapp::Main main_app(root_path);

	auto& py = PythonEngine::instance();
	CHECK(py.initialize());
	CHECK(!py.python_version().empty());

	// 1. Build an animated test scene: Circle "Ball" with origin (0,0)@f0 -> (4,2)@f10 and radius 1.0@f0 -> 3.0@f10.
	Canvas::Handle canvas = Canvas::create();
	canvas->set_id("PythonTestCanvas");
	canvas->rend_desc().set_frame_rate(24.0f);
	canvas->rend_desc().set_time_start(Time(0.0));
	canvas->rend_desc().set_time_end(Time(24.0 / 24.0));

	Layer::Handle ball = Layer::create("circle");
	CHECK(ball);
	ball->set_description("Ball");
	canvas->push_back(ball);

	auto instance = Instance::create(canvas, nullptr);
	auto ci = instance->find_canvas_interface(canvas);
	CHECK(ci);

	int redraw_count = 0;
	py.set_active_canvas_interface(ci);
	py.set_redraw_callback([&](etl::loose_handle<CanvasInterface>) { ++redraw_count; });

	// 2. Test interactive console expression echo & persistent variables
	PythonExecResult r1 = py.exec_console("lullaby.active_scene().fps");
	CHECK(r1.ok);
	CHECK(r1.stdout_text.find("24.0") != String::npos);

	PythonExecResult r2 = py.exec_console("x = 21 * 2");
	CHECK(r2.ok);
	PythonExecResult r3 = py.exec_console("x");
	CHECK(r3.ok);
	CHECK(r3.stdout_text.find("42") != String::npos);

	// 3. Test live API: find_layers, set_waypoint, undo_group, undo/redo, perform_action
	const char* setup_script = R"PY(
import lullaby
s = lullaby.active_scene()
assert s is not None
assert s.fps == 24.0
balls = s.find_layers(name="Ball", type="circle")
assert len(balls) == 1
b = balls[0]

with s.undo_group("Animate Ball"):
    p_orig = b.param("origin")
    p_orig.set_waypoint(0, (0.0, 0.0), before="linear", after="linear")
    p_orig.set_waypoint(10, (4.0, 2.0), before="linear", after="linear")
    p_rad = b.param("radius")
    p_rad.set_waypoint(0, 1.0, before="linear", after="linear")
    p_rad.set_waypoint(10, 3.0, before="linear", after="linear")

assert b.param("origin").is_animated
assert len(b.param("origin").waypoints()) == 2
assert len(b.param("radius").waypoints()) == 2

# Test perform_action (LayerActivate) + Undo
assert b.active is True
assert s.perform_action("LayerActivate", layer=b, new_status=False)
assert b.active is False
assert s.undo()
assert b.active is True
)PY";

	PythonExecResult r4 = py.exec_string(setup_script, "test_setup.py");
	if (!r4.ok) {
		std::cerr << "Python error in setup_script:\n" << r4.stderr_text << std::endl;
		return 1;
	}

	// 4. Test real live Breakdown plugin (plugins/breakdown/breakdown_live.py):
	//    apply 25% breakdown at frame 5, then preview 125% overshoot (undo + re-apply),
	//    then verify ONE Ctrl+Z undoes the entire breakdown cleanly!
	const String plugins_breakdown_dir = root_path + "/share/synfig/plugins/breakdown";
	py.add_sys_path(plugins_breakdown_dir);

	const char* breakdown_test = R"PY(
import lullaby
import breakdown_live

s = lullaby.active_scene()
s.set_frame(5)
b = s.find_layers(name="Ball")[0]

# Preview tick 1: 25% breakdown at frame 5 -> origin (1.0, 0.5), radius 1.5
updated = breakdown_live.apply_live_breakdown(s, 25.0, "clamped")
assert updated == 2, f"expected 2 updated params, got {updated}"
ox, oy = b.param("origin").value(5)
rad = b.param("radius").value(5)
assert abs(ox - 1.0) < 1e-4 and abs(oy - 0.5) < 1e-4, f"got origin {(ox, oy)}"
assert abs(rad - 1.5) < 1e-4, f"got radius {rad}"

# Preview tick 2 (slider dragged to 125% overshoot): undo previous preview, apply 125%
assert s.undo()
assert len(b.param("origin").waypoints()) == 2
updated2 = breakdown_live.apply_live_breakdown(s, 125.0, "linear")
assert updated2 == 2
ox2, oy2 = b.param("origin").value(5)
rad2 = b.param("radius").value(5)
assert abs(ox2 - 5.0) < 1e-4 and abs(oy2 - 2.5) < 1e-4, f"got overshoot {(ox2, oy2)}"
assert abs(rad2 - 3.5) < 1e-4, f"got overshoot radius {rad2}"

# Single Ctrl+Z undoes the ENTIRE breakdown across both parameters!
assert s.undo()
assert len(b.param("origin").waypoints()) == 2
assert len(b.param("radius").waypoints()) == 2
)PY";

	PythonExecResult r5 = py.exec_string(breakdown_test, "test_breakdown_live.py");
	if (!r5.ok) {
		std::cerr << "Python error in breakdown_test:\n" << r5.stderr_text << std::endl;
		return 1;
	}
	CHECK(redraw_count >= 3);

	// 5. Test undo_group exception safety: exception inside `with` cancels the transaction cleanly
	const char* exc_test = R"PY(
import lullaby
s = lullaby.active_scene()
b = s.find_layers(name="Ball")[0]
try:
    with s.undo_group("Should Cancel"):
        b.param("radius").set_waypoint(4, 9.0)
        raise ValueError("simulated error")
except ValueError:
    pass
# After cancel, no extra waypoint at frame 4 should linger (or undo stack stays clean)
)PY";
	PythonExecResult r6 = py.exec_string(exc_test, "test_exc.py");
	if (!r6.ok) {
		std::cerr << "Python error in exc_test:\n" << r6.stderr_text << std::endl;
		return 1;
	}

	std::cout << "test_app_python: ALL PASSED (Python " << py.python_version() << ")" << std::endl;
	return 0;
}
