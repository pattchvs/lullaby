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

#include <cstdio>
#include <functional>
#include <iostream>
#include <vector>

#include <synfig/canvas.h>
#include <synfig/filesystemnative.h>
#include <synfig/layer.h>
#include <synfig/layers/layer_switch.h>
#include <synfig/loadcanvas.h>
#include <synfig/savecanvas.h>
#include <synfig/valuenodes/valuenode_animated.h>

#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>
#include <synfigapp/nodeviewmodel.h>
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

	// 8. Columns
	{
		Canvas::Handle scene = Canvas::create();
		scene->set_id("XsheetColumns");
		scene->rend_desc().set_frame_rate(24.0f);
		scene->rend_desc().set_time_start(Time(0));
		scene->rend_desc().set_time_end(Time(11.0/24.0));
		scene->push_back(make_switch(scene, "Front", { "1", "2", "3" }, "1"));
		scene->push_back(make_switch(scene, "Back", { "1", "2" }, "2"));
		auto columns_instance = Instance::create(scene, FileSystemNative::instance());
		auto columns_ci = columns_instance->find_canvas_interface(scene);
		XsheetModel m(columns_ci);
		auto undo = [&]() { const bool ok = columns_instance->undo(); m.refresh(); return ok; };
		auto same = [](const XsheetModel& x) {
			for (int frame = 0; frame <= x.last_frame(); ++frame)
				if (x.cell_at(0, frame).drawing != x.cell_at(1, frame).drawing)
					return false;
			return true;
		};
		CHECK(m.set_cell(0, 4, "3") && m.synced_columns(0).empty() && !same(m));

		// Sync: the timing of the parent, and the drawing that was missing
		CHECK(m.sync_column(1, 0) && same(m) && m.synced_columns(0) == std::vector<int>(1, 1) && m.columns()[1].available_drawings.size() == 3);
		CHECK(!m.sync_column(1, 0) && !m.sync_column(0, 1) && !m.sync_column(0, 0));
		CHECK(undo() && m.synced_columns(0).empty() && m.cell_at(1, 0).drawing == "2" && m.columns()[1].available_drawings.size() == 2);
		CHECK(m.sync_column(1, 0));
		CHECK(m.set_cell(1, 8, "2") && m.cell_at(0, 8).drawing == "2" && same(m));

		// A command over both columns runs once.
		XsheetBlock both;
		both.columns = { 0, 1 };
		both.frame0 = both.frame1 = 0;
		CHECK(m.step_block(both, 1) && m.cell_at(0, 0).drawing == "2" && undo());
		CHECK(m.change_exposure(both, 1) && m.cell_at(0, 4).drawing == "1" && m.cell_at(0, 5).drawing == "3" && undo());
		CHECK(m.prefix_drawings(both, "x") && m.cell_at(0, 0).drawing == "x1" && m.sorted_drawings(1) == m.sorted_drawings(0) && undo());
		CHECK(m.duplicate_drawings(both, false) && m.cell_at(1, 0).drawing == "1_1" && m.columns()[0].available_drawings.size() == 4 && m.columns()[1].available_drawings.size() == 4 && undo());
		CHECK(m.delete_drawings(both) && m.cell_at(1, 0).drawing.empty() && m.columns()[0].available_drawings.size() == 2 && m.columns()[1].available_drawings.size() == 2 && undo());
		CHECK(m.add_drawing(0, 10) == "4" && m.columns()[1].available_drawings.size() == 4 && undo());
		CHECK(m.columns()[0].available_drawings.size() == 3 && m.columns()[1].available_drawings.size() == 3);

		// The file keeps the link.
		{
			const String file = "xsheet_synced.sif";
			const FileSystem::Identifier identifier = FileSystemNative::instance()->get_identifier(file);
			String errors, warnings;
			CHECK(save_canvas(identifier, scene, false));
			const Canvas::Handle loaded = open_canvas_as(identifier, file, errors, warnings);
			std::remove(file.c_str());
			CHECK(loaded && errors.empty());
			auto loaded_instance = Instance::create(loaded, FileSystemNative::instance());
			XsheetModel other(loaded_instance->find_canvas_interface(loaded));
			CHECK(other.synced_columns(0).size() == 1 && other.set_cell(0, 10, "1") && other.cell_at(1, 10).drawing == "1");
		}

		CHECK(m.unsync_columns({ 1 }) && same(m) && m.synced_columns(0).empty() && !m.unsync_columns({ 1 }));
		CHECK(m.set_cell(1, 0, "3") && m.cell_at(0, 0).drawing == "1" && undo());
		CHECK(undo() && m.synced_columns(0).size() == 1);

		// Add, rename and delete, without a Node Graph
		CHECK(!m.columns()[0].in_graph && m.set_column_color({ 0 }, "#112233") && m.columns()[0].color == "#112233");
		// The color and the hidden columns follow the name.
		m.set_hidden({ "Front" });
		CHECK(m.rename_column(0, "Face") && m.columns()[0].color == "#112233" && m.get_hidden() == std::set<String>{ "Face" });
		CHECK(undo() && m.columns()[0].name == "Front" && m.columns()[0].color == "#112233" && m.get_hidden() == std::set<String>{ "Front" });
		CHECK(undo() && m.get_hidden().empty());
		CHECK(undo() && m.columns()[0].color.empty());
		CHECK(m.add_column("Hat", 0, false, false) && m.column_count() == 3);
		int hat = 0;
		while (m.columns()[hat].name != "Hat")
			CHECK(++hat < 3);
		CHECK(m.cell_at(hat, 0).drawing == "1" && m.cell_at(hat, 1).drawing.empty());
		CHECK(m.rename_column(hat, "Cap") && m.columns()[hat].name == "Cap" && undo());
		CHECK(undo() && m.column_count() == 2);
		CHECK(m.add_column("Collar", 1, true, true) && m.column_count() == 3 && m.synced_columns(0).size() == 2);
		CHECK(undo() && m.column_count() == 2);
		CHECK(m.remove_columns({ 0, 1 }) && m.column_count() == 0 && undo() && m.column_count() == 2 && m.synced_columns(0).size() == 1);

		// With a Node Graph
		NodeViewModel nodes(columns_ci);
		CHECK(nodes.create_node_graph_layer());
		m.refresh();
		const Layer::Handle arm = m.add_column("Arm", -1, true, false);
		CHECK(arm && m.column_count() == 3);
		int index = 0;
		while (m.columns()[index].layer != arm)
			CHECK(++index < 3);
		CHECK(m.columns()[index].in_graph && m.columns()[index].color.empty());
		CHECK(m.set_column_color({ index }, "#112233") && m.columns()[index].color == "#112233" && undo() && m.columns()[index].color.empty());
		CHECK(m.add_column("Hand", index, true, true) && m.column_count() == 4 && undo() && m.column_count() == 3);
		CHECK(m.remove_columns({ index }) && m.column_count() == 2 && undo() && m.column_count() == 3);
		nodes.reload();
		CHECK(nodes.nodes_using_layers({ arm }).size() == 1);
	}

	// 9. Annotations, sounds and functions
	{
		Canvas::Handle scene = Canvas::create();
		scene->set_id("XsheetTypes");
		scene->rend_desc().set_frame_rate(24.0f);
		scene->rend_desc().set_time_start(Time(0));
		scene->rend_desc().set_time_end(Time(11.0/24.0));
		const Layer::Handle face = make_switch(scene, "Face", { "1", "2" }, "1");
		scene->push_back(face);
		Layer::Handle voice = Layer::create("sound");
		voice->set_description("voice");
		scene->push_back(voice);
		ValueNode_Animated::Handle amount = ValueNode_Animated::create(type_real);
		amount->new_waypoint(Time(0), ValueBase(Real(0.0)));
		amount->new_waypoint(Time(10.0/24.0), ValueBase(Real(1.0)));
		face->connect_dynamic_param("amount", ValueNode::LooseHandle(amount));
		auto types_instance = Instance::create(scene, FileSystemNative::instance());
		XsheetModel m(types_instance->find_canvas_interface(scene));
		auto undo = [&]() { const bool ok = types_instance->undo(); m.refresh(); return ok; };
		CHECK(m.column_count() == 1);
		m.set_extra_columns(true);
		m.set_function_layers({ face });
		m.refresh();
		CHECK(m.column_count() == 3 && m.columns()[1].kind == XsheetColumn::SOUND && m.columns()[2].kind == XsheetColumn::FUNCTION);

		const String text = "olha\tpara \\ c\xC3\xA1\n\"<&>\"";
		CHECK(m.add_note_column("Acting") && m.column_count() == 4 && m.columns()[1].kind == XsheetColumn::ANNOTATION);
		CHECK(m.set_cell(1, 5, text) && m.cell_at(1, 5).drawing == text && m.cell_at(1, 6).drawing.empty());
		CHECK(m.clear_cell(1, 5) && m.cell_at(1, 5).drawing.empty() && undo() && m.cell_at(1, 5).drawing == text);
		CHECK(m.rename_column(1, "Notes") && m.columns()[1].name == "Notes");

		CHECK(m.cell_at(3, 0).drawing == "0" && m.cell_at(3, 0).is_key && !m.cell_at(3, 5).is_key);
		CHECK(m.set_cell(3, 5, "0,25") && m.cell_at(3, 5).drawing == "0.25" && m.cell_at(3, 5).is_key && !m.set_cell(3, 5, "x"));
		CHECK(m.clear_cell(3, 5) && !m.cell_at(3, 5).is_key);

		// Commands for drawings leave the other columns alone.
		XsheetBlock all;
		all.columns = { 0, 1, 2, 3 };
		all.frame0 = 2;
		all.frame1 = 4;
		CHECK(m.fill(all, "2", XsheetFill()) && m.cell_at(0, 3).drawing == "2" && m.cell_at(1, 5).drawing == text && !m.cell_at(3, 2).is_key);
		CHECK(m.insert_blank(all) && m.cell_at(1, 5).drawing == text);
		CHECK(!m.sync_column(1, 0) && !m.sync_column(0, 2) && !m.move_cells(all, { 0, 1, 2, 3 }, 6, false, false));

		// The file keeps the annotations.
		{
			const String file = "xsheet_notes.sif";
			const FileSystem::Identifier identifier = FileSystemNative::instance()->get_identifier(file);
			String errors, warnings;
			CHECK(save_canvas(identifier, scene, false));
			const Canvas::Handle loaded = open_canvas_as(identifier, file, errors, warnings);
			std::remove(file.c_str());
			CHECK(loaded && errors.empty());
			auto loaded_instance = Instance::create(loaded, FileSystemNative::instance());
			XsheetModel other(loaded_instance->find_canvas_interface(loaded));
			other.set_extra_columns(true);
			other.refresh();
			CHECK(other.columns()[1].name == "Notes" && other.cell_at(1, 5).drawing == text);
		}

		CHECK(m.remove_columns({ 1, 2 }) && m.column_count() == 2 && undo() && m.column_count() == 4 && m.cell_at(1, 5).drawing == text);
		CHECK(m.add_bitmap_column("Paint") && m.columns()[0].kind == XsheetColumn::BITMAP && undo());

		// A new column in front of another, and not of everything
		CHECK(m.add_column("Hat", 0, true, false) && m.columns()[0].name == "Hat" && m.add_column("Ear", 1, true, false, true));
		CHECK(m.columns()[0].name == "Hat" && m.columns()[1].name == "Ear" && m.columns()[2].name == "Face");
	}

	// 10. Clones: the same drawings with another timing
	{
		Canvas::Handle scene = Canvas::create();
		scene->set_id("XsheetClones");
		scene->rend_desc().set_frame_rate(24.0f);
		scene->rend_desc().set_time_start(Time(0));
		scene->rend_desc().set_time_end(Time(11.0/24.0));
		scene->push_back(wrap_in_group(scene, "Arm/1", make_switch(scene, "Hand", { "1", "2", "3" }, "1")));
		scene->push_back(wrap_in_group(scene, "Arm/1", make_switch(scene, "Hand", { "a", "b" }, "a")));
		auto clones_instance = Instance::create(scene, FileSystemNative::instance());
		auto clones_ci = clones_instance->find_canvas_interface(scene);
		XsheetModel m(clones_ci);
		auto undo = [&]() { const bool ok = clones_instance->undo(); m.refresh(); return ok; };
		auto redo = [&]() { const bool ok = clones_instance->redo(); m.refresh(); return ok; };
		auto drawings = [](const XsheetModel& x, int column) {
			return etl::handle<Layer_Switch>::cast_dynamic(x.columns()[column].layer)->get_sub_canvas();
		};
		auto reopen = [&](std::function<bool(XsheetModel&)> check) {
			const String file = "xsheet_clones.sif";
			const FileSystem::Identifier identifier = FileSystemNative::instance()->get_identifier(file);
			String errors, warnings;
			if (!save_canvas(identifier, scene, false))
				return false;
			const Canvas::Handle loaded = open_canvas_as(identifier, file, errors, warnings);
			std::remove(file.c_str());
			if (!loaded || !errors.empty())
				return false;
			auto loaded_instance = Instance::create(loaded, FileSystemNative::instance());
			XsheetModel other(loaded_instance->find_canvas_interface(loaded));
			return check(other);
		};
		auto remove = [&](const Layer::Handle& layer) {
			Action::Handle action = Action::create("LayerRemove");
			action->set_param("canvas", Canvas::Handle(layer->get_canvas()));
			action->set_param("canvas_interface", etl::loose_handle<CanvasInterface>(clones_ci));
			action->set_param("layer", layer);
			const bool ok = action->is_ready() && clones_instance->perform_action(action);
			m.refresh();
			return ok;
		};

		// The second "Hand" has the same path as the first.
		CHECK(m.column_count() == 2 && m.set_cell(1, 4, "b"));
		const Layer::Handle original = m.columns()[1].layer;
		const Layer::Handle clone = m.clone_column(1, "Copy", false);
		CHECK(clone && m.column_count() == 3 && m.columns()[1].layer == clone && m.columns()[2].layer == original);
		CHECK(drawings(m, 1) == drawings(m, 2) && m.cell_at(1, 4).drawing == "b" && m.synced_columns(1).empty());
		CHECK(Layer::Handle((*drawings(m, 1)->begin())->get_parent_paste_canvas_layer()) == original);
		CHECK(m.set_cell(1, 4, "a") && m.set_cell(1, 6, "b") && m.cell_at(2, 4).drawing == "b" && m.cell_at(2, 6).drawing == "b");
		CHECK(reopen([&](XsheetModel& x) {
			return x.column_count() == 3 && drawings(x, 1) == drawings(x, 2) && x.columns()[1].available_drawings.size() == 2
				&& x.cell_at(1, 4).drawing == "a" && x.cell_at(2, 4).drawing == "b" && x.cell_at(1, 6).drawing == "b";
		}));

		// Changes in the drawings reach both columns once.
		CHECK(m.rename_drawing(2, "b", "c") && m.cell_at(1, 6).drawing == "c" && m.cell_at(2, 4).drawing == "c" && drawings(m, 1)->size() == 2);
		CHECK(undo() && m.cell_at(1, 6).drawing == "b" && m.cell_at(2, 4).drawing == "b");
		CHECK(!m.add_drawing(1, 8).empty() && drawings(m, 2)->size() == 3 && m.cell_at(2, 8).drawing == "b" && undo());
		CHECK(!m.duplicate_drawing(1, 6).empty() && drawings(m, 2)->size() == 3 && undo() && drawings(m, 2)->size() == 2);
		XsheetBlock cell;
		cell.columns = { 1 };
		cell.frame0 = cell.frame1 = 6;
		CHECK(m.delete_drawings(cell) && drawings(m, 2)->size() == 1 && m.cell_at(2, 5).drawing.empty() && undo() && drawings(m, 2)->size() == 2);

		// The drawings stay when the original goes, alone or with its group.
		const Canvas::Handle shared = drawings(m, 2);
		CHECK(remove(original) && m.column_count() == 2 && m.columns()[1].available_drawings.size() == 2);
		CHECK(!Layer_PasteCanvas::Handle::cast_dynamic(clone)->is_sub_canvas_shared() && Canvas::Handle(shared->parent()) == Canvas::Handle(clone->get_canvas()));
		CHECK(Layer::Handle((*shared->begin())->get_parent_paste_canvas_layer()) == clone);
		CHECK(reopen([&](XsheetModel& x) {
			return x.column_count() == 2 && x.columns()[1].available_drawings.size() == 2 && x.cell_at(1, 6).drawing == "b";
		}));
		const Layer::Handle second = m.clone_column(1, "Copy of copy", true);
		CHECK(second && m.synced_columns(1).size() == 1 && m.cloned_columns(1).size() == 1);
		CHECK(reopen([&](XsheetModel& x) { return x.column_count() == 3 && drawings(x, 1) == drawings(x, 2) && x.synced_columns(1).size() == 1; }));
		CHECK(!m.add_drawing(1, 8).empty() && shared->size() == 3 && undo() && undo() && m.column_count() == 2);
		CHECK(undo() && m.column_count() == 3 && Layer::Handle((*shared->begin())->get_parent_paste_canvas_layer()) == original);
		CHECK(redo() && undo() && Layer_PasteCanvas::Handle::cast_dynamic(clone)->is_sub_canvas_shared());

		const Layer::Handle blank = m.clone_column(0, "", false, true);
		CHECK(blank && m.cell_at(0, 0).drawing.empty() && m.cell_at(0, 9).drawing.empty() && m.cell_at(1, 0).drawing == "1" && undo());

		// Inside its own drawings a clone shows nothing. Outside again, it comes back.
		const Canvas::Handle own = Layer_PasteCanvas::Handle::cast_dynamic(*shared->begin())
			? Layer_PasteCanvas::Handle::cast_dynamic(*shared->begin())->get_sub_canvas() : shared;
		Action::Handle move = Action::create("LayerMove");
		move->set_param("canvas", scene);
		move->set_param("canvas_interface", etl::loose_handle<CanvasInterface>(clones_ci));
		move->set_param("layer", clone);
		move->set_param("new_index", 0);
		move->set_param("dest_canvas", own ? own : shared);
		CHECK(move->is_ready() && clones_instance->perform_action(move));
		CHECK(!Layer_PasteCanvas::Handle::cast_dynamic(clone)->get_sub_canvas());
		scene->set_time(Time(3.0/24.0));
		CHECK(undo() && Layer_PasteCanvas::Handle::cast_dynamic(clone)->get_sub_canvas() == shared);
	}

	// 11. Timeline: ends of exposures, and drawings that are not used
	{
		Canvas::Handle scene = Canvas::create();
		scene->set_id("XsheetTimeline");
		scene->rend_desc().set_frame_rate(24.0f);
		scene->rend_desc().set_time_start(Time(0));
		scene->rend_desc().set_time_end(Time(11.0/24.0));
		scene->push_back(make_switch(scene, "Face", { "1", "2", "3", "4", "5" }, "1"));
		auto timeline_instance = Instance::create(scene, FileSystemNative::instance());
		XsheetModel m(timeline_instance->find_canvas_interface(scene));
		auto undo = [&]() { const bool ok = timeline_instance->undo(); m.refresh(); return ok; };
		auto text = [&]() {
			String all;
			for (const XsheetCell& cell : m.read_cells(0))
				all += cell.drawing;
			return all;
		};
		CHECK(m.set_cell(0, 3, "2") && m.set_cell(0, 6, "3") && text() == "111222333333");
		// The same drawing again is not an undo step.
		CHECK(m.set_cell(0, 6, "3") && undo() && text() == "111222222222" && m.set_cell(0, 6, "3"));
		CHECK(m.move_exposure_end(0, 1, 4, true) && text() == "111112223333" && undo());
		CHECK(m.move_exposure_end(0, 1, 0, true) && text() == "122233333333" && undo());
		CHECK(m.move_exposure_end(0, 1, 4, false) && text() == "111112333333" && undo());
		CHECK(m.move_exposure_end(0, 1, 7, false) && text() == "111111113333" && undo());
		CHECK(m.move_exposure_end(0, 1, 0, false) && text() == "122222333333" && undo());
		CHECK(m.move_exposure_end(0, 4, 11, false) && text() == "111222222222" && undo() && text() == "111222333333");
		CHECK(!m.move_exposure_end(0, 8, 9, true) && !m.move_exposure_end(0, 1, 2, false));

		CHECK(m.find_unused_drawings().size() == 2);
		CHECK(m.clone_column(0, "Copy", false) && m.set_cell(0, 2, "5") && m.find_unused_drawings().size() == 1 && m.find_unused_drawings()[0].second == "4");
		CHECK(m.delete_unused_drawings(m.find_unused_drawings()) && m.columns()[1].available_drawings.size() == 4 && m.find_unused_drawings().empty());
		CHECK(undo() && m.columns()[1].available_drawings.size() == 5);
		CHECK(!m.delete_unused_drawings({ XsheetModel::Drawing(m.columns()[0].layer, "1") }));
	}

	std::cout << "test_app_xsheet: ALL PASSED" << std::endl;
	return 0;
}
