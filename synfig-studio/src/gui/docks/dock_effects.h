/* === S Y N F I G ========================================================= */
/*!	\file docks/dock_effects.h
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

#ifndef __SYNFIG_STUDIO_DOCK_EFFECTS_H
#define __SYNFIG_STUDIO_DOCK_EFFECTS_H

#include <map>
#include <memory>
#include <vector>

#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/label.h>
#include <gtkmm/popover.h>
#include <gtkmm/scrolledwindow.h>

#include <gui/docks/dock_canvasspecific.h>
#include <synfig/layer.h>
#include <synfigapp/action.h>

namespace studio {

//! Screen 10: the effects of the scene (filters and light layers of the root canvas) as cards
//! with a switch; the chosen one opens its sliders and its blend; "Add Effect" adds a preset.
class Dock_Effects : public Dock_CanvasSpecific
{
public:
	Dock_Effects();
	~Dock_Effects();

	//! Layer types the panel lists as effects
	static bool is_effect(const synfig::Layer::Handle& layer);

protected:
	void changed_canvas_view_vfunc(etl::loose_handle<CanvasView> canvas_view) override;

private:
	Gtk::Box box_;
	Gtk::Box* list_ = nullptr;
	Gtk::Label* empty_ = nullptr;
	Gtk::Label* blend_title_ = nullptr;
	Gtk::Box* blend_box_ = nullptr;
	std::map<int, Gtk::Button*> blend_buttons_;
	Gtk::Popover* add_menu_ = nullptr;
	synfig::Layer::LooseHandle chosen_;
	std::unique_ptr<synfigapp::Action::PassiveGrouper> drag_group_;
	std::vector<sigc::connection> connections_;
	bool rebuild_queued_ = false;

	void queue_rebuild();
	void rebuild();
	void sync_blend();
	void choose(const synfig::Layer::Handle& layer);
	void add_preset(int preset);
	void set_param(const synfig::Layer::Handle& layer, const char* param, const synfig::ValueBase& value, bool done);
	std::vector<synfig::Layer::Handle> effects() const;
};

} // namespace studio

#endif
