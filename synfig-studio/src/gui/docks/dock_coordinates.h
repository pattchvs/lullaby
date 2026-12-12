/* === L U L L A B Y ======================================================= */
/*!	\file docks/dock_coordinates.h
**	\brief Coordinates panel: the keyframe of the current frame, always at hand (T8.2)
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

#ifndef __SYNFIG_STUDIO_DOCK_COORDINATES_H
#define __SYNFIG_STUDIO_DOCK_COORDINATES_H

#include <memory>
#include <vector>

#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/checkbutton.h>
#include <gtkmm/label.h>

#include <synfig/valuenodes/valuenode_animated.h>

#include <synfigapp/value_desc.h>

#include <gui/docks/dock_canvasspecific.h>

namespace studio {

class Widget_Waypoint;

/*!	Like Harmony's Coordinates and Control Points view: position, time, interpolation and ease of the keyframe at
**	the current frame. It follows the parameter selected in the Parameters panel, or the position of the selected layer. */
class Dock_Coordinates : public Dock_CanvasSpecific
{
	Gtk::Box box_;
	Gtk::Label title_;
	Gtk::Button previous_, next_, add_, remove_, apply_;
	Gtk::CheckButton auto_apply_;
	std::unique_ptr<Widget_Waypoint> form_;

	synfigapp::ValueDesc value_desc_;
	synfig::ValueNode_Animated::Handle node_;
	synfig::Waypoint key_;    //!< as it is in the scene
	synfig::Waypoint loaded_; //!< as the form shows it, with the rounding of its fields
	bool has_key_ = false;
	bool loading_ = false;

	std::vector<sigc::connection> connections_;
	sigc::connection node_connection_, refresh_connection_;

	void queue_refresh();
	//! Find the parameter to show
	void find_value();
	void refresh();
	void update_buttons();

	//! Edits that were not applied yet
	bool is_edited() const;
	void on_form_changed();
	void apply();
	void add_key();
	void remove_key();
	void seek_key(bool next);

protected:
	void init_canvas_view_vfunc(etl::loose_handle<CanvasView> canvas_view) override;
	void changed_canvas_view_vfunc(etl::loose_handle<CanvasView> canvas_view) override;

public:
	Dock_Coordinates();
	~Dock_Coordinates();
};

}; // END of namespace studio

#endif
