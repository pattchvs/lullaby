/* === S Y N F I G ========================================================= */
/*!	\file surface.cpp
**	\brief Template File
**
**	\legal
**	Copyright (c) 2002-2005 Robert B. Quattlebaum Jr., Adrian Bentley
**	Copyright (c) 2012-2013 Carlos López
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
**
** ========================================================================= */

/* === H E A D E R S ======================================================= */

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "surface.h"
#include "target_scanline.h"
#include "target_tile.h"
#include <synfig/localization.h>

#ifdef HAS_VIMAGE
#include <Accelerate/Accelerate.h>
#endif

#endif

using namespace synfig;

/* === M A C R O S ========================================================= */

/* === G L O B A L S ======================================================= */

class target2surface : public synfig::Target_Tile
{
public:
	String engine;
	Surface *surface;
	bool	 sized;
public:
	target2surface(Surface *surface, String engine):
		surface(surface), sized() { set_engine(engine); }

	virtual bool start_frame(synfig::ProgressCallback * /* cb */)
	{
		set_tile_w(desc.get_w());
		set_tile_h(desc.get_h());
		return true;
	}

	bool add_tile(const synfig::Surface &surface, int /* x */, int /* y */)
	{
		*this->surface = surface;
		return true;
	}

	void end_frame() { }
};

class target2surface_scanline : public synfig::Target_Scanline
{
public:
	Surface *surface;
	bool	 sized;

	target2surface_scanline(Surface *surface):
		surface(surface), sized() { }

	virtual bool set_rend_desc(synfig::RendDesc *newdesc)
	{
		assert(newdesc);
		assert(surface);
		return synfig::Target_Scanline::set_rend_desc(newdesc);
	}

	virtual bool start_frame(synfig::ProgressCallback * /* cb */)
	{
		if(surface->get_w() != desc.get_w() || surface->get_h() != desc.get_h())
			surface->set_wh(desc.get_w(),desc.get_h());
		return true;
	}

	virtual void end_frame()
		{ }

	virtual Color * start_scanline(int scanline)
		{ return (*surface)[scanline]; }

	virtual bool end_scanline()
		{ return true; }
};




/* === P R O C E D U R E S ================================================= */

/* === M E T H O D S ======================================================= */

Target_Tile::Handle
synfig::surface_target(Surface *surface, const String &engine)
	{ return Target_Tile::Handle(new target2surface(surface, engine)); }

Target_Scanline::Handle
synfig::surface_target_scanline(Surface *surface)
	{ return Target_Scanline::Handle(new target2surface_scanline(surface)); }



void
synfig::Surface::clear()
{
#ifdef HAS_VIMAGE
	fill(Color(0.5,0.5,0.5,0.0000001));
#else
	surface<Color, ColorPrep>::clear();
#endif
}

void
synfig::Surface::blit_to(alpha_pen& pen, int x, int y, int w, int h) const
{
	static const float epsilon(0.00001f);
	static const float color_epsilon(0.000001f);
	const float alpha(pen.get_alpha());
	if (fabsf(alpha) <= color_epsilon)
		return;
	const Color::BlendMethod method(pen.get_blend_method());

	auto clip_rect = [&](int &rx, int &ry, int &rw, int &rh) -> bool {
		if (rx >= get_w() || ry >= get_h())
			return false;
		if (rx < 0) { rw += rx; rx = 0; }
		if (ry < 0) { rh += ry; ry = 0; }
		rw = std::min((long)rw, (long)(pen.end_x() - pen.x()));
		rh = std::min((long)rh, (long)(pen.end_y() - pen.y()));
		rw = std::min(rw, get_w() - rx);
		rh = std::min(rh, get_h() - ry);
		return rw > 0 && rh > 0;
	};

	if (method == Color::BLEND_STRAIGHT && fabs(alpha - 1.0f) < epsilon)
	{
		if (!clip_rect(x, y, w, h))
			return;

		const char *src = static_cast<const char*>(static_cast<const void*>(operator[](y) + x));
		char *dest = static_cast<char*>(static_cast<void*>(pen.x()));
		const size_t src_pitch = get_pitch();
		const size_t dst_pitch = pen.get_pitch();
		const size_t row_bytes = static_cast<size_t>(w) * sizeof(Color);
		for (int i = 0; i < h; ++i, src += src_pitch, dest += dst_pitch)
			memcpy(dest, src, row_bytes);
		return;
	}

	if (method == Color::BLEND_COMPOSITE)
	{
		if (!clip_rect(x, y, w, h))
			return;

		const char *src_row = static_cast<const char*>(static_cast<const void*>(operator[](y) + x));
		char *dst_row = static_cast<char*>(static_cast<void*>(pen.x()));
		const size_t src_pitch = get_pitch();
		const size_t dst_pitch = pen.get_pitch();
		const float one = Color::ceil;
		const float color_epsilon = 0.000001f;

		for (int row = 0; row < h; ++row, src_row += src_pitch, dst_row += dst_pitch)
		{
			const Color *s = reinterpret_cast<const Color*>(src_row);
			Color *d = reinterpret_cast<Color*>(dst_row);
			for (int col = 0; col < w; ++col)
			{
				const float a_src = s[col].get_a() * alpha;
				if (a_src == 0.0f)
				{
					if (fabsf(d[col].get_a()) <= color_epsilon)
						d[col] = Color::alpha();
					continue;
				}
				if (a_src == one)
				{
					d[col].set_r(s[col].get_r());
					d[col].set_g(s[col].get_g());
					d[col].set_b(s[col].get_b());
					d[col].set_a(one);
					continue;
				}
				const float a_dest = d[col].get_a();
				const float inv_a_src = one - a_src;
				const float a_out = a_src + a_dest * inv_a_src;
				if (fabsf(a_out) > color_epsilon)
				{
					Color sc = s[col];
					Color dc = d[col];
					sc *= a_src;
					dc *= a_dest;
					dc = sc + dc * inv_a_src;
					dc /= a_out;
					dc.set_a(a_out);
					d[col] = dc;
				}
				else
				{
					d[col] = Color::alpha();
				}
			}
		}
		return;
	}

	if (method == Color::BLEND_ADD_COMPOSITE)
	{
		if (!clip_rect(x, y, w, h))
			return;

		const char *src_row = static_cast<const char*>(static_cast<const void*>(operator[](y) + x));
		char *dst_row = static_cast<char*>(static_cast<void*>(pen.x()));
		const size_t src_pitch = get_pitch();
		const size_t dst_pitch = pen.get_pitch();

		for (int row = 0; row < h; ++row, src_row += src_pitch, dst_row += dst_pitch)
		{
			const Color *s = reinterpret_cast<const Color*>(src_row);
			Color *d = reinterpret_cast<Color*>(dst_row);
			for (int col = 0; col < w; ++col)
			{
				const float aa = s[col].get_a() * alpha;
				const float ba = d[col].get_a();
				if (aa == 0.0f)
				{
					if (ba > 1e-8f && ba <= 1.0f)
						continue;
					if (ba == 0.0f && d[col].get_r() == 0.0f && d[col].get_g() == 0.0f && d[col].get_b() == 0.0f)
						continue;
				}
				const float out_a = synfig::clamp(ba + aa, 0.f, 1.f);
				const float k = fabs(out_a) > 1e-8 ? static_cast<float>(1.0 / out_a) : 0.0f;
				const float ka = aa * k;
				const float kb = ba * k;
				d[col].set_r(d[col].get_r() * kb + s[col].get_r() * ka);
				d[col].set_g(d[col].get_g() * kb + s[col].get_g() * ka);
				d[col].set_b(d[col].get_b() * kb + s[col].get_b() * ka);
				d[col].set_a(out_a);
			}
		}
		return;
	}

	surface<Color, ColorPrep>::blit_to(pen,x,y,w,h);
}





