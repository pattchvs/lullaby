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
#include <vector>

#include <gtkmm/popover.h>

#include <synfig/time.h>
#include <synfig/vector.h>

#include <synfigapp/value_desc.h>

#include "workarearenderer.h"

namespace studio {

/*!	Like Harmony's Show Control: the path of the first selected layer, with a dot per frame and a square per key.
**	Drag a key to move it, click it to go to its frame, right-click it for its options. */
class Renderer_MotionPath : public studio::WorkAreaRenderer
{
private:
	bool dragging_;
	bool moved_; //!< else it is a click
	synfig::Time drag_time_;
	synfig::Point press_, pointer_; //!< in pixels
	std::unique_ptr<Gtk::Popover> menu_;

	synfigapp::ValueDesc get_path() const;
	synfig::Point to_screen(const synfig::Vector& position) const;
	//! The key under \a pos, but the one of the current frame: that is where the handle of the layer is
	bool find_key(const synfigapp::ValueDesc& path, const synfig::Point& pos, synfig::Time& time) const;
	void open_menu(const synfigapp::ValueDesc& path, const synfig::Time& time, const synfig::Point& pos);

public:
	Renderer_MotionPath();

	void render_vfunc(const Glib::RefPtr<Gdk::Window>& drawable, const Gdk::Rectangle& expose_area) override;
	bool event_vfunc(GdkEvent* event) override;

protected:
	bool get_enabled_vfunc() const override;
};

}; // END of namespace studio

#endif
