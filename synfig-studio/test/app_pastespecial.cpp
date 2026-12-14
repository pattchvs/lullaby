/* === L U L L A B Y ======================================================= */
/*!	\file test/app_pastespecial.cpp
**	\brief Headless tests for T7.6 Paste Special, Cycles, Loop-Transformation & Node View Paste Special.
*/
/* ========================================================================= */

#include <cmath>
#include <iostream>
#include <memory>

#include <synfig/angle.h>
#include <synfig/canvas.h>
#include <synfig/context.h>
#include <synfig/filesystemnative.h>
#include <synfig/layers/layer_pastecanvas.h>
#include <synfig/layers/layer_switch.h>
#include <synfig/main.h>
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/software/surfacesw.h>
#include <synfig/surface.h>
#include <synfig/transformation.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/valuenodes/valuenode_composite.h>

#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/layerkeys.h>
#include <synfigapp/main.h>
#include <synfigapp/nodeviewmodel.h>
#include <synfigapp/pastespecial.h>
#include <synfigapp/selectionmanager.h>
#include <synfigapp/xsheetmodel.h>

using namespace synfig;
using namespace synfigapp;

#define CHECK(cond) do { \
	if (!(cond)) { \
		std::cerr << "FAIL at line " << __LINE__ << ": " << #cond << std::endl; \
		return 1; \
	} \
} while (0)

class StubSelectionManager : public SelectionManager
{
	LayerList layers_;
	ChildrenList children_;
	LayerParamList params_;
public:
	int get_selected_layer_count() const override { return int(layers_.size()); }
	LayerList get_selected_layers() const override { return layers_; }
	Layer::Handle get_selected_layer() const override { return layers_.empty() ? Layer::Handle() : layers_.front(); }
	void set_selected_layer(const Layer::Handle& l) override { layers_.clear(); if (l) layers_.push_back(l); }
	void set_selected_layers(const LayerList& l) override { layers_ = l; }
	void clear_selected_layers() override { layers_.clear(); }

	int get_selected_children_count() const override { return int(children_.size()); }
	ChildrenList get_selected_children() const override { return children_; }
	ChildrenList::value_type get_selected_child() const override { return children_.empty() ? ChildrenList::value_type() : children_.front(); }
	void set_selected_child(const ChildrenList::value_type& c) override { children_.clear(); children_.push_back(c); }
	void set_selected_children(const ChildrenList& c) override { children_ = c; }
	void clear_selected_children() override { children_.clear(); }

	int get_selected_layer_parameter_count() const override { return int(params_.size()); }
	LayerParamList get_selected_layer_parameters() const override { return params_; }
	LayerParam get_selected_layer_parameter() const override { return params_.empty() ? LayerParam() : params_.front(); }
	void set_selected_layer_param(const LayerParam& p) override { params_.clear(); params_.push_back(p); }
	void set_selected_layer_parameters(const LayerParamList& p) override { params_ = p; }
	void clear_selected_layer_parameters() override { params_.clear(); }
};

static Color render_pixel_at(const Canvas::Handle& canvas, const Time& t, const Point& p)
{
	const int w = 160, h = 90;
	canvas->set_time(t);
	canvas->load_resources(t);
	rendering::Task::Handle task = canvas->build_rendering_task(ContextParams());
	if (!task)
		return Color();
	rendering::SurfaceResource::Handle surface(new rendering::SurfaceResource());
	surface->create(w, h);
	task->target_surface = surface;
	task->target_rect = RectInt(0, 0, w, h);
	task->source_rect = Rect(-4.0, -2.25, 4.0, 2.25);
	rendering::Renderer::get_renderer("software")->run(rendering::Task::List(1, task));
	std::vector<Color> pixels(size_t(w) * h);
	rendering::SurfaceResource::LockReadBase lock(surface);
	if (lock.convert(rendering::Surface::Token::Handle(), false, true))
		lock.get_surface()->get_pixels(&pixels[0]);
	const int ix = std::max(0, std::min(w - 1, int(std::llround((p[0] + 4.0) / 8.0 * (w - 1)))));
	const int iy = std::max(0, std::min(h - 1, int(std::llround((p[1] + 2.25) / 4.5 * (h - 1)))));
	return pixels[size_t(iy) * w + ix];
}

int main(int argc, char** argv)
{
#ifdef _WIN32
	const std::string rootpath = synfig::filesystem::Path::absolute_path(std::string(argc > 0 ? argv[0] : "") + "/../../");
#else
	const std::string rootpath = synfig::filesystem::Path::absolute_path(std::string(argc > 0 ? argv[0] : "") + "/../../../");
#endif
	synfigapp::Main app_main(rootpath);

	Canvas::Handle canvas = Canvas::create();
	RendDesc desc;
	desc.set_w(160);
	desc.set_h(90);
	desc.set_tl(Point(-4.0, 2.25));
	desc.set_br(Point(4.0, -2.25));
	desc.set_frame_rate(24.0f);
	desc.set_time_start(Time(0.0));
	desc.set_time_end(Time(4.0)); // 0..96f
	canvas->rend_desc() = desc;

	etl::handle<Instance> instance = Instance::create(canvas, FileSystemNative::instance());
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);
	etl::handle<StubSelectionManager> sm(new StubSelectionManager());
	ci->set_selection_manager(sm);

	// 1) Acceptance Test 1: 1-step walk -> 8-step additive walk cycle in one undo step
	{
		Layer::Handle peg = Layer::create("group");
		peg->set_description("WalkPeg");
		ValueNode_Composite::Handle xform = ValueNode_Composite::create(ValueBase(Transformation()));
		ValueNode_Animated::Handle off = ValueNode_Animated::create(type_vector);
		off->new_waypoint(Time(0.0 / 24.0), ValueBase(Vector(0.0, 0.0)));
		off->new_waypoint(Time(11.0 / 24.0), ValueBase(Vector(2.0, 0.0)));
		xform->set_link("offset", off);
		ValueNode_Animated::Handle rot = ValueNode_Animated::create(type_angle);
		rot->new_waypoint(Time(0.0 / 24.0), ValueBase(Angle::deg(-10.0)));
		rot->new_waypoint(Time(11.0 / 24.0), ValueBase(Angle::deg(10.0)));
		xform->set_link("angle", rot);
		peg->connect_dynamic_param("transformation", ValueNode::LooseHandle(xform));
		canvas->push_back(peg);

		// Create 7 additional additive cycles after 0..11f => 8 steps total (0..95f)
		const int written = PasteSpecial::create_cycle(
			ci, { peg }, 0, 11, 7, PasteSpecial::CYCLE_NORMAL, true, true, true);
		CHECK(written >= 28);

		// At end of step 8 (frame 95), offset X should have accumulated across cycles
		// Note: base_pose at dest_frame=12f is 2.0, stride is +2.0/cycle, cycle 6 end delta is +2.0 => 2 + 6*2 + 2 = 16.0!
		const Vector end_pos = ValueDesc(peg, "transformation").get_value(Time(95.0 / 24.0)).get(Transformation()).offset;
		CHECK(std::fabs(end_pos[0] - 16.0) < 1e-3);

		// Single Ctrl+Z reverts all 7 appended cycles cleanly
		CHECK(instance->undo());
		CHECK(off->waypoint_list().size() == 2);
	}

	// 2) Acceptance Test 2: Copy ONLY drawing swaps from Hand_L to Hand_R without touching Hand_R position or duplicating drawing files
	{
		Layer::Handle hand_l = Layer::create("switch");
		hand_l->set_description("Hand_L");
		Canvas::Handle sub_l = Canvas::create_inline(canvas);
		Layer::Handle l_open = Layer::create("circle"); l_open->set_description("Open");
		Layer::Handle l_fist = Layer::create("circle"); l_fist->set_description("Fist");
		sub_l->push_back(l_open);
		sub_l->push_back(l_fist);
		hand_l->set_param("canvas", ValueBase(sub_l));
		ValueNode_Animated::Handle exp_l = ValueNode_Animated::create(type_string);
		exp_l->new_waypoint(Time(0.0 / 24.0), ValueBase(String("Open")));
		exp_l->new_waypoint(Time(4.0 / 24.0), ValueBase(String("Fist")));
		hand_l->connect_dynamic_param("layer_name", ValueNode::LooseHandle(exp_l));
		ValueNode_Composite::Handle xf_l = ValueNode_Composite::create(ValueBase(Transformation()));
		ValueNode_Animated::Handle off_l = ValueNode_Animated::create(type_vector);
		off_l->new_waypoint(Time(0.0 / 24.0), ValueBase(Vector(-2.0, 1.0)));
		xf_l->set_link("offset", off_l);
		hand_l->connect_dynamic_param("transformation", ValueNode::LooseHandle(xf_l));
		canvas->push_back(hand_l);

		Layer::Handle hand_r = Layer::create("switch");
		hand_r->set_description("Hand_R");
		Canvas::Handle sub_r = Canvas::create_inline(canvas);
		Layer::Handle r_open = Layer::create("circle"); r_open->set_description("Open");
		sub_r->push_back(r_open);
		hand_r->set_param("canvas", ValueBase(sub_r));
		Transformation t_r;
		t_r.offset = Vector(3.0, -1.0);
		hand_r->set_param("transformation", ValueBase(t_r));
		canvas->push_back(hand_r);

		const PasteSpecial::KeyframeClipboard clip = PasteSpecial::copy_range(ci, { hand_l }, 0, 7);
		CHECK(!clip.empty());

		PasteSpecial::Options opt;
		opt.preset = PasteSpecial::PRESET_EXPOSURES_ONLY;
		opt.paste_drawing_files = false; // without duplicating drawing files!
		const int written = PasteSpecial::paste_special(ci, { hand_r }, 0, clip, opt);
		CHECK(written == 2);

		// Hand_R got Open@0f and Fist@4f, kept its own position (3, -1), and did NOT duplicate Fist drawing layer
		CHECK(ValueDesc(hand_r, "layer_name").get_value(Time(0.0 / 24.0)).get(String()) == "Open");
		CHECK(ValueDesc(hand_r, "layer_name").get_value(Time(4.0 / 24.0)).get(String()) == "Fist");
		CHECK(std::fabs(ValueDesc(hand_r, "transformation").get_value(Time(0.0)).get(Transformation()).offset[0] - 3.0) < 1e-4);
		CHECK(sub_r->size() == 1);

		// Re-paste with paste_drawing_files = true DOES clone missing "Fist" drawing into Hand_R
		opt.paste_drawing_files = true;
		CHECK(PasteSpecial::paste_special(ci, { hand_r }, 0, clip, opt) == 2);
		CHECK(sub_r->size() == 2);
	}

	// 3) Paste Special: Position Only + Reversed Order + Keyframes Only
	{
		Layer::Handle src = Layer::create("group");
		src->set_description("SrcPeg");
		ValueNode_Composite::Handle xf = ValueNode_Composite::create(ValueBase(Transformation()));
		ValueNode_Animated::Handle off = ValueNode_Animated::create(type_vector);
		off->new_waypoint(Time(0.0 / 24.0), ValueBase(Vector(0.0, 0.0)));
		off->new_waypoint(Time(4.0 / 24.0), ValueBase(Vector(4.0, 0.0)));
		xf->set_link("offset", off);
		ValueNode_Animated::Handle rot = ValueNode_Animated::create(type_angle);
		rot->new_waypoint(Time(0.0 / 24.0), ValueBase(Angle::deg(0.0)));
		rot->new_waypoint(Time(4.0 / 24.0), ValueBase(Angle::deg(90.0)));
		xf->set_link("angle", rot);
		src->connect_dynamic_param("transformation", ValueNode::LooseHandle(xf));
		canvas->push_back(src);

		Layer::Handle dst = Layer::create("group");
		dst->set_description("DstPeg");
		canvas->push_back(dst);

		const auto clip = PasteSpecial::copy_range(ci, { src }, 0, 4);
		PasteSpecial::Options opt;
		opt.preset = PasteSpecial::PRESET_CUSTOM;
		opt.paste_exposures = false;
		opt.paste_position = true;
		opt.paste_rotation = false;
		opt.paste_scale = false;
		opt.paste_skew = false;
		opt.paste_deformation = false;
		opt.paste_other = false;
		opt.paste_reversed = true;
		CHECK(PasteSpecial::paste_special(ci, { dst }, 10, clip, opt) == 2);

		// Reversed: 4.0 lands at frame 10, 0.0 lands at frame 14; rotation stays 0.0
		CHECK(std::fabs(ValueDesc(dst, "transformation").get_value(Time(10.0 / 24.0)).get(Transformation()).offset[0] - 4.0) < 1e-4);
		CHECK(std::fabs(ValueDesc(dst, "transformation").get_value(Time(14.0 / 24.0)).get(Transformation()).offset[0] - 0.0) < 1e-4);
		CHECK(std::fabs(Angle::deg(ValueDesc(dst, "transformation").get_value(Time(10.0 / 24.0)).get(Transformation()).angle).get()) < 1e-3);
	}

	// 4) XsheetModel create_cycle & paste_cycle (Normal, Reverse, Forward>Reverse, Reverse>Forward)
	{
		XsheetModel xs(ci);
		xs.refresh();
		int col = -1;
		for (int i = 0; i < xs.column_count(); ++i)
			if (xs.columns()[i].name == "Hand_L") { col = i; break; }
		CHECK(col >= 0);

		// Seed frames 0..2 with A, B, C
		CHECK(xs.set_cell(col, 0, "A"));
		CHECK(xs.set_cell(col, 1, "B"));
		CHECK(xs.set_cell(col, 2, "C"));

		XsheetBlock block;
		block.columns = { col };
		block.frame0 = 0;
		block.frame1 = 2;

		// Forward > Reverse (2 cycles after frame 2 => frames 3..5 = A,B,C; frames 6..8 = C,B,A)
		CHECK(xs.create_cycle(block, 2, 2));
		CHECK(xs.cell_at(col, 3).drawing == "A");
		CHECK(xs.cell_at(col, 4).drawing == "B");
		CHECK(xs.cell_at(col, 5).drawing == "C");
		CHECK(xs.cell_at(col, 6).drawing == "C");
		CHECK(xs.cell_at(col, 7).drawing == "B");
		CHECK(xs.cell_at(col, 8).drawing == "A");
		CHECK(instance->undo());

		// Reverse > Forward via paste_cycle at frame 10 (frames 10..12 = C,B,A; frames 13..15 = A,B,C)
		const XsheetClipboard cb = xs.copy_block(col, col, 0, 2);
		CHECK(xs.paste_cycle(col, 10, cb, 2, 3));
		CHECK(xs.cell_at(col, 10).drawing == "C");
		CHECK(xs.cell_at(col, 11).drawing == "B");
		CHECK(xs.cell_at(col, 12).drawing == "A");
		CHECK(xs.cell_at(col, 13).drawing == "A");
		CHECK(xs.cell_at(col, 14).drawing == "B");
		CHECK(xs.cell_at(col, 15).drawing == "C");
		CHECK(instance->undo());
	}

	// 5) Loop-Transformation node (Repeat, Ping-Pong, Repeat and Offset) + Node View Paste Special (Create New Columns)
	{
		Canvas::Handle gcanvas = Canvas::create();
		gcanvas->rend_desc() = desc;
		etl::handle<Instance> ginst = Instance::create(gcanvas, FileSystemNative::instance());
		etl::handle<CanvasInterface> gci = ginst->find_canvas_interface(gcanvas);
		gci->set_selection_manager(sm);

		Layer::Handle graph_layer = Layer::create("lullaby_node_graph");
		CHECK(graph_layer);
		Canvas::Handle sub = Canvas::create_inline(gcanvas);
		graph_layer->set_param("canvas", ValueBase(sub));
		gcanvas->push_back(graph_layer);

		NodeViewModel nvm(gci);
		nvm.set_active_layer(graph_layer);

		const String peg_id = nvm.add_node("peg", "StepPeg", 0.0, 0.0);
		const String loop_id = nvm.add_node("loop_transform", "LoopX", 0.0, 80.0);
		const String drw_id = nvm.add_node("drawing", "Dot", 0.0, 160.0);
		const String disp_id = nvm.add_node("display", "Display", 0.0, 240.0);
		CHECK(!peg_id.empty() && !loop_id.empty() && !drw_id.empty() && !disp_id.empty());

		CHECK(nvm.connect_ports(peg_id, 0, loop_id, 0, "transform"));
		CHECK(nvm.connect_ports(loop_id, 0, drw_id, 0, "transform"));
		CHECK(nvm.connect_ports(drw_id, 0, disp_id, 0, "image"));
		CHECK(nvm.set_output_node(disp_id));

		// Put a red circle inside Dot drawing
		Layer::Handle drw_layer = nvm.find_layer_for_node(drw_id);
		CHECK(drw_layer);
		if (auto pc = Layer_PasteCanvas::Handle::cast_dynamic(drw_layer)) {
			Layer::Handle circle = Layer::create("circle");
			circle->set_description("DotArt");
			circle->set_param("color", ValueBase(Color(1.0f, 0.0f, 0.0f, 1.0f)));
			circle->set_param("radius", ValueBase(Real(0.45)));
			pc->get_sub_canvas()->push_back(circle);
			drw_layer->set_param("layer_name", ValueBase(String("DotArt")));
		}

		// Animate StepPeg offset X from 0.0 at 0s to 2.0 at 1s
		Layer::Handle peg_layer = nvm.find_layer_for_node(peg_id);
		CHECK(peg_layer);
		ValueNode_Composite::Handle pxf = ValueNode_Composite::create(ValueBase(Transformation()));
		ValueNode_Animated::Handle poff = ValueNode_Animated::create(type_vector);
		Waypoint w0(ValueBase(Vector(0.0, 0.0)), Time(0.0));
		w0.set_before(INTERPOLATION_LINEAR); w0.set_after(INTERPOLATION_LINEAR);
		Waypoint w1(ValueBase(Vector(2.0, 0.0)), Time(1.0));
		w1.set_before(INTERPOLATION_LINEAR); w1.set_after(INTERPOLATION_LINEAR);
		poff->add(w0);
		poff->add(w1);
		pxf->set_link("offset", poff);
		peg_layer->connect_dynamic_param("transformation", ValueNode::LooseHandle(pxf));

		// Configure LoopX: [0s..1s]
		Layer::Handle loop_layer = nvm.find_layer_for_node(loop_id);
		CHECK(loop_layer);
		loop_layer->set_param("loop_start", ValueBase(Time(0.0)));
		loop_layer->set_param("loop_end", ValueBase(Time(1.0)));

		// Mode 0 (Repeat): at t=1.25s => source=0.25s => x=0.5
		loop_layer->set_param("loop_type", ValueBase(int(0)));
		Color c_rep = render_pixel_at(gcanvas, Time(1.25), Point(0.5, 0.0));
		CHECK(c_rep.get_r() > 0.8f);

		// Mode 1 (Ping-Pong): at t=1.25s => cycle 1 reversed => source=0.75s => x=1.5
		loop_layer->set_param("loop_type", ValueBase(int(1)));
		Color c_pp = render_pixel_at(gcanvas, Time(1.25), Point(1.5, 0.0));
		CHECK(c_pp.get_r() > 0.8f);

		// Mode 2 (Repeat and Offset): at t=1.25s => cycle 1 stride=+2.0 + x(0.25s)=0.5 => x=2.5
		loop_layer->set_param("loop_type", ValueBase(int(2)));
		Color c_off = render_pixel_at(gcanvas, Time(1.25), Point(2.5, 0.0));
		CHECK(c_off.get_r() > 0.8f);

		// Node View Paste Special: Create New Columns (COPY_DUPLICATE) with keep_keyframes = false
		const std::vector<String> created = nvm.paste_special_items({ peg_id, drw_id }, NodeViewModel::COPY_DUPLICATE, false);
		CHECK(created.size() == 2);
		Layer::Handle new_peg = nvm.find_layer_for_node(created[0]);
		Layer::Handle new_drw = nvm.find_layer_for_node(created[1]);
		CHECK(new_peg && new_drw && new_peg != peg_layer && new_drw != drw_layer);
		// Keyframes were stripped on the newly created Peg!
		CHECK(LayerKeys::animated_values(new_peg).empty());
		// Single undo removes both new columns cleanly
		CHECK(ginst->undo());
		CHECK(!nvm.find_layer_for_node(created[0]));
	}

	std::cout << "test_app_pastespecial: all checks passed" << std::endl;
	return 0;
}
