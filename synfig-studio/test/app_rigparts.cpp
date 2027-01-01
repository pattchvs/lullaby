/* === L U L L A B Y ======================================================= */
/*!	\file test/app_rigparts.cpp
**	\brief Tests for synfigapp::RigParts: guessing parts from names, marking with undo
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

#include <iostream>

#include <synfig/canvas.h>
#include <synfig/filesystem_path.h>
#include <synfig/layer.h>

#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>
#include <synfigapp/rigparts.h>

using namespace synfig;
using namespace synfigapp;

#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			std::cerr << "FAIL at line " << __LINE__ << ": " #cond << std::endl; \
			return 1; \
		} \
	} while (0)

int main(int argc, char** argv)
{
#ifdef _WIN32
	const std::string rootpath = synfig::filesystem::Path::absolute_path(std::string(argc > 0 ? argv[0] : "") + "/../../");
#else
	const std::string rootpath = synfig::filesystem::Path::absolute_path(std::string(argc > 0 ? argv[0] : "") + "/../../../");
#endif
	synfigapp::Main app_main(rootpath);

	// 1. Names from the studio's rigs (Brayo, Charlotte, Combinho) and from scratch
	CHECK(RigParts::guess("Brayo_Mouth_Chart1") == "mouth");
	CHECK(RigParts::guess("boca_2") == "mouth");
	CHECK(RigParts::readable("manga-mao_3") == "Manga mao 3");
	CHECK(RigParts::readable("__olho__esq") == "Olho esq");
	CHECK(RigParts::readable("Mouth") == "Mouth");
	CHECK(RigParts::readable("___") == "___");
	CHECK(RigParts::guess("Upper_Lip") == "mouth");
	CHECK(RigParts::guess("Mouth_Ext+Int") == "mouth");
	CHECK(RigParts::guess("Mão esquerda") == "hand");
	CHECK(RigParts::guess("Hand_L") == "hand");
	CHECK(RigParts::guess("LowerLid") == "eyelids");
	CHECK(RigParts::guess("Upper_Lid_1") == "eyelids");
	CHECK(RigParts::guess("sobrancelha_1") == "brows");
	CHECK(RigParts::guess("pupila") == "eyes");
	CHECK(RigParts::guess("ponta-pe") == "foot");
	CHECK(RigParts::guess("U_Arm_SH") == "arm");
	CHECK(RigParts::guess("Upper_Leg") == "leg");
	CHECK(RigParts::guess("rabo") == "tail");
	CHECK(RigParts::guess("Sleeve_Near") == "clothes");
	CHECK(RigParts::guess("Cabeça") == "head");
	CHECK(RigParts::guess("tronco") == "torso");
	// Words inside other words do not count: "clip" is no lip, "Shape" no hip
	CHECK(RigParts::guess("clip").empty());
	CHECK(RigParts::guess("Shape 3").empty());
	CHECK(RigParts::guess("").empty());
	CHECK(RigParts::find_part("mouth") && !RigParts::find_part("wing"));

	// 2. Marking wins over the name, with undo; unmarking leaves a set of the user's own alone
	Canvas::Handle canvas = Canvas::create();
	Layer::Handle hands = Layer::create("switch");
	hands->set_description("Mouth_old");
	hands->set_param("canvas", ValueBase(Canvas::create_inline(canvas)));
	canvas->push_back(hands);
	Layer::Handle mine = Layer::create("switch");
	mine->set_description("Faces");
	mine->set_param("canvas", ValueBase(Canvas::create_inline(canvas)));
	canvas->push_back(mine);
	mine->add_to_group("my set");

	etl::handle<Instance> instance = Instance::create(canvas, nullptr);
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);

	CHECK(RigParts::of(hands) == "mouth" && RigParts::marked(hands).empty());
	CHECK(RigParts::find(canvas, "mouth", true).size() == 1);
	CHECK(RigParts::mark(ci, hands, "hand"));
	CHECK(hands->get_group() == "part:hand");
	CHECK(RigParts::of(hands) == "hand");
	CHECK(RigParts::find(canvas, "mouth", true).empty());
	CHECK(instance->undo());
	CHECK(hands->get_group().empty() && RigParts::of(hands) == "mouth");
	CHECK(instance->redo());
	CHECK(RigParts::marked(hands) == "hand");
	CHECK(RigParts::mark(ci, hands, ""));
	CHECK(hands->get_group().empty());
	CHECK(!RigParts::mark(ci, hands, "wing"));

	CHECK(RigParts::mark(ci, mine, ""));
	CHECK(mine->get_group() == "my set");
	CHECK(RigParts::mark(ci, mine, "mouth"));
	// "Mouth_old" is a mouth by its name again, "Faces" by its mark
	CHECK(RigParts::find(canvas, "mouth", true).size() == 2);
	CHECK(RigParts::marked(mine) == "mouth" && RigParts::marked(hands).empty());

	std::cout << "app_rigparts: OK" << std::endl;
	return 0;
}
