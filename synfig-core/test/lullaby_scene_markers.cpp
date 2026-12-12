/* === L U L L A B Y ======================================================= */
/*!	\file test/lullaby_scene_markers.cpp
**	\brief Scene markers: colour, length and note of keyframes survive save and load.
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

#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>

#include <synfig/canvas.h>
#include <synfig/filesystemnative.h>
#include <synfig/keyframe.h>
#include <synfig/loadcanvas.h>
#include <synfig/main.h>
#include <synfig/savecanvas.h>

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

int
test_markers_roundtrip()
{
	Canvas::Handle canvas = Canvas::create();
	canvas->rend_desc().set_frame_rate(fps);
	canvas->rend_desc().set_time_end(Time(48) / fps);

	Keyframe marker(Time(12) / fps);
	marker.set_description("Jump");
	marker.set_marker_color("#e596c4");
	marker.set_marker_length(Time(6) / fps);
	marker.set_marker_note("Anticipation: hold 2 frames");
	canvas->keyframe_list().add(marker);

	// A plain keyframe stays plain: Synfig scenes do not grow new attributes
	canvas->keyframe_list().add(Keyframe(Time(30) / fps));

	const String file = "lullaby_scene_markers_test.sif";
	CHECK(save_canvas(FileSystemNative::instance()->get_identifier(file), canvas));
	const String text = read_file(file);
	CHECK(text.find("lullaby_color=\"#e596c4\"") != String::npos);
	CHECK(text.find("lullaby_length=\"6f\"") != String::npos || text.find("lullaby_length=\"0.25") != String::npos);
	CHECK(text.find("lullaby_note=\"Anticipation: hold 2 frames\"") != String::npos);
	// Only one keyframe has marker data
	CHECK(text.find("lullaby_color") == text.rfind("lullaby_color"));

	String errors, warnings;
	Canvas::Handle loaded = open_canvas_as(FileSystemNative::instance()->get_identifier(file), file, errors, warnings);
	std::remove(file.c_str());
	CHECK(loaded);
	CHECK(loaded->keyframe_list().size() == 2);

	KeyframeList::iterator k;
	CHECK(loaded->keyframe_list().find(Time(12) / fps, k));
	CHECK(k->get_description() == "Jump");
	CHECK(k->get_marker_color() == "#e596c4");
	CHECK(k->get_marker_length() == Time(6) / fps);
	CHECK(k->get_marker_note() == "Anticipation: hold 2 frames");

	CHECK(loaded->keyframe_list().find(Time(30) / fps, k));
	CHECK(k->get_marker_color().empty());
	CHECK(k->get_marker_length() == Time(0));
	CHECK(k->get_marker_note().empty());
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

	if (test_markers_roundtrip() != 0)
		return 1;
	std::cout << "test_lullaby_scene_markers: all checks passed" << std::endl;
	return 0;
}
