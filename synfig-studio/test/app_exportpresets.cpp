/* === L U L L A B Y ======================================================= */
/*!	\file test/app_exportpresets.cpp
**	\brief Every Export preset renders a real file through its synfig target.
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
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <set>

#include <glibmm/fileutils.h>
#include <glibmm/miscutils.h>

#include <synfig/canvas.h>
#include <synfig/filesystem_path.h>
#include <synfig/layer.h>
#include <synfig/os.h>
#include <synfig/target.h>
#include <synfig/targetparam.h>
#include <synfig/valuenode.h>
#include <synfigapp/exportpresets.h>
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

static Canvas::Handle make_scene()
{
	Canvas::Handle canvas = Canvas::create();
	RendDesc& desc = canvas->rend_desc();
	desc.set_w(64);
	desc.set_h(48);
	desc.set_tl(Point(-2, 1.5));
	desc.set_br(Point(2, -1.5));
	desc.set_frame_rate(12);
	desc.set_time_start(Time(0));
	desc.set_time_end(Time(2.0 / 12.0)); // three frames

	Layer::Handle circle = Layer::create("circle");
	circle->set_param("radius", ValueBase(Real(0.8)));
	circle->set_param("color", ValueBase(Color(0.9, 0.3, 0.5, 1.0)));
	canvas->push_back(circle);
	return canvas;
}

static void write_wav(const std::string& path, double seconds)
{
	const uint32_t rate = 22050, n = uint32_t(rate * seconds);
	std::ofstream f(path, std::ios::binary);
	auto u32 = [&f](uint32_t v) { f.write(reinterpret_cast<const char*>(&v), 4); };
	auto u16 = [&f](uint16_t v) { f.write(reinterpret_cast<const char*>(&v), 2); };
	f.write("RIFF", 4); u32(36 + n * 2); f.write("WAVEfmt ", 8);
	u32(16); u16(1); u16(1); u32(rate); u32(rate * 2); u16(2); u16(16);
	f.write("data", 4); u32(n * 2);
	for (uint32_t i = 0; i < n; ++i)
		u16(uint16_t(int16_t(8000 * std::sin(i * 2 * 3.14159265 * 440 / rate))));
}

static bool tool_available(const std::string& name)
{
	return !Glib::find_program_in_path(name).empty();
}

// The ffmpeg target on Windows only runs the ffmpeg.exe shipped next to the program
// (the package puts it there; a plain build folder may not have it).
static bool ffmpeg_available()
{
#ifdef _WIN32
	const synfig::filesystem::Path exe = synfig::OS::get_binary_path().parent_path() / synfig::filesystem::Path("ffmpeg.exe");
	return Glib::file_test(exe.u8string(), Glib::FILE_TEST_EXISTS);
#else
	return tool_available("ffmpeg") || tool_available("avconv");
#endif
}

int main(int argc, char* argv[])
{
	synfigapp::Main main_app(exe_root_path(argc > 0 ? argv[0] : nullptr));

	const std::vector<synfigapp::ExportPreset>& presets = synfigapp::export_presets();
	CHECK(!presets.empty(), "no presets");

	std::set<std::string> ids;
	for (const synfigapp::ExportPreset& p : presets) {
		CHECK(ids.insert(p.id).second, "duplicate id " + p.id);
		CHECK(!p.label.empty() && p.extension.size() > 1 && p.extension[0] == '.', "bad preset " + p.id);
		CHECK(synfigapp::find_export_preset(p.id) == &p, "find_export_preset " + p.id);
		CHECK(Target::book().count(p.target) == 1, "target not registered: " + p.target + " (" + p.id + ")");
	}
	CHECK(synfigapp::find_export_preset("nope") == nullptr, "unknown id must give nullptr");

	const std::string out_dir = Glib::build_filename(Glib::get_tmp_dir(), "lullaby-export-test");
	g_mkdir_with_parents(out_dir.c_str(), 0755);

	int rendered = 0, skipped = 0;
	for (const synfigapp::ExportPreset& p : presets) {
		if (p.target == "ffmpeg" && !ffmpeg_available()) { ++skipped; std::cout << "SKIP " << p.id << " (no ffmpeg)\n"; continue; }
		if (p.target == "imagemagick" && !tool_available("convert") && !tool_available("magick")) {
			++skipped; std::cout << "SKIP " << p.id << " (no ImageMagick)\n"; continue;
		}
		if (Target::book().count(p.target) != 1) continue;

		Canvas::Handle canvas = make_scene();
		const filesystem::Path file(Glib::build_filename(out_dir, p.id + p.extension));
		TargetParam tparam(p.video_codec, p.bitrate_kbps);
		Target::Handle target = Target::create(p.target, file, tparam);
		CHECK(target, "could not create target for " + p.id);
		if (!target) continue;

		target->set_canvas(canvas);
		RendDesc desc = canvas->rend_desc();
		target->set_rend_desc(&desc);
		const bool ok = target->render(nullptr);
		target.reset();
		CHECK(ok, "render failed for " + p.id);

		// A movie is one file; a sequence is name.0000.ext and so on.
		bool found = Glib::file_test(file.u8string(), Glib::FILE_TEST_EXISTS);
		if (!found && !p.is_movie) {
			const std::string stem = Glib::build_filename(out_dir, p.id);
			for (const char* sep : { ".", "_", "-" })
				for (const char* num : { "0000", "000", "00", "0" })
					found = found || Glib::file_test(stem + sep + num + p.extension, Glib::FILE_TEST_EXISTS);
		}
		CHECK(found, "no output file for " + p.id + " in " + out_dir);
		if (ok && found) ++rendered;
	}

	// Movies with a sound layer: MP4 and WebM must pick an audio codec their container takes.
	if (ffmpeg_available()) {
		const std::string wav = Glib::build_filename(out_dir, "tone.wav");
		write_wav(wav, 0.5);
		for (const char* id : { "mp4_h264", "webm_alpha", "mov_prores" }) {
			const synfigapp::ExportPreset* p = synfigapp::find_export_preset(id);
			if (!p) continue;
			Canvas::Handle canvas = make_scene();
			Layer::Handle sound = Layer::create("sound");
			CHECK(sound, "no sound layer type");
			if (!sound) break;
			sound->set_param("filename", ValueBase(String(wav)));
			canvas->push_front(sound);
			const filesystem::Path file(Glib::build_filename(out_dir, std::string(id) + "_sound" + p->extension));
			Target::Handle target = Target::create(p->target, file, TargetParam(p->video_codec, p->bitrate_kbps));
			if (!target) { CHECK(false, std::string("no target for sound ") + id); continue; }
			target->set_canvas(canvas);
			RendDesc desc = canvas->rend_desc();
			target->set_rend_desc(&desc);
			const bool ok = target->render(nullptr);
			target.reset();
			CHECK(ok, std::string("render with sound failed for ") + id);
			CHECK(Glib::file_test(file.u8string(), Glib::FILE_TEST_EXISTS), std::string("no file with sound for ") + id);
		}
	}

	std::cout << rendered << " formats rendered, " << skipped << " skipped\n";
	if (failures) {
		std::cerr << "Export preset tests FAILED with " << failures << " failure(s).\n";
		return 1;
	}
	std::cout << "All export preset tests PASSED.\n";
	return 0;
}
