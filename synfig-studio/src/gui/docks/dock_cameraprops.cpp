/* === S Y N F I G ========================================================= */
/*!	\file docks/dock_cameraprops.cpp
**	\brief Camera and Particles: the Pérola Compositing screen's right panel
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

#include <gui/docks/dock_cameraprops.h>

#include <cmath>

#include <glibmm/main.h>

#include <gui/canvasview.h>
#include <gui/localization.h>
#include <gui/lullaby_slider.h>
#include <synfig/canvas.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/selectionmanager.h>
#include <synfigapp/value_desc.h>

#endif

using namespace synfig;
using namespace studio;

namespace {

void add_class(Gtk::Widget& w, const char* c) { w.get_style_context()->add_class(c); }

double unit_of_pixel(const Canvas::Handle& c)
{
	const double pw = c ? std::fabs(c->rend_desc().get_pw()) : 0.0;
	return pw > 1e-12 ? pw : 1.0/60.0;
}

//! Reads "−2,5" or "2.5", whatever the locale
bool read_number(std::string s, double& v)
{
	for (size_t p; (p = s.find("\xe2\x88\x92")) != std::string::npos; ) s.replace(p, 3, "-");
	double sign = 1, value = 0, scale = 1;
	bool any = false, dot = false;
	for (char c : s) {
		if (c == '-' && !any) sign = -1;
		else if (c == ',' || c == '.') dot = true;
		else if (c >= '0' && c <= '9') {
			any = true;
			if (dot) { scale /= 10; value += (c - '0')*scale; } else value = value*10 + (c - '0');
		}
	}
	v = sign*value;
	return any;
}

Gtk::Box* missing_page(const char* text, const char* button, std::function<void()> run)
{
	auto box = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 14));
	auto l = Gtk::manage(new Gtk::Label(_(text)));
	l->set_line_wrap(true);
	l->set_max_width_chars(34);
	l->set_xalign(0);
	add_class(*l, "lb-efeitos-vazio");
	auto b = Gtk::manage(new Gtk::Button(_(button)));
	b->set_relief(Gtk::RELIEF_NONE);
	add_class(*b, "lb-efeitos-adicionar");
	b->signal_clicked().connect([run]() { Glib::signal_idle().connect_once(run); });
	box->pack_start(*l, false, false, 0);
	box->pack_start(*b, false, false, 0);
	return box;
}

} // namespace

Layer::Handle
Dock_CameraProps::scene_camera(const Canvas::Handle& canvas)
{
	if (!canvas) return Layer::Handle();
	Layer::Handle first;
	for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it)
		if ((*it)->get_name() == "lullaby_camera") {
			if (!first) first = *it;
			if ((*it)->active() && (*it)->get_param("active_camera").get(bool())) return *it;
		}
	return first;
}

Layer::Handle
Dock_CameraProps::add_camera(etl::loose_handle<CanvasView> cv)
{
	if (!cv) return Layer::Handle();
	etl::loose_handle<synfigapp::CanvasInterface> ci = cv->canvas_interface();
	synfigapp::Action::PassiveGrouper group(ci->get_instance().get(), _("Add Camera"));
	Layer::Handle l = ci->add_layer_to("lullaby_camera", cv->get_canvas(), 0);
	if (!l) return l;
	if (synfigapp::Action::Handle desc = synfigapp::Action::create("LayerSetDesc")) {
		desc->set_param("canvas", cv->get_canvas());
		desc->set_param("canvas_interface", ci);
		desc->set_param("layer", l);
		desc->set_param("new_description", String(_("Main Camera")));
		ci->get_instance()->perform_action(desc);
	}
	return l;
}

Layer::Handle
Dock_CameraProps::scene_particles(etl::loose_handle<CanvasView> cv)
{
	if (!cv) return Layer::Handle();
	Layer::Handle sel = cv->get_selection_manager()->get_selected_layer();
	if (sel && sel->get_name() == "lullaby_particles") return sel;
	Canvas::Handle canvas = cv->get_canvas();
	for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it)
		if ((*it)->get_name() == "lullaby_particles") return *it;
	return Layer::Handle();
}

Layer::Handle
Dock_CameraProps::add_particles(etl::loose_handle<CanvasView> cv)
{
	if (!cv) return Layer::Handle();
	etl::loose_handle<synfigapp::CanvasInterface> ci = cv->canvas_interface();
	synfigapp::Action::PassiveGrouper group(ci->get_instance().get(), _("Add Particles"));
	Layer::Handle camera = scene_camera(cv->get_canvas());
	Layer::Handle l = ci->add_layer_to("lullaby_particles", cv->get_canvas(), camera ? 1 : 0);
	if (!l) return l;
	if (synfigapp::Action::Handle desc = synfigapp::Action::create("LayerSetDesc")) {
		desc->set_param("canvas", cv->get_canvas());
		desc->set_param("canvas_interface", ci);
		desc->set_param("layer", l);
		desc->set_param("new_description", String(_("Rain")));
		ci->get_instance()->perform_action(desc);
	}
	cv->get_selection_manager()->clear_selected_layers();
	cv->get_selection_manager()->set_selected_layer(l);
	return l;
}

Dock_CameraProps::Dock_CameraProps():
	Dock_CanvasSpecific("camera_props", _("Camera and Particles"), "camera_icon"),
	box_(Gtk::ORIENTATION_VERTICAL, 16)
{
	add_class(box_, "lb-camera");
	// Camera | Particles
	auto tabs = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 3));
	tabs->set_homogeneous(true);
	tab_camera_ = Gtk::manage(new Gtk::Button(_("Camera")));
	tab_particles_ = Gtk::manage(new Gtk::Button(_("Particles")));
	for (Gtk::Button* b : { tab_camera_, tab_particles_ }) {
		b->set_relief(Gtk::RELIEF_NONE);
		b->set_focus_on_click(false);
		add_class(*b, "lb-segmento");
		tabs->pack_start(*b, true, true, 0);
	}
	add_class(*tab_camera_, "primeiro");
	add_class(*tab_particles_, "ultimo");
	tab_camera_->signal_clicked().connect([this]() { show_particles(false); });
	tab_particles_->signal_clicked().connect([this]() { show_particles(true); });
	box_.pack_start(*tabs, false, false, 0);

	auto slider = [this](std::vector<Binding>& list, Gtk::Box* into, const char* label, double lo, double hi,
	                     std::function<std::string(double)> show,
	                     std::function<double(const Layer::Handle&)> get,
	                     std::function<void(const Layer::Handle&, double, bool)> set) {
		auto row = Gtk::manage(new lullaby::SliderRow(_(label), lo, hi, show));
		into->pack_start(*row, false, false, 0);
		list.push_back({ row, get, set });
		const size_t i = list.size() - 1;
		std::vector<Binding>* where = &list;
		const bool camera = &list == &camera_rows_;
		row->signal_changed().connect([this, where, i, camera](double v, bool done) {
			if (syncing_) return;
			etl::loose_handle<CanvasView> cv = get_canvas_view();
			if (!cv) return;
			Layer::Handle l = camera ? scene_camera(cv->get_canvas()) : scene_particles(cv);
			if (l) (*where)[i].set(l, v, done);
		});
	};
	auto real_of = [](const char* p) { return [p](const Layer::Handle& l) { return double(l->get_param(p).get(Real())); }; };
	auto set_real = [this](const char* p) {
		return [this, p](const Layer::Handle& l, double v, bool done) { change(l, p, ValueBase(Real(v)), done); };
	};

	// Camera page
	camera_page_ = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 16));
	camera_title_ = Gtk::manage(new Gtk::Label());
	camera_title_->set_xalign(0);
	add_class(*camera_title_, "lb-painel-titulo");
	camera_page_->pack_start(*camera_title_, false, false, 0);
	camera_missing_ = missing_page(N_("This scene has no camera yet. With one, layers far away move slower and can blur."),
		N_("Add Camera"), [this]() { add_camera(get_canvas_view()); refresh(); });
	camera_page_->pack_start(*camera_missing_, false, false, 0);
	camera_fields_ = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 16));
	{
		auto rows = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 4));
		slider(camera_rows_, rows, N_("Zoom"), 0.25, 4.0,
			[](double v) { return lullaby::design_number(std::round(v*100), 0) + "%"; }, real_of("zoom"), set_real("zoom"));
		slider(camera_rows_, rows, N_("Field (FOV)"), 10, 120,
			[](double v) { return lullaby::design_number(std::round(v), 0) + "\xc2\xb0"; },
			[](const Layer::Handle& l) {
				return double(l->get_param(l->get_param("override_scene_fov").get(bool()) ? "fov_deg" : "scene_fov_deg").get(Real())); },
			[this](const Layer::Handle& l, double v, bool done) {
				if (!l->get_param("override_scene_fov").get(bool())) change(l, "override_scene_fov", ValueBase(true), false);
				change(l, "fov_deg", ValueBase(Real(v)), done);
			});
		slider(camera_rows_, rows, N_("Tilt"), -45, 45,
			[](double v) { return lullaby::design_number(v, 1) + "\xc2\xb0"; },
			[](const Layer::Handle& l) { return double(Angle::deg(l->get_param("angle").get(Angle())).get()); },
			[this](const Layer::Handle& l, double v, bool done) { change(l, "angle", ValueBase(Angle(Angle::deg(v))), done); });
		camera_fields_->pack_start(*rows, false, false, 0);

		// Position X, Y, Z in scene units
		auto line = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 8));
		const char* labels[] = { N_("Position X"), N_("Position Y"), N_("Position Z") };
		for (int k = 0; k < 3; ++k) {
			auto cell = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 2));
			auto l = Gtk::manage(new Gtk::Label(_(labels[k])));
			l->set_xalign(0);
			add_class(*l, "lb-mesa-rotulo");
			auto e = Gtk::manage(new Gtk::Entry());
			add_class(*e, "lb-mesa-campo");
			e->set_width_chars(1);
			e->set_size_request(-1, 40);
			cell->pack_start(*l, false, false, 0);
			cell->pack_start(*e, false, false, 0);
			line->pack_start(*cell, true, true, 0);
			position_.push_back(e);
			auto commit = [this, k, e]() {
				if (syncing_) return;
				etl::loose_handle<CanvasView> cv = get_canvas_view();
				Layer::Handle cam = cv ? scene_camera(cv->get_canvas()) : Layer::Handle();
				double v;
				if (!cam || !read_number(e->get_text(), v)) { refresh(); return; }
				if (k == 2) change(cam, "z_pos", ValueBase(Real(v)), true);
				else {
					Vector p = cam->get_param("position").get(Vector());
					p[k] = v;
					change(cam, "position", ValueBase(p), true);
				}
				refresh();
			};
			e->signal_activate().connect(commit);
			e->signal_focus_out_event().connect([commit](GdkEventFocus*) { commit(); return false; });
		}
		camera_fields_->pack_start(*line, false, false, 0);

		auto toggle = [this](const char* label, Gtk::Switch*& sw, std::function<void(bool)> run) {
			auto row = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 8));
			row->set_size_request(-1, 44);
			auto l = Gtk::manage(new Gtk::Label(_(label)));
			l->set_xalign(0);
			l->set_ellipsize(Pango::ELLIPSIZE_END);
			sw = Gtk::manage(new Gtk::Switch());
			add_class(*sw, "lb-interruptor");
			sw->set_valign(Gtk::ALIGN_CENTER);
			Gtk::Switch* s = sw;
			sw->property_active().signal_changed().connect([this, s, run]() { if (!syncing_) run(s->get_active()); });
			row->pack_start(*l, true, true, 0);
			row->pack_end(*sw, false, false, 0);
			return row;
		};
		auto toggles = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 0));
		toggles->pack_start(*toggle(N_("Perspective between layers"), perspective_, [this](bool on) {
			etl::loose_handle<CanvasView> cv = get_canvas_view();
			if (Layer::Handle cam = cv ? scene_camera(cv->get_canvas()) : Layer::Handle())
				change(cam, "camera_type", ValueBase(int(on ? 0 : 1)), true);
		}), false, false, 0);
		toggles->pack_start(*toggle(N_("Blur what is out of focus"), depth_of_field_, [this](bool on) {
			etl::loose_handle<CanvasView> cv = get_canvas_view();
			if (Layer::Handle cam = cv ? scene_camera(cv->get_canvas()) : Layer::Handle())
				change(cam, "depth_of_field", ValueBase(on), true);
			refresh();
		}), false, false, 0);
		camera_fields_->pack_start(*toggles, false, false, 0);
		auto aperture = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 0));
		slider(camera_rows_, aperture, N_("Aperture"), 1.4, 22,
			[](double v) { return "f " + lullaby::design_number(v, 1); }, real_of("aperture"), set_real("aperture"));
		camera_fields_->pack_start(*aperture, false, false, 0);
	}
	camera_page_->pack_start(*camera_fields_, false, false, 0);
	box_.pack_start(*camera_page_, false, false, 0);

	// Particles page
	particles_page_ = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 16));
	particles_title_ = Gtk::manage(new Gtk::Label());
	particles_title_->set_xalign(0);
	add_class(*particles_title_, "lb-painel-titulo");
	particles_page_->pack_start(*particles_title_, false, false, 0);
	particles_missing_ = missing_page(N_("No particles in this scene. Rain, snow or sparks fall from the top of the frame."),
		N_("Add Particles"), [this]() { add_particles(get_canvas_view()); refresh(); });
	particles_page_->pack_start(*particles_missing_, false, false, 0);
	particles_fields_ = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 4));
	{
		auto upp = [this]() { etl::loose_handle<CanvasView> cv = get_canvas_view(); return unit_of_pixel(cv ? cv->get_canvas() : Canvas::Handle()); };
		slider(particle_rows_, particles_fields_, N_("Amount"), 0, 200,
			[](double v) { return lullaby::design_number(std::round(v), 0); }, real_of("rate"), set_real("rate"));
		slider(particle_rows_, particles_fields_, N_("Size"), 1, 100,
			[](double v) { return lullaby::design_number(std::round(v), 0) + " px"; },
			[upp](const Layer::Handle& l) { return l->get_param("default_radius").get(Real()) / upp(); },
			[this, upp](const Layer::Handle& l, double v, bool done) { change(l, "default_radius", ValueBase(Real(v*upp())), done); });
		// Speed and wind: the length and the slant of the velocity (0° falls straight down)
		slider(particle_rows_, particles_fields_, N_("Speed"), 0, 600,
			[](double v) { return lullaby::design_number(std::round(v), 0) + " px"; },
			[upp](const Layer::Handle& l) { return l->get_param("velocity").get(Vector()).mag() / upp(); },
			[this, upp](const Layer::Handle& l, double v, bool done) {
				Vector vel = l->get_param("velocity").get(Vector());
				const double m = vel.mag();
				vel = m > 1e-9 ? vel * (v*upp() / m) : Vector(0, -v*upp());
				change(l, "velocity", ValueBase(vel), done);
			});
		slider(particle_rows_, particles_fields_, N_("Wind"), -60, 60,
			[](double v) { return lullaby::design_number(std::round(v), 0) + "\xc2\xb0"; },
			[](const Layer::Handle& l) { const Vector vel = l->get_param("velocity").get(Vector());
				return vel.mag() > 1e-9 ? std::atan2(vel[0], -vel[1]) * 180 / M_PI : 0.0; },
			[this](const Layer::Handle& l, double v, bool done) {
				const double m = std::max(1e-6, l->get_param("velocity").get(Vector()).mag());
				const double a = v * M_PI / 180;
				change(l, "velocity", ValueBase(Vector(m*std::sin(a), -m*std::cos(a))), done);
			});
		slider(particle_rows_, particles_fields_, N_("Variation"), 0, 1,
			[](double v) { return lullaby::design_number(std::round(v*100), 0) + "%"; }, real_of("scale_variation"), set_real("scale_variation"));
	}
	particles_page_->pack_start(*particles_fields_, false, false, 0);
	box_.pack_start(*particles_page_, false, false, 0);

	box_.set_margin_top(18);
	box_.set_margin_start(20);
	box_.set_margin_end(20);
	box_.set_margin_bottom(20);
	add(box_);
	box_.show_all();
	for (Gtk::Widget* w : { (Gtk::Widget*)camera_page_, (Gtk::Widget*)particles_page_, (Gtk::Widget*)camera_missing_,
	                        (Gtk::Widget*)particles_missing_, (Gtk::Widget*)camera_fields_, (Gtk::Widget*)particles_fields_ })
		w->set_no_show_all(true);
	show_particles(false);
}

Dock_CameraProps::~Dock_CameraProps()
{
	for (sigc::connection& c : connections_) c.disconnect();
}

void
Dock_CameraProps::show_particles(bool particles)
{
	particles_tab_ = particles;
	auto mark = [](Gtk::Button* b, bool on) {
		if (on) b->get_style_context()->add_class("ativo"); else b->get_style_context()->remove_class("ativo");
	};
	mark(tab_camera_, !particles);
	mark(tab_particles_, particles);
	camera_page_->set_visible(!particles);
	particles_page_->set_visible(particles);
	refresh();
}

void
Dock_CameraProps::changed_canvas_view_vfunc(etl::loose_handle<CanvasView> canvas_view)
{
	for (sigc::connection& c : connections_) c.disconnect();
	connections_.clear();
	if (canvas_view) {
		etl::loose_handle<synfigapp::CanvasInterface> ci = canvas_view->canvas_interface();
		connections_.push_back(ci->signal_layer_inserted().connect(sigc::hide(sigc::hide(sigc::mem_fun(*this, &Dock_CameraProps::refresh)))));
		connections_.push_back(ci->signal_layer_removed().connect(sigc::hide(sigc::mem_fun(*this, &Dock_CameraProps::refresh))));
		connections_.push_back(ci->signal_layer_param_changed().connect([this](Layer::Handle l, String) {
			// Values the sliders move are already shown; other changes (undo, the stage) are not
			if (!drag_group_ && l && (l->get_name() == "lullaby_camera" || l->get_name() == "lullaby_particles")) refresh();
		}));
		connections_.push_back(canvas_view->signal_layer_selection_changed().connect(sigc::mem_fun(*this, &Dock_CameraProps::refresh)));
		connections_.push_back(canvas_view->time_model()->signal_time_changed().connect(sigc::mem_fun(*this, &Dock_CameraProps::refresh)));
	}
	refresh();
}

void
Dock_CameraProps::refresh()
{
	etl::loose_handle<CanvasView> cv = get_canvas_view();
	Layer::Handle cam = cv ? scene_camera(cv->get_canvas()) : Layer::Handle();
	Layer::Handle parts = cv ? scene_particles(cv) : Layer::Handle();
	syncing_ = true;
	camera_title_->set_text(cam ? cam->get_non_empty_description() : _("Camera"));
	camera_missing_->set_visible(!cam && cv);
	camera_fields_->set_visible(bool(cam));
	if (cam) {
		for (Binding& b : camera_rows_) b.row->set_value(b.get(cam));
		const Vector p = cam->get_param("position").get(Vector());
		const double values[] = { p[0], p[1], cam->get_param("z_pos").get(Real()) };
		for (int k = 0; k < 3; ++k)
			if (!position_[k]->has_focus()) position_[k]->set_text(lullaby::design_number(values[k], 1));
		perspective_->set_active(cam->get_param("camera_type").get(int()) == 0);
		depth_of_field_->set_active(cam->get_param("depth_of_field").get(bool()));
		camera_rows_.back().row->set_sensitive(depth_of_field_->get_active());
	}
	particles_title_->set_text(parts ? parts->get_non_empty_description() : _("Particles"));
	particles_missing_->set_visible(!parts && cv);
	particles_fields_->set_visible(bool(parts));
	if (parts)
		for (Binding& b : particle_rows_) b.row->set_value(b.get(parts));
	syncing_ = false;
}

void
Dock_CameraProps::change(const Layer::Handle& layer, const char* param, const ValueBase& value, bool done)
{
	etl::loose_handle<CanvasView> cv = get_canvas_view();
	if (!cv || !layer) return;
	if (!done && !drag_group_)
		drag_group_.reset(new synfigapp::Action::PassiveGrouper(cv->canvas_interface()->get_instance().get(), _("Change Camera")));
	cv->canvas_interface()->change_value(synfigapp::ValueDesc(layer, param), value);
	if (done) drag_group_.reset();
}
