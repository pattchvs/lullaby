/* === S Y N F I G ========================================================= */
/*!	\file docks/dock_depthview.h
**	\brief Depth: the Pérola Compositing screen's side view of the scene's Z planes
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

#ifndef __SYNFIG_STUDIO_DOCK_DEPTHVIEW_H
#define __SYNFIG_STUDIO_DOCK_DEPTHVIEW_H

#include <map>
#include <memory>
#include <vector>

#include <cairomm/surface.h>
#include <gtkmm/drawingarea.h>
#include <gtkmm/gesturedrag.h>

#include <gui/docks/dock_canvasspecific.h>
#include <synfig/layer.h>
#include <synfig/time.h>
#include <synfigapp/action.h>

namespace studio {

//! Screen 10: the camera on the left, its field of view, and each layer of the scene as a
//! card at its Z. Drag a card to change its depth; a click selects it and puts the focus on it.
class Dock_DepthView : public Dock_CanvasSpecific
{
public:
	Dock_DepthView();
	~Dock_DepthView();

	//! Screen x of a depth: the camera stands at Z 6, the far end at Z −4
	static double x_of_z(double z, double width);
	static double z_of_x(double x, double width);

protected:
	void changed_canvas_view_vfunc(etl::loose_handle<CanvasView> canvas_view) override;

private:
	struct Card {
		synfig::Layer::LooseHandle layer;
		double x, y, w, h;
	};
	Gtk::DrawingArea area_;
	Glib::RefPtr<Gtk::GestureDrag> drag_;
	std::vector<Card> cards_;
	std::map<synfig::Layer*, Cairo::RefPtr<Cairo::ImageSurface>> thumbs_; //!< at most kMaxThumbs
	synfig::Time thumbs_time_;
	std::vector<sigc::connection> connections_;
	std::unique_ptr<synfigapp::Action::PassiveGrouper> drag_group_;
	int dragging_ = -1;
	double drag_z_ = 0;
	bool thumbs_queued_ = false;

	std::vector<synfig::Layer::Handle> planes() const;
	bool on_draw_area(const Cairo::RefPtr<Cairo::Context>& cr);
	void queue_thumbs();
	void render_thumbs();
	int card_at(double x, double y) const;
	void press(int card);
	void set_depth(const synfig::Layer::Handle& layer, double z, bool done);
};

} // namespace studio

#endif
