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
#include <synfig/canvas.h>
#include <synfig/context.h>
#include <synfig/layers/layer_switch.h>
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/software/surfacesw.h>
#include <synfig/surface.h>

#endif

using namespace synfig;

namespace {

bool usable(const Rect& r) { return r.is_valid() && !r.is_nan_or_inf(); }

//! Bounds of a layer on its canvas. An image has none in its rendering task, and a group of images
//! has none of its own either: the bounds come from the layers inside (the exposed one of a switch).
Rect layer_bounds(const Layer::Handle& layer, int depth = 0)
{
	Rect bounds = layer->get_bounding_rect();
	if (usable(bounds) || depth > 16)
		return bounds;
	const etl::handle<Layer_PasteCanvas> group = etl::handle<Layer_PasteCanvas>::cast_dynamic(layer);
	const Canvas::Handle canvas = group ? group->get_sub_canvas() : Canvas::Handle();
	if (!canvas)
		return bounds;
	Layer::Handle only;
	if (const etl::handle<Layer_Switch> sw = etl::handle<Layer_Switch>::cast_dynamic(layer))
		only = sw->get_current_layer();
	Rect inside;
	bool any = false;
	for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it) {
		if (!(*it)->active() || (only && *it != only))
			continue;
		const Rect b = layer_bounds(*it, depth + 1);
		if (usable(b)) { inside = any ? (inside | b) : b; any = true; }
	}
	return any ? group->get_summary_transformation().transform_bounds(inside) : bounds;
}

} // namespace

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
	Rect bounds = task->get_bounds();
	if (!usable(bounds))
		bounds = layer_bounds(layer);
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

Cairo::RefPtr<Cairo::ImageSurface>
studio::render_drawing_thumbnail(const Layer::Handle& column_layer, const String& name, const Time& time, int w, int h)
{
	Layer::Handle drawing;
	if (etl::handle<Layer_Switch> layer = etl::handle<Layer_Switch>::cast_dynamic(column_layer)) {
		const Canvas::Handle canvas = layer->get_sub_canvas();
		if (canvas)
			for (Canvas::const_iterator it = canvas->begin(); it != canvas->end() && !drawing; ++it)
				if ((*it)->get_description() == name)
					drawing = *it;
	} else if (column_layer) {
		// The same layer with another cel.
		drawing = column_layer->clone(column_layer->get_canvas(), GUID());
		drawing->disconnect_dynamic_param("drawing");
		drawing->set_param("drawing", ValueBase(name));
	}
	if (!drawing)
		return Cairo::RefPtr<Cairo::ImageSurface>();
	// A drawing that is not exposed has not been told the time, so its values may be old.
	CanvasBase queue;
	queue.push_back(drawing);
	queue.push_back(Layer::Handle());
	IndependentContext context(queue.begin());
	context.set_time(time);
	context.load_resources(time);
	return render_layer_thumbnail(drawing, w, h);
}
