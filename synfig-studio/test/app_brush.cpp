/* === L U L L A B Y ======================================================= */
/*!	\file app_brush.cpp
**	\brief Test the libmypaint brush engine on a synfig surface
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
**	\endlegal
*/
/* ========================================================================= */

#include <cmath>
#include <cstdlib>
#include <iostream>

#include <brushlib.h>

#include <synfig/surface.h>

using namespace synfig;

#define CHECK(x) do { if (!(x)) { std::cerr << "FAILED line " << __LINE__ << ": " #x << std::endl; return EXIT_FAILURE; } } while (0)

namespace {

//! A straight stroke from the left to the right, at the middle.
void stroke(brushlib::Brush& brush, brushlib::SurfaceWrapper& surface, int w, int h)
{
	brush.set_state(STATE_X, 4.f);
	brush.set_state(STATE_Y, h*0.5f);
	brush.set_state(STATE_ACTUAL_X, 4.f);
	brush.set_state(STATE_ACTUAL_Y, h*0.5f);
	for (int i = 0; i <= 40; ++i)
		brush.stroke_to(&surface, 4.f + (w - 8)*i/40.f, h*0.5f, 0.8f, 0.f, 0.f, 0.01);
}

float alpha_sum(const Surface& surface)
{
	float sum = 0.f;
	for (int y = 0; y < surface.get_h(); ++y)
		for (int x = 0; x < surface.get_w(); ++x)
			sum += surface[y][x].get_a();
	return sum;
}

} // namespace

int main()
{
	// The old names keep the values of libmypaint, so saved custom settings still match.
	CHECK(BRUSH_OPAQUE == 0 && BRUSH_RADIUS_LOGARITHMIC == 3 && BRUSH_ERASER == 32 && BRUSH_LOCK_ALPHA == 41);
	CHECK(BRUSH_OLD_SETTINGS_COUNT == 42 && BRUSH_SETTINGS_COUNT > BRUSH_OLD_SETTINGS_COUNT);
	CHECK(mypaint_brush_setting_from_cname("stroke_threshold") == BRUSH_STROKE_THRESHOLD);

	const int w = 64, h = 32;
	Surface surface(w, h);
	surface.clear();
	brushlib::SurfaceWrapper wrapper(&surface);

	// Red, 3 pixels of radius.
	brushlib::Brush brush;
	brush.set_base_value(BRUSH_RADIUS_LOGARITHMIC, std::log(3.f));
	brush.set_base_value(BRUSH_COLOR_H, 0.f);
	brush.set_base_value(BRUSH_COLOR_S, 1.f);
	brush.set_base_value(BRUSH_COLOR_V, 1.f);
	stroke(brush, wrapper, w, h);
	const float painted = alpha_sum(surface);
	CHECK(painted > 50.f);
	const Color middle = surface[h/2][w/2];
	CHECK(middle.get_a() > 0.5f && middle.get_r() > 0.9f && middle.get_g() < 0.1f && middle.get_b() < 0.1f);
	CHECK(surface[2][w/2].get_a() == 0.f); // far from the line

	// An eraser takes most of it away in one pass (its border is soft).
	brushlib::Brush eraser;
	eraser.set_base_value(BRUSH_RADIUS_LOGARITHMIC, std::log(5.f));
	eraser.set_base_value(BRUSH_ERASER, 1.f);
	stroke(eraser, wrapper, w, h);
	CHECK(alpha_sum(surface) < painted*0.4f);

	// A brush in the JSON format of libmypaint 1.6 (version 3) is read by the library.
	MyPaintBrush* json = mypaint_brush_new();
	CHECK(mypaint_brush_from_string(json,
		"{\"version\": 3, \"settings\": {\"radius_logarithmic\": {\"base_value\": 1.5, \"inputs\": "
		"{\"pressure\": [[0.0, -0.5], [1.0, 0.5]]}}}}"));
	CHECK(std::fabs(mypaint_brush_get_base_value(json, MYPAINT_BRUSH_SETTING_RADIUS_LOGARITHMIC) - 1.5f) < 1e-6f);
	CHECK(mypaint_brush_get_mapping_n(json, MYPAINT_BRUSH_SETTING_RADIUS_LOGARITHMIC, MYPAINT_BRUSH_INPUT_PRESSURE) == 2);
	mypaint_brush_unref(json);

	std::cout << "test_app_brush: ALL PASSED" << std::endl;
	return EXIT_SUCCESS;
}
