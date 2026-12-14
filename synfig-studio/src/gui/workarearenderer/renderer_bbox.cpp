/* === S Y N F I G ========================================================= */
/*!	\file renderer_bbox.cpp
**  \brief Renderer_BBox class is used to render in the workarea the bounding box
** of the selected layer(s)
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

#include "renderer_bbox.h"
#include <gui/canvasview.h>
#include <gui/transform_prefs.h>
#include <gui/workarea.h>

#endif

/* === U S I N G =========================================================== */

using namespace synfig;
using namespace studio;

/* === M A C R O S ========================================================= */

#define BBOX_COLOR_OUTLINE      Gdk::RGBA("#ffffff")
#define BBOX_COLOR_FAILBACK     Gdk::RGBA("#000000")

/* === G L O B A L S ======================================================= */

/* === P R O C E D U R E S ================================================= */

/* === M E T H O D S ======================================================= */

Renderer_BBox::~Renderer_BBox()
{
}

const synfig::Rect&
Renderer_BBox::get_bbox() const
{
	return get_work_area()->get_canvas_view()->get_bbox();
}

void
Renderer_BBox::render_vfunc(
	const Glib::RefPtr<Gdk::Window>& drawable,
	const Gdk::Rectangle& /*expose_area*/
)
{
	assert(get_work_area());
	if(!get_work_area())
		return;
	if (!get_work_area()->get_canvas_view())
		return;
	if (get_work_area()->get_canvas_view()->is_ducks_locked())
		return;

	Cairo::RefPtr<Cairo::Context> cr = drawable->create_cairo_context();

	const synfig::Vector::value_type window_startx(get_work_area()->get_window_tl()[0]);
	const synfig::Vector::value_type window_starty(get_work_area()->get_window_tl()[1]);
	const float pw(get_pw()),ph(get_ph());

	const synfig::Point curr_point(get_bbox().get_min());
	const synfig::Point drag_point(get_bbox().get_max());
	const TransformPrefs::BBoxStyle style = TransformPrefs::get_bbox_style();

	if (style != TransformPrefs::BBOX_OFF
		&& get_bbox().area()<10000000000000000.0 && get_bbox().area()>0.00000000000000001)
	{
		Point tl(std::min(drag_point[0],curr_point[0]),std::min(drag_point[1],curr_point[1]));
		Point br(std::max(drag_point[0],curr_point[0]),std::max(drag_point[1],curr_point[1]));

		tl[0]=(tl[0]-window_startx)/pw;
		tl[1]=(tl[1]-window_starty)/ph;
		br[0]=(br[0]-window_startx)/pw;
		br[1]=(br[1]-window_starty)/ph;
		if(tl[0]>br[0])
			std::swap(tl[0],br[0]);
		if(tl[1]>br[1])
			std::swap(tl[1],br[1]);

		cr->save();
		cr->set_line_cap(Cairo::LINE_CAP_BUTT);
		cr->set_line_join(Cairo::LINE_JOIN_MITER);

		cr->set_line_width(style == TransformPrefs::BBOX_CORNERS ? 2.0 : 1.0);
		cr->set_source_rgb(GDK_COLOR_TO_RGB(BBOX_COLOR_OUTLINE));

		// Operator difference was added in Cairo 1.9.4
		// It currently isn't supported by Cairomm
#if CAIRO_VERSION >= 10904
		cairo_set_operator(cr->cobj(), CAIRO_OPERATOR_DIFFERENCE);
#else
		// Fallback: set color to black
        cr->set_source_rgb(GDK_COLOR_TO_RGB(BBOX_COLOR_FAILBACK));
#endif

		const double x0 = int(tl[0]) + 0.5;
		const double y0 = int(tl[1]) + 0.5;
		const double w  = int(br[0] - tl[0] + 1);
		const double h  = int(br[1] - tl[1] + 1);

		if (style == TransformPrefs::BBOX_CORNERS) {
			const double len = std::max(6.0, std::min(18.0, std::min(w, h) * 0.25));
			// Top-left
			cr->move_to(x0, y0 + len); cr->line_to(x0, y0); cr->line_to(x0 + len, y0);
			// Top-right
			cr->move_to(x0 + w - len, y0); cr->line_to(x0 + w, y0); cr->line_to(x0 + w, y0 + len);
			// Bottom-right
			cr->move_to(x0 + w, y0 + h - len); cr->line_to(x0 + w, y0 + h); cr->line_to(x0 + w - len, y0 + h);
			// Bottom-left
			cr->move_to(x0 + len, y0 + h); cr->line_to(x0, y0 + h); cr->line_to(x0, y0 + h - len);
			cr->stroke();
		} else {
			if (style == TransformPrefs::BBOX_DASHED) {
				std::valarray<double> dashes(2);
				dashes[0] = 6.0;
				dashes[1] = 4.0;
				cr->set_dash(dashes, 0.0);
			}
			cr->rectangle(x0, y0, w, h);
			cr->stroke();
		}

		cr->restore();
	}

	// Render temporary shared pivot crosshair if set for multi-layer Transform Tool
	if (get_work_area()->has_temp_pivot()) {
		const Point tp = get_work_area()->get_temp_pivot();
		const double px = (tp[0] - window_startx) / pw;
		const double py = (tp[1] - window_starty) / ph;
		cr->save();
		cr->set_line_width(3.0);
		cr->set_source_rgba(0.05, 0.08, 0.12, 0.85);
		cr->arc(px, py, 7.0, 0.0, 2.0 * M_PI);
		cr->stroke();
		cr->set_line_width(1.6);
		cr->set_source_rgba(0.18, 0.86, 0.98, 0.95);
		cr->arc(px, py, 7.0, 0.0, 2.0 * M_PI);
		cr->move_to(px - 11.0, py); cr->line_to(px + 11.0, py);
		cr->move_to(px, py - 11.0); cr->line_to(px, py + 11.0);
		cr->stroke();
		cr->restore();
	}
}
