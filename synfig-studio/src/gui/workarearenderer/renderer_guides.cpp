/* === S Y N F I G ========================================================= */
/*!	\file renderer_guides.cpp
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

#include "renderer_guides.h"
#include <cmath>
#include <gui/workarea.h>
#include <synfigapp/drawingguides.h>

#endif

/* === U S I N G =========================================================== */

using namespace studio;

/* === M A C R O S ========================================================= */

#define GUIDE_COLOR_CURRENT     Gdk::RGBA("#ff6f6f")

/* === G L O B A L S ======================================================= */

/* === P R O C E D U R E S ================================================= */

/* === M E T H O D S ======================================================= */

Renderer_Guides::~Renderer_Guides()
{
}

bool
Renderer_Guides::get_enabled_vfunc()const
{
	const synfigapp::DrawingGuides& dg = synfigapp::DrawingGuides::instance();
	return get_work_area()->get_show_guides() || (dg.enabled() && (!dg.guides().empty() || dg.full_cursor_display()));
}

bool
Renderer_Guides::event_vfunc(GdkEvent* /*event*/)
{
	// TODO : All the guides stuff done in WorkArea::on_drawing_area_event(GdkEvent *event)
	// could be done here for better code maintenance (or not).
	return false;
}

void
Renderer_Guides::render_vfunc(
	const Glib::RefPtr<Gdk::Window>& drawable,
	const Gdk::Rectangle& /*expose_area*/
)
{
	assert(get_work_area());
	if(!get_work_area())
		return;


	int drawable_w = drawable->get_width();
	int drawable_h = drawable->get_height();

	Cairo::RefPtr<Cairo::Context> cr = drawable->create_cairo_context();

	const synfig::Vector::value_type window_startx(get_work_area()->get_window_tl()[0]);
	const synfig::Vector::value_type window_starty(get_work_area()->get_window_tl()[1]);
	const float pw(get_pw()),ph(get_ph());

	synfig::Color guides_color(get_work_area()->get_guides_color());

	// Draw out the guides
	{
		cr->save();
		cr->set_line_cap(Cairo::LINE_CAP_BUTT);
		cr->set_line_join(Cairo::LINE_JOIN_MITER);
		cr->set_antialias(Cairo::ANTIALIAS_NONE);

		cr->set_line_width(1.0);
		std::valarray<double> dashes(2);
		dashes[0]=5.0;
		dashes[1]=5.0;
		cr->set_dash(dashes, 0);

		Duckmatic::GuideList::const_iterator iter;

		for (iter = get_work_area()->get_guide_list().begin(); iter!=get_work_area()->get_guide_list().end(); ++iter)
		{

			float x_center((iter->point[0]-window_startx)/pw);
			float y_center((iter->point[1]-window_starty)/ph);
			bool current_guide = false;

			if(iter==get_work_area()->curr_guide){
				cr->set_source_rgb(GDK_COLOR_TO_RGB(GUIDE_COLOR_CURRENT));
				current_guide = true;
			}
			else{
				cr->set_source_rgb(guides_color.get_r(),guides_color.get_g(),guides_color.get_b());
				current_guide = false;
			}
			if((iter->angle.get() != 0)  && (synfig::Angle::deg(iter->angle).get() != 90)){
				//draw the center of rotation for the selected guide
				if (current_guide) {
					cr->save();
					cr->unset_dash();
					cr->set_source_rgb(0,0,1.0);
					cr->set_line_width(1.0);
					cr->move_to(x_center + 6.0, y_center);
					cr->line_to(x_center - 6.0, y_center);
					cr->stroke();
					cr->move_to(x_center, y_center + 6.0);
					cr->line_to(x_center, y_center - 6.0);
//					cr->set_source_rgb(0,1,0); //should it instead be a circle ?
//					cr->arc(x_center, y_center, 3.0, 0, 6.82);
					cr->stroke();
					cr->restore();
				}
				float slope = -tan(iter->angle.get());
				//handling exception of when ruler is parallel to its center of rotation axis
				if (std::isinf(x_center))
					x_center = 1;
				if (std::isinf(y_center))
					y_center = 0;
				synfig::Point point1;
				synfig::Point point2;
				bool point1_done = false, point2_done = false;
				float temp =0;
				// equation of guide: y = slope*(x - x_center) + y_center
				// intersection with x = 0
				temp =  slope * (-x_center) + y_center;
				if (temp>0 && temp < drawable_h){
					point1_done = true;
					point1 = synfig::Point(0.0, temp);
				}
				//intersection with x = drawable_w
				temp =  slope * (drawable_w - x_center) + y_center;
				if (temp>0 && temp < drawable_h){
					if (point1_done){
						point2 = synfig::Point(drawable_w, temp);
						point2_done = true;
					} else{
						point1 = synfig::Point(drawable_w, temp);
						point1_done = true;
					}
				}
				if (!point2_done) {
					//intersection with y = 0
					temp = x_center + (-y_center)/slope;
					if (temp>0.0 && temp < drawable_w){
						if (point1_done){
							point2 = synfig::Point(temp, 0.0);
							point2_done = true;
						} else {
							point1 = synfig::Point(temp, 0.0);
						}
					}
				}
				if (!point2_done){
					//intersection with y = drawable_h
					temp = x_center + (drawable_h - y_center)/slope;
					if (temp>0.0 && temp < drawable_w){
						point2 = synfig::Point(temp, drawable_h);
					}
				}
				cr->move_to(point1[0],point1[1]);
				cr->line_to(
				point2[0],
				point2[1]
				);
				cr->stroke();
			} else {
				if (synfig::Angle::deg(iter->angle).get() == 90){
					cr->move_to(
						x_center,
						0
						);
					cr->line_to(
						x_center,
						drawable_h
					);
					cr->stroke();
				} else {
					cr->move_to(
						0,
						y_center
						);
					cr->line_to(
						drawable_w,
						y_center
					);
					cr->stroke();
				}
			}
		}

		cr->restore();
	}

	// T7.5: Render Harmony Drawing Guides (Ruler, Rotatable Square Grid, Symmetry, Alignment, Full Cursor)
	const synfigapp::DrawingGuides& dg = synfigapp::DrawingGuides::instance();
	if (dg.enabled()) {
		const double extent = std::hypot(double(drawable_w), double(drawable_h)) * 1.5;
		const double pi = 3.14159265358979323846;
		const synfigapp::DrawingGuide* active_g = dg.active_guide();

		auto world_to_scr = [&](const synfig::Point& wp) -> synfig::Point {
			return synfig::Point((wp[0] - window_startx) / pw, (wp[1] - window_starty) / ph);
		};
		auto draw_inf_line = [&](const synfig::Point& origin_w, double angle_deg) {
			const double rad = angle_deg * pi / 180.0;
			const synfig::Vector dir(std::cos(rad), std::sin(rad));
			const synfig::Point p0 = world_to_scr(origin_w);
			const synfig::Point p1 = world_to_scr(origin_w + dir);
			synfig::Vector sd = p1 - p0;
			const double mag = sd.mag();
			if (mag < 1e-6) return;
			sd /= mag;
			cr->move_to(p0[0] - sd[0] * extent, p0[1] - sd[1] * extent);
			cr->line_to(p0[0] + sd[0] * extent, p0[1] + sd[1] * extent);
			cr->stroke();
		};

		cr->save();
		const std::vector<synfigapp::DrawingGuide>& glist = dg.guides();
		for (size_t i = 0; i < glist.size(); ++i) {
			const synfigapp::DrawingGuide& g = glist[i];
			if (!g.visible) continue;
			const bool is_active = (active_g && active_g->id == g.id);
			if (g.is_symmetry()) {
				cr->set_source_rgba(0.95, 0.25, 0.75, is_active ? 0.90 : 0.45);
				cr->set_line_width(is_active ? 1.8 : 1.0);
				std::valarray<double> sdash(2);
				sdash[0] = 8.0; sdash[1] = 4.0;
				cr->set_dash(sdash, 0.0);
				if (g.type == synfigapp::GUIDE_SYMMETRY_VERTICAL || g.type == synfigapp::GUIDE_SYMMETRY_DUAL)
					draw_inf_line(g.origin, 90.0 + g.angle_deg);
				if (g.type == synfigapp::GUIDE_SYMMETRY_HORIZONTAL || g.type == synfigapp::GUIDE_SYMMETRY_DUAL)
					draw_inf_line(g.origin, g.angle_deg);
			} else if (g.type == synfigapp::GUIDE_SQUARE_GRID) {
				cr->set_source_rgba(0.20, 0.72, 0.95, is_active ? 0.55 : 0.28);
				cr->set_line_width(1.0);
				cr->unset_dash();
				const double sp = std::max(0.1, g.spacing);
				const double rad = g.angle_deg * pi / 180.0;
				const synfig::Vector u(std::cos(rad), std::sin(rad));
				const synfig::Vector v(-u[1], u[0]);
				for (int k = -12; k <= 12; ++k) {
					draw_inf_line(g.origin + v * (k * sp), g.angle_deg);
					draw_inf_line(g.origin + u * (k * sp), g.angle_deg + 90.0);
				}
			} else {
				// Ruler or Alignment Guide
				cr->set_source_rgba(0.15, 0.85, 0.65, is_active ? 0.90 : 0.50);
				cr->set_line_width(is_active ? 1.6 : 1.0);
				cr->unset_dash();
				draw_inf_line(g.origin, g.angle_deg);
				if (dg.show_reference_lines() && g.type == synfigapp::GUIDE_RULER) {
					cr->set_source_rgba(0.15, 0.85, 0.65, 0.30);
					std::valarray<double> rdash(2);
					rdash[0] = 3.0; rdash[1] = 5.0;
					cr->set_dash(rdash, 0.0);
					draw_inf_line(g.origin, g.angle_deg + 90.0);
				}
			}
		}

		// Full Cursor Display crosshairs across entire viewport
		if (dg.full_cursor_display() && dg.has_cursor()) {
			const synfig::Point cp = world_to_scr(dg.cursor_world());
			cr->set_source_rgba(0.95, 0.85, 0.20, 0.60);
			cr->set_line_width(1.0);
			std::valarray<double> cdash(2);
			cdash[0] = 4.0; cdash[1] = 4.0;
			cr->set_dash(cdash, 0.0);
			cr->move_to(0.0, cp[1]); cr->line_to(double(drawable_w), cp[1]);
			cr->move_to(cp[0], 0.0); cr->line_to(cp[0], double(drawable_h));
			cr->stroke();
		}
		cr->restore();
	}
}
