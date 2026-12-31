/* === S Y N F I G ========================================================= */
/*!	\file lullaby_render.h
**	\brief Renders some layers of a canvas into a Cairo surface, for previews in panels
**
**	\legal
**	Copyright (c) 2026 Lullaby contributors
**
**	This file is part of Lullaby, a fork of Synfig Studio.
**
**	Lullaby is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**	\endlegal
*/

#ifndef __SYNFIG_STUDIO_LULLABY_RENDER_H
#define __SYNFIG_STUDIO_LULLABY_RENDER_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include <cairomm/surface.h>

#include <synfig/canvas.h>
#include <synfig/context.h>
#include <synfig/layer.h>
#include <synfig/rendering/common/task/tasktransformation.h>
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/surface.h>

namespace lullaby {

//! Renders \a layers (top first, as in the canvas) at time \a t, the part \a src of the scene,
//! into a w × h ARGB surface. Software renderer: the same on every machine.
inline Cairo::RefPtr<Cairo::ImageSurface>
render_layers(const synfig::Canvas::Handle& canvas, const std::vector<synfig::Layer::Handle>& layers,
              synfig::Time t, const synfig::Rect& src, int w, int h)
{
	using namespace synfig;
	if (w < 1 || h < 1 || layers.empty()) return Cairo::RefPtr<Cairo::ImageSurface>();
	CanvasBase list(layers.begin(), layers.end());
	list.push_back(Layer::Handle());
	ContextParams params;
	Context ctx(list.begin(), params);
	const Time saved = canvas->get_time();
	canvas->set_time(t);
	rendering::Task::Handle task = ctx.build_rendering_task();
	canvas->set_time(saved);
	if (!task) return Cairo::RefPtr<Cairo::ImageSurface>();
	// Synfig's y goes up; the image's goes down
	Matrix m;
	m.m11 = -1.0;
	m.m21 = src.miny + src.maxy;
	rendering::TaskTransformationAffine::Handle flip(new rendering::TaskTransformationAffine());
	flip->transformation->matrix = m;
	flip->sub_task() = task;
	rendering::SurfaceResource::Handle surface = new rendering::SurfaceResource();
	surface->create(w, h);
	flip->target_surface = surface;
	flip->target_rect = RectInt(0, 0, w, h);
	flip->source_rect = Rect(src.minx, src.miny, src.maxx, src.maxy);
	rendering::Task::List tasks;
	tasks.push_back(flip);
	rendering::Renderer::get_renderer("software")->run(tasks);

	std::vector<Color> px(size_t(w) * h, Color(0, 0, 0, 0));
	{
		rendering::SurfaceResource::LockReadBase lock(surface);
		if (lock.convert(rendering::Surface::Token::Handle(), false, true)) lock.get_surface()->get_pixels(&px[0]);
	}
	auto image = Cairo::ImageSurface::create(Cairo::FORMAT_ARGB32, w, h);
	image->flush();
	unsigned char* data = image->get_data();
	const int stride = image->get_stride();
	for (int y = 0; y < h; ++y)
		for (int x = 0; x < w; ++x) {
			const Color c = px[size_t(y)*w + x].clamped();
			const float a = c.get_a();
			uint32_t* p = reinterpret_cast<uint32_t*>(data + y*stride) + x;
			auto ch = [a](float v) { return uint32_t(std::round(std::max(0.f, std::min(1.f, v)) * a * 255)); };
			*p = (uint32_t(std::round(a * 255)) << 24) | (ch(c.get_r()) << 16) | (ch(c.get_g()) << 8) | ch(c.get_b());
		}
	image->mark_dirty();
	return image;
}

} // namespace lullaby

#endif
