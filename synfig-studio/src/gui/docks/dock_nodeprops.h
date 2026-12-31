/* === S Y N F I G ========================================================= */
/*!	\file docks/dock_nodeprops.h
**	\brief Node Properties: the Pérola Rig screen's panel for the selected node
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

#ifndef __SYNFIG_STUDIO_DOCK_NODEPROPS_H
#define __SYNFIG_STUDIO_DOCK_NODEPROPS_H

#include <functional>
#include <vector>

#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/drawingarea.h>
#include <gtkmm/entry.h>
#include <gtkmm/label.h>

#include <gui/docks/dock_canvasspecific.h>
#include <synfig/layer.h>

namespace studio {

//! Screen 05: kind and parent, the name, position, rotation and scale of the selected layer,
//! then New Bone, Link Drawing and Reset Pose.
class Dock_NodeProps : public Dock_CanvasSpecific
{
public:
	Dock_NodeProps();
	~Dock_NodeProps();

	//! Link the selected layer of the view to the stage's active bone (ValueDescBoneLink)
	static bool link_to_active_bone(etl::loose_handle<CanvasView> canvas_view);

protected:
	void changed_canvas_view_vfunc(etl::loose_handle<CanvasView> canvas_view) override;

private:
	struct Field {
		Gtk::Entry* entry;
		std::function<bool(const synfig::Layer::Handle&, double&)> get;
		std::function<void(const synfig::Layer::Handle&, double)> set;
		int digits;
		const char* unit;
	};
	Gtk::Box box_;
	Gtk::Label kind_;
	Gtk::Label name_;
	Gtk::Label empty_;
	Gtk::Box* fields_box_ = nullptr;
	Gtk::DrawingArea* badge_ = nullptr;
	std::string badge_icon_ = "node-peg";
	Gtk::Box* actions_ = nullptr;
	Gtk::Button* link_ = nullptr;
	std::vector<Field> fields_;
	sigc::connection selection_connection_;
	sigc::connection time_connection_;
	sigc::connection changed_connection_;
	bool syncing_ = false;
	bool force_ = false; //!< refresh also the field being typed in

	synfig::Layer::Handle layer() const;
	void refresh();
	void link_drawing();
	void reset_pose();

	Gtk::Entry* limit_min_ = nullptr;
	Gtk::Entry* limit_max_ = nullptr;
	Gtk::DrawingArea* limit_gauge_ = nullptr;
	Gtk::Button* limit_off_ = nullptr;
	double limit_fraction_ = -1; //!< where the current turn is between the two ends; -1 without a limit
	//! Set one end of the rotation limit; the first one converts the angle into a Range
	void set_limit_end(bool is_min, double degrees);
	void remove_limit();
};

} // namespace studio

#endif
