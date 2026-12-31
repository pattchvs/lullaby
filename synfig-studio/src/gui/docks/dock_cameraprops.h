/* === S Y N F I G ========================================================= */
/*!	\file docks/dock_cameraprops.h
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

#ifndef __SYNFIG_STUDIO_DOCK_CAMERAPROPS_H
#define __SYNFIG_STUDIO_DOCK_CAMERAPROPS_H

#include <functional>
#include <memory>
#include <vector>

#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/entry.h>
#include <gtkmm/label.h>
#include <gtkmm/switch.h>

#include <gui/docks/dock_canvasspecific.h>
#include <synfig/layer.h>
#include <synfigapp/action.h>

namespace lullaby { class SliderRow; }

namespace studio {

//! Screen 10: the scene camera (zoom, field of view, tilt, position, perspective, depth of
//! field) and, in the second tab, the particles of the scene
class Dock_CameraProps : public Dock_CanvasSpecific
{
public:
	Dock_CameraProps();
	~Dock_CameraProps();

	//! The camera the scene renders through (the active lullaby_camera of the top level)
	static synfig::Layer::Handle scene_camera(const synfig::Canvas::Handle& canvas);
	//! Adds a camera on top of the scene and returns it
	static synfig::Layer::Handle add_camera(etl::loose_handle<CanvasView> canvas_view);
	//! The particles shown in the second tab: the selected ones, or the first of the scene
	static synfig::Layer::Handle scene_particles(etl::loose_handle<CanvasView> canvas_view);
	//! Adds particles (rain) on top of the scene and returns them
	static synfig::Layer::Handle add_particles(etl::loose_handle<CanvasView> canvas_view);

	//! Show the Particles tab (the Particles tool)
	void show_particles(bool particles);

protected:
	void changed_canvas_view_vfunc(etl::loose_handle<CanvasView> canvas_view) override;

private:
	struct Binding {
		lullaby::SliderRow* row;
		std::function<double(const synfig::Layer::Handle&)> get;
		std::function<void(const synfig::Layer::Handle&, double, bool)> set;
	};
	Gtk::Box box_;
	Gtk::Button* tab_camera_ = nullptr;
	Gtk::Button* tab_particles_ = nullptr;
	Gtk::Box* camera_page_ = nullptr;
	Gtk::Box* particles_page_ = nullptr;
	Gtk::Label* camera_title_ = nullptr;
	Gtk::Label* particles_title_ = nullptr;
	Gtk::Box* camera_fields_ = nullptr;
	Gtk::Box* particles_fields_ = nullptr;
	Gtk::Box* camera_missing_ = nullptr;
	Gtk::Box* particles_missing_ = nullptr;
	Gtk::Switch* perspective_ = nullptr;
	Gtk::Switch* depth_of_field_ = nullptr;
	std::vector<Gtk::Entry*> position_;
	std::vector<Binding> camera_rows_, particle_rows_;
	std::vector<sigc::connection> connections_;
	std::unique_ptr<synfigapp::Action::PassiveGrouper> drag_group_;
	bool particles_tab_ = false;
	bool syncing_ = false;

	void refresh();
	void change(const synfig::Layer::Handle& layer, const char* param, const synfig::ValueBase& value, bool done);
};

} // namespace studio

#endif
