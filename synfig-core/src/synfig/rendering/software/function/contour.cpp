/* === S Y N F I G ========================================================= */
/*!	\file synfig/rendering/software/function/contour.cpp
**	\brief Contour
**
**	\legal
**	......... ... 2015 Ivan Mahonin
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

#include "contour.h"

#include <synfig/debug/debugsurface.h>

#endif

using namespace synfig;
using namespace rendering;

/* === M A C R O S ========================================================= */

/* === G L O B A L S ======================================================= */

/* === P R O C E D U R E S ================================================= */

/* === M E T H O D S ======================================================= */

namespace {

class FastContourCompositePen : public synfig::Surface::pen
{
	Color value;
	float base_alpha;

	inline void blend_pixel(Color &dst, float a) const
	{
		static const float color_epsilon = 0.000001f;
		const float one = Color::ceil;
		if (fabsf(a) <= color_epsilon)
			return;
		const float a_src = value.get_a() * a;
		if (a_src == 0.0f) {
			if (fabsf(dst.get_a()) <= color_epsilon)
				dst = Color::alpha();
			return;
		}
		if (a_src == one) {
			dst.set_r(value.get_r());
			dst.set_g(value.get_g());
			dst.set_b(value.get_b());
			dst.set_a(one);
			return;
		}
		const float a_dest = dst.get_a();
		const float inv_a_src = one - a_src;
		const float a_out = a_src + a_dest * inv_a_src;
		if (fabsf(a_out) > color_epsilon) {
			Color sc = value;
			Color dc = dst;
			sc *= a_src;
			dc *= a_dest;
			dc = sc + dc * inv_a_src;
			dc /= a_out;
			dc.set_a(a_out);
			dst = dc;
		} else {
			dst = Color::alpha();
		}
	}

public:
	FastContourCompositePen(const synfig::Surface::pen &pen, float alpha):
		synfig::Surface::pen(pen), base_alpha(alpha) { }

	inline void set_value(const Color &c) { value = c; }
	inline void put_value() { blend_pixel(*x(), base_alpha); }
	inline void put_value_alpha(float a) { blend_pixel(*x(), base_alpha * a); }

	inline void put_hline(int l)
	{
		for (; l > 0; --l, inc_x())
			blend_pixel(*x(), base_alpha);
	}

	inline void put_block(int h, int w)
	{
		for (; h > 0; --h) {
			put_hline(w);
			dec_x(w);
			inc_y();
		}
	}
};

template<typename AlphaPen>
void render_polyspan_impl(
	synfig::Surface &target_surface,
	AlphaPen &p,
	const Polyspan &polyspan,
	bool invert,
	bool antialias,
	rendering::Contour::WindingStyle winding_style,
	const Color &color,
	bool simple_fill )
{
	synfig::Surface::pen sp(target_surface.begin());
	const RectInt &window = polyspan.get_window();
	const Polyspan::cover_array &covers = polyspan.get_covers();

	Polyspan::cover_array::const_iterator cur_mark = covers.begin();
	Polyspan::cover_array::const_iterator end_mark = covers.end();

	Real cover = 0, area = 0, alpha = 0;
	int	y = 0, x = 0;

	p.set_value(color);
	sp.set_value(color);
	cover = 0;

	if (cur_mark == end_mark)
	{
		if (invert)
		{
			if (simple_fill)
			{
				sp.move_to(window.minx, window.miny);
				sp.put_block(window.maxy - window.miny, window.maxx - window.minx);
			}
			else
			{
				p.move_to(window.minx, window.miny);
				p.put_block(window.maxy - window.miny, window.maxx - window.minx);
			}
		}
		return;
	}

	if (invert)
	{
		if (simple_fill)
		{
			sp.move_to(window.minx, window.miny);
			y = window.miny;
			int l = window.maxx - window.minx;
			sp.put_block(cur_mark->y - window.miny, l);
			l = cur_mark->x - window.minx;
			sp.move_to(window.minx, cur_mark->y);
			if (l) sp.put_hline(l);
		}
		else
		{
			p.move_to(window.minx, window.miny);
			y = window.miny;
			int l = window.maxx - window.minx;
			p.put_block(cur_mark->y - window.miny, l);
			l = cur_mark->x - window.minx;
			p.move_to(window.minx, cur_mark->y);
			if (l) p.put_hline(l);
		}
	}

	while(true)
	{
		y = cur_mark->y;
		x = cur_mark->x;

		p.move_to(x,y);

		area = cur_mark->area;
		cover += cur_mark->cover;

		while(++cur_mark != covers.end())
		{
			if (y != cur_mark->y || x != cur_mark->x)
				break;

			area += cur_mark->area;
			cover += cur_mark->cover;
		}

		if (area)
		{
			alpha = polyspan.extract_alpha(cover - area, winding_style);
			if (invert) alpha = 1 - alpha;

			if (antialias)
			{
				if (alpha) p.put_value_alpha(alpha);
			}
			else
			{
				if (alpha >= .5) p.put_value();
			}

			p.inc_x();
			++x;
		}

		if (cur_mark == end_mark) break;

		if (y != cur_mark->y)
		{
			if (invert)
			{
				if (simple_fill)
				{
					sp.move_to(p);
					sp.put_hline(window.maxx - x);
				}
				else
				{
					p.put_hline(window.maxx - x);
				}

				if (++y != cur_mark->y)
				{
					if (simple_fill)
					{
						sp.move_to(window.minx, y);
						sp.put_block(cur_mark->y - y, window.maxx - window.minx);
					}
					else
					{
						p.move_to(window.minx, y);
						p.put_block(cur_mark->y - y, window.maxx - window.minx);
					}
				}

				if (simple_fill)
				{
					sp.move_to(window.minx, cur_mark->y);
					sp.put_hline(cur_mark->x - window.minx);
				}
				else
				{
					p.move_to(window.minx, cur_mark->y);
					p.put_hline(cur_mark->x - window.minx);
				}
			}

			cover = 0;
			continue;
		}

		if (x < cur_mark->x)
		{
			alpha = polyspan.extract_alpha(cover, winding_style);
			if (invert) alpha = 1 - alpha;
			if (alpha >= .5)
			{
				if (simple_fill)
				{
					sp.move_to(p);
					sp.put_hline(cur_mark->x - x);
					p.move_to(sp);
				}
				else
				{
					p.put_hline(cur_mark->x - x);
				}
			}
		}
	}

	if (invert)
	{
		if (simple_fill)
		{
			sp.move_to(p);
			sp.put_hline(window.maxx - x);
			sp.move_to(window.minx, y+1);
			sp.put_block(window.maxy - y - 1, window.maxx - window.minx);
		}
		else
		{
			p.put_hline(window.maxx - x);
			p.move_to(window.minx, y+1);
			p.put_block(window.maxy - y - 1, window.maxx - window.minx);
		}
	}
}

} // anonymous namespace

void
software::Contour::render_polyspan(
	synfig::Surface &target_surface,
	const Polyspan &polyspan,
	bool invert,
	bool antialias,
	rendering::Contour::WindingStyle winding_style,
	const Color &color,
	Color::value_type opacity,
	Color::BlendMethod blend_method )
{
	bool simple_fill = (Color::BLEND_METHODS_OVERWRITE_ON_ALPHA_ONE & (1 << blend_method))
			        && fabsf(1.f - opacity*color.get_a()) <= 1e-6;

	if (blend_method == Color::BLEND_COMPOSITE)
	{
		FastContourCompositePen fp(target_surface.begin(), opacity);
		render_polyspan_impl(target_surface, fp, polyspan, invert, antialias, winding_style, color, simple_fill);
		return;
	}

	synfig::Surface::alpha_pen p(target_surface.begin(), opacity, blend_method);
	render_polyspan_impl(target_surface, p, polyspan, invert, antialias, winding_style, color, simple_fill);
}

void
software::Contour::build_polyspan(
	const rendering::Contour::ChunkList &chunks,
	const Matrix &transform_matrix,
	Polyspan &out_polyspan,
	Real detail )
{
	Vector p1, pp0, pp1;
	for(rendering::Contour::ChunkList::const_iterator i = chunks.begin(); i != chunks.end(); ++i)
	{
		switch(i->type)
		{
			case rendering::Contour::CLOSE:
				out_polyspan.close();
				break;
			case rendering::Contour::MOVE:
				p1 = transform_matrix.get_transformed(i->p1);
				out_polyspan.move_to(p1[0], p1[1]);
				break;
			case rendering::Contour::LINE:
				p1 = transform_matrix.get_transformed(i->p1);
				out_polyspan.line_to(p1[0], p1[1], detail);
				break;
			case rendering::Contour::CONIC:
				p1 = transform_matrix.get_transformed(i->p1);
				pp0 = transform_matrix.get_transformed(i->pp0);
				out_polyspan.conic_to(p1[0], p1[1], pp0[0], pp0[1], detail);
				break;
			case rendering::Contour::CUBIC:
				p1 = transform_matrix.get_transformed(i->p1);
				pp0 = transform_matrix.get_transformed(i->pp0);
				pp1 = transform_matrix.get_transformed(i->pp1);
				out_polyspan.cubic_to(p1[0], p1[1], pp0[0], pp0[1], pp1[0], pp1[1], detail);
				break;
			default:
				break;
		}
	}
}


void
software::Contour::render_contour(
	synfig::Surface &target_surface,
	const rendering::Contour::ChunkList &chunks,
	bool invert,
	bool antialias,
	rendering::Contour::WindingStyle winding_style,
	const Matrix &transform_matrix,
	const Color &color,
	Color::value_type opacity,
	Color::BlendMethod blend_method )
{
	Polyspan polyspan;
	polyspan.init(0, 0, target_surface.get_w(), target_surface.get_h());
	build_polyspan(chunks, transform_matrix, polyspan);
	polyspan.sort_marks();

	return render_polyspan(
		target_surface,
		polyspan,
		invert,
		antialias,
		winding_style,
		color,
		opacity,
		blend_method );
}

/* === E N T R Y P O I N T ================================================= */
