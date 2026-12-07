/*!	\file viewport.cpp
**	\brief lullaby-bench: measures opening a scene and redrawing the work area
**
**	\legal
**	Copyright (c) 2026 Lullaby contributors
**
**	This file is part of Lullaby, based on Synfig.
**
**	Synfig is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 2 of the License, or
**	(at your option) any later version.
**
**	Synfig is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with Synfig.  If not, see <https://www.gnu.org/licenses/>.
**	\endlegal
*/

// Usage: lullaby-bench <scene> <work-area-width> <frames>
// Prints one JSON line: {"open_ms": ..., "viewport_ms": ...}
//
// Follows Renderer_Canvas::enqueue_render_frame(), which draws the work area in
// the studio, with the "Preview" quality and the whole frame visible.

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <vector>

#include <glibmm.h>

#include <synfig/canvas.h>
#include <synfig/context.h>
#include <synfig/filesystemnative.h>
#include <synfig/filesystem_path.h>
#include <synfig/general.h>
#include <synfig/loadcanvas.h>
#include <synfig/main.h>
#include <synfig/os.h>
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/common/task/tasktransformation.h>
#include <synfig/rendering/surface.h>

using namespace synfig;

typedef std::chrono::steady_clock Clock;

static double
ms_since(Clock::time_point start)
{
	return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

static bool
draw_frame(const Canvas::Handle& canvas, const rendering::Renderer::Handle& renderer, const Time& time, int width)
{
	RendDesc desc = canvas->rend_desc();
	const int height = std::max(1, width * desc.get_h() / std::max(1, desc.get_w()));
	desc.clear_flags();
	desc.set_wh(width, height);
	desc.set_render_excluded_contexts(true);

	// Scenes are usually stored with Y up; the renderer wants ordered corners
	Matrix matrix;
	Vector p0 = desc.get_tl(), p1 = desc.get_br();
	if (p0[0] > p1[0]) { matrix.m00 = -1.0; matrix.m20 = p0[0] + p1[0]; std::swap(p0[0], p1[0]); }
	if (p0[1] > p1[1]) { matrix.m11 = -1.0; matrix.m21 = p0[1] + p1[1]; std::swap(p0[1], p1[1]); }
	desc.set_tl_br(p0, p1);

	canvas->set_time(time);
	canvas->load_resources(time);
	canvas->set_outline_grow(desc.get_outline_grow());

	rendering::Task::Handle task = canvas->build_rendering_task(ContextParams(desc.get_render_excluded_contexts()));
	if (!task)
		return false;

	rendering::TaskTransformationAffine::Handle flip = new rendering::TaskTransformationAffine();
	flip->transformation->matrix = matrix;
	flip->sub_task() = task;

	flip->target_surface = new rendering::SurfaceResource();
	flip->target_surface->create(width, height);
	flip->target_rect = RectInt(VectorInt(), flip->target_surface->get_size());
	flip->source_rect = Rect(desc.get_tl(), desc.get_br());
	return renderer->run(flip);
}

int
main(int argc, char** argv)
{
	if (argc != 4) {
		std::cerr << "Usage: lullaby-bench <scene> <work-area-width> <frames>" << std::endl;
		return 2;
	}
	Glib::init();
	const std::string scene = filesystem::absolute(filesystem::Path(Glib::filename_to_utf8(argv[1]))).u8string();
	const int width = std::atoi(argv[2]);
	const int frames = std::max(1, std::atoi(argv[3]));

	OS::fallback_binary_path = filesystem::Path(Glib::filename_to_utf8(argv[0]));
	Main synfig_main(OS::get_binary_path().parent_path().parent_path().u8string());

	String errors, warnings;
	Clock::time_point start = Clock::now();
	Canvas::Handle canvas = open_canvas_as(FileSystemNative::instance()->get_identifier(scene), scene, errors, warnings);
	const double open_ms = ms_since(start);
	if (!canvas) {
		std::cerr << "Cannot open " << scene << ": " << errors << std::endl;
		return 1;
	}

	rendering::Renderer::Handle renderer = rendering::Renderer::get_renderer("software-preview");
	const Time begin = canvas->rend_desc().get_time_start();
	const Time length = canvas->rend_desc().get_time_end() - begin;

	// The first frame also loads images and fills caches, so it is not counted
	if (!draw_frame(canvas, renderer, begin, width)) {
		std::cerr << "Cannot render " << scene << std::endl;
		return 1;
	}
	std::vector<double> times;
	for (int i = 0; i < frames; ++i) {
		start = Clock::now();
		if (!draw_frame(canvas, renderer, begin + length * ((i + 0.5) / frames), width))
			return 1;
		times.push_back(ms_since(start));
	}
	std::sort(times.begin(), times.end());

	std::cout << "{\"open_ms\": " << open_ms << ", \"viewport_ms\": " << times[times.size() / 2] << "}" << std::endl;
	return 0;
}
