/* === S Y N F I G ========================================================= */
/*!	\file brushlib.h
**	\brief Helper file to integrate libmypaint into synfig
**
**	\legal
**	......... ... 2014 Ivan Mahonin
**	Copyright (c) 2026 Lullaby Contributors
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

/* === S T A R T =========================================================== */

#ifndef __SYNFIG_BRUSH_H
#define __SYNFIG_BRUSH_H

/* === H E A D E R S ======================================================= */

extern "C" {
#include <mypaint-brush.h>
}
#include <synfig/angle.h> // we need PI
#include <synfig/surface.h>

/* === M A C R O S ========================================================= */

/* === T Y P E D E F S ===================================================== */

/* === C L A S S E S & S T R U C T S ======================================= */

// Names of the old brushlib, with the values of libmypaint.
enum {
	BRUSH_OPAQUE = MYPAINT_BRUSH_SETTING_OPAQUE,
	BRUSH_OPAQUE_MULTIPLY = MYPAINT_BRUSH_SETTING_OPAQUE_MULTIPLY,
	BRUSH_OPAQUE_LINEARIZE = MYPAINT_BRUSH_SETTING_OPAQUE_LINEARIZE,
	BRUSH_RADIUS_LOGARITHMIC = MYPAINT_BRUSH_SETTING_RADIUS_LOGARITHMIC,
	BRUSH_HARDNESS = MYPAINT_BRUSH_SETTING_HARDNESS,
	BRUSH_ANTI_ALIASING = MYPAINT_BRUSH_SETTING_ANTI_ALIASING,
	BRUSH_DABS_PER_BASIC_RADIUS = MYPAINT_BRUSH_SETTING_DABS_PER_BASIC_RADIUS,
	BRUSH_DABS_PER_ACTUAL_RADIUS = MYPAINT_BRUSH_SETTING_DABS_PER_ACTUAL_RADIUS,
	BRUSH_DABS_PER_SECOND = MYPAINT_BRUSH_SETTING_DABS_PER_SECOND,
	BRUSH_RADIUS_BY_RANDOM = MYPAINT_BRUSH_SETTING_RADIUS_BY_RANDOM,
	BRUSH_SPEED1_SLOWNESS = MYPAINT_BRUSH_SETTING_SPEED1_SLOWNESS,
	BRUSH_SPEED2_SLOWNESS = MYPAINT_BRUSH_SETTING_SPEED2_SLOWNESS,
	BRUSH_SPEED1_GAMMA = MYPAINT_BRUSH_SETTING_SPEED1_GAMMA,
	BRUSH_SPEED2_GAMMA = MYPAINT_BRUSH_SETTING_SPEED2_GAMMA,
	BRUSH_OFFSET_BY_RANDOM = MYPAINT_BRUSH_SETTING_OFFSET_BY_RANDOM,
	BRUSH_OFFSET_BY_SPEED = MYPAINT_BRUSH_SETTING_OFFSET_BY_SPEED,
	BRUSH_OFFSET_BY_SPEED_SLOWNESS = MYPAINT_BRUSH_SETTING_OFFSET_BY_SPEED_SLOWNESS,
	BRUSH_SLOW_TRACKING = MYPAINT_BRUSH_SETTING_SLOW_TRACKING,
	BRUSH_SLOW_TRACKING_PER_DAB = MYPAINT_BRUSH_SETTING_SLOW_TRACKING_PER_DAB,
	BRUSH_TRACKING_NOISE = MYPAINT_BRUSH_SETTING_TRACKING_NOISE,
	BRUSH_COLOR_H = MYPAINT_BRUSH_SETTING_COLOR_H,
	BRUSH_COLOR_S = MYPAINT_BRUSH_SETTING_COLOR_S,
	BRUSH_COLOR_V = MYPAINT_BRUSH_SETTING_COLOR_V,
	BRUSH_RESTORE_COLOR = MYPAINT_BRUSH_SETTING_RESTORE_COLOR,
	BRUSH_CHANGE_COLOR_H = MYPAINT_BRUSH_SETTING_CHANGE_COLOR_H,
	BRUSH_CHANGE_COLOR_L = MYPAINT_BRUSH_SETTING_CHANGE_COLOR_L,
	BRUSH_CHANGE_COLOR_HSL_S = MYPAINT_BRUSH_SETTING_CHANGE_COLOR_HSL_S,
	BRUSH_CHANGE_COLOR_V = MYPAINT_BRUSH_SETTING_CHANGE_COLOR_V,
	BRUSH_CHANGE_COLOR_HSV_S = MYPAINT_BRUSH_SETTING_CHANGE_COLOR_HSV_S,
	BRUSH_SMUDGE = MYPAINT_BRUSH_SETTING_SMUDGE,
	BRUSH_SMUDGE_LENGTH = MYPAINT_BRUSH_SETTING_SMUDGE_LENGTH,
	BRUSH_SMUDGE_RADIUS_LOG = MYPAINT_BRUSH_SETTING_SMUDGE_RADIUS_LOG,
	BRUSH_ERASER = MYPAINT_BRUSH_SETTING_ERASER,
	BRUSH_STROKE_THRESHOLD = MYPAINT_BRUSH_SETTING_STROKE_THRESHOLD,
	BRUSH_STROKE_DURATION_LOGARITHMIC = MYPAINT_BRUSH_SETTING_STROKE_DURATION_LOGARITHMIC,
	BRUSH_STROKE_HOLDTIME = MYPAINT_BRUSH_SETTING_STROKE_HOLDTIME,
	BRUSH_CUSTOM_INPUT = MYPAINT_BRUSH_SETTING_CUSTOM_INPUT,
	BRUSH_CUSTOM_INPUT_SLOWNESS = MYPAINT_BRUSH_SETTING_CUSTOM_INPUT_SLOWNESS,
	BRUSH_ELLIPTICAL_DAB_RATIO = MYPAINT_BRUSH_SETTING_ELLIPTICAL_DAB_RATIO,
	BRUSH_ELLIPTICAL_DAB_ANGLE = MYPAINT_BRUSH_SETTING_ELLIPTICAL_DAB_ANGLE,
	BRUSH_DIRECTION_FILTER = MYPAINT_BRUSH_SETTING_DIRECTION_FILTER,
	BRUSH_LOCK_ALPHA = MYPAINT_BRUSH_SETTING_LOCK_ALPHA,
	BRUSH_SETTINGS_COUNT = MYPAINT_BRUSH_SETTINGS_COUNT,
	BRUSH_OLD_SETTINGS_COUNT = BRUSH_LOCK_ALPHA + 1 //!< those the old brushlib had
};

enum {
	INPUT_PRESSURE = MYPAINT_BRUSH_INPUT_PRESSURE,
	INPUT_SPEED1 = MYPAINT_BRUSH_INPUT_SPEED1,
	INPUT_SPEED2 = MYPAINT_BRUSH_INPUT_SPEED2,
	INPUT_RANDOM = MYPAINT_BRUSH_INPUT_RANDOM,
	INPUT_STROKE = MYPAINT_BRUSH_INPUT_STROKE,
	INPUT_DIRECTION = MYPAINT_BRUSH_INPUT_DIRECTION,
	INPUT_TILT_DECLINATION = MYPAINT_BRUSH_INPUT_TILT_DECLINATION,
	INPUT_TILT_ASCENSION = MYPAINT_BRUSH_INPUT_TILT_ASCENSION,
	INPUT_CUSTOM = MYPAINT_BRUSH_INPUT_CUSTOM,
	INPUT_COUNT = MYPAINT_BRUSH_INPUTS_COUNT
};

enum {
	STATE_X = MYPAINT_BRUSH_STATE_X,
	STATE_Y = MYPAINT_BRUSH_STATE_Y,
	STATE_PRESSURE = MYPAINT_BRUSH_STATE_PRESSURE,
	STATE_ACTUAL_X = MYPAINT_BRUSH_STATE_ACTUAL_X,
	STATE_ACTUAL_Y = MYPAINT_BRUSH_STATE_ACTUAL_Y,
	STATE_STROKE = MYPAINT_BRUSH_STATE_STROKE,
	STATE_COUNT = MYPAINT_BRUSH_STATES_COUNT
};

namespace brushlib {
	//! A surface that libmypaint can paint on. Subclasses draw the dabs.
	class ActiveSurface {
		struct Link {
			MyPaintSurface surface;
			ActiveSurface* owner;
		} link_;

		static int c_draw_dab(MyPaintSurface* self, float x, float y, float radius,
			float color_r, float color_g, float color_b, float opaque, float hardness,
			float alpha_eraser, float aspect_ratio, float angle, float lock_alpha, float /* colorize */)
		{
			return reinterpret_cast<Link*>(self)->owner->draw_dab(x, y, radius, color_r, color_g, color_b,
				opaque, hardness, alpha_eraser, aspect_ratio, angle, lock_alpha) ? 1 : 0;
		}

		static void c_get_color(MyPaintSurface* self, float x, float y, float radius,
			float* color_r, float* color_g, float* color_b, float* color_a)
		{
			reinterpret_cast<Link*>(self)->owner->get_color(x, y, radius, color_r, color_g, color_b, color_a);
		}

	public:
		ActiveSurface()
		{
			link_.surface = MyPaintSurface();
			link_.surface.draw_dab = &c_draw_dab;
			link_.surface.get_color = &c_get_color;
			link_.surface.refcount = 1;
			link_.owner = this;
		}
		ActiveSurface(const ActiveSurface&) = delete;
		ActiveSurface& operator=(const ActiveSurface&) = delete;
		virtual ~ActiveSurface() { }

		MyPaintSurface* c_surface() { return &link_.surface; }

		virtual bool draw_dab(
			float /* x */, float /* y */,
			float /* radius */,
			float /* color_r */, float /* color_g */, float /* color_b */,
			float /* opaque */, float /* hardness */ = 0.5,
			float /* alpha_eraser */ = 1.0,
			float /* aspect_ratio */ = 1.0, float /* angle */ = 0.0,
			float /* lock_alpha */ = 0.0
		) { return false; };

		virtual void get_color(
			float /* x */, float /* y */,
			float /* radius */,
			float * color_r, float * color_g, float * color_b, float * color_a
		) { *color_r = 0.f; *color_g = 0.f; *color_b = 0.f; *color_a = 0.f; };
	};

	//! A brush of libmypaint, with the calls of the old brushlib.
	class Brush {
		MyPaintBrush* brush_;
	public:
		Brush(): brush_(mypaint_brush_new()) { mypaint_brush_from_defaults(brush_); }
		Brush(const Brush&) = delete;
		Brush& operator=(const Brush&) = delete;
		~Brush() { mypaint_brush_unref(brush_); }

		void set_base_value(int id, float value) { mypaint_brush_set_base_value(brush_, MyPaintBrushSetting(id), value); }
		float get_base_value(int id) const { return mypaint_brush_get_base_value(brush_, MyPaintBrushSetting(id)); }
		void set_mapping_n(int id, int input, int n) { mypaint_brush_set_mapping_n(brush_, MyPaintBrushSetting(id), MyPaintBrushInput(input), n); }
		void set_mapping_point(int id, int input, int index, float x, float y)
			{ mypaint_brush_set_mapping_point(brush_, MyPaintBrushSetting(id), MyPaintBrushInput(input), index, x, y); }
		float get_state(int i) const { return mypaint_brush_get_state(brush_, MyPaintBrushState(i)); }
		void set_state(int i, float value) { mypaint_brush_set_state(brush_, MyPaintBrushState(i), value); }
		bool stroke_to(ActiveSurface* surface, float x, float y, float pressure, float xtilt, float ytilt, double dtime)
			{ return mypaint_brush_stroke_to(brush_, surface->c_surface(), x, y, pressure, xtilt, ytilt, dtime) != 0; }
	};

	class SurfaceWrapper: public ActiveSurface {
	public:
		typedef synfig::Surface surface_type;
		surface_type *surface;
		int extra_left;
		int extra_right;
		int extra_top;
		int extra_bottom;
		int offset_x;
		int offset_y;

		explicit SurfaceWrapper(surface_type* surface = nullptr):
			surface(surface),
			extra_left(0), extra_right(0),
			extra_top(0), extra_bottom(0),
			offset_x(0), offset_y(0) { }

		void reset() {
			extra_left = 0;
			extra_right = 0;
			extra_top = 0;
			extra_bottom = 0;
			offset_x = 0;
			offset_y = 0;
		}

		virtual bool draw_dab(
			float x, float y,
			float radius,
			float color_r, float color_g, float color_b,
			float opaque, float hardness = 0.5,
			float alpha_eraser = 1.0,
			float aspect_ratio = 1.0, float angle = 0.0,
			float /* lock_alpha */ = 0.0
		) {
			if (!surface) return false;

			x += (float)offset_x;
			y += (float)offset_y;

			float cs = cosf(angle/180.f*(float)PI);
			float sn = sinf(angle/180.f*(float)PI);

			// calculate bounds
			if (aspect_ratio < 1.0) aspect_ratio = 1.0;
			if (hardness > 1.0) hardness = 1.0;
			if (hardness < 0.0) hardness = 0.0;
			float maxr = fabsf(radius);
			int x0 = (int)(x - maxr - 1.f);
			int x1 = (int)(x + maxr + 1.f);
			int y0 = (int)(y - maxr - 1.f);
			int y1 = (int)(y + maxr + 1.f);

			bool erase = alpha_eraser < 1.0;
			if ( !erase && (x0 < 0
			 || y0 < 0
			 || x1+1 > surface->get_w()
			 || y1+1 > surface->get_h()) )
			{
				int l = x0 < 0 ? x0 : 0;
				int t = y0 < 0 ? y0 : 0;
				int r = x1+1 > surface->get_w() ? x1+1 : surface->get_w();
				int b = y1+1 > surface->get_h() ? y1+1 : surface->get_h();

				extra_left   -= l; // increase because l and t is negative
				extra_top    -= t;
				extra_right  += r - surface->get_w();
				extra_bottom += b - surface->get_h();

				synfig::Surface tmp;
				tmp = *surface;
				surface->set_wh(r-l, b-t);
				surface->clear();
				synfig::Surface::pen p(surface->get_pen(-l, -t));
				tmp.blit_to(p);

				offset_x -= l;
				offset_y -= t;
				x -= (float)l; y -= (float)t;
				x0 -= l; y0 -= t;
				x1 -= l; y1 -= t;
			}

			y0 = std::max(y0, 0);
			y1 = std::min(y1, surface->get_h() - 1);
			x0 = std::max(x0, 0);
			x1 = std::min(x1, surface->get_w() - 1);

			for(int py = y0; py <= y1; py++)
			{
				for(int px = x0; px <= x1; px++)
				{
					float dx = (float)px - x;
					float dy = (float)py - y;
					float dyr = (dy*cs-dx*sn)*aspect_ratio;
					float dxr = (dy*sn+dx*cs);
					float dd = (dyr*dyr + dxr*dxr) / (radius*radius);
					if (dd <= 1.f)
					{
						float opa = dd < hardness
								  ? dd + 1-(dd/hardness)
								  : hardness/(1-hardness)*(1-dd);
						opa *= opaque;
						synfig::Color &c = (*surface)[py][px];
						if (erase)
						{
							c.set_a(c.get_a()*(1.0 - (1.0 - alpha_eraser)*opa));
						}
						else
						{
							float bg_alpha = c.get_a();
							float src_alpha = opa;

							float final_alpha = src_alpha + bg_alpha * (1.0 - src_alpha);

							if (final_alpha > 0.0001) {
								float src_weight = src_alpha / final_alpha;
								float bg_weight = (bg_alpha * (1.0 - src_alpha)) / final_alpha;

								c.set_r(color_r * src_weight + c.get_r() * bg_weight);
								c.set_g(color_g * src_weight + c.get_g() * bg_weight);
								c.set_b(color_b * src_weight + c.get_b() * bg_weight);
								c.set_a(std::min(1.0f, final_alpha));
							} else {
								c.set_r(color_r);
								c.set_g(color_g);
								c.set_b(color_b);
								c.set_a(src_alpha);
							}
						}
					}
				}
			}

			return true;
		};

		virtual void get_color(
			float x, float y,
			float /* radius */,
			float * color_r, float * color_g, float * color_b, float * color_a
		) {
			if (!surface) {
				*color_r = 0.f; *color_g = 0.f; *color_b = 0.f; *color_a = 0.f;
				return;
			}

			x += (float)offset_x;
			y += (float)offset_y;

			synfig::Color c = surface->cubic_sample(x, y);
			*color_r = c.get_r();
			*color_g = c.get_g();
			*color_b = c.get_b();
			*color_a = c.get_a();
		};
	};

}; // END of namespace brush

/* === E N D =============================================================== */

#endif
