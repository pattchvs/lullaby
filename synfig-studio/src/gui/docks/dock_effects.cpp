/* === S Y N F I G ========================================================= */
/*!	\file docks/dock_effects.cpp
**	\brief Effects: the Pérola Compositing screen's list of scene effects
**
**	\legal
**	Copyright (c) 2026 Lullaby contributors
**
**	This file is part of Lullaby, a fork of Synfig Studio.
**
**	Lullaby is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**	\endlegal
*/

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include <gui/docks/dock_effects.h>

#include <cmath>
#include <set>

#include <gdkmm/general.h>
#include <glibmm/main.h>
#include <gtkmm/drawingarea.h>
#include <gtkmm/switch.h>
#include <gtkmm/viewport.h>

#include <gui/canvasview.h>
#include <gui/localization.h>
#include <gui/lullaby_icons.h>
#include <gui/lullaby_slider.h>
#include <synfig/canvas.h>
#include <synfig/color.h>
#include <synfig/gradient.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/selectionmanager.h>
#include <synfigapp/value_desc.h>

#endif

using namespace synfig;
using namespace studio;

namespace {

void add_class(Gtk::Widget& w, const char* c) { w.get_style_context()->add_class(c); }

const char* kBadge48 = "M24.0 1.0L25.3 1.3L26.6 2.0L27.7 2.9L28.7 4.0L29.7 4.8L30.8 5.4L31.9 5.6L33.2 5.6L34.7 5.5L36.2 5.5L37.6 5.7L38.8 6.4L39.6 7.4L40.1 8.8L40.4 10.3L40.5 11.7L40.7 13.0L41.1 14.1L41.9 15.0L42.9 15.8L44.1 16.7L45.3 17.6L46.2 18.7L46.7 20.0L46.6 21.4L46.2 22.7L45.4 24.0L44.6 25.2L43.9 26.3L43.5 27.4L43.5 28.6L43.7 29.9L44.1 31.3L44.4 32.8L44.4 34.2L43.9 35.5L43.0 36.5L41.8 37.3L40.4 37.7L39.0 38.1L37.7 38.5L36.7 39.2L35.9 40.0L35.3 41.2L34.7 42.5L34.0 43.8L33.0 44.9L31.9 45.6L30.5 45.8L29.1 45.6L27.7 45.1L26.4 44.4L25.2 44.0L24.0 43.8L22.8 44.0L21.6 44.4L20.3 45.1L18.9 45.6L17.5 45.8L16.1 45.6L15.0 44.9L14.0 43.8L13.3 42.5L12.7 41.2L12.1 40.0L11.3 39.2L10.3 38.5L9.0 38.1L7.6 37.7L6.2 37.3L5.0 36.5L4.1 35.5L3.6 34.2L3.6 32.8L3.9 31.3L4.3 29.9L4.5 28.6L4.5 27.4L4.1 26.3L3.4 25.2L2.6 24.0L1.8 22.7L1.4 21.4L1.3 20.0L1.8 18.7L2.7 17.6L3.9 16.7L5.1 15.8L6.1 15.0L6.9 14.1L7.3 13.0L7.5 11.7L7.6 10.3L7.9 8.8L8.4 7.4L9.2 6.4L10.4 5.7L11.8 5.5L13.3 5.5L14.8 5.6L16.1 5.6L17.2 5.4L18.3 4.8L19.3 4.0L20.3 2.9L21.4 2.0L22.7 1.3Z";

//! Filters always count as effects; colour and gradient layers only when they tint or light
//! what is below (a blend other than Composite), so a background is not an effect
const std::set<String> kFilters = {
	"colorcorrect", "lullaby_glow", "blur", "radial_blur", "halftone2", "halftone3", "lumakey",
	"chromakey", "clamp", "shade", "bevel", "noise_distort", "twirl", "spherize", "inside_out",
	"stretch", "warp", "curve_warp" };
const std::set<String> kLights = { "solid_color", "linear_gradient", "radial_gradient", "conical_gradient" };

int blend_of(const Layer::Handle& l)
{
	return l->get_param_list().count("blend_method") ? l->get_param("blend_method").get(int()) : -1;
}

const char* icon_of(const Layer::Handle& l)
{
	const String n = l->get_name();
	if (n == "solid_color" || n == "colorcorrect") return "fx-night";
	if (n == "linear_gradient" || n == "blur" || n == "radial_blur") return "fx-fog";
	if (n == "lullaby_glow") return "fx-glow";
	if (n == "radial_gradient") return blend_of(l) == Color::BLEND_ADD ? "fx-glow" : "fx-vignette";
	return "fx-vignette";
}

//! Units of the scene in a pixel of the image
double unit_of_pixel(const Canvas::Handle& c)
{
	const double pw = c ? std::fabs(c->rend_desc().get_pw()) : 0.0;
	return pw > 1e-12 ? pw : 1.0/60.0;
}

std::string percent(double v) { return lullaby::design_number(std::round(v*100), 0) + "%"; }
std::string pixels(double v) { return lullaby::design_number(std::round(v), 0) + " px"; }

//! A slider of an effect: which parameter, its range, how it shows
struct Spec {
	const char* label;
	const char* param;
	double lo, hi;
	enum Kind { AMOUNT, DISTANCE, VECTOR_DISTANCE, REAL, SCALE } kind;
};

std::vector<Spec> specs_of(const Layer::Handle& l)
{
	const String n = l->get_name();
	if (n == "lullaby_glow")    return { { N_("Intensity"), "amount", 0, 1, Spec::AMOUNT }, { N_("Softness"), "softness", 0, 200, Spec::DISTANCE } };
	if (n == "colorcorrect")    return { { N_("Brightness"), "brightness", -0.5, 0.5, Spec::REAL }, { N_("Contrast"), "contrast", 0, 2, Spec::SCALE } };
	if (n == "linear_gradient") return { { N_("Density"), "amount", 0, 1, Spec::AMOUNT } };
	if (n == "radial_gradient") return { { N_("Strength"), "amount", 0, 1, Spec::AMOUNT }, { N_("Size"), "radius", 20, 1600, Spec::DISTANCE } };
	if (n == "blur")            return { { N_("Size"), "size", 0, 100, Spec::VECTOR_DISTANCE } };
	if (n == "solid_color")     return { { N_("Strength"), "amount", 0, 1, Spec::AMOUNT } };
	if (l->get_param_list().count("amount")) return { { N_("Amount"), "amount", 0, 1, Spec::AMOUNT } };
	return {};
}

} // namespace

bool
Dock_Effects::is_effect(const Layer::Handle& l)
{
	if (!l) return false;
	const String n = l->get_name();
	if (kFilters.count(n)) return true;
	if (kLights.count(n)) {
		const int b = blend_of(l);
		return b != Color::BLEND_COMPOSITE && b != Color::BLEND_STRAIGHT && b != Color::BLEND_BEHIND && b >= 0;
	}
	return false;
}

Dock_Effects::Dock_Effects():
	Dock_CanvasSpecific("effects", _("Effects"), "layer_icon"),
	box_(Gtk::ORIENTATION_VERTICAL, 8)
{
	add_class(box_, "lb-efeitos");
	auto head = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 8));
	head->set_margin_start(8);
	head->set_margin_end(6);
	head->set_margin_bottom(4);
	auto title = Gtk::manage(new Gtk::Label(_("Effects")));
	add_class(*title, "lb-painel-titulo");
	auto scope = Gtk::manage(new Gtk::Label(_("Whole scene")));
	add_class(*scope, "lb-efeitos-escopo");
	head->pack_start(*title, false, false, 0);
	head->pack_end(*scope, false, false, 0);
	box_.pack_start(*head, false, false, 0);

	auto scroll = Gtk::manage(new Gtk::ScrolledWindow());
	scroll->set_policy(Gtk::POLICY_NEVER, Gtk::POLICY_AUTOMATIC);
	list_ = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 8));
	scroll->add(*list_);
	if (auto vp = dynamic_cast<Gtk::Viewport*>(scroll->get_child())) vp->set_shadow_type(Gtk::SHADOW_NONE);
	box_.pack_start(*scroll, true, true, 0);

	empty_ = Gtk::manage(new Gtk::Label(_("No effects yet. Add one to change the light and the colour of the whole scene.")));
	empty_->set_line_wrap(true);
	empty_->set_max_width_chars(34);
	empty_->set_xalign(0);
	empty_->set_margin_start(8);
	add_class(*empty_, "lb-efeitos-vazio");

	// Blend of the chosen effect: Normal | Add | Screen | Multiply
	auto bottom = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 10));
	blend_title_ = Gtk::manage(new Gtk::Label());
	blend_title_->set_xalign(0);
	blend_title_->set_margin_start(8);
	add_class(*blend_title_, "lb-efeitos-escopo");
	bottom->pack_start(*blend_title_, false, false, 0);
	blend_box_ = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 3));
	blend_box_->set_homogeneous(true);
	const std::pair<int, const char*> blends[] = {
		{ Color::BLEND_COMPOSITE, N_("Normal") }, { Color::BLEND_ADD, N_("Add up") },
		{ Color::BLEND_SCREEN, N_("Screen") }, { Color::BLEND_MULTIPLY, N_("Multiply") } };
	int i = 0;
	for (const auto& b : blends) {
		auto button = Gtk::manage(new Gtk::Button(_(b.second)));
		button->set_relief(Gtk::RELIEF_NONE);
		button->set_focus_on_click(false);
		add_class(*button, "lb-segmento");
		add_class(*button, i == 0 ? "primeiro" : i == 3 ? "ultimo" : "meio");
		const int method = b.first;
		button->signal_clicked().connect([this, method]() {
			if (Layer::Handle l = Layer::Handle(chosen_)) set_param(l, "blend_method", ValueBase(method), true);
			sync_blend();
		});
		blend_buttons_[method] = button;
		blend_box_->pack_start(*button, true, true, 0);
		++i;
	}
	bottom->pack_start(*blend_box_, false, false, 0);

	auto add_button = Gtk::manage(new Gtk::Button());
	add_button->set_relief(Gtk::RELIEF_NONE);
	add_class(*add_button, "lb-efeitos-adicionar");
	{
		auto inner = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 8));
		inner->set_halign(Gtk::ALIGN_CENTER);
		inner->pack_start(*lullaby_icons::make_icon("plus", 18), false, false, 0);
		inner->pack_start(*Gtk::manage(new Gtk::Label(_("Add Effect"))), false, false, 0);
		add_button->add(*inner);
	}
	add_menu_ = Gtk::manage(new Gtk::Popover(*add_button));
	add_menu_->set_position(Gtk::POS_TOP);
	{
		auto menu = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 2));
		menu->set_border_width(6);
		const std::pair<const char*, const char*> presets[] = {
			{ N_("Night Colour"), "fx-night" }, { N_("Fog"), "fx-fog" }, { N_("Soft glow"), "fx-glow" },
			{ N_("Vignette"), "fx-vignette" }, { N_("Soft blur"), "fx-fog" } };
		int p = 0;
		for (const auto& preset : presets) {
			auto item = Gtk::manage(new Gtk::Button());
			item->set_relief(Gtk::RELIEF_NONE);
			auto row = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 10));
			row->pack_start(*lullaby_icons::make_icon(preset.second, 18), false, false, 0);
			row->pack_start(*Gtk::manage(new Gtk::Label(_(preset.first))), false, false, 0);
			item->add(*row);
			const int which = p++;
			item->signal_clicked().connect([this, which]() {
				add_menu_->popdown();
				Glib::signal_idle().connect_once([this, which]() { add_preset(which); });
			});
			menu->pack_start(*item, false, false, 0);
		}
		menu->show_all();
		add_menu_->add(*menu);
	}
	add_button->signal_clicked().connect([this]() { add_menu_->popup(); });
	bottom->pack_start(*add_button, false, false, 0);
	box_.pack_end(*bottom, false, false, 0);

	box_.set_margin_top(18);
	box_.set_margin_start(14);
	box_.set_margin_end(14);
	box_.set_margin_bottom(14);
	add(box_);
	box_.show_all();
}

Dock_Effects::~Dock_Effects()
{
	for (sigc::connection& c : connections_) c.disconnect();
}

void
Dock_Effects::changed_canvas_view_vfunc(etl::loose_handle<CanvasView> canvas_view)
{
	for (sigc::connection& c : connections_) c.disconnect();
	connections_.clear();
	chosen_ = nullptr;
	if (canvas_view) {
		etl::loose_handle<synfigapp::CanvasInterface> ci = canvas_view->canvas_interface();
		auto later = [this]() { queue_rebuild(); };
		connections_.push_back(ci->signal_layer_inserted().connect(sigc::hide(sigc::hide(later))));
		connections_.push_back(ci->signal_layer_removed().connect(sigc::hide(later)));
		connections_.push_back(ci->signal_layer_moved().connect(sigc::hide(sigc::hide(sigc::hide(later)))));
		connections_.push_back(ci->signal_layer_raised().connect(sigc::hide(later)));
		connections_.push_back(ci->signal_layer_lowered().connect(sigc::hide(later)));
		connections_.push_back(ci->signal_layer_new_description().connect(sigc::hide(sigc::hide(later))));
		connections_.push_back(ci->signal_layer_status_changed().connect(sigc::hide(sigc::hide(later))));
		// Values moved by the sliders need no rebuild; a blend change can make a layer an effect
		connections_.push_back(ci->signal_layer_param_changed().connect([this](Layer::Handle, String param) {
			if (param == "blend_method" || param == "z_depth") queue_rebuild();
		}));
		connections_.push_back(canvas_view->signal_layer_selection_changed().connect([this, canvas_view]() {
			Layer::Handle l = canvas_view->get_selection_manager()->get_selected_layer();
			if (is_effect(l) && l != Layer::Handle(chosen_)) { chosen_ = l; queue_rebuild(); }
		}));
	}
	queue_rebuild();
}

std::vector<Layer::Handle>
Dock_Effects::effects() const
{
	std::vector<Layer::Handle> out;
	etl::loose_handle<CanvasView> cv = const_cast<Dock_Effects*>(this)->get_canvas_view();
	if (!cv) return out;
	Canvas::Handle canvas = cv->get_canvas();
	for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it)
		if (is_effect(*it)) out.push_back(*it);
	return out;
}

void
Dock_Effects::queue_rebuild()
{
	if (rebuild_queued_) return;
	rebuild_queued_ = true;
	// Not now: the click that asked for it may come from a card about to be replaced
	Glib::signal_idle().connect_once([this]() { rebuild_queued_ = false; rebuild(); });
}

void
Dock_Effects::rebuild()
{
	for (Gtk::Widget* w : list_->get_children()) {
		list_->remove(*w);
		if (w != empty_) delete w;
	}
	etl::loose_handle<CanvasView> cv = get_canvas_view();
	const std::vector<Layer::Handle> all = effects();
	if (chosen_ && std::find(all.begin(), all.end(), Layer::Handle(chosen_)) == all.end()) chosen_ = nullptr;
	if (!chosen_ && !all.empty()) chosen_ = all.front();
	if (all.empty()) list_->pack_start(*empty_, false, false, 0);

	Canvas::Handle canvas = cv ? cv->get_canvas() : Canvas::Handle();
	const double upp = unit_of_pixel(canvas);
	for (const Layer::Handle& l : all) {
		const bool chosen = l == Layer::Handle(chosen_);
		auto card = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 0));
		add_class(*card, "lb-efeito");
		if (chosen) add_class(*card, "escolhido");
		auto top = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 12));
		top->set_size_request(-1, 64);
		top->set_margin_start(8);
		top->set_margin_end(14);
		auto pick = Gtk::manage(new Gtk::Button());
		pick->set_relief(Gtk::RELIEF_NONE);
		pick->set_focus_on_click(false);
		add_class(*pick, "lb-efeito-escolher");
		auto inner = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 12));
		auto badge = Gtk::manage(new Gtk::DrawingArea());
		badge->set_size_request(46, 46);
		const std::string icon = icon_of(l);
		badge->signal_draw().connect([badge, icon](const Cairo::RefPtr<Cairo::Context>& cr) {
			cr->scale(46.0/48.0, 46.0/48.0);
			cr->begin_new_path();
			lullaby_icons::append_svg_path(cr, kBadge48);
			Gdk::Cairo::set_source_rgba(cr, lullaby_icons::theme_color(*badge, "lb_azul", "#73A7B3"));
			cr->fill();
			cr->translate(12.5, 12.5);
			lullaby_icons::draw_line_icon(cr, icon, 23, lullaby_icons::theme_color(*badge, "lb_sobre_azul", "#10242A"));
			return true;
		});
		inner->pack_start(*badge, false, false, 0);
		auto names = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 0));
		names->set_valign(Gtk::ALIGN_CENTER);
		auto name = Gtk::manage(new Gtk::Label(l->get_non_empty_description()));
		name->set_xalign(0);
		name->set_ellipsize(Pango::ELLIPSIZE_END);
		add_class(*name, "lb-efeito-nome");
		// Where it acts: an effect changes everything below it in the stack
		String above, below;
		bool seen = false;
		for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it) {
			if (*it == l) { seen = true; continue; }
			if (is_effect(*it) || !(*it)->active() || (*it)->get_name() == "lullaby_camera") continue;
			if (!seen) above = (*it)->get_non_empty_description();
			else if (below.empty()) below = (*it)->get_non_empty_description();
		}
		String where;
		if (above.empty()) where = _("Over the whole scene");
		else if (below.empty()) where = _("Under everything");
		else where = strprintf(_("Between %s and %s"), above.c_str(), below.c_str());
		auto sub = Gtk::manage(new Gtk::Label(where));
		sub->set_xalign(0);
		sub->set_ellipsize(Pango::ELLIPSIZE_END);
		add_class(*sub, "lb-efeito-onde");
		names->pack_start(*name, false, false, 0);
		names->pack_start(*sub, false, false, 0);
		inner->pack_start(*names, true, true, 0);
		pick->add(*inner);
		Layer::LooseHandle weak = l;
		pick->signal_clicked().connect([this, weak]() { if (weak) choose(Layer::Handle(weak)); });
		top->pack_start(*pick, true, true, 0);

		auto on = Gtk::manage(new Gtk::Switch());
		add_class(*on, "lb-interruptor");
		on->set_valign(Gtk::ALIGN_CENTER);
		on->set_active(l->active());
		on->set_tooltip_text(_("Turn this effect on or off"));
		on->property_active().signal_changed().connect([this, on, weak]() {
			etl::loose_handle<CanvasView> cv = get_canvas_view();
			if (!cv || !weak || Layer::Handle(weak)->active() == on->get_active()) return;
			synfigapp::Action::Handle action = synfigapp::Action::create("LayerActivate");
			if (!action) return;
			action->set_param("canvas", cv->get_canvas());
			action->set_param("canvas_interface", cv->canvas_interface());
			action->set_param("layer", Layer::Handle(weak));
			action->set_param("new_status", on->get_active());
			cv->canvas_interface()->get_instance()->perform_action(action);
		});
		top->pack_start(*on, false, false, 0);
		card->pack_start(*top, false, false, 0);

		if (chosen) {
			auto sliders = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 0));
			sliders->set_margin_start(18);
			sliders->set_margin_end(18);
			sliders->set_margin_bottom(12);
			for (const Spec& spec : specs_of(l)) {
				const Spec s = spec;
				auto show = [s](double v) {
					switch (s.kind) {
					case Spec::AMOUNT: case Spec::SCALE: return percent(v);
					case Spec::DISTANCE: case Spec::VECTOR_DISTANCE: return pixels(v);
					default: return lullaby::design_number(v, 2);
					}
				};
				auto row = Gtk::manage(new lullaby::SliderRow(_(s.label), s.lo, s.hi, show, 46));
				ValueBase v = l->get_param(s.param);
				double now = 0;
				if (s.kind == Spec::VECTOR_DISTANCE) now = v.get(Vector())[0] / upp;
				else if (s.kind == Spec::DISTANCE) now = v.get(Real()) / upp;
				else now = v.get(Real());
				row->set_value(now);
				row->signal_changed().connect([this, weak, s, upp](double value, bool done) {
					if (!weak) return;
					ValueBase out;
					if (s.kind == Spec::VECTOR_DISTANCE) out = ValueBase(Vector(value*upp, value*upp));
					else if (s.kind == Spec::DISTANCE) out = ValueBase(Real(value*upp));
					else out = ValueBase(Real(value));
					set_param(Layer::Handle(weak), s.param, out, done);
				});
				sliders->pack_start(*row, false, false, 0);
			}
			card->pack_start(*sliders, false, false, 0);
		}
		card->show_all();
		list_->pack_start(*card, false, false, 0);
	}
	list_->show_all();
	sync_blend();
}

void
Dock_Effects::sync_blend()
{
	Layer::Handle l(chosen_);
	const bool can = l && l->get_param_list().count("blend_method");
	blend_box_->set_sensitive(can);
	blend_title_->set_text(l ? strprintf(_("Blend of the %s"), l->get_non_empty_description().c_str()) : _("Blend"));
	const int b = can ? blend_of(l) : -1;
	for (auto& kv : blend_buttons_) {
		if (kv.first == b) add_class(*kv.second, "ativo");
		else kv.second->get_style_context()->remove_class("ativo");
	}
}

void
Dock_Effects::choose(const Layer::Handle& layer)
{
	chosen_ = layer;
	if (etl::loose_handle<CanvasView> cv = get_canvas_view()) {
		cv->get_selection_manager()->clear_selected_layers();
		cv->get_selection_manager()->set_selected_layer(layer);
	}
	queue_rebuild();
}

void
Dock_Effects::set_param(const Layer::Handle& layer, const char* param, const ValueBase& value, bool done)
{
	etl::loose_handle<CanvasView> cv = get_canvas_view();
	if (!cv || !layer) return;
	// One undo step for a whole drag
	if (!done && !drag_group_)
		drag_group_.reset(new synfigapp::Action::PassiveGrouper(cv->canvas_interface()->get_instance().get(), _("Change Effect")));
	cv->canvas_interface()->change_value(synfigapp::ValueDesc(layer, param), value);
	if (done) drag_group_.reset();
}

void
Dock_Effects::add_preset(int preset)
{
	etl::loose_handle<CanvasView> cv = get_canvas_view();
	if (!cv) return;
	etl::loose_handle<synfigapp::CanvasInterface> ci = cv->canvas_interface();
	Canvas::Handle canvas = cv->get_canvas();
	const RendDesc& rd = canvas->rend_desc();
	// Over the selected layer of the scene's top level, or over everything
	int depth = 0;
	if (Layer::Handle sel = cv->get_selection_manager()->get_selected_layer())
		if (sel->get_canvas() == canvas) depth = std::max(0, sel->get_depth());

	static const char* types[] = { "solid_color", "linear_gradient", "lullaby_glow", "radial_gradient", "blur" };
	static const char* names[] = { N_("Night Colour"), N_("Fog"), N_("Soft glow"), N_("Vignette"), N_("Soft blur") };
	if (preset < 0 || preset > 4) return;
	synfigapp::Action::PassiveGrouper group(ci->get_instance().get(), _("Add Effect"));
	Layer::Handle l = ci->add_layer_to(types[preset], canvas, depth);
	if (!l) return;
	auto set = [&](const char* p, const ValueBase& v) { ci->change_value(synfigapp::ValueDesc(l, p), v); };
	const Color cream(1.0f, 0.97f, 0.93f, 1.0f), ink(0.12f, 0.23f, 0.26f, 1.0f);
	const double half_h = std::fabs(rd.get_tl()[1] - rd.get_br()[1]) / 2;
	const double half_w = std::fabs(rd.get_tl()[0] - rd.get_br()[0]) / 2;
	switch (preset) {
	case 0: // cold and dark: a blue multiplied over the scene
		set("color", ValueBase(Color(0.36f, 0.47f, 0.68f, 1.0f)));
		set("blend_method", ValueBase(int(Color::BLEND_MULTIPLY)));
		set("amount", ValueBase(Real(0.7)));
		break;
	case 1: { // a haze that grows towards the ground
		Color clear = cream; clear.set_a(0);
		set("gradient", ValueBase(Gradient(cream, clear)));
		set("p1", ValueBase(Point(0, -half_h)));
		set("p2", ValueBase(Point(0, half_h * 0.4)));
		set("blend_method", ValueBase(int(Color::BLEND_SCREEN)));
		set("amount", ValueBase(Real(0.38)));
		break; }
	case 2: // glow: the layer's own defaults (screen, 60%)
		break;
	case 3: // dark edges
		set("gradient", ValueBase(Gradient(Color(1, 1, 1, 1), ink)));
		set("center", ValueBase(Point(0, 0)));
		set("radius", ValueBase(Real(std::sqrt(half_w*half_w + half_h*half_h))));
		set("blend_method", ValueBase(int(Color::BLEND_MULTIPLY)));
		set("amount", ValueBase(Real(0.6)));
		break;
	case 4:
		set("size", ValueBase(Vector(0.05, 0.05)));
		break;
	}
	synfigapp::Action::Handle desc = synfigapp::Action::create("LayerSetDesc");
	if (desc) {
		desc->set_param("canvas", canvas);
		desc->set_param("canvas_interface", ci);
		desc->set_param("layer", l);
		desc->set_param("new_description", String(_(names[preset])));
		ci->get_instance()->perform_action(desc);
	}
	chosen_ = l;
	cv->get_selection_manager()->clear_selected_layers();
	cv->get_selection_manager()->set_selected_layer(l);
	queue_rebuild();
}
