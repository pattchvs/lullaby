/* === S Y N F I G ========================================================= */
/*!	\file renderer_grid.cpp
**	\brief Template File
**
**	\legal
**	Copyright (c) 2002-2005 Robert B. Quattlebaum Jr., Adrian Bentley
**  Copyright (c) 2011 Nikita Kitaev
**
**	This file is part of Synfig.
**
**	Synfig is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 2 of the License, or
**	(at your option) any later version.
**
**	Synfig is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with Synfig.  If not, see <https://www.gnu.org/licenses/>.
**	\endlegal
*/
/* ========================================================================= */

/* === H E A D E R S ======================================================= */

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "renderer_grid.h"

#include <gui/workarea.h>

#include <synfig/misc.h>
#include <synfigapp/viewcontrols.h>

#endif

/* === U S I N G =========================================================== */

using namespace synfig;
using namespace studio;

/* === M A C R O S ========================================================= */

/* === G L O B A L S ======================================================= */

/* === P R O C E D U R E S ================================================= */

/* === M E T H O D S ======================================================= */

Renderer_Grid::~Renderer_Grid()
{
}

bool
Renderer_Grid::get_enabled_vfunc()const
{
	const synfigapp::GridOverlayConfig& gc = synfigapp::ViewControls::instance().grid();
	return get_work_area()->grid_status() || gc.show_safe_area || gc.kind != synfigapp::GRID_SQUARE;
}

synfig::Vector
Renderer_Grid::get_grid_size()const
{
	return get_work_area()->get_grid_size();
}

void
Renderer_Grid::render_vfunc(
	const Glib::RefPtr<Gdk::Window>& drawable,
	const Gdk::Rectangle& /*expose_area*/
)
{
	assert(get_work_area());
	if(!get_work_area())
		return;

	Cairo::RefPtr<Cairo::Context> cr = drawable->create_cairo_context();

	int drawable_w = drawable->get_width();
	int drawable_h = drawable->get_height();

	synfig::Vector grid_size(get_grid_size());
	if(grid_size[0] < 0) grid_size[0] = -grid_size[0];
	if(grid_size[1] < 0) grid_size[1] = -grid_size[1];

	const synfig::Vector::value_type window_startx(get_work_area()->get_window_tl()[0]);
	const synfig::Vector::value_type window_endx(get_work_area()->get_window_br()[0]);
	const synfig::Vector::value_type window_starty(get_work_area()->get_window_tl()[1]);
	const synfig::Vector::value_type window_endy(get_work_area()->get_window_br()[1]);
	const float pw(get_pw()),ph(get_ph());
	
	synfig::Color grid_color(get_work_area()->get_grid_color());
	const synfigapp::GridOverlayConfig& gc = synfigapp::ViewControls::instance().grid();

	// T8.8: Field Chart (12-Field / 16-Field) or Proportion Grid
	if (gc.kind != synfigapp::GRID_SQUARE && get_work_area()->get_canvas()) {
		const synfig::RendDesc& desc = get_work_area()->get_canvas()->rend_desc();
		std::vector<synfigapp::LineSegment2D> lines;
		if (gc.kind == synfigapp::GRID_FIELD_12)
			lines = synfigapp::GridOverlayConfig::build_field_chart_lines(desc, 12, gc.outline_only);
		else if (gc.kind == synfigapp::GRID_FIELD_16)
			lines = synfigapp::GridOverlayConfig::build_field_chart_lines(desc, 16, gc.outline_only);
		else if (gc.kind == synfigapp::GRID_PROPORTION)
			lines = synfigapp::GridOverlayConfig::build_proportion_grid_lines(desc, gc.proportion_divisions, gc.outline_only);

		cr->save();
		for (size_t i = 0; i < lines.size(); ++i) {
			const synfigapp::LineSegment2D& seg = lines[i];
			cr->set_line_width(seg.major ? 1.5 : 0.85);
			cr->set_source_rgba(grid_color.get_r(), grid_color.get_g(), grid_color.get_b(), seg.major ? 0.85 : 0.45);
			cr->move_to((seg.a[0] - window_startx) / pw, (seg.a[1] - window_starty) / ph);
			cr->line_to((seg.b[0] - window_startx) / pw, (seg.b[1] - window_starty) / ph);
			cr->stroke();
		}
		cr->restore();
	}

	// T8.8: Safe Area (90% Action Safe + 80% Title Safe)
	if (gc.show_safe_area && get_work_area()->get_canvas()) {
		const synfig::RendDesc& desc = get_work_area()->get_canvas()->rend_desc();
		synfig::Rect action_safe, title_safe;
		synfigapp::GridOverlayConfig::build_safe_area_rects(desc, action_safe, title_safe);
		auto draw_rect = [&](const synfig::Rect& r, double rr, double gg, double bb) {
			const double x0 = (r.minx - window_startx) / pw;
			const double x1 = (r.maxx - window_startx) / pw;
			const double y0 = (r.miny - window_starty) / ph;
			const double y1 = (r.maxy - window_starty) / ph;
			cr->set_source_rgba(rr, gg, bb, 0.85);
			cr->rectangle(std::min(x0, x1), std::min(y0, y1), std::fabs(x1 - x0), std::fabs(y1 - y0));
			cr->stroke();
		};
		cr->save();
		cr->set_line_width(1.2);
		std::valarray<double> sdash(2);
		sdash[0] = 6.0; sdash[1] = 4.0;
		cr->set_dash(sdash, 0);
		draw_rect(action_safe, 0.25, 0.78, 0.95);
		draw_rect(title_safe,  0.98, 0.75, 0.22);
		cr->restore();
	}

	// Draw out the square grid when enabled and in square mode
	if(get_work_area()->grid_status() && gc.kind == synfigapp::GRID_SQUARE && !gc.outline_only && grid_size[0]>pw*3.5 && grid_size[1]>ph*3.5)
	{
		synfig::Vector::value_type x,y;

		x=floor(window_startx/grid_size[0])*grid_size[0];
		y=floor(window_starty/grid_size[1])*grid_size[1];

		cr->save();
		cr->set_line_cap(Cairo::LINE_CAP_BUTT);
		cr->set_line_join(Cairo::LINE_JOIN_MITER);
		cr->set_antialias(Cairo::ANTIALIAS_NONE);

		cr->set_line_width(1.0);
		cr->set_source_rgb(grid_color.get_r(),grid_color.get_g(),grid_color.get_b()); 
		std::valarray<double> dashes(2);
		dashes[0]=4.0;
		dashes[1]=4.0;
		cr->set_dash(dashes, 0);

		if(x<window_endx)
			for(;x<window_endx;x+=grid_size[0])
			{
				cr->move_to(
					round_to_int((x-window_startx)/pw),
					0
					);
				cr->line_to(
					round_to_int((x-window_startx)/pw),
					drawable_h
				);
				cr->stroke();
			}
		else
			for(;x>window_endx;x-=grid_size[0])
			{
				cr->move_to(
					round_to_int((x-window_startx)/pw),
					0
					);
				cr->line_to(
					round_to_int((x-window_startx)/pw),
					drawable_h
				);
				cr->stroke();
			}

		if(y<window_endy)
			for(;y<window_endy;y+=grid_size[1])
			{
				cr->move_to(
					0,
					round_to_int((y-window_starty)/ph)
					);
				cr->line_to(
					drawable_w,
					round_to_int((y-window_starty)/ph)
				);
				cr->stroke();
			}
		else
			for(;y>window_endy;y-=grid_size[1])
			{
				cr->move_to(
					0,
					round_to_int((y-window_starty)/ph)
					);
				cr->line_to(
					drawable_w,
					round_to_int((y-window_starty)/ph)
				);
				cr->stroke();
			}
		cr->restore();
	}
}
