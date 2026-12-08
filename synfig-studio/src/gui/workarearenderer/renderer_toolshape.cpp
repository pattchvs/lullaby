/* === L U L L A B Y ======================================================= */
/*!	\file renderer_toolshape.cpp
**	\brief What a tool is about to do: lines, areas and the size of a brush
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "renderer_toolshape.h"

#include <cmath>

#include <gui/workarea.h>

#endif

using namespace synfig;
using namespace studio;

void
Renderer_ToolShape::set(const ItemList& items)
{
	if (items_.empty() && items.empty())
		return;
	items_ = items;
	if (get_work_area())
		get_work_area()->queue_draw();
}

void
Renderer_ToolShape::render_vfunc(const Glib::RefPtr<Gdk::Window>& drawable, const Gdk::Rectangle& /*expose_area*/)
{
	Cairo::RefPtr<Cairo::Context> cr = drawable->create_cairo_context();
	cr->set_line_cap(Cairo::LINE_CAP_ROUND);
	cr->set_line_join(Cairo::LINE_JOIN_ROUND);
	const double unit = 1.0/std::fabs(get_work_area()->get_pw());

	for (const Item& item : items_) {
		if (item.points.empty())
			continue;
		std::vector<Point> points;
		for (const Point& p : item.points)
			points.push_back(get_work_area()->comp_to_screen_coords(p));

		if (item.radii.size() == points.size()) {
			// Drawn as a whole, so that the parts do not add up.
			cr->push_group();
			cr->set_source_rgb(0.90, 0.59, 0.77);
			for (size_t i = 1; i < points.size(); ++i) {
				cr->set_line_width((item.radii[i - 1] + item.radii[i])*unit);
				cr->move_to(points[i - 1][0], points[i - 1][1]);
				cr->line_to(points[i][0], points[i][1]);
				cr->stroke();
			}
			if (points.size() > 1) {
				cr->pop_group_to_source();
				cr->paint_with_alpha(0.5);
			} else {
				cr->pop_group();
			}
			// The brush itself. Two colors show over any drawing.
			for (int k = 0; k < 2; ++k) {
				cr->set_line_width(1.0);
				k ? cr->set_source_rgb(1.0, 1.0, 1.0) : cr->set_source_rgb(0.12, 0.23, 0.26);
				cr->arc(points.back()[0], points.back()[1], std::max(1.0, item.radii.back()*unit - k), 0.0, 6.2831853);
				cr->stroke();
			}
			continue;
		}

		cr->move_to(points[0][0], points[0][1]);
		for (size_t i = 1; i < points.size(); ++i)
			cr->line_to(points[i][0], points[i][1]);
		if (item.closed)
			cr->close_path();
		if (item.marker) {
			cr->set_line_width(4.5);
			cr->set_source_rgb(0.12, 0.23, 0.26);
			cr->stroke_preserve();
			cr->set_line_width(2.0);
			cr->set_source_rgb(1.0, 0.65, 0.85);
			cr->stroke();
			continue;
		}
		cr->set_line_width(1.5);
		cr->set_source_rgb(1.0, 1.0, 1.0);
		cr->stroke_preserve();
		std::vector<double> dashes(2, 4.0);
		cr->set_dash(dashes, 0.0);
		cr->set_source_rgb(0.12, 0.23, 0.26);
		cr->stroke();
		cr->unset_dash();
	}
}
