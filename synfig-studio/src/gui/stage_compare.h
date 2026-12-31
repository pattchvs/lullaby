/* === S Y N F I G ========================================================= */
/*!	\file stage_compare.h
**	\brief The Compositing screen's before/after split over the stage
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

#ifndef __SYNFIG_STUDIO_STAGE_COMPARE_H
#define __SYNFIG_STUDIO_STAGE_COMPARE_H

#include <vector>

#include <cairomm/surface.h>
#include <gtkmm/drawingarea.h>
#include <gtkmm/gesturedrag.h>
#include <gtkmm/overlay.h>

#include <synfig/time.h>

namespace studio {

class CanvasView;

//! Screen 10: left of a pink divider the stage shows the scene without its effects; a scalloped
//! handle drags the divider. Shown in Compositing when the scene has an effect that is on.
class StageCompare
{
public:
	StageCompare(CanvasView& view, Gtk::Overlay& stage);
	~StageCompare();

	void set_mode(bool compositing);

private:
	CanvasView& view_;
	Gtk::DrawingArea* picture_ = nullptr;  //!< the plain scene, the divider, the two labels
	Gtk::DrawingArea* handle_ = nullptr;   //!< 56 px, the only part that takes the pointer
	Glib::RefPtr<Gtk::GestureDrag> drag_;
	Cairo::RefPtr<Cairo::ImageSurface> plain_;
	int plain_w_ = 0, plain_h_ = 0;
	synfig::Time plain_time_;
	double split_ = 0.30, drag_split_ = 0.30;
	bool compositing_ = false, dirty_ = true, queued_ = false;
	std::vector<sigc::connection> connections_;

	bool has_effects() const;
	bool frame_on_screen(double& x0, double& y0, double& x1, double& y1) const;
	void refresh();
	void queue_render();
	void render_plain();
	bool draw_picture(const Cairo::RefPtr<Cairo::Context>& cr);
	bool draw_handle(const Cairo::RefPtr<Cairo::Context>& cr);
	void place_handle();
};

} // namespace studio

#endif
