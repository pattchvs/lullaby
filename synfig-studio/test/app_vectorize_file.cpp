/* === L U L L A B Y ======================================================= */
/*!	\file test/app_vectorize_file.cpp
**	\brief File > Vectorize Image: a real PNG on disk becomes outline layers, undoable in one step.
**
**	Lullaby Studio, a fork of Synfig Studio.
**
**	This file is part of Lullaby.
**
**	Lullaby is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**	\endlegal
*/
/* ========================================================================= */

#include <cmath>
#include <cstdlib>
#include <iostream>

#include <glibmm/fileutils.h>
#include <glibmm/miscutils.h>

#include <synfig/canvas.h>
#include <synfig/filesystem_path.h>
#include <synfig/layer.h>
#include <synfig/surface.h>
#include <synfig/target.h>
#include <synfig/target_scanline.h>
#include <synfig/targetparam.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/importvectorizer.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>

using namespace synfig;

static int failures = 0;

#define CHECK(cond, msg) do { \
	if (!(cond)) { \
		std::cerr << "FAIL [" << __LINE__ << "]: " << (msg) << "\n"; \
		++failures; \
	} \
} while (0)

static String exe_root_path(const char* argv0)
{
	String s = argv0 ? String(argv0) : String();
#ifdef _WIN32
	return filesystem::Path::absolute_path(s + "/../../");
#else
	return filesystem::Path::absolute_path(s + "/../../../");
#endif
}

static Canvas::Handle make_canvas()
{
	Canvas::Handle canvas = Canvas::create();
	RendDesc& desc = canvas->rend_desc();
	desc.set_w(160);
	desc.set_h(120);
	desc.set_tl(Point(-4, 3));
	desc.set_br(Point(4, -3));
	desc.set_time_start(Time(0));
	desc.set_time_end(Time(0));
	return canvas;
}

// A black ring on white, like a scanned pencil circle.
static bool write_line_art_png(const String& path)
{
	Canvas::Handle canvas = make_canvas();
	Layer::Handle paper = Layer::create("rectangle");
	Layer::Handle ink = Layer::create("circle");
	Layer::Handle hole = Layer::create("circle");
	if (!paper || !ink || !hole) return false;
	paper->set_param("point1", ValueBase(Point(-5, 4)));
	paper->set_param("point2", ValueBase(Point(5, -4)));
	paper->set_param("color", ValueBase(Color(1, 1, 1, 1)));
	ink->set_param("radius", ValueBase(Real(2.0)));
	ink->set_param("color", ValueBase(Color(0, 0, 0, 1)));
	hole->set_param("radius", ValueBase(Real(1.7)));
	hole->set_param("color", ValueBase(Color(1, 1, 1, 1)));
	canvas->push_back(hole);
	canvas->push_back(ink);
	canvas->push_back(paper);

	Target::Handle target = Target::create("png", filesystem::Path(path), TargetParam());
	if (!target) return false;
	target->set_canvas(canvas);
	RendDesc desc = canvas->rend_desc();
	target->set_rend_desc(&desc);
	const bool ok = target->render(nullptr);
	target.reset();
	return ok && Glib::file_test(path, Glib::FILE_TEST_EXISTS);
}

int main(int argc, char* argv[])
{
	synfigapp::Main main_app(exe_root_path(argc > 0 ? argv[0] : nullptr));

	const String png = Glib::build_filename(Glib::get_tmp_dir(), "lullaby-vectorize-ring.png");
	CHECK(write_line_art_png(png), "could not write the test image");

	Surface surface;
	CHECK(synfigapp::ImportVectorizer::load_image_surface(png, surface), "PNG did not load");
	CHECK(surface.get_w() == 160 && surface.get_h() == 120, "PNG loaded at the wrong size");
	CHECK(!synfigapp::ImportVectorizer::load_image_surface(png + ".missing", surface), "a missing file must fail");

	Canvas::Handle canvas = make_canvas();
	etl::handle<synfigapp::Instance> instance = synfigapp::Instance::create(canvas, FileSystem::Handle());
	etl::handle<synfigapp::CanvasInterface> ci = instance->find_canvas_interface(canvas);
	CHECK(ci, "no canvas interface");
	if (!ci) return EXIT_FAILURE;

	const size_t before = canvas->size();
	const auto layers = synfigapp::ImportVectorizer::instance().vectorize_image_file(*ci, png);
	CHECK(layers.size() == 1 && layers[0] && layers[0]->get_name() == "group", "expected one group layer");
	CHECK(canvas->size() == before + 1, "the group was not added to the scene");
	if (layers.size() == 1 && layers[0]) {
		Canvas::Handle inner = layers[0]->get_param("canvas").get(Canvas::Handle());
		CHECK(inner && inner->size() == 2, "a ring is one shape and one hole");
		int regions = 0;
		if (inner) for (const Layer::Handle& l : *inner) if (l->get_name() == "region") ++regions;
		CHECK(regions == 2, "shape and hole must be filled regions");
	}

	// The traced ring must look like the ring: black on the band, clear inside and outside.
	{
		Surface out;
		etl::handle<Target_Scanline> target = surface_target_scanline(&out);
		RendDesc desc = canvas->rend_desc();
		target->set_rend_desc(&desc);
		target->set_canvas(canvas);
		CHECK(target->render(nullptr), "could not render the traced scene");
		CHECK(out.get_w() == 160 && out.get_h() == 120, "render size");
		if (out.get_w() == 160 && out.get_h() == 120) {
			// world (0,0) is pixel (80,60); the ring band is between radius 1.7 and 2.0 = 34..40 px
			const Color band = out[60][80 + 37];
			const Color band_top = out[60 - 37][80];
			const Color centre = out[60][80];
			const Color outside = out[10][10];
			CHECK(band.get_a() > 0.9f && band.get_r() < 0.1f, "ring band (right) must be black");
			CHECK(band_top.get_a() > 0.9f && band_top.get_r() < 0.1f, "ring band (top) must be black, picture must not be flipped");
			CHECK(centre.get_a() < 0.1f, "the hole must be clear");
			CHECK(outside.get_a() < 0.1f, "outside the ring must be clear");
		}
	}

	// One undo removes the whole vectorization.
	CHECK(instance->undo(), "undo failed");
	CHECK(canvas->size() == before, "one undo must remove every vectorized layer");

	CHECK(synfigapp::ImportVectorizer::instance().vectorize_image_file(*ci, png + ".missing").empty(),
		"a missing file must not add layers");

	if (failures) {
		std::cerr << failures << " failure(s)\n";
		return EXIT_FAILURE;
	}
	std::cout << "vectorized " << layers.size() << " outline(s)\n";
	return EXIT_SUCCESS;
}
