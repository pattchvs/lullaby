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

	// 7. Cell commands. A column is written as a row of one-letter drawings, with a capital letter at each key.
	{
		Canvas::Handle cells = Canvas::create();
		cells->rend_desc().set_frame_rate(24.0f);
		cells->rend_desc().set_time_start(Time(0.0));
		cells->rend_desc().set_time_end(Time(11.0/24.0)); // frames 0..11
		const std::vector<String> names = { "A", "B", "C", "1", "2", "10" };
		etl::handle<Layer_Switch> one = make_switch(cells, "One", names, "A"), two = make_switch(cells, "Two", names, "A");
		cells->push_back(wrap_in_group(cells, "One-P", one));
		cells->push_back(two);
		auto cells_instance = Instance::create(cells, nullptr);
		XsheetModel m(cells_instance->find_canvas_interface(cells));
		CHECK(m.column_count() == 2);

		auto text = [&](int column) {
			String row;
			for (const XsheetCell& cell : m.read_cells(column)) {
				const char c = cell.drawing.empty() ? '_' : cell.drawing[0];
				row += cell.is_key ? (c == '_' ? '-' : c) : char(std::tolower(c));
			}
			return row;
		};
		auto block = [](int first, int last, std::vector<int> columns = { 0 }) {
			XsheetBlock b;
			b.columns = columns;
			b.frame0 = first;
			b.frame1 = last;
			return b;
		};
		// Each command starts from AaBbbCcccccc, changes it in one undo step and gives `expected`.
		CHECK(m.set_cell(0, 2, "B") && m.set_cell(0, 5, "C"));
		const String start = "AaBbbCcccccc";
		CHECK(text(0) == start);
		auto check = [&](bool result, const String& expected) {
			const String got = text(0);
			const bool undone = !result || cells_instance->undo();
			m.refresh();
			if (!result || got != expected || !undone || text(0) != start) {
				std::cerr << "expected " << expected << ", got " << got << ", after undo " << text(0) << std::endl;
				return false;
			}
			return true;
		};
		CHECK(check(m.insert_blank(block(3, 4)), "AaB-_BbCcccc"));
		CHECK(check(m.clear_and_pull(block(1, 3)), "ABCccccccccc"));
		CHECK(check(m.clear_exposures(block(3, 3)), "Aa-__Ccccccc"));
		CHECK(check(m.change_exposure(block(0, 2), 1), "AaaBbbbCcccc"));
		CHECK(check(m.change_exposure(block(3, 3), -1), "AaBbCccccccc"));
		CHECK(check(m.set_exposure(block(0, 4), 1), "ABCccccccccc"));
		CHECK(check(m.extend_exposure(block(0, 0), 3, false), "AaaaBCcccccc"));
		CHECK(check(m.extend_exposure(block(0, 0), 3, true), "AaaaBbbCcccc"));
		CHECK(check(m.add_keys(block(8, 8)), "AaBbbCccCccc"));
		CHECK(!m.remove_keys(block(0, 11)));
		CHECK(check(m.step_block(block(3, 3), 1), "AaBCcCcccccc"));
		CHECK(check(m.step_block(block(2, 3), 1), "AaCcBCcccccc"));

		XsheetFill options;
		options.key_after = true;
		CHECK(check(m.fill(block(6, 7), "C", options), "AaBbbCCcCccc"));
		options.insert = true;
		CHECK(check(m.fill(block(1, 2), "B", options), "ABbABbbCcccc"));

		XsheetSequence sequence;
		sequence.hold = 2;
		CHECK(check(m.fill_sequence(block(0, 3), sequence), "1122BCcccccc"));
		sequence.start = "A";
		sequence.hold = 1;
		sequence.cycle = 2;
		CHECK(check(m.fill_sequence(block(0, 4), sequence), "ABABACcccccc"));
		sequence.start = "C";
		sequence.cycle = 0;
		sequence.increment = -1;
		CHECK(check(m.fill_sequence(block(0, 2), sequence), "CBABbCcccccc"));
		sequence.start = "7";
		sequence.increment = 1;
		sequence.padding = 2;
		sequence.create_missing = true;
		CHECK(m.fill_sequence(block(0, 1), sequence));
		CHECK(m.cell_at(0, 1).drawing == "08" && m.columns()[0].available_drawings.size() == 8);
		CHECK(cells_instance->undo());
		m.refresh();
		CHECK(text(0) == start && m.columns()[0].available_drawings.size() == 6);

		CHECK(m.fill_random(block(0, 11), "A", "C", XsheetFill()));
		for (int frame = 1; frame < 12; ++frame) {
			const String drawing = m.cell_at(0, frame).drawing;
			CHECK((drawing == "A" || drawing == "B" || drawing == "C") && drawing != m.cell_at(0, frame - 1).drawing);
		}
		CHECK(cells_instance->undo());
		m.refresh();

		// Drag cells
		CHECK(check(m.move_cells(block(2, 3), { 0 }, 7, false, false), "Aa-_BCcBbCcc"));
		CHECK(check(m.move_cells(block(2, 3), { 0 }, 7, false, true), "AaBbbCcBbCcc"));
		CHECK(check(m.move_cells(block(2, 4), { 0 }, 0, true, false), "BbbAaCcccccc"));
		CHECK(check(m.move_cells(block(2, 4), { 1 }, 4, true, false), "AaCccccccccc"));
		CHECK(m.move_cells(block(2, 4), { 1 }, 4, true, true) && text(1) == "AaaaBbbAaaaa");
		CHECK(cells_instance->undo());
		m.refresh();

		// Cells pushed after the end of the scene are kept.
		CHECK(m.insert_blank(block(0, 9)) && m.last_frame() == 15 && m.cell_at(0, 15).drawing == "C");
		CHECK(m.clear_and_pull(block(0, 9)) && m.last_frame() == 11 && text(0) == start);
		CHECK(cells_instance->undo() && cells_instance->undo());
		m.refresh();

		CHECK(m.find_exposure(0, 3, 1) == 5 && m.find_exposure(0, 3, -1) == 2 && m.find_exposure(0, 2, -1) == 0);
		CHECK(m.find_exposure(0, 6, 1) == -1 && m.find_exposure(0, 0, -1) == -1);

		// Blank cells, and a drawing created after them
		CHECK(m.set_cell(0, 3, "-") && text(0) == "AaB-_Ccccccc");
		CHECK(m.fill_empty(block(0, 11)) && text(0) == start && cells_instance->undo());
		m.refresh();
		XsheetModel::extend_previous_drawing = true;
		CHECK(!m.add_drawing(0, 4).empty() && text(0) == "AaBb1Ccccccc" && cells_instance->undo());
		XsheetModel::extend_previous_drawing = false;
		m.refresh();
		CHECK(cells_instance->undo());
		m.refresh();
		CHECK(text(0) == start);

		// Drawings
		CHECK(m.delete_drawings(block(2, 2)) && text(0) == "Aa-__Ccccccc" && m.columns()[0].available_drawings.size() == 5);
		CHECK(cells_instance->undo());
		m.refresh();
		CHECK(text(0) == start && m.columns()[0].available_drawings.size() == 6);
		CHECK(m.prefix_drawings(block(0, 3), "x_") && m.cell_at(0, 0).drawing == "x_A" && m.cell_at(0, 2).drawing == "x_B" && m.cell_at(0, 5).drawing == "C");
		CHECK(cells_instance->undo());
		m.refresh();
		CHECK(!m.rename_drawings_by_frame(block(2, 10)) || m.cell_at(0, 2).drawing == "2");
		m.refresh();
		CHECK(text(0) == start); // there is another drawing 2
		CHECK(m.rename_drawings_by_frame(block(3, 11)) && m.cell_at(0, 2).drawing == "3" && m.cell_at(0, 5).drawing == "5");
		CHECK(cells_instance->undo());
		m.refresh();
		CHECK(m.duplicate_drawings(block(2, 5), true) && m.cell_at(0, 2).drawing == "B_1" && m.cell_at(0, 5).drawing == "C_1");
		CHECK(one->dynamic_param_list().count("transformation") && Layer::Handle(one->get_parent_paste_canvas_layer())->dynamic_param_list().count("transformation"));
		CHECK(cells_instance->undo());
		m.refresh();
		CHECK(text(0) == start && !one->dynamic_param_list().count("transformation"));
	}

	std::cout << "test_app_xsheet: ALL PASSED" << std::endl;
	return 0;
}
