/* === L U L L A B Y ======================================================= */
/*!	\file renderer_shifttrace.cpp
**	\brief Interactive WorkArea overlay renderer for Shift & Trace handles.
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**
**	This file is part of Lullaby (derived from Synfig Studio).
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

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "renderer_shifttrace.h"

#include <cmath>
#include <cstdio>

#include <gdk/gdkkeysyms.h>

#include <gui/exception_guard.h>
#include <gui/localization.h>
#include <gui/workarea.h>
#include <synfig/general.h>
#include <synfigapp/viewcontrols.h>

#endif

using namespace synfig;
using namespace studio;

namespace {

static const double kRingRadiusPx = 64.0;
static const double kCenterHitRadiusPx = 16.0;
static const double kRotateHitRadiusPx = 16.0;

static void draw_rounded_rect(
	const Cairo::RefPtr<Cairo::Context>& cr,
	double x, double y, double w, double h, double r )
{
	const double pi = 3.14159265358979323846;
	cr->begin_new_sub_path();
	cr->arc(x + w - r, y + r, r, -pi * 0.5, 0.0);
	cr->arc(x + w - r, y + h - r, r, 0.0, pi * 0.5);
	cr->arc(x + r, y + h - r, r, pi * 0.5, pi);
	cr->arc(x + r, y + r, r, pi, pi * 1.5);
	cr->close_path();
}

} // anonymous namespace

Renderer_ShiftTrace::Renderer_ShiftTrace():
	drag_kind_(DRAG_NONE),
	drag_frame_(0),
	start_angle_(Angle::zero()),
	start_pointer_rad_(0.0),
	hover_rotate_(false),
	hover_center_(false)
{
}

Renderer_ShiftTrace::~Renderer_ShiftTrace()
{
}

bool
Renderer_ShiftTrace::get_enabled_vfunc() const
{
	return get_work_area()
		&& get_work_area()->get_onion_skin()
		&& get_work_area()->get_shift_trace_edit_mode();
}

void
Renderer_ShiftTrace::compute_handle_screen_positions(
	const Point& pivot_comp,
	const Vector& offset_comp,
	const Angle& angle,
	Point& out_center_scr,
	Point& out_rot_scr ) const
{
	const Point center_comp = pivot_comp + offset_comp;
	out_center_scr = comp_to_screen_coords(center_comp);

	const double rad = static_cast<double>(Angle::rad(angle).get());
	// Respect composition axis orientation (Synfig Y points up -> ph < 0)
	const double sx = (get_pw() < 0.0f) ? -1.0 : 1.0;
	const double sy = (get_ph() < 0.0f) ? -1.0 : 1.0;
	out_rot_scr = Point(
		out_center_scr[0] + sx * kRingRadiusPx * std::cos(rad),
		out_center_scr[1] + sy * kRingRadiusPx * std::sin(rad)
	);
}

void
Renderer_ShiftTrace::render_vfunc(
	const Glib::RefPtr<Gdk::Window>& drawable,
	const Gdk::Rectangle& /*expose_area*/ )
{
	if (!get_enabled_vfunc())
		return;

	WorkArea* wa = get_work_area();
	Cairo::RefPtr<Cairo::Context> cr = drawable->create_cairo_context();
	cr->save();

	WorkArea::OnionReferenceFrame target;
	const bool has_target = wa->get_shift_trace_target_frame(target);

	const int view_w = drawable->get_width();

	if (!has_target) {
		const std::string msg = _("Shift & Trace: no onion skin reference frame at this time");
		cr->select_font_face("Sans", Cairo::FONT_SLANT_NORMAL, Cairo::FONT_WEIGHT_NORMAL);
		cr->set_font_size(12.0);
		Cairo::TextExtents ext;
		cr->get_text_extents(msg, ext);
		const double pad_x = 12.0, pad_y = 6.0;
		const double bw = ext.width + pad_x * 2.0;
		const double bh = ext.height + pad_y * 2.0;
		const double bx = std::max(8.0, (view_w - bw) * 0.5);
		const double by = 10.0;

		draw_rounded_rect(cr, bx, by, bw, bh, 6.0);
		cr->set_source_rgba(0.11, 0.13, 0.17, 0.88);
		cr->fill_preserve();
		cr->set_source_rgba(0.45, 0.65, 0.70, 0.9);
		cr->set_line_width(1.2);
		cr->stroke();

		cr->set_source_rgba(0.95, 0.96, 0.98, 1.0);
		cr->move_to(bx + pad_x - ext.x_bearing, by + pad_y - ext.y_bearing);
		cr->show_text(msg);
		cr->restore();
		return;
	}

	const synfigapp::ShiftTraceTransform xf = wa->get_shift_trace_table().get(target.frame_key);
	const synfigapp::OnionSkinConfig& cfg = wa->get_onion_skin_config();
	const Color accent = cfg.tint_enabled
		? cfg.color_for_direction(target.direction)
		: Color(0.45f, 0.65f, 0.70f, 1.0f);

	const Point pivot_comp = xf.has_pivot ? xf.pivot : Point(0, 0);
	Point center_scr, rot_scr;
	compute_handle_screen_positions(pivot_comp, xf.offset, xf.angle, center_scr, rot_scr);

	// 1. Original unshifted pivot marker (subtle cross) when offset is non-zero
	if (xf.offset.mag_squared() > 1e-8) {
		const Point orig_scr = comp_to_screen_coords(pivot_comp);
		cr->save();
		std::vector<double> dashes;
		dashes.push_back(4.0);
		dashes.push_back(4.0);
		cr->set_dash(dashes, 0.0);
		cr->set_line_width(1.2);
		cr->set_source_rgba(accent.get_r(), accent.get_g(), accent.get_b(), 0.55);
		cr->move_to(orig_scr[0], orig_scr[1]);
		cr->line_to(center_scr[0], center_scr[1]);
		cr->stroke();

		cr->unset_dash();
		cr->arc(orig_scr[0], orig_scr[1], 3.5, 0.0, 2.0 * 3.14159265358979323846);
		cr->fill();
		cr->restore();
	}

	const synfigapp::ShiftTraceProperties& st_props = synfigapp::ViewControls::instance().shift_trace();

	// T8.8: Optional Acme 3-hole Animation Peg Bar overlay (Top or Bottom)
	if (st_props.show_pegs) {
		cr->save();
		const double peg_y = (st_props.peg_position == synfigapp::PEG_TOP) ? 26.0 : (double(drawable->get_height()) - 26.0);
		const double mid_x = view_w * 0.5;
		cr->set_source_rgba(0.18, 0.22, 0.28, 0.80);
		draw_rounded_rect(cr, mid_x - 120.0, peg_y - 10.0, 240.0, 20.0, 4.0);
		cr->fill();
		cr->set_source_rgba(0.92, 0.94, 0.98, 0.92);
		// Center round peg hole
		cr->arc(mid_x, peg_y, 5.5, 0.0, 2.0 * 3.14159265358979323846);
		cr->fill();
		// Left & right slotted peg holes
		draw_rounded_rect(cr, mid_x - 86.0, peg_y - 4.0, 26.0, 8.0, 4.0);
		cr->fill();
		draw_rounded_rect(cr, mid_x + 60.0, peg_y - 4.0, 26.0, 8.0, 4.0);
		cr->fill();
		cr->restore();
	}

	// 2-5. Manipulators & Crosshair (respecting ShiftTraceProperties)
	if (st_props.show_manipulators) {
	// 2. Rotation ring
	cr->save();
	std::vector<double> ring_dash;
	ring_dash.push_back(5.0);
	ring_dash.push_back(4.0);
	cr->set_dash(ring_dash, 0.0);
	cr->set_line_width(drag_kind_ == DRAG_ROTATE || hover_rotate_ ? 2.2 : 1.5);
	cr->set_source_rgba(accent.get_r(), accent.get_g(), accent.get_b(), 0.85);
	cr->arc(center_scr[0], center_scr[1], kRingRadiusPx, 0.0, 2.0 * 3.14159265358979323846);
	cr->stroke();
	cr->restore();

	// 3. Rotation arm
	cr->save();
	cr->set_line_width(2.0);
	cr->set_source_rgba(accent.get_r(), accent.get_g(), accent.get_b(), 0.9);
	cr->move_to(center_scr[0], center_scr[1]);
	cr->line_to(rot_scr[0], rot_scr[1]);
	cr->stroke();
	cr->restore();

	// 4. Center Move/Pivot Handle
	cr->save();
	const double cr_r = (drag_kind_ == DRAG_MOVE || drag_kind_ == DRAG_PIVOT || hover_center_) ? 11.0 : 9.0;
	cr->arc(center_scr[0], center_scr[1], cr_r, 0.0, 2.0 * 3.14159265358979323846);
	cr->set_source_rgba(0.10, 0.12, 0.16, 0.85);
	cr->fill_preserve();
	cr->set_source_rgba(accent.get_r(), accent.get_g(), accent.get_b(), 1.0);
	cr->set_line_width(2.0);
	cr->stroke();

	if (st_props.show_crosshair) {
		// Crosshair inside center handle
		cr->set_source_rgba(1.0, 1.0, 1.0, 0.95);
		cr->set_line_width(1.4);
		cr->move_to(center_scr[0] - 5.0, center_scr[1]);
		cr->line_to(center_scr[0] + 5.0, center_scr[1]);
		cr->move_to(center_scr[0], center_scr[1] - 5.0);
		cr->line_to(center_scr[0], center_scr[1] + 5.0);
		cr->stroke();
	}
	cr->restore();

	// 5. Rotation knob
	cr->save();
	const double rot_r = (drag_kind_ == DRAG_ROTATE || hover_rotate_) ? 9.5 : 7.5;
	cr->arc(rot_scr[0], rot_scr[1], rot_r, 0.0, 2.0 * 3.14159265358979323846);
	cr->set_source_rgba(accent.get_r(), accent.get_g(), accent.get_b(), 0.95);
	cr->fill_preserve();
	cr->set_source_rgba(0.08, 0.10, 0.13, 0.95);
	cr->set_line_width(1.8);
	cr->stroke();

	cr->arc(rot_scr[0], rot_scr[1], 3.0, 0.0, 2.0 * 3.14159265358979323846);
	cr->set_source_rgba(1.0, 1.0, 1.0, 0.95);
	cr->fill();
	cr->restore();
	}

	// 6. Top HUD pill
	const double deg = static_cast<double>(Angle::deg(xf.angle).get());
	const char* dir_str = (target.direction < 0) ? _("Past") : _("Future");
	char buf[256];
	std::snprintf(
		buf, sizeof(buf),
		_("Shift & Trace  •  Frame %d (%s)  |  Offset: %.2f, %.2f  •  Rot: %.1f°  |  Drag: Move • Knob/Alt: Rotate • Shift: Pivot • R: Reset • Esc: Done"),
		target.frame_key,
		dir_str,
		static_cast<double>(xf.offset[0]),
		static_cast<double>(xf.offset[1]),
		deg
	);
	const std::string hud(buf);
	cr->select_font_face("Sans", Cairo::FONT_SLANT_NORMAL, Cairo::FONT_WEIGHT_NORMAL);
	cr->set_font_size(11.5);
	Cairo::TextExtents ext;
	cr->get_text_extents(hud, ext);

	const double pad_x = 12.0, pad_y = 6.0;
	const double bw = ext.width + pad_x * 2.0;
	const double bh = ext.height + pad_y * 2.0;
	const double bx = std::max(8.0, (view_w - bw) * 0.5);
	const double by = 10.0;

	draw_rounded_rect(cr, bx, by, bw, bh, 6.0);
	cr->set_source_rgba(0.10, 0.12, 0.16, 0.88);
	cr->fill_preserve();
	cr->set_source_rgba(accent.get_r(), accent.get_g(), accent.get_b(), 0.95);
	cr->set_line_width(1.3);
	cr->stroke();

	cr->set_source_rgba(0.96, 0.97, 0.99, 1.0);
	cr->move_to(bx + pad_x - ext.x_bearing, by + pad_y - ext.y_bearing);
	cr->show_text(hud);

	cr->restore();
}

bool
Renderer_ShiftTrace::event_vfunc(GdkEvent* event)
{
	SYNFIG_EXCEPTION_GUARD_BEGIN()

	if (!get_enabled_vfunc())
		return false;

	WorkArea* wa = get_work_area();

	switch (event->type) {
	case GDK_KEY_PRESS: {
		const guint key = event->key.keyval;
		const bool ctrl = (event->key.state & GDK_CONTROL_MASK) != 0;
		const synfigapp::ShiftTraceProperties& st_props = synfigapp::ViewControls::instance().shift_trace();
		const char* kn = gdk_keyval_name(key);
		const String matched = kn ? st_props.match_shortcut(String(kn)) : String();
		if (key == GDK_KEY_Escape || matched == "exit") {
			drag_kind_ = DRAG_NONE;
			wa->set_shift_trace_edit_mode(false);
			return true;
		}
		if (!ctrl && (key == GDK_KEY_r || key == GDK_KEY_R || matched == "reset")) {
			WorkArea::OnionReferenceFrame target;
			if (wa->get_shift_trace_target_frame(target)) {
				wa->reset_shift_trace_frame(target.frame_key);
				synfigapp::ViewControls::instance().shift_trace().reset_scale(target.frame_key);
			}
			return true;
		}
		if (!ctrl && (key == GDK_KEY_bracketleft || key == GDK_KEY_bracketright || matched == "prev_ref" || matched == "next_ref")) {
			const std::vector<WorkArea::OnionReferenceFrame> refs = wa->get_onion_reference_frames();
			if (!refs.empty()) {
				WorkArea::OnionReferenceFrame target;
				size_t idx = 0;
				if (wa->get_shift_trace_target_frame(target)) {
					for (size_t i = 0; i < refs.size(); ++i) {
						if (refs[i].frame_key == target.frame_key) {
							idx = i;
							break;
						}
					}
				}
				if (key == GDK_KEY_bracketleft || matched == "prev_ref")
					idx = (idx == 0) ? (refs.size() - 1) : (idx - 1);
				else
					idx = (idx + 1) % refs.size();
				wa->set_shift_trace_target_frame(refs[idx].frame_key);
			}
			return true;
		}
		return false;
	}
	case GDK_BUTTON_PRESS: {
		if (event->button.button != 1)
			return false;

		// T8.8: Ctrl+Click picks the nearest onion-skin reference drawing directly on canvas
		if ((event->button.state & GDK_CONTROL_MASK) != 0) {
			const std::vector<WorkArea::OnionReferenceFrame> refs = wa->get_onion_reference_frames();
			if (!refs.empty()) {
				const Point click_scr(event->button.x, event->button.y);
				std::vector<std::pair<int, Point> > centers;
				const synfigapp::ShiftTraceTable& st = wa->get_shift_trace_table();
				for (size_t i = 0; i < refs.size(); ++i) {
					const synfigapp::ShiftTraceTransform xf = st.get_effective(refs[i].frame_key);
					const Point pivot = xf.has_pivot ? xf.pivot : Point(0.0, 0.0);
					centers.push_back(std::make_pair(refs[i].frame_key, comp_to_screen_coords(pivot + xf.offset)));
				}
				const int picked = synfigapp::ShiftTraceProperties::pick_reference_frame_at(click_scr, centers, 10000.0);
				if (picked >= 0) {
					wa->set_shift_trace_target_frame(picked);
					wa->queue_draw();
				}
			}
			return true;
		}

		WorkArea::OnionReferenceFrame target;
		if (!wa->get_shift_trace_target_frame(target))
			return true; // consume left-click while in Shift & Trace edit mode

		const Point click_scr(event->button.x, event->button.y);
		const Point click_comp = screen_to_comp_coords(click_scr);
		const synfigapp::ShiftTraceTransform xf = wa->get_shift_trace_table().get(target.frame_key);
		const Point pivot_comp = xf.has_pivot ? xf.pivot : Point(0, 0);
		Point center_scr, rot_scr;
		compute_handle_screen_positions(pivot_comp, xf.offset, xf.angle, center_scr, rot_scr);

		const bool alt = (event->button.state & GDK_MOD1_MASK) != 0;
		const bool shift = (event->button.state & GDK_SHIFT_MASK) != 0;

		drag_frame_ = target.frame_key;
		drag_start_comp_ = click_comp;
		start_offset_ = xf.offset;
		start_angle_ = xf.angle;
		start_pivot_ = pivot_comp;

		// Ensure Shift & Trace visibility is active when the user starts manipulating
		if (!wa->get_shift_trace_table().is_enabled())
			wa->set_shift_trace_enabled(true);

		if (alt || (click_scr - rot_scr).mag() <= kRotateHitRadiusPx) {
			drag_kind_ = DRAG_ROTATE;
			const Point center_comp = pivot_comp + xf.offset;
			start_pointer_rad_ = std::atan2(click_comp[1] - center_comp[1], click_comp[0] - center_comp[0]);
		} else if (shift) {
			drag_kind_ = DRAG_PIVOT;
		} else {
			drag_kind_ = DRAG_MOVE;
		}

		wa->queue_draw();
		return true;
	}
	case GDK_MOTION_NOTIFY: {
		const Point pos_scr(event->motion.x, event->motion.y);
		const Point pos_comp = screen_to_comp_coords(pos_scr);

		if (drag_kind_ != DRAG_NONE) {
			synfigapp::ShiftTraceTable& table = wa->get_shift_trace_table();
			synfigapp::ShiftTraceTransform xf = table.get(drag_frame_);
			if (!xf.has_pivot)
				xf.pivot = start_pivot_;

			if (drag_kind_ == DRAG_MOVE) {
				xf.offset = start_offset_ + (pos_comp - drag_start_comp_);
				table.set(drag_frame_, xf);
			} else if (drag_kind_ == DRAG_ROTATE) {
				const Point center_comp = start_pivot_ + start_offset_;
				const double cur_rad = std::atan2(pos_comp[1] - center_comp[1], pos_comp[0] - center_comp[0]);
				const double delta_rad = cur_rad - start_pointer_rad_;
				xf.angle = start_angle_ + Angle::rad(delta_rad);
				table.set(drag_frame_, xf);
			} else if (drag_kind_ == DRAG_PIVOT) {
				// Move pivot while keeping the rendered onion frame stationary on screen
				const Point new_pivot = start_pivot_ + (pos_comp - drag_start_comp_);
				const Vector dp = start_pivot_ - new_pivot;
				const double rad = static_cast<double>(Angle::rad(start_angle_).get());
				const double c = std::cos(rad);
				const double s = std::sin(rad);
				const Vector r_dp(dp[0] * c - dp[1] * s, dp[0] * s + dp[1] * c);
				xf.pivot = new_pivot;
				xf.has_pivot = true;
				xf.offset = start_offset_ + dp - r_dp;
				table.set(drag_frame_, xf);
			}

			wa->queue_draw();
			return true;
		}

		// Hover feedback
		WorkArea::OnionReferenceFrame target;
		bool new_hover_rot = false;
		bool new_hover_center = false;
		if (wa->get_shift_trace_target_frame(target)) {
			const synfigapp::ShiftTraceTransform xf = wa->get_shift_trace_table().get(target.frame_key);
			const Point pivot_comp = xf.has_pivot ? xf.pivot : Point(0, 0);
			Point center_scr, rot_scr;
			compute_handle_screen_positions(pivot_comp, xf.offset, xf.angle, center_scr, rot_scr);
			new_hover_rot = (pos_scr - rot_scr).mag() <= kRotateHitRadiusPx;
			new_hover_center = !new_hover_rot && (pos_scr - center_scr).mag() <= kCenterHitRadiusPx;
		}
		if (new_hover_rot != hover_rotate_ || new_hover_center != hover_center_) {
			hover_rotate_ = new_hover_rot;
			hover_center_ = new_hover_center;
			wa->queue_draw();
		}
		return false;
	}
	case GDK_BUTTON_RELEASE: {
		if (event->button.button == 1 && drag_kind_ != DRAG_NONE) {
			drag_kind_ = DRAG_NONE;
			wa->notify_onion_skin_changed();
			wa->queue_draw();
			return true;
		}
		return false;
	}
	default:
		break;
	}

	return false;

	SYNFIG_EXCEPTION_GUARD_END_BOOL(false)
}
