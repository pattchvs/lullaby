/* === L U L L A B Y ======================================================= */
/*!	\file test/app_layerkeys.cpp
**	\brief Tests for synfigapp::LayerKeys (Animation menu: keys, reset, flip, clear).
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

#include <cmath>
#include <iostream>

#include <synfig/canvas.h>
#include <synfig/filesystem_path.h>
#include <synfig/layer.h>
#include <synfig/transformation.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/valuenodes/valuenode_composite.h>

#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/layerkeys.h>
#include <synfigapp/main.h>
#include <synfigapp/nodeviewmodel.h>
#include <synfigapp/selectionmanager.h>
#include <synfigapp/value_desc.h>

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

const float fps = 24.0f;

Time frame(int f) { return Time(f) / fps; }

//! The animated node of a parameter, or of the offset of a converted transformation
ValueNode_Animated::Handle
animated(Layer::Handle layer, const char* param)
{
	auto it = layer->dynamic_param_list().find(param);
	if (it == layer->dynamic_param_list().end())
		return nullptr;
	if (auto composite = ValueNode_Composite::Handle::cast_dynamic(it->second))
		return ValueNode_Animated::Handle::cast_dynamic(composite->get_link("offset"));
	return ValueNode_Animated::Handle::cast_dynamic(it->second);
}

Transformation
transformation_at(Layer::Handle layer, int f)
{
	auto it = layer->dynamic_param_list().find("transformation");
	if (it == layer->dynamic_param_list().end())
		return layer->get_param("transformation").get(Transformation());
	return (*it->second)(frame(f)).get(Transformation());
}

} // END of anonymous namespace

int main(int /*argc*/, const char* argv[])
{
#ifdef _WIN32
	const std::string root_path = synfig::filesystem::Path::absolute_path(std::string(argv[0]) + "/../../");
#else
	const std::string root_path = synfig::filesystem::Path::absolute_path(std::string(argv[0]) + "/../../../");
#endif
	synfigapp::Main main_app(root_path);

	Canvas::Handle canvas = Canvas::create();
	canvas->rend_desc().set_frame_rate(fps);
	canvas->rend_desc().set_time_end(frame(48));

	Layer::Handle group = Layer::create("group");
	group->set_param("canvas", ValueBase(Canvas::create_inline(canvas)));
	Transformation moved;
	moved.offset = Vector(1.0, 0.5);
	group->set_param("transformation", ValueBase(moved));
	canvas->push_back(group);

	Layer::Handle circle = Layer::create("circle");
	canvas->push_back(circle);

	auto instance = Instance::create(canvas, nullptr);
	auto ci = instance->find_canvas_interface(canvas);
	CHECK(ci);
	const LayerKeys::LayerList selection = { group };

	// 1. Add Keyframe: a static transformation becomes animated with a key here
	CHECK(LayerKeys::key_all(ci, selection, frame(10)));
	CHECK(animated(group, "transformation"));
	CHECK(animated(group, "transformation")->waypoint_list().size() == 1);
	// Again on the same frame: nothing to add
	CHECK(!LayerKeys::key_all(ci, selection, frame(10)));
	CHECK(LayerKeys::key_all(ci, selection, frame(20)));
	CHECK(animated(group, "transformation")->waypoint_list().size() == 2);

	// A layer without transformation gets its origin keyed
	CHECK(LayerKeys::key_all(ci, { circle }, frame(5)));
	CHECK(animated(circle, "origin"));

	// 2. Previous / next key of the selection only
	CHECK(LayerKeys::neighbour_key(selection, frame(15), true) == frame(20));
	CHECK(LayerKeys::neighbour_key(selection, frame(15), false) == frame(10));
	CHECK(LayerKeys::neighbour_key(selection, frame(20), true) == frame(20));
	CHECK(LayerKeys::neighbour_key(selection, frame(12), false) == frame(10));
	CHECK(LayerKeys::neighbour_key({ circle }, frame(12), false) == frame(5));

	// 3. Flip in Animation mode: mirrored at 20, untouched at 10
	ci->set_mode(MODE_ANIMATE);
	CHECK(LayerKeys::flip(ci, selection, frame(20), true));
	CHECK(std::fabs(transformation_at(group, 20).scale[0] + 1.0) < 1e-6);
	CHECK(std::fabs(transformation_at(group, 10).scale[0] - 1.0) < 1e-6);
	CHECK(LayerKeys::flip(ci, selection, frame(20), false));
	CHECK(std::fabs(transformation_at(group, 20).scale[1] + 1.0) < 1e-6);
	// Undo is one step per flip
	CHECK(instance->undo());
	CHECK(std::fabs(transformation_at(group, 20).scale[1] - 1.0) < 1e-6);
	CHECK(std::fabs(transformation_at(group, 20).scale[0] + 1.0) < 1e-6);

	// 4. Reset at 20: position, scale back to defaults; frame 10 keeps its offset
	CHECK(LayerKeys::reset(ci, selection, frame(20), LayerKeys::RESET_TRANSFORM));
	CHECK(transformation_at(group, 20).offset.mag() < 1e-6);
	CHECK(std::fabs(transformation_at(group, 20).scale[0] - 1.0) < 1e-6);
	CHECK((transformation_at(group, 10).offset - Vector(1.0, 0.5)).mag() < 1e-6);
	// Nothing left to reset
	CHECK(!LayerKeys::reset(ci, selection, frame(20), LayerKeys::RESET_TRANSFORM));

	// Reset All Except Z leaves z_depth alone, Reset All does not
	group->set_param("z_depth", ValueBase(Real(2.0)));
	CHECK(!LayerKeys::reset(ci, selection, frame(20), LayerKeys::RESET_ALL_EXCEPT_Z));
	CHECK(LayerKeys::reset(ci, selection, frame(20), LayerKeys::RESET_ALL));
	CHECK(std::fabs(ValueDesc(group, "z_depth").get_value(frame(20)).get(Real()) - 0.0) < 1e-6);
	ci->set_mode(MODE_NORMAL);

	// 5. Clear All Values: no animation left, the value at 10 stays
	CHECK(LayerKeys::clear_values(ci, selection, frame(10)));
	CHECK(!animated(group, "transformation"));
	CHECK((transformation_at(group, 0).offset - Vector(1.0, 0.5)).mag() < 1e-6);
	CHECK(instance->undo());
	CHECK(animated(group, "transformation"));

	// 6. Value types: the motion and the keys stay when X and Y are split or joined
	{
		Layer::Handle other = Layer::create("group");
		other->set_param("canvas", ValueBase(Canvas::create_inline(canvas)));
		canvas->push_back(other);
		const LayerKeys::LayerList one = { other };
		const auto scale_node = [&other]() -> ValueNode::Handle {
			auto composite = ValueNode_Composite::Handle::cast_dynamic(other->dynamic_param_list().find("transformation")->second);
			return composite ? ValueNode::Handle(composite->get_link("scale")) : ValueNode::Handle();
		};
		const auto set_scale = [&](int f, const Vector& v) {
			Transformation t = transformation_at(other, f);
			t.scale = v;
			Action::Handle action = Action::create("ValueDescSet");
			action->set_param("canvas", ci->get_canvas());
			action->set_param("canvas_interface", ci);
			action->set_param("time", frame(f));
			action->set_param("value_desc", ValueDesc(other, "transformation"));
			action->set_param("new_value", ValueBase(t));
			return action->is_ready() && instance->perform_action(action);
		};
		const auto scale_at = [&other](int f, Real x, Real y) { return (transformation_at(other, f).scale - Vector(x, y)).mag() < 1e-6; };

		CHECK(!LayerKeys::set_position_type(ci, one, frame(0), LayerKeys::PAIR_LOCKED));
		CHECK(!LayerKeys::set_scale_type(ci, one, frame(0), LayerKeys::PAIR_TOGETHER));
		CHECK(LayerKeys::set_scale_type(ci, one, frame(0), LayerKeys::PAIR_LOCKED));
		CHECK(!LayerKeys::set_scale_type(ci, one, frame(0), LayerKeys::PAIR_LOCKED));
		CHECK(scale_at(0, 1, 1));

		// Locked: whatever axis is pulled, the proportion stays
		ci->set_mode(MODE_ANIMATE);
		CHECK(set_scale(0, Vector(1, 1)));
		CHECK(set_scale(24, Vector(3, 1)));
		CHECK(scale_at(24, 3, 3));
		CHECK(set_scale(24, Vector(3, 2)));
		CHECK(scale_at(24, 2, 2));
		CHECK(scale_at(0, 1, 1));
		const Vector middle = transformation_at(other, 12).scale;

		CHECK(LayerKeys::set_scale_type(ci, one, frame(0), LayerKeys::PAIR_SEPARATE));
		auto split = ValueNode_Composite::Handle::cast_dynamic(scale_node());
		CHECK(split);
		auto y = ValueNode_Animated::Handle::cast_dynamic(split->get_link(1));
		CHECK(y && y->waypoint_list().size() == 2);
		CHECK(scale_at(12, middle[0], middle[1]) && scale_at(24, 2, 2));

		// Only X changes, then both are joined with every key
		CHECK(set_scale(36, Vector(5, 2)));
		CHECK(scale_at(36, 5, 2));
		CHECK(LayerKeys::set_scale_type(ci, one, frame(0), LayerKeys::PAIR_TOGETHER));
		auto joined = ValueNode_Animated::Handle::cast_dynamic(scale_node());
		CHECK(joined && joined->get_type() == type_vector && joined->waypoint_list().size() == 3);
		CHECK(scale_at(0, 1, 1) && scale_at(24, 2, 2) && scale_at(36, 5, 2));

		// Locked where Y is half of X, and mirrored by Flip
		CHECK(set_scale(0, Vector(2, 1)));
		CHECK(LayerKeys::set_scale_type(ci, one, frame(0), LayerKeys::PAIR_LOCKED));
		CHECK(scale_at(0, 2, 1) && scale_at(36, 5, 2.5));
		ci->set_mode(MODE_NORMAL);
		CHECK(LayerKeys::flip(ci, one, frame(0), true));
		CHECK(scale_at(0, -2, 1));
		CHECK(instance->undo());
		CHECK(scale_at(0, 2, 1));

		// Position: split and joined again
		CHECK(LayerKeys::key_all(ci, one, frame(48)));
		CHECK(LayerKeys::set_position_type(ci, one, frame(0), LayerKeys::PAIR_SEPARATE));
		CHECK(LayerKeys::set_position_type(ci, one, frame(0), LayerKeys::PAIR_TOGETHER));
		CHECK(!LayerKeys::set_position_type(ci, one, frame(0), LayerKeys::PAIR_TOGETHER));
	}

	// T8.3 Batch 2: Lock / Unlock / Lock All / Unlock All / Lock All Others, edit guard, Enable/Disable All, Invert Selection, Select All Children
	{
		class LocalSel : public SelectionManager {
		public:
			LayerList sel;
			int get_selected_layer_count() const override { return int(sel.size()); }
			LayerList get_selected_layers() const override { return sel; }
			Layer::Handle get_selected_layer() const override { return sel.empty() ? Layer::Handle() : sel.front(); }
			void set_selected_layers(const LayerList& l) override { sel = l; }
			void set_selected_layer(const Layer::Handle& l) override { sel.clear(); if (l) sel.push_back(l); }
			void clear_selected_layers() override { sel.clear(); }
			ChildrenList get_selected_children() const override { return {}; }
			int get_selected_children_count() const override { return 0; }
			ChildrenList::value_type get_selected_child() const override { return ChildrenList::value_type(); }
			void set_selected_children(const ChildrenList&) override {}
			void set_selected_child(const ChildrenList::value_type&) override {}
			void clear_selected_children() override {}
			LayerParamList get_selected_layer_parameters() const override { return {}; }
			int get_selected_layer_parameter_count() const override { return 0; }
			LayerParam get_selected_layer_parameter() const override { return LayerParam(); }
			void set_selected_layer_parameters(const LayerParamList&) override {}
			void set_selected_layer_param(const LayerParam&) override {}
			void clear_selected_layer_parameters() override {}
		};
		etl::handle<LocalSel> sm(new LocalSel());
		ci->set_selection_manager(sm);

		Layer::Handle other = Layer::create("circle");
		other->set_description("LockTarget");
		canvas->push_back(other);

		// Lock single layer blocks change_value; unlock restores editing!
		CHECK(LayerKeys::set_layers_locked(ci, { other }, true) == 1);
		CHECK(other->is_hit_locked() && LayerKeys::is_effectively_locked(other));
		CHECK(!ci->change_value(ValueDesc(other, "amount"), ValueBase(Real(0.25))));
		CHECK(std::fabs(other->get_param("amount").get(Real()) - 1.0) < 1e-4);

		// Lock All Others keeps `other` unlocked when unlocked, locks all remaining layers
		CHECK(LayerKeys::set_layers_locked(ci, { other }, false) == 1);
		CHECK(!other->is_hit_locked());
		CHECK(ci->change_value(ValueDesc(other, "amount"), ValueBase(Real(0.5))));
		CHECK(std::fabs(other->get_param("amount").get(Real()) - 0.5) < 1e-4);

		CHECK(LayerKeys::set_all_layers_locked(ci, true, { other }) >= 1);
		CHECK(!other->is_hit_locked());
		CHECK(group->is_hit_locked());

		// Unlock All unlocks everything in one undoable step
		CHECK(LayerKeys::set_all_layers_locked(ci, false) >= 1);
		CHECK(!group->is_hit_locked() && !other->is_hit_locked());
		CHECK(instance->undo());
		CHECK(group->is_hit_locked());
		CHECK(LayerKeys::set_all_layers_locked(ci, false) >= 1);

		// Disable All / Enable All in one undo step
		CHECK(LayerKeys::set_all_layers_enabled(ci, false) >= 2);
		CHECK(!group->active() && !other->active());
		CHECK(instance->undo());
		CHECK(group->active() && other->active());

		// Invert Selection
		sm->set_selected_layer(other);
		const LayerKeys::LayerList inv = LayerKeys::invert_layer_selection(ci);
		CHECK(!inv.empty());
		for (const Layer::Handle& l : inv)
			CHECK(l != other);

		// Select All Children on classic group layer
		Canvas::Handle sub = Canvas::create_inline(canvas);
		Layer::Handle child1 = Layer::create("circle");
		Layer::Handle child2 = Layer::create("circle");
		sub->push_back(child1);
		sub->push_back(child2);
		group->set_param("canvas", ValueBase(sub));
		const SelectionManager::LayerList kids = NodeViewModel::find_related({ group }, NodeViewModel::RELATION_ALL_CHILDREN, true);
		CHECK(kids.size() == 2);

		// Batch 3: nudge_xy, nudge_z (normal & maintain_size), skew, rotate, scale + locked guard + single undo
		ci->set_mode(MODE_NORMAL);
		ci->set_time(Time(0.0));
		auto read_xform = [](const Layer::Handle& l) {
			return ValueDesc(l, "transformation").get_value(Time(0.0)).get(Transformation());
		};
		auto read_z = [](const Layer::Handle& l) {
			return ValueDesc(l, "z_depth").get_value(Time(0.0)).get(Real());
		};
		const Vector orig_offset = read_xform(group).offset;
		CHECK(LayerKeys::nudge_xy(ci, { group }, Time(0.0), Vector(0.5, -0.25)));
		const Vector nudged_offset = read_xform(group).offset;
		CHECK(std::fabs(nudged_offset[0] - (orig_offset[0] + 0.5)) < 1e-4);
		CHECK(std::fabs(nudged_offset[1] - (orig_offset[1] - 0.25)) < 1e-4);
		CHECK(instance->undo());
		CHECK(std::fabs(read_xform(group).offset[0] - orig_offset[0]) < 1e-4);

		// Nudge XY on simple circle layer (origin param)
		const Vector circle_orig = ValueDesc(other, "origin").get_value(Time(0.0)).get(Vector());
		CHECK(LayerKeys::nudge_xy(ci, { other }, Time(0.0), Vector(0.25, 0.75)));
		CHECK(std::fabs(ValueDesc(other, "origin").get_value(Time(0.0)).get(Vector())[0] - (circle_orig[0] + 0.25)) < 1e-4);
		CHECK(instance->undo());

		// Nudge Z normal + Maintain Size (reversible scale compensation)
		const Real z0 = read_z(group);
		const Vector s0 = read_xform(group).scale;
		CHECK(LayerKeys::nudge_z(ci, { group }, Time(0.0), 0.5, false));
		CHECK(std::fabs(read_z(group) - (z0 + 0.5)) < 1e-4);
		CHECK(std::fabs(read_xform(group).scale[0] - s0[0]) < 1e-4);
		CHECK(instance->undo());

		CHECK(LayerKeys::nudge_z(ci, { group }, Time(0.0), 1.0, true));
		CHECK(std::fabs(read_z(group) - (z0 + 1.0)) < 1e-4);
		const Vector s_fwd = read_xform(group).scale;
		CHECK(std::fabs(s_fwd[0] - s0[0] * std::exp(0.1)) < 1e-4);
		CHECK(LayerKeys::nudge_z(ci, { group }, Time(0.0), -1.0, true));
		CHECK(std::fabs(read_z(group) - z0) < 1e-4);
		CHECK(std::fabs(read_xform(group).scale[0] - s0[0]) < 1e-4);

		// Skew, Rotate, Scale
		const Real skew0 = Angle::deg(read_xform(group).skew_angle).get();
		CHECK(LayerKeys::skew(ci, { group }, Time(0.0), Angle::deg(15.0)));
		CHECK(std::fabs(Angle::deg(read_xform(group).skew_angle).get() - (skew0 + 15.0)) < 1e-3);
		CHECK(instance->undo());

		const Real rot0 = Angle::deg(read_xform(group).angle).get();
		CHECK(LayerKeys::rotate(ci, { group }, Time(0.0), Angle::deg(30.0)));
		CHECK(std::fabs(Angle::deg(read_xform(group).angle).get() - (rot0 + 30.0)) < 1e-3);
		CHECK(instance->undo());

		CHECK(LayerKeys::scale(ci, { group }, Time(0.0), Vector(2.0, 0.5)));
		const Vector s_scaled = read_xform(group).scale;
		CHECK(std::fabs(s_scaled[0] - s0[0] * 2.0) < 1e-4);
		CHECK(std::fabs(s_scaled[1] - s0[1] * 0.5) < 1e-4);
		CHECK(instance->undo());

		// Locked layer refuses nudge/skew/flip
		CHECK(LayerKeys::set_layers_locked(ci, { group }, true) == 1);
		CHECK(!LayerKeys::nudge_xy(ci, { group }, Time(0.0), Vector(1.0, 0.0)));
		CHECK(!LayerKeys::nudge_z(ci, { group }, Time(0.0), 0.5, false));
		CHECK(!LayerKeys::skew(ci, { group }, Time(0.0), Angle::deg(10.0)));
		CHECK(!LayerKeys::flip(ci, { group }, Time(0.0), true));
		CHECK(LayerKeys::set_layers_locked(ci, { group }, false) == 1);

		// Batch 4: Peg Selection Mode resolution (child inside group resolves to enclosing Peg/Group; root resolves to self)
		CHECK(LayerKeys::resolve_peg_target(child1) == group);
		CHECK(LayerKeys::resolve_peg_target(other) == other);

		// Batch 5: Reposition All Drawings (single + synced), Break Down Extra Views, Paste Behaviour
		Layer::Handle sw1 = Layer::create("switch");
		sw1->set_description("Hand");
		Canvas::Handle sw1_sub = Canvas::create_inline(canvas);
		Layer::Handle d1 = Layer::create("circle");
		d1->set_description("Hand_1");
		d1->set_param("origin", ValueBase(Vector(1.0, 0.0)));
		Layer::Handle d2 = Layer::create("circle");
		d2->set_description("Hand_2");
		d2->set_param("origin", ValueBase(Vector(2.0, 0.0)));
		sw1_sub->push_back(d1);
		sw1_sub->push_back(d2);
		sw1->set_param("canvas", ValueBase(sw1_sub));
		canvas->push_back(sw1);

		Layer::Handle sw2 = Layer::create("switch");
		sw2->set_description("Sleeve");
		Canvas::Handle sw2_sub = Canvas::create_inline(canvas);
		Layer::Handle sd1 = Layer::create("circle");
		sd1->set_description("Sleeve_1");
		sd1->set_param("origin", ValueBase(Vector(0.0, 1.0)));
		sw2_sub->push_back(sd1);
		sw2->set_param("canvas", ValueBase(sw2_sub));
		canvas->push_back(sw2);

		// Reposition all drawings in sw1 only (sw2 stays untouched)
		CHECK(LayerKeys::reposition_all_drawings(ci, { sw1 }, Time(0.0), Vector(0.5, 0.25), 0.0, Vector(1.0, 1.0), false) == 2);
		CHECK(std::fabs(ValueDesc(d1, "origin").get_value(Time(0.0)).get(Vector())[0] - 1.5) < 1e-4);
		CHECK(std::fabs(ValueDesc(d2, "origin").get_value(Time(0.0)).get(Vector())[0] - 2.5) < 1e-4);
		CHECK(std::fabs(ValueDesc(sd1, "origin").get_value(Time(0.0)).get(Vector())[0] - 0.0) < 1e-4);
		CHECK(instance->undo());
		CHECK(std::fabs(ValueDesc(d1, "origin").get_value(Time(0.0)).get(Vector())[0] - 1.0) < 1e-4);

		// Reposition all drawings on synced sibling Switch layers (both sw1 and sw2 move in one undo step)
		CHECK(LayerKeys::reposition_all_drawings(ci, { sw1 }, Time(0.0), Vector(-0.5, 0.0), 0.0, Vector(1.0, 1.0), true) == 3);
		CHECK(std::fabs(ValueDesc(d1, "origin").get_value(Time(0.0)).get(Vector())[0] - 0.5) < 1e-4);
		CHECK(std::fabs(ValueDesc(sd1, "origin").get_value(Time(0.0)).get(Vector())[0] - (-0.5)) < 1e-4);
		CHECK(instance->undo());
		CHECK(std::fabs(ValueDesc(sd1, "origin").get_value(Time(0.0)).get(Vector())[0] - 0.0) < 1e-4);

		// Break down extra views into existing matching Switch layer
		Layer::Handle extra_group = Layer::create("group");
		extra_group->set_description("ExtraViews");
		Canvas::Handle extra_sub = Canvas::create_inline(canvas);
		Layer::Handle extra_hand = Layer::create("circle");
		extra_hand->set_description("Hand_3Q");
		extra_sub->push_back(extra_hand);
		extra_group->set_param("canvas", ValueBase(extra_sub));
		canvas->push_back(extra_group);
		CHECK(LayerKeys::breakdown_extra_views(ci, { extra_group }, { sw1, sw2 }, Time(0.0)) == 1);
		CHECK(sw1_sub->size() == 3);
		CHECK(extra_sub->size() == 0);
		CHECK(instance->undo());
		CHECK(sw1_sub->size() == 2);

		// Paste Behaviour: 0=Normal, 1=Center if Outside, 2=Always Center
		Layer::Handle pasted_in = Layer::create("circle");
		pasted_in->set_param("origin", ValueBase(Vector(0.5, 0.5)));
		pasted_in->set_param("radius", ValueBase(Real(0.2)));
		canvas->push_back(pasted_in);
		// Normal does nothing
		CHECK(!LayerKeys::apply_paste_behaviour(ci, { pasted_in }, Time(0.0), Point(0, 0), Point(-2, -2), Point(2, 2), 0));
		// Center-if-outside leaves in-view layer untouched
		CHECK(!LayerKeys::apply_paste_behaviour(ci, { pasted_in }, Time(0.0), Point(0, 0), Point(-2, -2), Point(2, 2), 1));
		// Always-center moves in-view layer to (0, 0)
		CHECK(LayerKeys::apply_paste_behaviour(ci, { pasted_in }, Time(0.0), Point(0, 0), Point(-2, -2), Point(2, 2), 2));
		CHECK(std::fabs(ValueDesc(pasted_in, "origin").get_value(Time(0.0)).get(Vector())[0]) < 1e-3);
		// Center-if-outside moves far-away layer to viewport center (3, 1)
		pasted_in->set_param("origin", ValueBase(Vector(50.0, 50.0)));
		CHECK(LayerKeys::apply_paste_behaviour(ci, { pasted_in }, Time(0.0), Point(3.0, 1.0), Point(1.0, -1.0), Point(5.0, 3.0), 1));
		CHECK(std::fabs(ValueDesc(pasted_in, "origin").get_value(Time(0.0)).get(Vector())[0] - 3.0) < 1e-3);
		CHECK(std::fabs(ValueDesc(pasted_in, "origin").get_value(Time(0.0)).get(Vector())[1] - 1.0) < 1e-3);
	}

	std::cout << "test_app_layerkeys: all checks passed" << std::endl;
	return 0;
}
