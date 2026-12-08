/* === L U L L A B Y ======================================================= */
/*!	\file layerthumbnail.cpp
**	\brief Small picture of a layer
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include <gui/layerthumbnail.h>

#include <cmath>
#include <cstdint>

#include <synfig/canvasbase.h>
#include <synfig/context.h>
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/software/surfacesw.h>
#include <synfig/surface.h>

#endif

using namespace synfig;

Cairo::RefPtr<Cairo::ImageSurface>
studio::render_layer_thumbnail(const Layer::Handle& layer, int w, int h)
{
	Cairo::RefPtr<Cairo::ImageSurface> image;
	rendering::Renderer::Handle renderer = rendering::Renderer::get_renderer("software");
	CanvasBase queue;
	queue.push_back(layer);
	queue.push_back(Layer::Handle());
	rendering::Task::Handle task = Context(queue.begin(), ContextParams()).build_rendering_task();
	if (!task || !renderer)
		return image;
	const Rect bounds = task->get_bounds();
	if (!bounds.is_valid() || bounds.is_nan_or_inf() || bounds.area() < 1e-9)
		return image;
	const Real unit = 1.06*std::max((bounds.maxx - bounds.minx)/w, (bounds.maxy - bounds.miny)/h);
	const Point center = (bounds.get_min() + bounds.get_max())*0.5;
	const Vector half(0.5*unit*w, 0.5*unit*h);
	rendering::SurfaceResource::Handle surface(new rendering::SurfaceResource());
	surface->create(w, h);
	task = task->clone_recursive();
	task->target_surface = surface;
	task->target_rect = RectInt(0, 0, w, h);
	task->source_rect = Rect(center - half, center + half);
	renderer->run(rendering::Task::List(1, task));
	rendering::SurfaceResource::LockRead<rendering::SurfaceSW> lock(surface);
	if (!lock)
		return image;

	image = Cairo::ImageSurface::create(Cairo::FORMAT_ARGB32, w, h);
	image->flush();
	const synfig::Surface& pixels = lock->get_surface();
	for (int y = 0; y < h; ++y) {
		uint32_t* row = reinterpret_cast<uint32_t*>(image->get_data() + y*image->get_stride());
		for (int x = 0; x < w; ++x) {
			// The scene has Y up.
			const Color c = pixels[h - 1 - y][x].clamped();
			auto byte = [&](float v) { return uint32_t(std::round(255.f*v*c.get_a())); };
			row[x] = uint32_t(std::round(255.f*c.get_a())) << 24 | byte(c.get_r()) << 16 | byte(c.get_g()) << 8 | byte(c.get_b());
		}
	}
	image->mark_dirty();
	return image;
}
