/* === L U L L A B Y ======================================================= */
/*!	\file test/app_xsheet.cpp
**	\brief Tests for synfigapp::XsheetModel (Switch Group columns, cell edits, holds, copy/paste, Undo/Redo).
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
#include <vector>

#include <synfig/canvas.h>
#include <synfig/layer.h>
#include <synfig/layers/layer_switch.h>
#include <synfig/valuenodes/valuenode_animated.h>

#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>
#include <synfigapp/xsheetmodel.h>

using namespace synfig;
using namespace synfigapp;

#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			std::cerr << "FAIL at line " << __LINE__ << ": " #cond << std::endl; \
			return 1; \
		} \
	} while (0)

namespace {

etl::handle<Layer_Switch> make_switch(
	Canvas::Handle parent_canvas,
	const String& desc,
	const std::vector<String>& drawings,
	const String& initial)
{
	Canvas::Handle sub = Canvas::create_inline(parent_canvas);
	for (const String& name : drawings) {
		Layer::Handle grp = Layer::create("group");
		grp->set_description(name);
		grp->set_param("canvas", ValueBase(Canvas::create_inline(sub)));
		sub->push_back(grp);
	}
	Layer::Handle sw_raw = Layer::create("switch");
	sw_raw->set_description(desc);
	sw_raw->set_param("canvas", ValueBase(sub));
	sw_raw->set_param("layer_name", ValueBase(initial));
	return etl::handle<Layer_Switch>::cast_dynamic(sw_raw);
}

Layer::Handle wrap_in_group(Canvas::Handle parent_canvas, const String& desc, Layer::Handle child)
{
	Canvas::Handle sub = Canvas::create_inline(parent_canvas);
	sub->push_back(child);
	Layer::Handle grp = Layer::create("group");
	grp->set_description(desc);
	grp->set_param("canvas", ValueBase(sub));
	return grp;
}

String eval_switch_drawing_at(Canvas::Handle canvas, etl::handle<Layer_Switch> sw, const XsheetModel& model, int frame)
{
	canvas->set_time(model.time_of_frame(frame));
	Layer::Handle cur = sw->get_current_layer();
	return cur ? cur->get_description() : String();
}

} // anonymous namespace

int main(int /*argc*/, const char* argv[])
{
#ifdef _WIN32
	const std::string root_path = synfig::filesystem::Path::absolute_path(std::string(argv[0]) + "/../../");
#else
	const std::string root_path = synfig::filesystem::Path::absolute_path(std::string(argv[0]) + "/../../../");
#endif
	synfigapp::Main main_app(root_path);

	Canvas::Handle canvas = Canvas::create();
	canvas->set_id("XsheetTestCanvas");
	canvas->rend_desc().set_frame_rate(24.0f);
	canvas->rend_desc().set_time_start(Time(0.0));
	canvas->rend_desc().set_time_end(Time(24.0 / 24.0)); // frames 0..24

	// 1. Build a scene with 3 Switch Groups: unique "Mouth", and two "Eyes" under different parents.
	etl::handle<Layer_Switch> sw_mouth = make_switch(canvas, "Mouth", {"A", "B", "C", "X"}, "X");
	etl::handle<Layer_Switch> sw_hero_eyes = make_switch(canvas, "Eyes", {"Open", "Blink"}, "Open");
	etl::handle<Layer_Switch> sw_villain_eyes = make_switch(canvas, "Eyes", {"Glare", "Blink"}, "Glare");

	canvas->push_back(sw_mouth);
	canvas->push_back(wrap_in_group(canvas, "Hero", sw_hero_eyes));
	canvas->push_back(wrap_in_group(canvas, "Villain", sw_villain_eyes));

	auto instance = Instance::create(canvas, nullptr);
	auto ci = instance->find_canvas_interface(canvas);
	CHECK(ci);

	XsheetModel model(ci);
	CHECK(model.column_count() == 3);
	CHECK(model.first_frame() == 0);
	CHECK(model.last_frame() == 24);

	// Column disambiguation matches T1.4 semantics
	CHECK(model.columns()[0].name == "Mouth");
	CHECK(model.columns()[1].name == "Hero/Eyes");
	CHECK(model.columns()[2].name == "Villain/Eyes");
	CHECK(model.columns()[0].available_drawings.size() == 4);
	CHECK(model.columns()[0].available_drawings[0] == "A");

	// Initial state: static switch shows "X" with key on first_frame only
	CHECK(model.cell_at(0, 0).drawing == "X");
	CHECK(model.cell_at(0, 0).is_key);
	CHECK(model.cell_at(0, 5).drawing == "X");
	CHECK(!model.cell_at(0, 5).is_key);

	// 2. Lip-sync timing edits + live canvas evaluation + Constant interpolation + Undo/Redo
	CHECK(model.set_cell(0, 2, "A"));
	CHECK(model.set_cell(0, 5, "B"));
	CHECK(model.set_cell(0, 8, "-")); // blank exposure
	CHECK(model.set_cell(0, 10, "C"));

	CHECK(eval_switch_drawing_at(canvas, sw_mouth, model, 0) == "X");
	CHECK(eval_switch_drawing_at(canvas, sw_mouth, model, 1) == "X");
	CHECK(eval_switch_drawing_at(canvas, sw_mouth, model, 2) == "A");
	CHECK(eval_switch_drawing_at(canvas, sw_mouth, model, 4) == "A");
	CHECK(eval_switch_drawing_at(canvas, sw_mouth, model, 5) == "B");
	CHECK(eval_switch_drawing_at(canvas, sw_mouth, model, 7) == "B");
	CHECK(eval_switch_drawing_at(canvas, sw_mouth, model, 8).empty());
	CHECK(eval_switch_drawing_at(canvas, sw_mouth, model, 10) == "C");

	// Verify every waypoint uses INTERPOLATION_CONSTANT
	auto mouth_anim = ValueNode_Animated::Handle::cast_dynamic(sw_mouth->dynamic_param_list().at("layer_name"));
	CHECK(mouth_anim);
	for (const auto& wp : mouth_anim->waypoint_list()) {
		CHECK(wp.get_before() == INTERPOLATION_CONSTANT);
		CHECK(wp.get_after() == INTERPOLATION_CONSTANT);
	}

	// Undo the last edit (frame 10 "C") and verify frame 10 reverts to blank hold from frame 8
	CHECK(instance->undo());
	CHECK(eval_switch_drawing_at(canvas, sw_mouth, model, 10).empty());
	CHECK(model.cell_at(0, 10).drawing.empty());
	CHECK(!model.cell_at(0, 10).is_key);

	// Redo brings "C" back at frame 10
	CHECK(instance->redo());
	CHECK(eval_switch_drawing_at(canvas, sw_mouth, model, 10) == "C");
	CHECK(model.cell_at(0, 10).is_key);

	// 3. Extend hold (drag down from frame 2 "A" through frame 7):
	//    clears frame 5 "B", holds "A" across 2..7, and preserves frame 8 (blank) & frame 10 ("C")!
	CHECK(model.extend_hold(0, 2, 7));
	for (int f = 2; f <= 7; ++f) {
		CHECK(model.cell_at(0, f).drawing == "A");
		CHECK(eval_switch_drawing_at(canvas, sw_mouth, model, f) == "A");
	}
	CHECK(!model.cell_at(0, 5).is_key);
	CHECK(model.cell_at(0, 8).drawing.empty());
	CHECK(model.cell_at(0, 10).drawing == "C");

	// Single Ctrl+Z undoes the entire hold extension and restores "B" at frame 5!
	CHECK(instance->undo());
	CHECK(model.cell_at(0, 5).is_key);
	CHECK(model.cell_at(0, 5).drawing == "B");
	CHECK(eval_switch_drawing_at(canvas, sw_mouth, model, 5) == "B");

	// Also test extend_hold preserving a non-key post-hold exposure (extend f2 "A" to f6 when f5 is "B" held to f7):
	CHECK(model.extend_hold(0, 2, 6));
	CHECK(model.cell_at(0, 6).drawing == "A");
	CHECK(model.cell_at(0, 7).is_key);
	CHECK(model.cell_at(0, 7).drawing == "B");
	CHECK(instance->undo());
	CHECK(model.cell_at(0, 5).drawing == "B");
	CHECK(!model.cell_at(0, 7).is_key);

	// 4. Multi-column block Copy & Paste + TSV round-trip + single-step Undo
	CHECK(model.set_cell(1, 3, "Blink"));
	CHECK(model.set_cell(1, 6, "Open"));

	XsheetClipboard clip = model.copy_block(0, 1, 2, 7);
	CHECK(clip.rows == 6);
	CHECK(clip.cols == 2);

	const String tsv = clip.to_tsv();
	XsheetClipboard parsed = XsheetClipboard::from_tsv(tsv);
	CHECK(parsed.rows == clip.rows);
	CHECK(parsed.cols == clip.cols);
	CHECK(parsed.to_tsv() == tsv);

	// Paste block [2..7] onto frames [12..17] across Mouth + Hero/Eyes
	CHECK(model.paste_block(0, 12, clip));
	CHECK(model.cell_at(0, 12).drawing == "A");
	CHECK(model.cell_at(0, 14).drawing == "A");
	CHECK(model.cell_at(0, 15).is_key && model.cell_at(0, 15).drawing == "B");
	CHECK(model.cell_at(0, 17).drawing == "B");
	// Frame 18 preserves "C" that was held from frame 10!
	CHECK(model.cell_at(0, 18).drawing == "C");

	CHECK(model.cell_at(1, 12).drawing == "Open");
	CHECK(model.cell_at(1, 13).is_key && model.cell_at(1, 13).drawing == "Blink");
	CHECK(model.cell_at(1, 16).is_key && model.cell_at(1, 16).drawing == "Open");

	// Single Ctrl+Z reverts BOTH columns of the paste!
	CHECK(instance->undo());
	CHECK(model.cell_at(0, 12).drawing == "C");
	CHECK(!model.cell_at(0, 15).is_key);
	CHECK(model.cell_at(1, 13).drawing == "Open");
	CHECK(!model.cell_at(1, 13).is_key);

	// 5. Clear exposure key + Undo
	CHECK(model.clear_cell(0, 5));
	CHECK(!model.cell_at(0, 5).is_key);
	CHECK(model.cell_at(0, 5).drawing == "A");
	CHECK(instance->undo());
	CHECK(model.cell_at(0, 5).is_key);
	CHECK(model.cell_at(0, 5).drawing == "B");

	// 6. Drawing Substitutions
	CHECK(model.find_column((*sw_mouth->get_sub_canvas()->begin())) == 0);
	CHECK(model.find_column(*canvas->rbegin()) == -1);
	CHECK(model.find_columns_inside(*canvas->rbegin()) == std::vector<int>(1, 2));
	CHECK(model.swap_drawing(0, 20, "A", true)); // C since frame 10
	CHECK(model.cell_at(0, 20).is_key && model.cell_at(0, 24).drawing == "A" && model.cell_at(0, 19).drawing == "C");
	CHECK(model.swap_drawing(0, 20, "C", true));
	CHECK(model.cell_at(0, 20).is_key && model.cell_at(0, 20).drawing == "C");
	CHECK(model.swap_drawing(0, 20, "C", false));
	CHECK(!model.cell_at(0, 20).is_key && model.cell_at(0, 24).drawing == "C");
	CHECK(model.step_drawing(0, 20, 1, true) == "X");
	CHECK(model.step_drawing(0, 20, 1, true) == "A"); // around the end
	CHECK(model.step_drawing(0, 20, -1, true) == "X");

	CHECK(model.duplicate_drawing(0, 20) == "X_1");
	CHECK(eval_switch_drawing_at(canvas, sw_mouth, model, 20) == "X_1");
	CHECK(instance->undo());
	model.refresh();
	CHECK(model.columns()[0].available_drawings.size() == 4 && model.cell_at(0, 20).drawing == "X");

	CHECK(!model.rename_drawing(0, "C", "A")); // in use
	CHECK(model.rename_drawing(0, "C", "12"));
	CHECK(eval_switch_drawing_at(canvas, sw_mouth, model, 10) == "12");
	CHECK(instance->undo());
	model.refresh();
	CHECK(eval_switch_drawing_at(canvas, sw_mouth, model, 10) == "C");
	CHECK(model.rename_drawing(2, "Glare", "10") && model.rename_drawing(2, "Blink", "9")); // not animated
	CHECK(eval_switch_drawing_at(canvas, sw_villain_eyes, model, 0) == "10");
	CHECK((model.sorted_drawings(2) == std::vector<String>{ "9", "10" }));

	std::cout << "test_app_xsheet: ALL PASSED" << std::endl;
	return 0;
}
