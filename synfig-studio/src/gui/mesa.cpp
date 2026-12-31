/* === S Y N F I G ========================================================= */
/*!	\file mesa.cpp
**	\brief The bottom section of the Pérola design ("mesa"): tools, transport, time views
**
**	This file is part of Lullaby, a fork of Synfig Studio.
**	Licensed under the GNU General Public License, version 3 or later.
*/
/* ========================================================================= */

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include <gui/mesa.h>

#include <gtkmm/paned.h>

#include <cmath>

#include <glibmm/main.h>
#include <glibmm/markup.h>
#include <synfigapp/main.h>
#include <gdkmm/general.h>
#include <gtkmm/gesturedrag.h>
#include <gtkmm/accelmap.h>
#include <gtkmm/drawingarea.h>
#include <gtkmm/overlay.h>
#include <gtkmm/entry.h>
#include <clocale>

#include <gui/app.h>
#include <gui/canvasview.h>
#include <gui/docks/dockable.h>
#include <gui/docks/dockbook.h>
#include <gui/docks/dockmanager.h>
#include <gui/docks/dock_toolbox.h>
#include <gui/localization.h>
#include <gui/lullaby_icons.h>
#include <gui/mainwindow.h>
#include <gui/statemanager.h>
#include <gui/timemodel.h>
#include <gui/transform_prefs.h>
#include <gui/workarea.h>
#include <gui/docks/dock_nodeprops.h>
#include <synfig/gradient.h>
#include <gui/docks/dock_cameraprops.h>
#include <gui/docks/dock_soundprops.h>
#include <gui/lullaby_slider.h>
#include <gui/sound_recorder.h>
#include <glibmm/fileutils.h>
#include <glibmm/miscutils.h>
#include <gtkmm/filechoosernative.h>
#include <gtkmm/popover.h>
#include <synfig/keyframe.h>
#include <synfigapp/soundmanager.h>
#include <synfig/valuenodes/valuenode_bone.h>
#include <synfigapp/action.h>
#include <synfigapp/instance.h>

#include <synfig/transformation.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/selectionmanager.h>
#include <synfigapp/value_desc.h>

#endif

using namespace studio;

namespace {

struct ToolDef {
	const char* id;     //!< id of the design
	const char* label;
	const char* state;  //!< Smach state it activates
	const char* icon;
};

// The twelve tools of the design, in its order. Other tools stay in Edit > Tools and on
// their keys.
const ToolDef kTools[] = {
	{ "select",    N_("Select"),     "normal",    "tool-select"    },
	{ "transform", N_("Transform"),  "normal",    "tool-transform" },
	{ "brush",     N_("Brush"),      "brush",     "tool-brush"     },
	{ "pencil",    N_("Pencil"),     "draw",      "tool-pencil"    },
	{ "eraser",    N_("Eraser"),     "eraser",    "tool-eraser"    },
	{ "fill",      N_("Fill"),       "fill",      "tool-fill"      },
	{ "eyedrop",   N_("Eyedropper"), "eyedrop",   "tool-eyedrop"   },
	{ "text",      N_("Text"),       "text",      "tool-text"      },
	{ "shapes",    N_("Shapes"),     "rectangle", "tool-shapes"    },
	{ "cut",       N_("Cutter"),     "cutter",    "tool-cut"       },
	{ "skeleton",  N_("Skeleton"),   "bone",      "tool-skeleton"  },
	{ "pivot",     N_("Pivot"),      "pivot",     "tool-pivot"     },
};

// Compositing (screen 10) puts these between Transform and Pivot, in place of the drawing tools
const ToolDef kCompositingTools[] = {
	{ "camera",    N_("Camera"),     "",          "tool-camera"    },
	{ "light",     N_("Lamp"),      "",          "tool-light"     },
	{ "mask",      N_("Mask"),       "polygon",   "tool-mask"      },
	{ "particles", N_("Particles"),  "",          "tool-particles" },
};

//! The key of an action as the design writes it: "S", "⇧E"
std::string
key_label(const std::string& accel_path)
{
	Gtk::AccelKey key;
	if (!Gtk::AccelMap::lookup_entry(accel_path, key) || key.get_key() == 0)
		return "";
	std::string s;
	if (key.get_mod() & Gdk::SHIFT_MASK) s += "\u21e7";
	if (key.get_mod() & Gdk::CONTROL_MASK) s += "Ctrl+";
	if (key.get_mod() & Gdk::MOD1_MASK) s += "Alt+";
	const guint32 c = gdk_keyval_to_unicode(gdk_keyval_to_upper(key.get_key()));
	if (c) s += Glib::ustring(1, gunichar(c));
	else s += gdk_keyval_name(key.get_key());
	return s;
}

void
add_class(Gtk::Widget& w, const char* c) { w.get_style_context()->add_class(c); }

int
frame_of(const synfig::Time& t, float fps)
{
	return fps > 0 ? int(std::floor(double(t) * fps + 0.5)) : 0;
}

} // namespace

Mesa::Mesa():
	Gtk::Box(Gtk::ORIENTATION_VERTICAL, 0)
{
	add_class(*this, "lb-mesa");
	lullaby_icons::round_corners(*this, 28);
	build_tools_row();
	build_transport_row();
	build_drawing_row();
	// 8 px under the two rows when the time views are away (screen 04)
	bottom_space_ = Gtk::manage(new Gtk::Box());
	bottom_space_->set_size_request(-1, 8);
	pack_end(*bottom_space_, false, false, 0);
	show_all();
	bottom_space_->set_no_show_all(true);
	bottom_space_->hide();
	drawing_bar_->set_no_show_all(true);
	drawing_bar_->hide();

	App::signal_canvas_view_focus().connect(sigc::mem_fun(*this, &Mesa::on_canvas_view_focus));
	Glib::signal_timeout().connect(sigc::mem_fun(*this, &Mesa::on_timer), 200);
}

void
Mesa::set_content(Gtk::Widget* content)
{
	if (content_ && content_->get_parent() == this)
		remove(*content_);
	content_ = content;
	if (!content_) return;
	pack_start(*content_, true, true, 0);
	content_->show();
	// The tabs of the time views are the pills of the transport row
	if (DockBook* book = dynamic_cast<DockBook*>(content_)) {
		book->set_show_tabs(false);
		book->signal_switch_page().connect(sigc::hide(sigc::hide(sigc::mem_fun(*this, &Mesa::sync_view_tabs))));
	}
	sync_view_tabs();
}

void
Mesa::build_tools_row()
{
	auto row = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 0));
	add_class(*row, "lb-mesa-ferramentas");
	row->set_size_request(-1, 64);
	tools_bar_ = row;

	tools_row_ = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 0));
	std::vector<ToolDef> all(std::begin(kTools), std::end(kTools) - 1);
	all.insert(all.end(), std::begin(kCompositingTools), std::end(kCompositingTools));
	all.push_back(*(std::end(kTools) - 1)); // Pivot stays last
	for (const ToolDef& t : all) {
		const std::string id = t.id;
		auto btn = Gtk::manage(new Gtk::ToggleButton());
		btn->set_relief(Gtk::RELIEF_NONE);
		btn->set_focus_on_click(false);
		btn->set_valign(Gtk::ALIGN_CENTER);
		add_class(*btn, "lb-ferramenta");

		const bool extra = std::find_if(std::begin(kCompositingTools), std::end(kCompositingTools),
			[&id](const ToolDef& c) { return id == c.id; }) != std::end(kCompositingTools);
		const std::string accel = id == "select"
			? "<Actions>/mainwindow/set-tool-select"
			: "<Actions>/action_group_state_manager/set-state-" + std::string(t.state);
		const std::string key = extra ? std::string() : key_label(accel);
		btn->set_tooltip_text(key.empty() ? Glib::ustring(_(t.label))
			: Glib::ustring(_(t.label)) + " (" + key + ")");

		// Icon over the name, the key in the top right corner
		auto overlay = Gtk::manage(new Gtk::Overlay());
		auto col = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 2));
		col->set_valign(Gtk::ALIGN_CENTER);
		col->pack_start(*lullaby_icons::make_icon(t.icon, 22), false, false, 0);
		auto name = Gtk::manage(new Gtk::Label(_(t.label)));
		add_class(*name, "lb-ferramenta-nome");
		col->pack_start(*name, false, false, 0);
		overlay->add(*col);
		auto keyl = Gtk::manage(new Gtk::Label(key));
		add_class(*keyl, "lb-ferramenta-tecla");
		keyl->set_halign(Gtk::ALIGN_END);
		keyl->set_valign(Gtk::ALIGN_START);
		overlay->add_overlay(*keyl);
		overlay->set_overlay_pass_through(*keyl, true);
		btn->add(*overlay);
		tool_labels_.push_back({ name, keyl, _(t.label), key });

		btn->signal_toggled().connect([this, btn, id]() {
			if (syncing_) return;
			if (!btn->get_active()) {
				// Like a radio group: clicking the current tool keeps it on
				syncing_ = true;
				btn->set_active(true);
				syncing_ = false;
				return;
			}
			select_tool(id);
		});
		tool_buttons_[id] = btn;
		tools_row_->pack_start(*btn, false, false, 0);
		if (extra) { btn->show_all_children(); btn->set_no_show_all(true); compositing_tools_.push_back(btn); }
		else if (id != "select" && id != "transform" && id != "pivot") drawing_tools_.push_back(btn);
	}
	row->pack_start(*tools_row_, false, false, 0);
	build_sound_tools(*row);

	// Options of the current tool, then "More options" (the Tool Options panel)
	auto right = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 8));
	right->set_valign(Gtk::ALIGN_CENTER);
	options_box_ = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 6));
	right->pack_start(*options_box_, false, false, 0);
	{
		// Transform and Select: rotation and scale of the selected layer
		auto field = [this](const char* label, double lo, double hi, int digits, const char* unit,
		                   std::function<double(const synfig::Transformation&)> get,
		                   std::function<void(synfig::Transformation&, double)> set) {
			auto box = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 8));
			fields_.push_back(box);
			auto l = Gtk::manage(new Gtk::Label(_(label)));
			l->set_halign(Gtk::ALIGN_START);
			add_class(*l, "lb-mesa-rotulo");
			// A plain field (as in the design, no +/- buttons): type a value and press Enter
			auto spin = Gtk::manage(new Gtk::Entry());
			add_class(*spin, "lb-mesa-campo");
			spin->set_width_chars(1);
			spin->set_size_request(64, 40);
			const std::string u = unit;
			auto syncing = std::make_shared<bool>(false);
			auto apply = [spin, set, lo, hi]() {
				std::string txt = spin->get_text();
				for (auto& ch : txt) if (ch == ',') ch = '.';
				for (size_t p; (p = txt.find("\u2212")) != std::string::npos; ) txt.replace(p, 3, "-");
				char* end = nullptr;
				double v = std::strtod(txt.c_str(), &end); // digits, '.' and sign only: no locale issue
				if (end == txt.c_str()) return;
				v = std::max(lo, std::min(hi, v));
				etl::loose_handle<CanvasView> cv = App::get_selected_canvas_view();
				if (!cv) return;
				synfig::Layer::Handle layer = cv->get_selection_manager()->get_selected_layer();
				if (!layer || !layer->get_param_list().count("transformation")) return;
				synfigapp::ValueDesc vd(layer, "transformation");
				synfig::ValueBase val = vd.get_value(cv->get_time());
				if (val.get_type() != synfig::type_transformation) return;
				synfig::Transformation t = val.get(synfig::Transformation());
				set(t, v);
				cv->canvas_interface()->change_value(vd, synfig::ValueBase(t));
			};
			spin->signal_activate().connect([apply, spin]() { apply(); spin->get_toplevel()->grab_focus(); });
			spin->signal_focus_out_event().connect([apply](GdkEventFocus*) { apply(); return false; });
			box->pack_start(*l, false, false, 0);
			box->pack_start(*spin, false, false, 0);
			box->set_data("lb-refresh", new std::function<void()>([spin, get, box, digits, u]() {
				if (spin->has_focus()) return;
				etl::loose_handle<CanvasView> cv = App::get_selected_canvas_view();
				synfig::Layer::Handle layer = cv ? cv->get_selection_manager()->get_selected_layer() : synfig::Layer::Handle();
				synfig::ValueBase v;
				if (layer && layer->get_param_list().count("transformation"))
					v = synfigapp::ValueDesc(layer, "transformation").get_value(cv->get_time());
				const bool ok = v.get_type() == synfig::type_transformation;
				box->set_sensitive(ok);
				const double value = ok ? get(v.get(synfig::Transformation())) : 0.0;
				Glib::ustring txt = synfig::strprintf("%.*f", digits, value);
				// the decimal mark of the language (comma in Portuguese)
				const char* dp = localeconv()->decimal_point;
				if (dp && *dp == ',') for (auto it = txt.begin(); it != txt.end(); ++it) if (*it == '.') { txt.replace(it, std::next(it), ","); break; }
				txt += u;
				if (ok && value < 0.0 && txt.size() && txt[0] == '-') txt = "\u2212" + txt.substr(1); // a true minus, as in the design
				if (!ok) txt = "\u2014"; // nothing selected that has a transformation
				if (spin->get_text() != txt) spin->set_text(txt);
			}), [](gpointer p) { delete static_cast<std::function<void()>*>(p); });
			return box;
		};
		// Place in pixels from the centre of the frame, y up (wide windows only)
		auto units = []() {
			etl::loose_handle<CanvasView> cv = App::get_selected_canvas_view();
			const double pw = cv ? std::fabs(cv->get_canvas()->rend_desc().get_pw()) : 0.0;
			return pw > 1e-12 ? pw : 1.0/60.0;
		};
		Gtk::Box* px = field(N_("Position X"), -1e7, 1e7, 1, "",
			[units](const synfig::Transformation& t) { return t.offset[0]/units(); },
			[units](synfig::Transformation& t, double v) { t.offset[0] = v*units(); });
		Gtk::Box* py = field(N_("Position Y"), -1e7, 1e7, 1, "",
			[units](const synfig::Transformation& t) { return t.offset[1]/units(); },
			[units](synfig::Transformation& t, double v) { t.offset[1] = v*units(); });
		for (Gtk::Box* b : { px, py }) { options_box_->pack_start(*b, false, false, 0); wide_only_.push_back(b); b->show_all_children(); b->set_no_show_all(true); }
		options_box_->pack_start(*field(N_("Rotation"), -36000, 36000, 1, "\u00b0",
			[](const synfig::Transformation& t) { return synfig::Angle::deg(t.angle).get(); },
			[](synfig::Transformation& t, double v) { t.angle = synfig::Angle::deg(v); }), false, false, 0);
		options_box_->pack_start(*field(N_("Scale"), -100000, 100000, 0, "%",
			[](const synfig::Transformation& t) { return t.scale[0] * 100.0; },
			[](synfig::Transformation& t, double v) {
				const double old = t.scale[0];
				t.scale[0] = v / 100.0;
				// keep the proportion between X and Y
				t.scale[1] = std::fabs(old) > 1e-9 ? t.scale[1] * (t.scale[0] / old) : t.scale[0];
			}), false, false, 0);
	}
	// Skeleton: the influence of the active bone, then New Bone and Link (screen 05)
	{
		bone_box_ = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 14));
		auto field = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 8));
		fields_.push_back(field);
		auto l = Gtk::manage(new Gtk::Label(_("Influence")));
		l->set_halign(Gtk::ALIGN_START);
		add_class(*l, "lb-mesa-rotulo");
		influence_ = Gtk::manage(new Gtk::Entry());
		add_class(*influence_, "lb-mesa-campo");
		influence_->set_width_chars(1);
		influence_->set_size_request(80, 40);
		influence_->set_tooltip_text(_("How far the active bone bends the drawing around it, in parts of its length"));
		field->pack_start(*l, false, false, 0);
		field->pack_start(*influence_, false, false, 0);
		auto commit = [this]() {
			if (syncing_) return;
			std::string txt = this->influence_->get_text();
			std::string clean;
			for (char c : txt) if ((c >= '0' && c <= '9') || c == ',' || c == '.') clean += c == ',' ? '.' : c;
			// No strtod: it follows the locale
			double v = 0, scale = 1; bool dot = false, any = false;
			for (char c : clean) {
				if (c == '.') { dot = true; continue; }
				any = true;
				if (dot) { scale /= 10; v += (c - '0')*scale; } else v = v*10 + (c - '0');
			}
			if (any) set_bone_influence(std::max(1.0, std::min(400.0, v)));
			refresh_bone_influence();
		};
		influence_->signal_activate().connect(commit);
		influence_->signal_focus_out_event().connect([commit](GdkEventFocus*) { commit(); return false; });
		bone_box_->pack_start(*field, false, false, 0);

		auto group = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 3));
		auto bone = Gtk::manage(new Gtk::Button(_("New Bone")));
		bone->set_tooltip_text(_("Start a new chain: the next bone you draw on the stage has no parent"));
		bone->signal_clicked().connect([]() {
			etl::loose_handle<CanvasView> cv = App::get_selected_canvas_view();
			if (cv) cv->canvas_interface()->signal_active_bone_changed()(synfig::ValueNode::Handle());
		});
		auto link = Gtk::manage(new Gtk::Button(_("Link to bone")));
		link->set_tooltip_text(_("Make the selected drawing follow the active bone"));
		link->signal_clicked().connect([]() {
			Dock_NodeProps::link_to_active_bone(App::get_selected_canvas_view());
		});
		for (Gtk::Button* b : { bone, link }) {
			b->set_relief(Gtk::RELIEF_NONE);
			b->set_focus_on_click(false);
			add_class(*b, "lb-mesa-botao");
			group->pack_start(*b, false, false, 0);
		}
		add_class(*bone, "primeiro");
		add_class(*link, "ultimo");
		lowered_.push_back(group);
		bone_box_->pack_start(*group, false, false, 0);
		bone_box_->show_all_children();
		bone_box_->set_no_show_all(true);
		right->pack_start(*bone_box_, false, false, 0);
	}
	// Mirror and Reset pivot (wide windows only)
	{
		auto group = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 3));
		mirror_group_ = group;
		auto with_layer = [](const std::function<void(etl::loose_handle<CanvasView>, synfig::Layer::Handle)>& run) {
			etl::loose_handle<CanvasView> cv = App::get_selected_canvas_view();
			synfig::Layer::Handle layer = cv ? cv->get_selection_manager()->get_selected_layer() : synfig::Layer::Handle();
			if (cv && layer) run(cv, layer);
		};
		auto mirror = Gtk::manage(new Gtk::Button(_("Mirror")));
		mirror->set_tooltip_text(_("Flip the selected layer from left to right"));
		mirror->signal_clicked().connect([with_layer]() {
			with_layer([](etl::loose_handle<CanvasView> cv, synfig::Layer::Handle layer) {
				if (!layer->get_param_list().count("transformation")) return;
				synfigapp::ValueDesc vd(layer, "transformation");
				synfig::ValueBase val = vd.get_value(cv->get_time());
				if (val.get_type() != synfig::type_transformation) return;
				synfig::Transformation t = val.get(synfig::Transformation());
				t.scale[0] = -t.scale[0];
				cv->canvas_interface()->change_value(vd, synfig::ValueBase(t));
			});
		});
		auto pivot = Gtk::manage(new Gtk::Button(_("Reset Pivot")));
		pivot->set_tooltip_text(_("Put the pivot of the selected layer back at its origin"));
		pivot->signal_clicked().connect([with_layer]() {
			with_layer([](etl::loose_handle<CanvasView> cv, synfig::Layer::Handle layer) {
				if (!layer->get_param_list().count("origin")) return;
				synfigapp::ValueDesc vd(layer, "origin");
				if (vd.get_value(cv->get_time()).get_type() != synfig::type_vector) return;
				cv->canvas_interface()->change_value(vd, synfig::ValueBase(synfig::Vector(0, 0)));
			});
		});
		for (Gtk::Button* b : { mirror, pivot }) {
			b->set_relief(Gtk::RELIEF_NONE);
			b->set_focus_on_click(false);
			add_class(*b, "lb-mesa-botao");
			group->pack_start(*b, false, false, 0);
		}
		add_class(*mirror, "primeiro");
		add_class(*pivot, "ultimo");
		group->set_no_show_all(true);
		group->show_all_children();
		right->pack_start(*group, false, false, 0);
		wide_only_.push_back(group);
		lowered_.push_back(group);
	}
	// Compositing: preview quality (Draft: a quarter of the pixels, Half, Full)
	{
		quality_box_ = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 14));
		auto l = Gtk::manage(new Gtk::Label(_("Preview quality")));
		add_class(*l, "lb-mesa-rotulo-linha");
		quality_box_->pack_start(*l, false, false, 0);
		auto group = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 3));
		const char* names[] = { N_("Draft"), N_("Half"), N_("Full") };
		const char* tips[] = { N_("Fast: the stage shows one pixel in four, each way"),
		                       N_("The stage shows one pixel in two, each way"),
		                       N_("The stage shows every pixel") };
		for (int q = 0; q < 3; ++q) {
			auto b = Gtk::manage(new Gtk::Button(_(names[q])));
			b->set_relief(Gtk::RELIEF_NONE);
			b->set_focus_on_click(false);
			b->set_tooltip_text(_(tips[q]));
			add_class(*b, "lb-segmento");
			add_class(*b, q == 0 ? "primeiro" : q == 2 ? "ultimo" : "meio");
			b->signal_clicked().connect([this, q]() { set_preview_quality(q); });
			quality_buttons_.push_back(b);
			group->pack_start(*b, false, false, 0);
		}
		quality_box_->pack_start(*group, false, false, 0);
		quality_box_->show_all_children();
		quality_box_->set_no_show_all(true);
		right->pack_start(*quality_box_, false, false, 0);
	}
	build_sound_fields(*right);
	auto more = Gtk::manage(new Gtk::Button());
	more_button_ = more;
	lowered_.push_back(more);
	more->set_relief(Gtk::RELIEF_NONE);
	more->set_focus_on_click(false);
	add_class(*more, "lb-mesa-redondo");
	more->set_tooltip_text(_("More Options"));
	more->add(*lullaby_icons::make_icon("chevron-down", 18));
	more->signal_clicked().connect([]() {
		if (App::main_window) App::main_window->present_tool_options();
	});
	right->pack_start(*more, false, false, 0);
	row->pack_end(*right, false, false, 0);
	pack_start(*row, false, false, 0);
}

void
Mesa::build_transport_row()
{
	auto row = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 10));
	add_class(*row, "lb-mesa-transporte");
	row->set_size_request(-1, 52);
	transport_bar_ = row;

	// Scalloped play button
	auto play = Gtk::manage(new Gtk::Button());
	play->set_relief(Gtk::RELIEF_NONE);
	play->set_focus_on_click(false);
	add_class(*play, "lb-play");
	play->set_tooltip_text(_("Play (Space)"));
	auto area = Gtk::manage(new Gtk::DrawingArea());
	area->set_size_request(48, 48);
	area->signal_draw().connect([this, area](const Cairo::RefPtr<Cairo::Context>& cr) {
		lullaby_icons::draw_play_button(cr, area->get_allocated_width(),
			lullaby_icons::theme_color(*area, "lb_azul", "#73A7B3"),
			lullaby_icons::theme_color(*area, "lb_sobre_azul", "#10242A"), playing_);
		return true;
	});
	play_icon_ = area;
	play->add(*area);
	play->signal_clicked().connect([]() {
		etl::loose_handle<CanvasView> cv = App::get_selected_canvas_view();
		if (cv) cv->activate_action(cv->is_playing() ? "pause" : "play");
	});
	row->pack_start(*play, false, false, 0);

	// "25 de 120"
	auto counter = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 6));
	counter->set_size_request(112, -1);
	counter_ = counter;
	frame_ = Gtk::manage(new Gtk::Label("0"));
	add_class(*frame_, "lb-quadro");
	frame_total_ = Gtk::manage(new Gtk::Label());
	add_class(*frame_total_, "lb-quadro-total");
	frame_->set_valign(Gtk::ALIGN_BASELINE);
	frame_total_->set_valign(Gtk::ALIGN_BASELINE);
	counter->pack_start(*frame_, false, false, 0);
	counter->pack_start(*frame_total_, false, false, 0);
	counter->set_valign(Gtk::ALIGN_CENTER);
	row->pack_start(*counter, false, false, 0);

	// First, previous, next, last frame: one connected group
	{
		auto group = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 3));
		group->set_valign(Gtk::ALIGN_CENTER);
		struct Step { const char* icon; const char* tip; const char* action; const char* shape; };
		static const Step steps[] = {
			{ "first-frame", N_("First Frame"),    "seek-begin",      "primeiro" },
			{ "prev-frame",  N_("Previous Frame"), "seek-prev-frame", "meio"     },
			{ "next-frame",  N_("Next Frame"),     "seek-next-frame", "meio"     },
			{ "last-frame",  N_("Last Frame"),     "seek-end",        "ultimo"   },
		};
		for (const Step& st : steps) {
			auto b = Gtk::manage(new Gtk::Button());
			b->set_relief(Gtk::RELIEF_NONE);
			b->set_focus_on_click(false);
			add_class(*b, "lb-passo");
			add_class(*b, st.shape);
			b->set_tooltip_text(_(st.tip));
			b->add(*lullaby_icons::make_icon(st.icon, 20));
			const std::string action = st.action;
			b->signal_clicked().connect([action]() {
				etl::loose_handle<CanvasView> cv = App::get_selected_canvas_view();
				if (cv) cv->activate_action(action);
			});
			group->pack_start(*b, false, false, 0);
		}
		row->pack_start(*group, false, false, 0);
	}

	// Time views: Timeline, Xsheet, Nodes, Curves
	{
		auto tabs = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 3));
		tabs->set_valign(Gtk::ALIGN_CENTER);
		view_tabs_box_ = tabs;
		struct View { const char* dock; const char* label; const char* shape; };
		static const View views[] = {
			{ "depth_view", N_("Depth"),   "primeiro" },
			{ "timeline",  N_("Timeline"), "primeiro" },
			{ "xsheet",    N_("Xsheet"),   "meio"     },
			{ "node_view", N_("Nodes"),    "meio"     },
			{ "curves",    N_("Curves"),   "ultimo"   },
		};
		for (const View& v : views) {
			auto b = Gtk::manage(new Gtk::ToggleButton(_(v.label)));
			b->set_relief(Gtk::RELIEF_NONE);
			b->set_focus_on_click(false);
			add_class(*b, "lb-aba-tempo");
			add_class(*b, v.shape);
			const std::string dock = v.dock;
			b->signal_toggled().connect([this, b, dock]() {
				if (syncing_) return;
				if (!b->get_active()) { sync_view_tabs(); return; }
				show_view(dock);
			});
			view_tabs_[dock] = b;
			tabs->pack_start(*b, false, false, 0);
			// Depth belongs to Compositing (screen 10)
			if (dock == "depth_view") { b->show_all_children(); b->set_no_show_all(true); b->hide(); }
		}
		row->pack_start(*tabs, false, false, 0);
	}

	// Right: play range, Loop, New keyframe F6
	{
		auto right = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 8));
		right->set_valign(Gtk::ALIGN_CENTER);
		range_ = Gtk::manage(new Gtk::Label());
		add_class(*range_, "lb-mesa-rotulo");
		range_->set_no_show_all(true);
		right->pack_start(*range_, false, false, 0);

		loop_ = Gtk::manage(new Gtk::ToggleButton());
		loop_->set_relief(Gtk::RELIEF_NONE);
		loop_->set_focus_on_click(false);
		add_class(*loop_, "lb-mesa-pilula");
		add_class(*loop_, "loop");
		loop_->set_tooltip_text(_("Play in a loop"));
		{
			auto box = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 8));
			box->pack_start(*lullaby_icons::make_icon("loop", 18), false, false, 0);
			box->pack_start(*Gtk::manage(new Gtk::Label(_("Loop"))), false, false, 0);
			loop_->add(*box);
		}
		loop_->signal_toggled().connect([this]() {
			if (syncing_) return;
			etl::loose_handle<CanvasView> cv = App::get_selected_canvas_view();
			if (cv) cv->time_model()->set_play_repeat(loop_->get_active());
		});
		right->pack_start(*loop_, false, false, 0);

		auto key = Gtk::manage(new Gtk::Button());
		key->set_relief(Gtk::RELIEF_NONE);
		key->set_focus_on_click(false);
		add_class(*key, "lb-mesa-pilula");
		key->set_tooltip_text(_("Add a keyframe at the current frame"));
		{
			auto box = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 8));
			box->pack_start(*Gtk::manage(new Gtk::Label(_("New keyframe"))), false, false, 0);
			auto f6 = Gtk::manage(new Gtk::Label(key_label("<Actions>/canvasview/add-keyframe-all")));
			add_class(*f6, "lb-tecla");
			box->pack_start(*f6, false, false, 0);
			key->add(*box);
		}
		key->signal_clicked().connect([]() {
			etl::loose_handle<CanvasView> cv = App::get_selected_canvas_view();
			if (cv) cv->activate_action("add-keyframe-all");
		});
		right->pack_start(*key, false, false, 0);
		row->pack_end(*right, false, false, 0);
	}
	pack_start(*row, false, false, 0);
}

void
Mesa::select_tool(const std::string& id)
{
	if (id == "camera" || id == "light" || id == "mask" || id == "particles") {
		compositing_tool(id);
		return;
	}
	pending_tool_.clear(); // a tool of its own: Camera, Light and Particles are no longer lit
	const ToolDef* def = nullptr;
	for (const ToolDef& t : kTools) if (id == t.id) def = &t;
	if (!def) return;

	// Select is the transform tool without its box; Transform brings the box back
	if (id == "select") {
		if (!select_flavour_) {
			const int cur = int(TransformPrefs::get_bbox_style());
			saved_bbox_style_ = cur == TransformPrefs::BBOX_OFF ? int(TransformPrefs::BBOX_SOLID) : cur;
			TransformPrefs::set_bbox_style(TransformPrefs::BBOX_OFF);
		}
		select_flavour_ = true;
	} else if (select_flavour_) {
		select_flavour_ = false;
		if (saved_bbox_style_ >= 0)
			TransformPrefs::set_bbox_style(TransformPrefs::BBoxStyle(saved_bbox_style_));
	}

	const std::string state = def->state;
	if (auto sm = App::get_state_manager())
		if (auto act = sm->get_action_group()->get_action("set-state-" + state)) {
			act->activate();
			sync_tool(state);
			if (etl::loose_handle<CanvasView> cv = App::get_selected_canvas_view())
				cv->queue_draw();
			return;
		}
	if (App::dock_toolbox)
		App::dock_toolbox->change_state(state);
}

void
Mesa::sync_tool(const std::string& state)
{
	// A tool chosen elsewhere (keys, menus) ends the Select flavour
	if (state != "normal" && select_flavour_) {
		select_flavour_ = false;
		if (saved_bbox_style_ >= 0)
			TransformPrefs::set_bbox_style(TransformPrefs::BBoxStyle(saved_bbox_style_));
	}
	std::string active;
	if (state == "normal") active = select_flavour_ ? "select" : "transform";
	else if (state == "polygon" && mask_settings_saved_) active = "mask";
	else if (state == "circle" || state == "polygon" || state == "star" || state == "rectangle") active = "shapes";
	else for (const ToolDef& t : kTools) if (state == t.state) active = t.id;
	// Camera, Light and Particles pick their layer and move it with Transform
	if (state == "normal" && !pending_tool_.empty()) active = pending_tool_;
	else if (state != "normal") pending_tool_.clear();

	syncing_ = true;
	for (auto* map : { &tool_buttons_, &draw_buttons_ })
		for (auto& kv : *map) {
			kv.second->set_active(kv.first == active);
			auto ctx = kv.second->get_style_context();
			if (kv.first == active) ctx->add_class("ativa"); else ctx->remove_class("ativa");
		}
	syncing_ = false;
	// Rotation and scale belong to Select and Transform; the bone's influence to Skeleton
	if (active != "mask" && mask_settings_saved_) restore_mask_settings();
	active_tool_ = active;
	update_option_groups();
}

void
Mesa::show_view(const std::string& dock)
{
	if (!App::dock_manager) return;
	try {
		Dockable& d = App::dock_manager->find_dockable(dock);
		if (rig_ && dock == "node_view") {
			// Rig screen: the nodes take the left of the window, the mesa keeps its two rows
			set_collapsed(true);
			d.present();
		} else if (dock == "xsheet" && App::main_window) {
			// The Xsheet stands beside the stage, and the stage takes the height
			App::main_window->show_side_panel(d);
			set_collapsed(true);
		} else {
			if (App::main_window && App::main_window->side_panel_shows("xsheet")) {
				// Back to the mesa: the Xsheet returns to its book, behind the others
				App::main_window->hide_side_panel();
			}
			set_collapsed(false);
			DockBook* book = dynamic_cast<DockBook*>(content_);
			if (book && d.get_parent() != book)
				book->add(d); // the time views live in the mesa
			if (book) book->set_current_page(book->page_num(d));
			d.present();
		}
	} catch (...) {}
	sync_view_tabs();
}

void
Mesa::update_option_groups()
{
	const bool skeleton = active_tool_ == "skeleton";
	if (sound_box_) sound_box_->set_visible(sound_);
	if (more_button_) more_button_->set_visible(!sound_);
	if (sound_) {
		for (Gtk::Widget* w : { (Gtk::Widget*)options_box_, (Gtk::Widget*)bone_box_, (Gtk::Widget*)mirror_group_, (Gtk::Widget*)quality_box_ })
			if (w) w->set_visible(false);
		return;
	}
	if (quality_box_) quality_box_->set_visible(compositing_);
	if (compositing_) {
		if (options_box_) options_box_->set_visible(false);
		if (bone_box_) bone_box_->set_visible(false);
		if (mirror_group_) mirror_group_->set_visible(false);
		return;
	}
	if (options_box_) options_box_->set_visible(active_tool_ == "select" || active_tool_ == "transform");
	if (bone_box_) bone_box_->set_visible(skeleton);
	if (mirror_group_) mirror_group_->set_visible(wide_ && !skeleton);
	if (skeleton) refresh_bone_influence();
}

//! The active bone of the stage, if any
static synfig::ValueNode_Bone::Handle
active_bone()
{
	etl::loose_handle<CanvasView> cv = App::get_selected_canvas_view();
	if (!cv || !cv->get_work_area()) return synfig::ValueNode_Bone::Handle();
	return synfig::ValueNode_Bone::Handle::cast_dynamic(
		synfig::ValueNode::Handle(cv->get_work_area()->get_active_bone_value_node()));
}

void
Mesa::refresh_bone_influence()
{
	if (!influence_) return;
	synfig::ValueNode_Bone::Handle bone = active_bone();
	etl::loose_handle<CanvasView> cv = App::get_selected_canvas_view();
	influence_->set_sensitive(bool(bone));
	if (influence_->has_focus()) return;
	if (!bone || !cv) { influence_->set_text("\xe2\x80\x94"); return; }
	const synfig::Time t = cv->get_time();
	const double length = (*bone->get_link("length"))(t).get(synfig::Real());
	const double width = (*bone->get_link("width"))(t).get(synfig::Real());
	syncing_ = true;
	influence_->set_text(std::fabs(length) > 1e-9 ? synfig::strprintf("%.0f%%", 100.0*width/std::fabs(length)) : "\xe2\x80\x94");
	syncing_ = false;
}

void
Mesa::set_bone_influence(double percent)
{
	synfig::ValueNode_Bone::Handle bone = active_bone();
	etl::loose_handle<CanvasView> cv = App::get_selected_canvas_view();
	if (!bone || !cv) return;
	const synfig::Time t = cv->get_time();
	const double length = std::fabs((*bone->get_link("length"))(t).get(synfig::Real()));
	const synfig::Real width = length*percent/100.0;
	// Both ends of the bone reach as far
	synfigapp::Action::PassiveGrouper group(cv->canvas_interface()->get_instance().get(), _("Set Bone Influence"));
	for (const char* name : { "width", "tipwidth" })
		cv->canvas_interface()->change_value(
			synfigapp::ValueDesc(synfig::LinkableValueNode::Handle(bone), bone->get_link_index_from_name(name)),
			synfig::ValueBase(width));
}

namespace {
//! The sound the sound tools work on, and a frame of the scene for a time
synfig::Layer::Handle chosen_sound() { return Dock_SoundProps::scene_sound(App::get_selected_canvas_view()); }
}

Mesa::~Mesa()
{
	sound_poll_.disconnect();
}

void
Mesa::build_sound_tools(Gtk::Box& row)
{
	// Screen 11: Select, Cut, Trim, Volume, Fade, Marker, Record
	sound_tools_ = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 0));
	struct SoundTool { const char* id; const char* label; const char* icon; const char* tip; };
	const SoundTool tools[] = {
		{ "select",  N_("Select"),  "tool-select",  N_("Select") },
		{ "cut",     N_("Cut here"), "tool-cut",     N_("Cut the sound in two at the playhead") },
		{ "trim",    N_("Trim"),    "tool-trim",    N_("End the sound at the playhead") },
		{ "volume",  N_("Volume"),  "tool-volume",  N_("Volume of the sound") },
		{ "fade",    N_("Fade in/out"), "tool-fade",    N_("Fade the sound in and out") },
		{ "marker",  N_("Marker"),  "tool-marker",  N_("Put a marker at the playhead") },
		{ "record",  N_("Record"),  "tool-record",  N_("Record a speech line from the microphone, from the playhead") },
	};
	for (const SoundTool& t : tools) {
		const std::string id = t.id;
		Gtk::Button* btn = id == "select" ? Gtk::manage(new Gtk::ToggleButton()) : Gtk::manage(new Gtk::Button());
		btn->set_relief(Gtk::RELIEF_NONE);
		btn->set_focus_on_click(false);
		btn->set_valign(Gtk::ALIGN_CENTER);
		add_class(*btn, "lb-ferramenta");
		const std::string key = id == "select" ? key_label("<Actions>/mainwindow/set-tool-select") : std::string();
		btn->set_tooltip_text(key.empty() ? Glib::ustring(_(t.tip)) : Glib::ustring(_(t.tip)) + " (" + key + ")");
		auto overlay = Gtk::manage(new Gtk::Overlay());
		auto col = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 2));
		col->set_valign(Gtk::ALIGN_CENTER);
		col->pack_start(*lullaby_icons::make_icon(t.icon, 22), false, false, 0);
		auto name = Gtk::manage(new Gtk::Label(_(t.label)));
		add_class(*name, "lb-ferramenta-nome");
		col->pack_start(*name, false, false, 0);
		overlay->add(*col);
		auto keyl = Gtk::manage(new Gtk::Label(key));
		add_class(*keyl, "lb-ferramenta-tecla");
		keyl->set_halign(Gtk::ALIGN_END);
		keyl->set_valign(Gtk::ALIGN_START);
		overlay->add_overlay(*keyl);
		overlay->set_overlay_pass_through(*keyl, true);
		btn->add(*overlay);
		if (id == "record") record_label_ = name;
		if (auto toggle = dynamic_cast<Gtk::ToggleButton*>(btn)) {
			toggle->set_active(true);
			toggle->signal_toggled().connect([this, toggle]() {
				if (syncing_) return;
				syncing_ = true; toggle->set_active(true); syncing_ = false;
				select_tool("select");
			});
		} else {
			btn->signal_clicked().connect([this, id, btn]() { sound_tool(id, btn); });
		}
		sound_tools_->pack_start(*btn, false, false, 0);
		if (id == "record") record_button_ = btn;
	}
	sound_tools_->show_all();
	sound_tools_->set_no_show_all(true);
	sound_tools_->hide();
	row.pack_start(*sound_tools_, false, false, 0);
}

void
Mesa::build_sound_fields(Gtk::Box& right)
{
	// Start and length of the chosen sound, then Import Sound
	sound_box_ = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 14));
	sound_box_->set_valign(Gtk::ALIGN_END);
	auto fields = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 6));
	auto field = [this, fields](const char* label, Gtk::Entry*& entry) {
		auto col = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 2));
		auto l = Gtk::manage(new Gtk::Label(_(label)));
		l->set_halign(Gtk::ALIGN_START);
		add_class(*l, "lb-mesa-campo-nome");
		entry = Gtk::manage(new Gtk::Entry());
		add_class(*entry, "lb-mesa-campo");
		add_class(*entry, "lb-mesa-campo-som");
		entry->set_width_chars(1);
		entry->set_size_request(96, 40);
		col->pack_start(*l, false, false, 0);
		col->pack_start(*entry, false, false, 0);
		fields->pack_start(*col, false, false, 0);
	};
	field(N_("Start"), sound_start_);
	field(N_("Sound length"), sound_length_);
	auto parse = [](const Glib::ustring& text, double& out) {
		// "2,0 s" or "2.0": the number, with either decimal mark
		std::string t;
		for (char c : text.raw()) { if (c == ',') c = '.'; if ((c >= '0' && c <= '9') || c == '.' || c == '-') t += c; }
		if (t.empty()) return false;
		double v = 0, scale = 1; bool frac = false, neg = false;
		for (char c : t) {
			if (c == '-') { neg = true; continue; }
			if (c == '.') { frac = true; continue; }
			if (frac) { scale /= 10; v += (c - '0')*scale; } else v = v*10 + (c - '0');
		}
		out = neg ? -v : v;
		return true;
	};
	sound_start_->signal_activate().connect([this, parse]() {
		double frame = 0;
		etl::loose_handle<CanvasView> cv = App::get_selected_canvas_view();
		synfig::Layer::Handle l = chosen_sound();
		if (!cv || !l || !parse(sound_start_->get_text(), frame)) { sync_sound_fields(); return; }
		// Move the sound: its start and the waypoints of its volume
		const double fps = std::max(1.0, double(l->get_canvas()->rend_desc().get_frame_rate()));
		Dock_SoundProps::Shape s = Dock_SoundProps::read_shape(l);
		const double shift = std::round(frame)/fps - s.from;
		etl::loose_handle<synfigapp::CanvasInterface> ci = cv->canvas_interface();
		synfigapp::Action::PassiveGrouper group(ci->get_instance().get(), _("Move Sound"));
		const synfig::ValueBase d = l->get_param("delay");
		const double delay = d.get_type() == synfig::type_time ? double(d.get(synfig::Time())) : 0.0;
		ci->change_value(synfigapp::ValueDesc(l, "delay"), synfig::ValueBase(synfig::Time(delay + shift)), false);
		s.from += shift; s.to += shift;
		Dock_SoundProps::set_shape(cv, l, s);
		sync_sound_fields();
	});
	sound_length_->signal_activate().connect([this, parse]() {
		double seconds = 0;
		etl::loose_handle<CanvasView> cv = App::get_selected_canvas_view();
		synfig::Layer::Handle l = chosen_sound();
		if (!cv || !l || !parse(sound_length_->get_text(), seconds) || seconds <= 0) { sync_sound_fields(); return; }
		Dock_SoundProps::Shape s = Dock_SoundProps::read_shape(l);
		synfigapp::Action::PassiveGrouper group(cv->canvas_interface()->get_instance().get(), _("Trim Sound"));
		s.to = s.from + seconds;
		Dock_SoundProps::set_shape(cv, l, s);
		sync_sound_fields();
	});
	sound_box_->pack_start(*fields, false, false, 0);
	auto import = Gtk::manage(new Gtk::Button());
	import->set_relief(Gtk::RELIEF_NONE);
	import->set_focus_on_click(false);
	add_class(*import, "lb-mesa-importar");
	{
		auto in = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 8));
		in->pack_start(*lullaby_icons::make_icon("plus", 18), false, false, 0);
		in->pack_start(*Gtk::manage(new Gtk::Label(_("Import Sound"))), false, false, 0);
		import->add(*in);
	}
	import->signal_clicked().connect(sigc::mem_fun(*this, &Mesa::import_sound));
	sound_box_->pack_start(*import, false, false, 0);
	sound_box_->show_all_children();
	sound_box_->set_no_show_all(true);
	sound_box_->hide();
	right.pack_start(*sound_box_, false, false, 0);
}

void
Mesa::sync_sound_fields()
{
	if (!sound_start_ || !sound_length_ || sound_start_->has_focus() || sound_length_->has_focus()) return;
	synfig::Layer::Handle l = chosen_sound();
	if (!l) { sound_start_->set_text(""); sound_length_->set_text(""); return; }
	const double fps = std::max(1.0, double(l->get_canvas()->rend_desc().get_frame_rate()));
	const Dock_SoundProps::Shape s = Dock_SoundProps::read_shape(l);
	sound_start_->set_text(std::to_string(int(std::round(s.from*fps))));
	sound_length_->set_text(lullaby::design_number(s.to - s.from, 1) + " s");
}

void
Mesa::set_sound(bool on)
{
	if (on == sound_) return;
	sound_ = on;
	tools_row_->set_visible(!on);
	sound_tools_->set_visible(on);
	update_option_groups();
	sound_poll_.disconnect();
	if (on) {
		sync_sound_fields();
		// The fields follow the chosen sound while the Sound screen is open
		sound_poll_ = Glib::signal_timeout().connect([this]() { sync_sound_fields(); return true; }, 500);
	}
}

void
Mesa::sound_tool(const std::string& id, Gtk::Button* btn)
{
	etl::loose_handle<CanvasView> cv = App::get_selected_canvas_view();
	if (!cv) return;
	synfig::Layer::Handle l = chosen_sound();
	const synfig::Time now = cv->get_time();
	if (id == "cut" && l) Dock_SoundProps::split(cv, l, now);
	else if (id == "trim" && l) Dock_SoundProps::trim_end(cv, l, now);
	else if (id == "fade" && l) {
		// On and off: a gentle 0,3 s each way
		Dock_SoundProps::Shape s = Dock_SoundProps::read_shape(l);
		const bool off = s.fade_in > 0.05 || s.fade_out > 0.05;
		s.fade_in = s.fade_out = off ? 0.0 : 0.3;
		synfigapp::Action::PassiveGrouper group(cv->canvas_interface()->get_instance().get(), _("Fade Sound"));
		Dock_SoundProps::set_shape(cv, l, s);
	} else if (id == "volume" && l) {
		auto pop = Gtk::manage(new Gtk::Popover(*btn));
		auto row = Gtk::manage(new lullaby::SliderRow(_("Volume"), 0, 1,
			[](double v) { return lullaby::design_number(v*100, 0) + "%"; }));
		row->set_size_request(320, -1);
		row->set_border_width(12);
		row->set_value(std::min(1.0, Dock_SoundProps::read_shape(l).volume));
		synfig::Layer::LooseHandle weak = l;
		auto group = std::make_shared<std::unique_ptr<synfigapp::Action::PassiveGrouper>>();
		row->signal_changed().connect([cv, weak, group](double v, bool done) {
			synfig::Layer::Handle layer(weak);
			if (!layer) return;
			if (!*group) group->reset(new synfigapp::Action::PassiveGrouper(cv->canvas_interface()->get_instance().get(), _("Change Sound")));
			Dock_SoundProps::Shape s = Dock_SoundProps::read_shape(layer);
			s.volume = v;
			Dock_SoundProps::set_shape(cv, layer, s);
			if (done) group->reset();
		});
		pop->add(*row);
		pop->show_all_children();
		pop->signal_closed().connect([pop]() { Glib::signal_idle().connect_once([pop]() { delete pop; }); });
		pop->popup();
	} else if (id == "marker") {
		// A marker is a named keyframe: it shows on the ruler and the Xsheet
		synfig::Keyframe key(now);
		key.set_description(_("Marker"));
		if (synfigapp::Action::Handle a = synfigapp::Action::create("KeyframeAdd")) {
			a->set_param("canvas", cv->get_canvas());
			a->set_param("canvas_interface", cv->canvas_interface());
			a->set_param("keyframe", key);
			cv->canvas_interface()->get_instance()->perform_action(a);
		}
	} else if (id == "record") record();
	sync_sound_fields();
}

void
Mesa::record()
{
	etl::loose_handle<CanvasView> cv = App::get_selected_canvas_view();
	if (!cv) return;
	if (!recorder_) recorder_.reset(new SoundRecorder());
	if (recorder_->recording()) {
		recorder_->stop([this](bool ok) {
			if (record_label_) record_label_->set_text(_("Record"));
			if (record_button_) record_button_->get_style_context()->remove_class("gravando");
			etl::loose_handle<CanvasView> view = App::get_selected_canvas_view();
			if (!ok || !view) return;
			const double fps = std::max(1.0, double(view->get_canvas()->rend_desc().get_frame_rate()));
			synfigapp::SoundManager::instance().import_sound_layer(*view->canvas_interface(), recorder_->file(),
				record_frame_, -1, fps);
		});
		return;
	}
	// Next to the scene, or in Lullaby's folder for a scene not saved yet
	std::string folder = Glib::path_get_dirname(cv->get_canvas()->get_file_name());
	if (folder.empty() || folder == "." || !Glib::file_test(folder, Glib::FILE_TEST_IS_DIR))
		folder = synfigapp::Main::get_user_app_directory().u8string();
	std::string file;
	for (int n = 1; n < 1000; ++n) {
		file = Glib::build_filename(folder, synfig::strprintf("gravacao-%d.wav", n));
		if (!Glib::file_test(file, Glib::FILE_TEST_EXISTS)) break;
	}
	std::string error;
	record_frame_ = int(std::round(cv->get_time()*cv->get_canvas()->rend_desc().get_frame_rate()));
	if (!recorder_->start(file, error)) {
		App::dialog_message_1b("WARNING", _("Could not record"), error, _("Close"));
		return;
	}
	if (record_label_) record_label_->set_text(_("Stop"));
	if (record_button_) record_button_->get_style_context()->add_class("gravando");
}

void
Mesa::import_sound()
{
	etl::loose_handle<CanvasView> cv = App::get_selected_canvas_view();
	if (!cv) return;
	auto chooser = Gtk::FileChooserNative::create(_("Import Sound"), Gtk::FILE_CHOOSER_ACTION_OPEN, _("Import"), _("Cancel"));
	auto filter = Gtk::FileFilter::create();
	filter->set_name(_("Sound files"));
	for (const char* ext : { "*.wav", "*.ogg", "*.mp3", "*.aif", "*.aiff", "*.flac" }) filter->add_pattern(ext);
	chooser->add_filter(filter);
	chooser->set_modal(true);
	if (Gtk::Window* top = dynamic_cast<Gtk::Window*>(get_toplevel())) chooser->set_transient_for(*top);
	chooser->signal_response().connect([chooser, cv](int response) {
		if (response != Gtk::RESPONSE_ACCEPT || !cv) return;
		const double fps = std::max(1.0, double(cv->get_canvas()->rend_desc().get_frame_rate()));
		const int frame = int(std::round(cv->get_time()*fps));
		synfigapp::SoundManager::instance().import_sound_layer(*cv->canvas_interface(), chooser->get_filename(), frame, -1, fps);
	});
	chooser->show();
	import_chooser_ = chooser;
}

void
Mesa::set_compositing(bool on)
{
	if (on == compositing_) return;
	compositing_ = on;
	for (Gtk::Widget* w : drawing_tools_) w->set_visible(!on);
	for (Gtk::Widget* w : compositing_tools_) w->set_visible(on);
	// Depth comes first; Timeline then joins the row in the middle
	auto depth = view_tabs_.find("depth_view"), timeline = view_tabs_.find("timeline");
	if (depth != view_tabs_.end()) depth->second->set_visible(on);
	if (timeline != view_tabs_.end()) {
		auto ctx = timeline->second->get_style_context();
		if (on) { ctx->remove_class("primeiro"); ctx->add_class("meio"); }
		else { ctx->remove_class("meio"); ctx->add_class("primeiro"); }
	}
	if (on) sync_preview_quality();
	update_option_groups();
}

void
Mesa::set_preview_quality(int quality)
{
	etl::loose_handle<CanvasView> cv = App::get_selected_canvas_view();
	if (!cv || !cv->get_work_area()) return;
	WorkArea* wa = cv->get_work_area();
	if (quality == 2) wa->set_low_resolution_flag(false);
	else {
		wa->set_low_res_pixel_size(quality == 0 ? 4 : 2);
		wa->set_low_resolution_flag(true);
	}
	sync_preview_quality();
}

void
Mesa::sync_preview_quality()
{
	etl::loose_handle<CanvasView> cv = App::get_selected_canvas_view();
	int q = 2;
	if (cv && cv->get_work_area() && cv->get_work_area()->get_low_resolution_flag())
		q = cv->get_work_area()->get_low_res_pixel_size() >= 4 ? 0 : 1;
	for (int i = 0; i < int(quality_buttons_.size()); ++i) {
		auto ctx = quality_buttons_[i]->get_style_context();
		if (i == q) ctx->add_class("ativo"); else ctx->remove_class("ativo");
	}
}

void
Mesa::compositing_tool(const std::string& id)
{
	etl::loose_handle<CanvasView> cv = App::get_selected_canvas_view();
	if (!cv) return;
	auto select = [cv](const synfig::Layer::Handle& l) {
		if (!l) return;
		cv->get_selection_manager()->clear_selected_layers();
		cv->get_selection_manager()->set_selected_layer(l);
	};
	if (id == "mask") {
		// A polygon that keeps only what is inside it: alpha over, inverted. The polygon
		// tool's own options come back when another tool is chosen.
		synfigapp::Settings& s = synfigapp::Main::settings();
		if (!mask_settings_saved_) {
			for (const char* key : { "polygon.blend", "polygon.invert", "polygon.layer_polygon", "polygon.layer_region",
			                         "polygon.layer_outline", "polygon.layer_advanced_outline" })
				saved_mask_settings_[key] = s.get_value(key);
			mask_settings_saved_ = true;
		}
		s.set_value("polygon.blend", synfig::strprintf("%d", int(synfig::Color::BLEND_ALPHA_OVER)));
		s.set_value("polygon.invert", "1");
		s.set_value("polygon.layer_polygon", "1");
		for (const char* key : { "polygon.layer_region", "polygon.layer_outline", "polygon.layer_advanced_outline" })
			s.set_value(key, "0");
		activate_state("polygon");
		return;
	}
	synfig::Layer::Handle layer;
	if (id == "camera") {
		layer = Dock_CameraProps::scene_camera(cv->get_canvas());
		if (!layer) layer = Dock_CameraProps::add_camera(cv);
	} else if (id == "particles") {
		layer = Dock_CameraProps::scene_particles(cv);
		if (!layer) layer = Dock_CameraProps::add_particles(cv);
		if (App::dock_manager)
			try {
				if (auto d = dynamic_cast<Dock_CameraProps*>(&App::dock_manager->find_dockable("camera_props"))) d->show_particles(true);
			} catch (...) {}
	} else if (id == "light") {
		// A soft warm light, added at the middle of the stage, ready to move
		etl::loose_handle<synfigapp::CanvasInterface> ci = cv->canvas_interface();
		synfigapp::Action::PassiveGrouper group(ci->get_instance().get(), _("Add Light"));
		int depth = 0;
		if (synfig::Layer::Handle sel = cv->get_selection_manager()->get_selected_layer())
			if (sel->get_canvas() == cv->get_canvas()) depth = std::max(0, sel->get_depth());
		layer = ci->add_layer_to("radial_gradient", cv->get_canvas(), depth);
		if (layer) {
			synfig::Color warm(1.0f, 0.86f, 0.55f, 0.9f), clear = warm;
			clear.set_a(0);
			auto set = [&](const char* p, const synfig::ValueBase& v) { ci->change_value(synfigapp::ValueDesc(layer, p), v); };
			set("gradient", synfig::ValueBase(synfig::Gradient(warm, clear)));
			set("center", synfig::ValueBase(synfig::Point(0, 0)));
			set("radius", synfig::ValueBase(synfig::Real(1.5)));
			set("blend_method", synfig::ValueBase(int(synfig::Color::BLEND_ADD)));
			if (synfigapp::Action::Handle desc = synfigapp::Action::create("LayerSetDesc")) {
				desc->set_param("canvas", cv->get_canvas());
				desc->set_param("canvas_interface", ci);
				desc->set_param("layer", layer);
				desc->set_param("new_description", synfig::String(_("Lamp")));
				ci->get_instance()->perform_action(desc);
			}
		}
	}
	select(layer);
	// Move it with Transform; the button of this tool stays lit
	pending_tool_ = id;
	activate_state("normal");
}

void
Mesa::activate_state(const std::string& state)
{
	if (auto sm = App::get_state_manager())
		if (auto act = sm->get_action_group()->get_action("set-state-" + state)) {
			act->activate();
			sync_tool(state);
			return;
		}
	if (App::dock_toolbox) App::dock_toolbox->change_state(state);
}

void
Mesa::restore_mask_settings()
{
	mask_settings_saved_ = false;
	auto saved = saved_mask_settings_;
	// After the polygon tool has written its options on leaving
	Glib::signal_idle().connect_once([saved]() {
		for (const auto& kv : saved) synfigapp::Main::settings().set_value(kv.first, kv.second);
	});
}

void
Mesa::set_rig(bool rig)
{
	if (rig == rig_) return;
	rig_ = rig;
	if (rig) {
		// After the layout is in place: the split must have its size first
		Glib::signal_timeout().connect_once([this]() {
			if (!rig_) return;
			set_collapsed(true);
			sync_view_tabs();
		}, 150);
	} else if (collapsed_ && !(App::main_window && App::main_window->side_panel_shows("xsheet"))) {
		set_collapsed(false);
	}
	sync_view_tabs();
}

void
Mesa::set_wide(bool wide)
{
	wide_ = wide;
	if (wide) get_style_context()->add_class("largo"); else get_style_context()->remove_class("largo");
	if (tools_bar_) tools_bar_->set_size_request(-1, wide ? 80 : 64);
	if (transport_bar_) {
		transport_bar_->set_size_request(-1, wide ? 68 : 52);
		transport_bar_->set_spacing(wide ? 16 : 10);
	}
	if (play_icon_) play_icon_->set_size_request(wide ? 60 : 48, wide ? 60 : 48);
	if (counter_) counter_->set_size_request(wide ? 148 : 112, -1);
	if (view_tabs_box_) view_tabs_box_->set_margin_start(wide ? 12 : 0);
	// The drawing bar: screen 06 is 1920 wide; on small windows it keeps to the compact sizes
	if (drawing_bar_) drawing_bar_->set_size_request(-1, wide ? 88 : 64);
	if (size_slider_) size_slider_->set_size_request(wide ? 190 : 110, 40);
	if (opacity_slider_) opacity_slider_->set_size_request(wide ? 150 : 90, 40);
	if (sliders_box_) sliders_box_->set_spacing(wide ? 32 : 14);
	// Wide: the key follows the name ("Pincel H"); compact: it sits in the corner
	for (const ToolLabels& t : tool_labels_) {
		if (wide && !t.key_text.empty())
			t.name->set_markup(Glib::Markup::escape_text(t.label) + " <span weight=\"normal\" alpha=\"80%\">" + Glib::Markup::escape_text(t.key_text) + "</span>");
		else
			t.name->set_text(t.label);
		t.key->set_visible(!wide);
	}
	// Wide: labels over the entries, and two more fields and buttons
	for (Gtk::Box* f : fields_) {
		f->set_orientation(wide ? Gtk::ORIENTATION_VERTICAL : Gtk::ORIENTATION_HORIZONTAL);
		f->set_spacing(wide ? 2 : 8);
		std::vector<Gtk::Widget*> kids = f->get_children();
		if (kids.size() >= 2) {
			kids[0]->set_valign(wide ? Gtk::ALIGN_END : Gtk::ALIGN_CENTER);
			kids[1]->set_size_request(wide ? 80 : 64, 40);
		}
	}
	for (Gtk::Widget* w : wide_only_) w->set_visible(wide);
	update_option_groups();
	for (Gtk::Widget* w : lowered_) {
		w->set_valign(wide ? Gtk::ALIGN_END : Gtk::ALIGN_CENTER);
	}
	if (options_box_) options_box_->get_parent()->set_valign(Gtk::ALIGN_CENTER);
}

namespace {

//! The design's slider: a 20 px pill track, the value in blue and a 6 x 40 cream handle
class PillSlider : public Gtk::DrawingArea
{
public:
	PillSlider(int width, double value) : value_(value)
	{
		set_size_request(width, 40);
		set_valign(Gtk::ALIGN_CENTER);
		add_events(Gdk::BUTTON_PRESS_MASK | Gdk::BUTTON_RELEASE_MASK | Gdk::POINTER_MOTION_MASK);
		drag_ = Gtk::GestureDrag::create(*this);
		drag_->signal_drag_begin().connect([this](double x, double) { start_x_ = x; move_to(x, false); });
		drag_->signal_drag_update().connect([this](double dx, double) { move_to(start_x_ + dx, false); });
		drag_->signal_drag_end().connect([this](double dx, double) { move_to(start_x_ + dx, true); });
	}
	double get_value() const { return value_; }
	void set_value(double v) { value_ = std::max(0.0, std::min(1.0, v)); queue_draw(); }
	//! The value moved; the flag is true when the drag ends
	sigc::signal<void, bool>& signal_changed() { return signal_changed_; }

protected:
	bool on_draw(const Cairo::RefPtr<Cairo::Context>& cr) override
	{
		auto ctx = get_style_context();
		auto colour = [&](const char* name, const char* fallback) {
			Gdk::RGBA c;
			if (!ctx->lookup_color(name, c)) c.set(fallback);
			return c;
		};
		const double w = get_allocated_width(), h = get_allocated_height();
		const double top = (h - 20) / 2;
		auto pill = [&](double x0, double x1, double rl, double rr) {
			cr->begin_new_sub_path();
			cr->arc(x1 - rr, top + rr, rr, -M_PI/2, 0);
			cr->arc(x1 - rr, top + 20 - rr, rr, 0, M_PI/2);
			cr->arc(x0 + rl, top + 20 - rl, rl, M_PI/2, M_PI);
			cr->arc(x0 + rl, top + rl, rl, M_PI, 3*M_PI/2);
			cr->close_path();
		};
		Gdk::RGBA track = colour("lb_controle", "#29454E"), fill = colour("lb_azul", "#73A7B3"),
		          knob = colour("lb_texto", "#FFF7EE");
		pill(0, w, 10, 10);
		Gdk::Cairo::set_source_rgba(cr, track);
		cr->fill();
		const double hx = 3 + value_ * (w - 6);
		const double fill_w = std::max(0.0, hx - 0.02*w);
		if (fill_w > 10) {
			pill(0, fill_w, 10, 4);
			Gdk::Cairo::set_source_rgba(cr, fill);
			cr->fill();
		}
		cr->begin_new_sub_path();
		cr->arc(hx, top - 10 + 3, 3, M_PI, 2*M_PI);
		cr->arc(hx, top + 30 - 3, 3, 0, M_PI);
		cr->close_path();
		Gdk::Cairo::set_source_rgba(cr, knob);
		cr->fill();
		return true;
	}

private:
	double value_;
	double start_x_ = 0;
	Glib::RefPtr<Gtk::GestureDrag> drag_;
	sigc::signal<void, bool> signal_changed_;

	void move_to(double x, bool final)
	{
		const double w = std::max(1, get_allocated_width() - 6);
		set_value((x - 3) / w);
		signal_changed_.emit(final);
	}
};

const double kMaxStroke = 40.0; //!< px at the end of the Size slider (12 px sits at 28%)

} // namespace

void
Mesa::build_drawing_row()
{
	// Screen 06: [drawing tools] [Size, Opacity] [< frame >, Onion skin, Show All Tab]
	auto bar = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 0));
	add_class(*bar, "lb-mesa-desenho");
	bar->set_size_request(-1, 88);
	drawing_bar_ = bar;

	auto tools = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 0));
	tools->set_valign(Gtk::ALIGN_CENTER);
	for (const char* want : { "pencil", "brush", "eraser", "fill", "eyedrop" }) {
		for (const ToolDef& t : kTools) {
			if (std::string(t.id) != want) continue;
			const std::string id = t.id;
			auto btn = Gtk::manage(new Gtk::ToggleButton());
			btn->set_relief(Gtk::RELIEF_NONE);
			btn->set_focus_on_click(false);
			btn->set_valign(Gtk::ALIGN_CENTER);
			add_class(*btn, "lb-ferramenta");
			add_class(*btn, "desenho");
			const std::string key = key_label("<Actions>/action_group_state_manager/set-state-" + std::string(t.state));
			btn->set_tooltip_text(key.empty() ? Glib::ustring(_(t.label)) : Glib::ustring(_(t.label)) + " (" + key + ")");
			auto col = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 4));
			col->set_valign(Gtk::ALIGN_CENTER);
			col->pack_start(*lullaby_icons::make_icon(t.icon, 25), false, false, 0);
			auto name = Gtk::manage(new Gtk::Label());
			add_class(*name, "lb-ferramenta-nome");
			name->set_markup(Glib::Markup::escape_text(_(t.label)) + (key.empty() ? "" :
				" <span weight=\"normal\" alpha=\"80%\">" + Glib::Markup::escape_text(key) + "</span>"));
			col->pack_start(*name, false, false, 0);
			btn->add(*col);
			btn->signal_toggled().connect([this, btn, id]() {
				if (syncing_) return;
				if (!btn->get_active()) { syncing_ = true; btn->set_active(true); syncing_ = false; return; }
				select_tool(id);
			});
			draw_buttons_[id] = btn;
			tools->pack_start(*btn, false, false, 0);
		}
	}
	bar->pack_start(*tools, false, false, 0);

	// Size (the width of new lines and brush strokes) and Opacity (of new strokes)
	auto sliders = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 32));
	sliders->set_halign(Gtk::ALIGN_CENTER);
	sliders->set_valign(Gtk::ALIGN_CENTER);
	auto slider_group = [&](const char* label, int width, PillSlider*& slider, Gtk::Label*& value) {
		auto box = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 12));
		auto l = Gtk::manage(new Gtk::Label(_(label)));
		add_class(*l, "lb-mesa-rotulo");
		box->pack_start(*l, false, false, 0);
		slider = Gtk::manage(new PillSlider(width, 0.0));
		slider->set_tooltip_text(_(label));
		box->pack_start(*slider, false, false, 0);
		value = Gtk::manage(new Gtk::Label());
		add_class(*value, "lb-desenho-valor");
		value->set_size_request(48, -1);
		value->set_xalign(0);
		box->pack_start(*value, false, false, 0);
		sliders->pack_start(*box, false, false, 0);
	};
	PillSlider* size = nullptr;
	PillSlider* opacity = nullptr;
	slider_group(N_("Size"), 190, size, size_value_);
	slider_group(N_("Opacity"), 150, opacity, opacity_value_);
	size_slider_ = size;
	opacity_slider_ = opacity;
	sliders_box_ = sliders;
	size->signal_changed().connect([this, size](bool) {
		const double px = std::max(1.0, std::round(size->get_value() * kMaxStroke));
		synfigapp::Main::set_bline_width(synfig::Distance(px, synfig::Distance::SYSTEM_PIXELS));
		size_value_->set_text(synfig::strprintf(_("%d px"), (int)px));
	});
	synfigapp::Main::signal_bline_width_changed().connect(sigc::mem_fun(*this, &Mesa::refresh_drawing));
	const double start_opacity = synfigapp::Main::settings().get_value("brush.opacity", 1.0);
	opacity->set_value(start_opacity);
	opacity_value_->set_text(synfig::strprintf("%d%%", (int)std::round(start_opacity*100)));
	opacity->signal_changed().connect([this, opacity](bool final) {
		const double v = std::round(opacity->get_value() * 100) / 100;
		opacity_value_->set_text(synfig::strprintf("%d%%", (int)std::round(v*100)));
		if (!final) return;
		// Brush strokes read it as they start; the Pencil reads it when chosen
		synfigapp::Main::settings().set_value("brush.opacity", v);
		etl::loose_handle<CanvasView> cv = App::get_selected_canvas_view();
		const bool pencil = cv && std::string(cv->get_smach().get_state_name()) == "draw";
		if (pencil) cv->get_smach().egress();
		synfigapp::Main::settings().set_value("draw.opacity", v);
		if (pencil) select_tool("pencil");
	});
	bar->pack_start(*sliders, true, true, 0);

	// Frame: previous, number, next; then Onion skin and Show All
	auto right = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 14));
	right->set_valign(Gtk::ALIGN_CENTER);
	auto stepper = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 3));
	auto step = [&](const char* icon, const char* tip, const char* action, const char* shape) {
		auto b = Gtk::manage(new Gtk::Button());
		b->set_relief(Gtk::RELIEF_NONE);
		b->set_focus_on_click(false);
		add_class(*b, "lb-passo");
		add_class(*b, "desenho");
		add_class(*b, shape);
		b->set_tooltip_text(_(tip));
		b->add(*lullaby_icons::make_icon(icon, 20));
		const std::string a = action;
		b->signal_clicked().connect([a]() {
			etl::loose_handle<CanvasView> cv = App::get_selected_canvas_view();
			if (cv) cv->activate_action(a);
		});
		return b;
	};
	stepper->pack_start(*step("prev-frame", N_("Previous Frame"), "seek-prev-frame", "primeiro"), false, false, 0);
	draw_frame_ = Gtk::manage(new Gtk::Label("0"));
	add_class(*draw_frame_, "lb-desenho-quadro");
	stepper->pack_start(*draw_frame_, false, false, 0);
	stepper->pack_start(*step("next-frame", N_("Next Frame"), "seek-next-frame", "ultimo"), false, false, 0);
	right->pack_start(*stepper, false, false, 0);

	draw_onion_ = Gtk::manage(new Gtk::ToggleButton(_("Onion skin")));
	draw_onion_->set_relief(Gtk::RELIEF_NONE);
	draw_onion_->set_focus_on_click(false);
	add_class(*draw_onion_, "lb-mesa-pilula");
	add_class(*draw_onion_, "desenho");
	draw_onion_->set_tooltip_text(_("Show Onion Skin"));
	draw_onion_->signal_toggled().connect([this]() {
		if (syncing_) return;
		etl::loose_handle<CanvasView> cv = App::get_selected_canvas_view();
		if (cv && cv->get_work_area() && cv->get_work_area()->get_onion_skin() != draw_onion_->get_active())
			cv->activate_action("toggle-onion-skin");
	});
	right->pack_start(*draw_onion_, false, false, 0);

	auto all = Gtk::manage(new Gtk::Button());
	all->set_relief(Gtk::RELIEF_NONE);
	all->set_focus_on_click(false);
	add_class(*all, "lb-mesa-pilula");
	add_class(*all, "desenho");
	all->set_tooltip_text(_("Show the whole window again (Tab)"));
	{
		auto box = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 8));
		box->pack_start(*lullaby_icons::make_icon("fullscreen", 20), false, false, 0);
		auto l = Gtk::manage(new Gtk::Label());
		l->set_markup(Glib::Markup::escape_text(_("Show All")) + " <span alpha=\"80%\">Tab</span>");
		box->pack_start(*l, false, false, 0);
		all->add(*box);
	}
	all->signal_clicked().connect([this]() { signal_show_all_.emit(); });
	right->pack_start(*all, false, false, 0);
	bar->pack_end(*right, false, false, 0);

	pack_start(*bar, false, false, 0);
	refresh_drawing();
}

void
Mesa::refresh_drawing()
{
	if (!size_slider_) return;
	const double px = synfigapp::Main::get_bline_width().get(synfig::Distance::SYSTEM_PIXELS, synfig::RendDesc());
	static_cast<PillSlider*>(size_slider_)->set_value(std::min(1.0, px / kMaxStroke));
	size_value_->set_text(synfig::strprintf(_("%d px"), (int)std::round(px)));
	etl::loose_handle<CanvasView> cv = App::get_selected_canvas_view();
	if (draw_onion_ && cv && cv->get_work_area()) {
		syncing_ = true;
		draw_onion_->set_active(cv->get_work_area()->get_onion_skin());
		syncing_ = false;
	}
}

void
Mesa::set_drawing(bool drawing)
{
	if (drawing == drawing_) return;
	drawing_ = drawing;
	if (tools_bar_) tools_bar_->set_visible(!drawing);
	if (transport_bar_) transport_bar_->set_visible(!drawing);
	drawing_bar_->set_visible(drawing);
	if (drawing) {
		refresh_drawing();
		bool drawing_tool = false;
		for (auto& kv : draw_buttons_) drawing_tool = drawing_tool || kv.second->get_active();
		if (!drawing_tool) Glib::signal_idle().connect_once([this]() { if (drawing_) select_tool("brush"); });
	}
	if (content_) content_->set_visible(!drawing && !collapsed_);
	bottom_space_->set_visible(false);
	// The split above leaves the bar its natural height
	if (auto paned = dynamic_cast<Gtk::Paned*>(get_parent())) {
		if (drawing) {
			if (!collapsed_) saved_position_ = paned->get_position();
			Glib::signal_idle().connect_once([this, paned]() {
				int min_h = 0, nat_h = 0;
				get_preferred_height(min_h, nat_h);
				paned->set_position(paned->get_allocated_height() - min_h - paned->get_handle_window()->get_height());
				// The handle's input window is wider than the gap it draws: take up the rest
				Glib::signal_timeout().connect_once([this, paned, min_h]() {
					const int extra = get_allocated_height() - min_h;
					if (drawing_ && extra != 0) paned->set_position(paned->get_position() + extra);
				}, 60);
			});
		} else if (saved_position_ > 0 && !collapsed_) {
			paned->set_position(saved_position_);
		}
	}
}

void
Mesa::set_collapsed(bool collapsed)
{
	if (collapsed == collapsed_ || !content_) return;
	collapsed_ = collapsed;
	Gtk::Paned* paned = dynamic_cast<Gtk::Paned*>(get_parent());
	if (collapsed) {
		if (paned) saved_position_ = paned->get_position();
		content_->hide();
		bottom_space_->show();
		if (paned) {
			int minimum = 0, natural = 0;
			get_preferred_height(minimum, natural);
			paned->set_position(std::max(0, paned->get_allocated_height() - minimum));
		}
	} else {
		content_->show();
		bottom_space_->hide();
		if (paned && saved_position_ > 0) paned->set_position(saved_position_);
	}
}

void
Mesa::on_side_panel_hidden()
{
	if (!collapsed_) return;
	DockBook* book = dynamic_cast<DockBook*>(content_);
	if (rig_) {
		// Rig: the mesa is short for the nodes, not for an Xsheet beside the stage
		try {
			if (!book || App::dock_manager->find_dockable("xsheet").get_parent() == book) return;
		} catch (...) { return; }
	}
	set_collapsed(false);
	try {
		Dockable& xsheet = App::dock_manager->find_dockable("xsheet");
		if (book && xsheet.get_parent() != book) {
			book->add(xsheet);
			book->set_current_page(0);
		}
	} catch (...) {}
	sync_view_tabs();
}

void
Mesa::sync_view_tabs()
{
	std::string current;
	if (collapsed_)
		current = rig_ ? "node_view" : "xsheet";
	else if (DockBook* book = dynamic_cast<DockBook*>(content_))
		if (Dockable* d = dynamic_cast<Dockable*>(book->get_nth_page(book->get_current_page())))
			current = d->get_name();
	syncing_ = true;
	for (auto& kv : view_tabs_)
		kv.second->set_active(kv.first == current);
	syncing_ = false;
}

void
Mesa::on_canvas_view_focus(etl::loose_handle<CanvasView> view)
{
	if (drawing_) Glib::signal_idle().connect_once([this]() { refresh_drawing(); });
	time_connection_.disconnect();
	bounds_connection_.disconnect();
	if (view) {
		time_connection_ = view->time_model()->signal_time_changed().connect(sigc::mem_fun(*this, &Mesa::refresh_time));
		bounds_connection_ = view->time_model()->signal_changed().connect(sigc::mem_fun(*this, &Mesa::refresh_time));
	}
	refresh_time();
}

void
Mesa::refresh_time()
{
	etl::loose_handle<CanvasView> cv = App::get_selected_canvas_view();
	if (!cv) {
		frame_->set_text("0");
		frame_total_->set_text("");
		range_->hide();
		return;
	}
	etl::handle<TimeModel> tm = cv->time_model();
	const float fps = tm->get_frame_rate();
	frame_->set_text(synfig::strprintf("%d", frame_of(tm->get_time(), fps)));
	if (draw_frame_) draw_frame_->set_text(frame_->get_text());
	frame_total_->set_text(synfig::strprintf(_("of %d"), frame_of(tm->get_upper(), fps)));
	if (tm->get_play_bounds_enabled()) {
		range_->set_text(synfig::strprintf(_("Range %d to %d"),
			frame_of(tm->get_play_bounds_lower(), fps), frame_of(tm->get_play_bounds_upper(), fps)));
		range_->show();
	} else {
		range_->hide();
	}
	syncing_ = true;
	loop_->set_active(tm->get_play_repeat());
	syncing_ = false;
}

bool
Mesa::on_timer()
{
	if (!get_mapped()) return true;
	etl::loose_handle<CanvasView> cv = App::get_selected_canvas_view();
	const bool playing = cv && cv->is_playing();
	if (playing != playing_) {
		playing_ = playing;
		play_icon_->queue_draw();
	}
	if (!playing && options_box_->get_visible())
		for (Gtk::Widget* w : options_box_->get_children())
			if (auto f = static_cast<std::function<void()>*>(w->get_data("lb-refresh")))
				(*f)();
	return true;
}
