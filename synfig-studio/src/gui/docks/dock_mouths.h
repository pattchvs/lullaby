/* === S Y N F I G ========================================================= */
/*!	\file docks/dock_mouths.h
**	\brief Mouths: the Pérola Sound screen's chart of the lip sync mouths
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

#ifndef __SYNFIG_STUDIO_DOCK_MOUTHS_H
#define __SYNFIG_STUDIO_DOCK_MOUTHS_H

#include <map>
#include <vector>

#include <cairomm/surface.h>
#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/flowbox.h>
#include <gtkmm/scrolledwindow.h>
#include <gtkmm/label.h>

#include <gui/docks/dock_canvasspecific.h>
#include <synfig/layer.h>

namespace studio {

//! Screen 11: the mouths of the lip sync switch in a grid of 4 × 2. The mouth on screen now is
//! pink; a click puts another one on the current stretch of the speech.
class Dock_Mouths : public Dock_CanvasSpecific
{
public:
	Dock_Mouths();
	~Dock_Mouths();

	//! The switch that changes mouths: the selected one, the one around the selection, or the
	//! first animated switch of the scene
	static synfig::Layer::Handle lip_sync_switch(etl::loose_handle<CanvasView> cv);
	//! The mouths of a switch, in its order
	static std::vector<synfig::Layer::Handle> mouths(const synfig::Layer::Handle& switch_layer);
	//! Which mouth the switch shows at time t
	static synfig::String mouth_at(const synfig::Layer::Handle& switch_layer, synfig::Time t);
	//! The time inside the groups around a layer, for a time of the scene
	static synfig::Time local_time(const synfig::Layer::Handle& layer, synfig::Time t);

protected:
	void changed_canvas_view_vfunc(etl::loose_handle<CanvasView> canvas_view) override;

private:
	Gtk::Box box_;
	Gtk::Label* frame_label_ = nullptr;
	Gtk::FlowBox* grid_ = nullptr;
	Gtk::ScrolledWindow* scroll_ = nullptr;
	Gtk::Label* empty_ = nullptr;
	Gtk::Label* hint_ = nullptr;
	synfig::Layer::LooseHandle switch_;
	std::vector<std::pair<synfig::String, Gtk::Button*>> cards_;
	std::map<synfig::Layer*, Cairo::RefPtr<Cairo::ImageSurface>> thumbs_;
	std::vector<sigc::connection> connections_;
	bool queued_ = false;

	void queue_rebuild();
	void rebuild();
	void sync_current();
	void pick(const synfig::String& name);
};

} // namespace studio

#endif
