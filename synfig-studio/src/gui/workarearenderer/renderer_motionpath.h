/* === L U L L A B Y ======================================================= */
/*!	\file workarearenderer/renderer_motionpath.h
**	\brief Motion path of the selected layer on the stage (T8.2)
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

#ifndef __SYNFIG_RENDERER_MOTIONPATH_H
#define __SYNFIG_RENDERER_MOTIONPATH_H

#include <memory>
#include <functional>
#include <utility>
#include <vector>

#include <gtkmm/popover.h>

#include <synfig/time.h>
#include <synfig/vector.h>

#include <synfigapp/value_desc.h>

#include "workarearenderer.h"

namespace studio {

/*!	Like Harmony's Show Control: the path of the first selected layer, with a dot per frame and a square per key.
**	Drag a key to move it, click it to go to its frame, right-click it for its options.
**	Right-click the path to add a control point (a circle): it shapes the path and has no frame. */
class Renderer_MotionPath : public studio::WorkAreaRenderer
{
private:
	bool dragging_;
	bool moved_; //!< else it is a click
	synfig::Time drag_time_;
	int drag_point_; //!< a control point, or -1 for a key
	synfig::Point press_, pointer_; //!< in pixels
	std::unique_ptr<Gtk::Popover> menu_;

	synfigapp::ValueDesc get_path() const;
	synfig::Point to_screen(const synfig::Vector& position) const;
	//! The key under \a pos, but the one of the current frame: that is where the handle of the layer is
	bool find_key(const synfigapp::ValueDesc& path, const synfig::Point& pos, synfig::Time& time) const;
	//! The control point under \a pos, or -1
	int find_control_point(const synfigapp::ValueDesc& path, const synfig::Point& pos) const;
	//! Is the path itself under \a pos?
	bool is_on_path(const synfigapp::ValueDesc& path, const synfig::Point& pos) const;
	//! The path on the screen, frame by frame
	std::vector<synfig::Point> screen_points(const synfigapp::ValueDesc& path, int& step) const;
	synfig::Vector to_position(const synfig::Point& pos) const;

	typedef std::vector<std::pair<Glib::ustring, std::function<void()>>> MenuItems;
	void open_menu(const synfig::Point& pos, const MenuItems& items);
	void open_key_menu(const synfigapp::ValueDesc& path, const synfig::Time& time, const synfig::Point& pos);
	void open_control_point_menu(const synfigapp::ValueDesc& path, int index, const synfig::Point& pos);
	void open_path_menu(const synfigapp::ValueDesc& path, const synfig::Point& pos);

public:
	Renderer_MotionPath();

	void render_vfunc(const Glib::RefPtr<Gdk::Window>& drawable, const Gdk::Rectangle& expose_area) override;
	bool event_vfunc(GdkEvent* event) override;

protected:
	bool get_enabled_vfunc() const override;
};

}; // END of namespace studio

#endif
