/* === L U L L A B Y ======================================================= */
/*!	\file docks/dock_xsheet.cpp
**	\brief Harmony-style Exposure Sheet (Xsheet) dock panel for Switch Groups.
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**
**	This file is part of Lullaby (a fork of Synfig).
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

#include "dock_xsheet.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>
#include <vector>

#include <gdk/gdkkeysyms.h>
#include <gdkmm/cursor.h>
#include <glibmm/main.h>
#include <gtkmm/adjustment.h>
#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/clipboard.h>
#include <gtkmm/comboboxtext.h>
#include <gtkmm/drawingarea.h>
#include <gtkmm/entry.h>
#include <gtkmm/entrycompletion.h>
#include <gtkmm/grid.h>
#include <gtkmm/liststore.h>
#include <gtkmm/menu.h>
#include <gtkmm/menuitem.h>
#include <gtkmm/overlay.h>
#include <gtkmm/scrollbar.h>
#include <gtkmm/searchentry.h>
#include <gtkmm/separatormenuitem.h>
#include <gtkmm/stylecontext.h>
#include <pangomm/layout.h>

#include <gui/canvasview.h>
#include <gui/localization.h>
#include <gui/smoothscroll.h>
#include <gui/timemodel.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/selectionmanager.h>
#include <synfigapp/xsheetmodel.h>

#endif

using namespace synfig;
using namespace synfigapp;
using namespace studio;

namespace {

constexpr int HEADER_H = 28;
constexpr int FRAME_COL_W = 54;
constexpr int COL_W = 96;
constexpr int ROW_H = 22;
constexpr int HANDLE_SIZE = 7;

template <typename T>
inline T clamp_val(T v, T lo, T hi)
{
	return v < lo ? lo : (v > hi ? hi : v);
}

String to_lower_ascii(const String& s)
{
	String out;
	out.reserve(s.size());
	for (unsigned char ch : s)
		out.push_back(static_cast<char>(std::tolower(ch)));
	return out;
}

bool is_primary_accel(guint state)
{
#ifdef __APPLE__
	return (state & (Gdk::META_MASK | Gdk::CONTROL_MASK)) != 0;
#else
	return (state & Gdk::CONTROL_MASK) != 0;
#endif
}

struct CompletionColumns : public Gtk::TreeModel::ColumnRecord
{
	Gtk::TreeModelColumn<Glib::ustring> name;
	CompletionColumns() { add(name); }
};

class XsheetGridWidget : public Gtk::DrawingArea
{
public:
	sigc::signal<void> signal_selection_changed;

	XsheetGridWidget(XsheetModel& model, etl::loose_handle<CanvasView> canvas_view):
		model_(model),
		canvas_view_(canvas_view),
		hadj_(Gtk::Adjustment::create(0, 0, 100, COL_W, COL_W * 2, 100)),
		vadj_(Gtk::Adjustment::create(0, 0, 100, ROW_H, ROW_H * 8, 100)),
		anchor_vcol_(-1),
		anchor_frame_(0),
		cursor_vcol_(-1),
		cursor_frame_(0),
		dragging_select_(false),
		dragging_hold_(false),
		hold_drag_to_frame_(0),
		inline_editing_(false),
		edit_vcol_(-1),
		edit_frame_(0)
	{
		set_can_focus(true);
		set_hexpand(true);
		set_vexpand(true);
		add_events(
			Gdk::BUTTON_PRESS_MASK
			| Gdk::BUTTON_RELEASE_MASK
			| Gdk::POINTER_MOTION_MASK
			| Gdk::SCROLL_MASK
			| Gdk::SMOOTH_SCROLL_MASK
			| Gdk::KEY_PRESS_MASK);

		hadj_->signal_value_changed().connect(sigc::mem_fun(*this, &XsheetGridWidget::on_scroll_changed));
		vadj_->signal_value_changed().connect(sigc::mem_fun(*this, &XsheetGridWidget::on_scroll_changed));

		// Inline cell editor with autocomplete over the Switch Group's drawings.
		completion_store_ = Gtk::ListStore::create(completion_cols_);
		completion_ = Gtk::EntryCompletion::create();
		completion_->set_model(completion_store_);
		completion_->set_text_column(completion_cols_.name);
		completion_->set_inline_completion(true);
		completion_->set_popup_completion(true);
		completion_->set_minimum_key_length(0);

		inline_entry_.set_completion(completion_);
		inline_entry_.set_has_frame(false);
		inline_entry_.set_halign(Gtk::ALIGN_START);
		inline_entry_.set_valign(Gtk::ALIGN_START);
		inline_entry_.signal_activate().connect(sigc::mem_fun(*this, &XsheetGridWidget::commit_inline_edit));
		inline_entry_.signal_key_press_event().connect(sigc::mem_fun(*this, &XsheetGridWidget::on_inline_key_press), false);
		inline_entry_.signal_focus_out_event().connect(sigc::mem_fun(*this, &XsheetGridWidget::on_inline_focus_out));
	}

	Gtk::Entry& inline_entry() { return inline_entry_; }
	Glib::RefPtr<Gtk::Adjustment> hadjustment() const { return hadj_; }
	Glib::RefPtr<Gtk::Adjustment> vadjustment() const { return vadj_; }

	void set_filter(const String& filter)
	{
		filter_ = to_lower_ascii(filter);
		rebuild_visible_columns();
		update_adjustments();
		queue_draw();
		signal_selection_changed.emit();
	}

	void sync_after_model_refresh()
	{
		rebuild_visible_columns();
		clamp_selection();
		update_adjustments();
		queue_draw();
		signal_selection_changed.emit();
	}

	void on_canvas_time_changed()
	{
		queue_draw();
	}

	int active_model_column() const
	{
		if (cursor_vcol_ < 0 || cursor_vcol_ >= static_cast<int>(visible_cols_.size()))
			return -1;
		return visible_cols_[cursor_vcol_];
	}

	bool has_selection() const
	{
		return !visible_cols_.empty() && anchor_vcol_ >= 0 && cursor_vcol_ >= 0;
	}

	void get_selection_bounds(int& vc0, int& vc1, int& f0, int& f1) const
	{
		vc0 = std::min(anchor_vcol_, cursor_vcol_);
		vc1 = std::max(anchor_vcol_, cursor_vcol_);
		f0 = std::min(anchor_frame_, cursor_frame_);
		f1 = std::max(anchor_frame_, cursor_frame_);
	}

	void apply_drawing_to_selection(const String& drawing)
	{
		if (!has_selection())
			return;
		int vc0, vc1, f0, f1;
		get_selection_bounds(vc0, vc1, f0, f1);
		if (vc0 == vc1 && f0 == f1) {
			model_.set_cell(visible_cols_[vc0], f0, drawing);
		} else {
			// Apply per visible column (respects active column filter!).
			for (int vc = vc0; vc <= vc1; ++vc)
				model_.fill_block(visible_cols_[vc], visible_cols_[vc], f0, f1, drawing);
		}
		queue_draw();
	}

	void extend_selection_hold_by(int delta_frames)
	{
		if (!has_selection() || delta_frames <= 0)
			return;
		int vc0, vc1, f0, f1;
		get_selection_bounds(vc0, vc1, f0, f1);
		const int target_frame = f1 + delta_frames;
		for (int vc = vc0; vc <= vc1; ++vc)
			model_.extend_hold(visible_cols_[vc], f0, target_frame);
		cursor_frame_ = target_frame;
		anchor_frame_ = f0;
		update_adjustments();
		queue_draw();
		signal_selection_changed.emit();
	}

	void extend_selection_hold_to_playhead()
	{
		if (!has_selection() || !canvas_view_ || !canvas_view_->time_model())
			return;
		const int playhead = model_.frame_of_time(canvas_view_->time_model()->get_time());
		int vc0, vc1, f0, f1;
		get_selection_bounds(vc0, vc1, f0, f1);
		if (playhead <= f0)
			return;
		for (int vc = vc0; vc <= vc1; ++vc)
			model_.extend_hold(visible_cols_[vc], f0, playhead);
		cursor_frame_ = playhead;
		anchor_frame_ = f0;
		update_adjustments();
		queue_draw();
		signal_selection_changed.emit();
	}

	void clear_selection()
	{
		if (!has_selection())
			return;
		int vc0, vc1, f0, f1;
		get_selection_bounds(vc0, vc1, f0, f1);
		if (vc0 == vc1) {
			model_.clear_block(visible_cols_[vc0], visible_cols_[vc0], f0, f1);
		} else {
			// If visible columns are contiguous in the model, clear in one single undo step;
			// otherwise clear each selected visible column.
			bool contiguous = true;
			for (int vc = vc0 + 1; vc <= vc1; ++vc) {
				if (visible_cols_[vc] != visible_cols_[vc - 1] + 1) {
					contiguous = false;
					break;
				}
			}
			if (contiguous) {
				model_.clear_block(visible_cols_[vc0], visible_cols_[vc1], f0, f1);
			} else {
				for (int vc = vc0; vc <= vc1; ++vc)
					model_.clear_block(visible_cols_[vc], visible_cols_[vc], f0, f1);
			}
		}
		queue_draw();
	}

	void copy_selection()
	{
		if (!has_selection())
			return;
		int vc0, vc1, f0, f1;
		get_selection_bounds(vc0, vc1, f0, f1);

		XsheetClipboard clip;
		clip.rows = f1 - f0 + 1;
		clip.cols = vc1 - vc0 + 1;
		clip.cells.resize(static_cast<size_t>(clip.rows * clip.cols));
		for (int r = 0; r < clip.rows; ++r) {
			const int frame = f0 + r;
			for (int c = 0; c < clip.cols; ++c) {
				const XsheetCell cell = model_.cell_at(visible_cols_[vc0 + c], frame);
				XsheetClipboardCell& out = clip.cells[static_cast<size_t>(r * clip.cols + c)];
				if (r == 0 || cell.is_key) {
					out.is_key = true;
					out.drawing = cell.drawing;
				} else {
					out.is_key = false;
				}
			}
		}
		clipboard_ = clip;
		if (auto sys_cb = Gtk::Clipboard::get())
			sys_cb->set_text(clip.to_tsv());
	}

	void paste_at_selection()
	{
		if (!has_selection())
			return;
		int vc0, vc1, f0, f1;
		get_selection_bounds(vc0, vc1, f0, f1);

		XsheetClipboard clip = clipboard_;
		if (auto sys_cb = Gtk::Clipboard::get()) {
			const Glib::ustring sys_text = sys_cb->wait_for_text();
			if (!sys_text.empty() && sys_text.raw() != clipboard_.to_tsv()) {
				XsheetClipboard parsed = XsheetClipboard::from_tsv(sys_text.raw());
				if (!parsed.empty())
					clip = std::move(parsed);
			}
		}
		if (clip.empty())
			return;

		// Check if destination visible columns are contiguous; if so, paste in a single Undo step.
		const int max_cols = std::min(clip.cols, static_cast<int>(visible_cols_.size()) - vc0);
		if (max_cols <= 0)
			return;

		bool contiguous = true;
		for (int c = 1; c < max_cols; ++c) {
			if (visible_cols_[vc0 + c] != visible_cols_[vc0 + c - 1] + 1) {
				contiguous = false;
				break;
			}
		}
		if (contiguous) {
			model_.paste_block(visible_cols_[vc0], f0, clip);
		} else {
			for (int c = 0; c < max_cols; ++c) {
				XsheetClipboard single_col;
				single_col.rows = clip.rows;
				single_col.cols = 1;
				single_col.cells.resize(static_cast<size_t>(clip.rows));
				for (int r = 0; r < clip.rows; ++r)
					single_col.cells[static_cast<size_t>(r)] = clip.cells[static_cast<size_t>(r * clip.cols + c)];
				model_.paste_block(visible_cols_[vc0 + c], f0, single_col);
			}
		}

		anchor_vcol_ = vc0;
		cursor_vcol_ = vc0 + max_cols - 1;
		anchor_frame_ = f0;
		cursor_frame_ = f0 + clip.rows - 1;
		update_adjustments();
		queue_draw();
		signal_selection_changed.emit();
	}

	void start_inline_edit(int vcol, int frame, const String& initial_text, bool replace_existing)
	{
		if (vcol < 0 || vcol >= static_cast<int>(visible_cols_.size()))
			return;
		if (frame < model_.first_frame() || frame > model_.last_frame())
			return;

		cancel_inline_edit();
		ensure_cell_visible(vcol, frame);

		const int model_col = visible_cols_[vcol];
		edit_vcol_ = vcol;
		edit_frame_ = frame;
		inline_editing_ = true;

		// Populate autocomplete suggestions with the Switch Group's child drawings.
		completion_store_->clear();
		for (const String& name : model_.columns()[model_col].available_drawings) {
			auto row = *(completion_store_->append());
			row[completion_cols_.name] = name;
		}
		{
			auto row = *(completion_store_->append());
			row[completion_cols_.name] = "-";
		}

		const int sx = static_cast<int>(hadj_->get_value());
		const int sy = static_cast<int>(vadj_->get_value());
		const int cell_x = FRAME_COL_W + vcol * COL_W - sx;
		const int cell_y = HEADER_H + (frame - model_.first_frame()) * ROW_H - sy;

		inline_entry_.set_margin_start(std::max(FRAME_COL_W, cell_x + 1));
		inline_entry_.set_margin_top(std::max(HEADER_H, cell_y + 1));
		inline_entry_.set_size_request(COL_W - 2, ROW_H - 2);

		if (replace_existing) {
			inline_entry_.set_text(initial_text);
			inline_entry_.show();
			inline_entry_.grab_focus();
			inline_entry_.set_position(-1);
		} else {
			const XsheetCell cur = model_.cell_at(model_col, frame);
			inline_entry_.set_text(cur.drawing);
			inline_entry_.show();
			inline_entry_.grab_focus();
			inline_entry_.select_region(0, -1);
		}
	}

	void cancel_inline_edit()
	{
		if (!inline_editing_)
			return;
		inline_editing_ = false;
		inline_entry_.hide();
		grab_focus();
		queue_draw();
	}

protected:
	void on_size_allocate(Gtk::Allocation& allocation) override
	{
		Gtk::DrawingArea::on_size_allocate(allocation);
		update_adjustments();
	}

	bool on_draw(const Cairo::RefPtr<Cairo::Context>& cr) override
	{
		const int w = get_allocated_width();
		const int h = get_allocated_height();
		if (w <= 0 || h <= 0)
			return true;

		auto style = get_style_context();
		const Gdk::RGBA bg = style->get_background_color(Gtk::STATE_FLAG_NORMAL);
		const Gdk::RGBA fg = style->get_color(Gtk::STATE_FLAG_NORMAL);
		const bool dark = (bg.get_red() * 0.299 + bg.get_green() * 0.587 + bg.get_blue() * 0.114) < 0.5;

		// Theme-aware surface colors + Lullaby brand accents (#73A7B3 blue, #E596C4 pink).
		const double bg_r = bg.get_red(), bg_g = bg.get_green(), bg_b = bg.get_blue();
		const double fg_r = fg.get_red(), fg_g = fg.get_green(), fg_b = fg.get_blue();
		const double alt_delta = dark ? 0.035 : -0.035;
		const double hdr_delta = dark ? -0.05 : -0.08;
		const double grid_alpha = dark ? 0.14 : 0.16;
		const double beat_alpha = dark ? 0.30 : 0.32;

		const double blue_r = 0x73 / 255.0, blue_g = 0xA7 / 255.0, blue_b = 0xB3 / 255.0;
		const double pink_r = 0xE5 / 255.0, pink_g = 0x96 / 255.0, pink_b = 0xC4 / 255.0;

		cr->set_source_rgb(bg_r, bg_g, bg_b);
		cr->paint();

		if (visible_cols_.empty()) {
			auto layout = create_pango_layout(
				model_.column_count() == 0
					? _("No Switch Groups in this scene.\nAdd a Switch Group layer (or import lip sync / Harmony rig) to time drawings in the Xsheet.")
					: _("No Switch Groups match the current filter."));
			layout->set_alignment(Pango::ALIGN_CENTER);
			layout->set_width(std::max(120, w - 32) * PANGO_SCALE);
			int tw = 0, th = 0;
			layout->get_pixel_size(tw, th);
			cr->set_source_rgba(fg_r, fg_g, fg_b, 0.65);
			cr->move_to((w - tw) * 0.5, std::max(24.0, (h - th) * 0.42));
			layout->show_in_cairo_context(cr);
			return true;
		}

		const int sx = static_cast<int>(hadj_->get_value());
		const int sy = static_cast<int>(vadj_->get_value());
		const int first_f = model_.first_frame();
		const int total_rows = model_.frame_count();
		const int total_cols = static_cast<int>(visible_cols_.size());

		const int cur_frame = (canvas_view_ && canvas_view_->time_model())
			? model_.frame_of_time(canvas_view_->time_model()->get_time())
			: first_f;

		const int row_start = std::max(0, sy / ROW_H);
		const int row_end = std::min(total_rows - 1, (sy + std::max(0, h - HEADER_H)) / ROW_H + 1);
		const int col_start = std::max(0, sx / COL_W);
		const int col_end = std::min(total_cols - 1, (sx + std::max(0, w - FRAME_COL_W)) / COL_W + 1);

		Pango::FontDescription font = style->get_font(Gtk::STATE_FLAG_NORMAL);
		Pango::FontDescription bold_font = font;
		bold_font.set_weight(Pango::WEIGHT_BOLD);

		auto draw_text = [&](const String& text, double x, double y, double max_w, bool bold, bool centered, double alpha) {
			auto layout = create_pango_layout(text);
			layout->set_font_description(bold ? bold_font : font);
			layout->set_ellipsize(Pango::ELLIPSIZE_END);
			layout->set_width(std::max(8, static_cast<int>(max_w)) * PANGO_SCALE);
			layout->set_alignment(centered ? Pango::ALIGN_CENTER : Pango::ALIGN_LEFT);
			int tw = 0, th = 0;
			layout->get_pixel_size(tw, th);
			cr->set_source_rgba(fg_r, fg_g, fg_b, alpha);
			cr->move_to(x, y + (ROW_H - th) * 0.5);
			layout->show_in_cairo_context(cr);
		};

		// 1. Scrollable data cells area
		cr->save();
		cr->rectangle(FRAME_COL_W, HEADER_H, std::max(0, w - FRAME_COL_W), std::max(0, h - HEADER_H));
		cr->clip();

		const int content_right = FRAME_COL_W + total_cols * COL_W - sx;
		const int content_bottom = HEADER_H + total_rows * ROW_H - sy;

		// Row backgrounds (alternating bands + 4-frame beat tint + current frame playhead row)
		for (int r = row_start; r <= row_end; ++r) {
			const int frame = first_f + r;
			const int y = HEADER_H + r * ROW_H - sy;
			if (frame == cur_frame) {
				cr->set_source_rgba(pink_r, pink_g, pink_b, dark ? 0.22 : 0.26);
				cr->rectangle(FRAME_COL_W, y, std::max(0, content_right - FRAME_COL_W), ROW_H);
				cr->fill();
			} else if ((r / 4) % 2 == 1) {
				cr->set_source_rgb(
					clamp_val(bg_r + alt_delta, 0.0, 1.0),
					clamp_val(bg_g + alt_delta, 0.0, 1.0),
					clamp_val(bg_b + alt_delta, 0.0, 1.0));
				cr->rectangle(FRAME_COL_W, y, std::max(0, content_right - FRAME_COL_W), ROW_H);
				cr->fill();
			}
		}

		// Selection fill
		if (has_selection()) {
			int vc0, vc1, f0, f1;
			get_selection_bounds(vc0, vc1, f0, f1);
			const int sel_x = FRAME_COL_W + vc0 * COL_W - sx;
			const int sel_y = HEADER_H + (f0 - first_f) * ROW_H - sy;
			const int sel_w = (vc1 - vc0 + 1) * COL_W;
			const int sel_h = (f1 - f0 + 1) * ROW_H;
			cr->set_source_rgba(blue_r, blue_g, blue_b, dark ? 0.26 : 0.22);
			cr->rectangle(sel_x, sel_y, sel_w, sel_h);
			cr->fill();
		}

		// Grid lines
		cr->set_line_width(1.0);
		for (int c = col_start; c <= col_end + 1 && c <= total_cols; ++c) {
			const double x = FRAME_COL_W + c * COL_W - sx + 0.5;
			cr->set_source_rgba(fg_r, fg_g, fg_b, grid_alpha);
			cr->move_to(x, HEADER_H);
			cr->line_to(x, std::min(h, content_bottom));
			cr->stroke();
		}
		for (int r = row_start; r <= row_end + 1 && r <= total_rows; ++r) {
			const double y = HEADER_H + r * ROW_H - sy + 0.5;
			const bool is_beat = (r % 4 == 0);
			cr->set_source_rgba(fg_r, fg_g, fg_b, is_beat ? beat_alpha : grid_alpha);
			cr->move_to(FRAME_COL_W, y);
			cr->line_to(std::min(w, content_right), y);
			cr->stroke();
		}

		// Cell contents (keys vs Harmony hold exposure lines)
		for (int vc = col_start; vc <= col_end; ++vc) {
			const int model_col = visible_cols_[vc];
			const int cell_x = FRAME_COL_W + vc * COL_W - sx;
			for (int r = row_start; r <= row_end; ++r) {
				const int frame = first_f + r;
				const int cell_y = HEADER_H + r * ROW_H - sy;
				const XsheetCell cell = model_.cell_at(model_col, frame);

				if (cell.is_key) {
					// Left accent bar indicating an explicit exposure key
					cr->set_source_rgba(blue_r, blue_g, blue_b, 0.90);
					cr->rectangle(cell_x + 1, cell_y + 2, 3, ROW_H - 4);
					cr->fill();

					if (cell.drawing.empty()) {
						draw_text("—", cell_x + 6, cell_y, COL_W - 10, false, true, 0.45);
					} else {
						draw_text(cell.drawing, cell_x + 8, cell_y, COL_W - 12, true, false, 0.96);
					}
				} else if (!cell.drawing.empty()) {
					// Classic Harmony vertical hold line
					const double mid_x = cell_x + COL_W * 0.5 + 0.5;
					cr->set_source_rgba(fg_r, fg_g, fg_b, 0.34);
					cr->set_line_width(1.5);
					cr->move_to(mid_x, cell_y + 1);
					cr->line_to(mid_x, cell_y + ROW_H - 1);
					cr->stroke();
				}
			}
		}

		// Selection border + bottom-right drag-to-extend handle
		if (has_selection()) {
			int vc0, vc1, f0, f1;
			get_selection_bounds(vc0, vc1, f0, f1);
			const double sel_x = FRAME_COL_W + vc0 * COL_W - sx + 0.5;
			const double sel_y = HEADER_H + (f0 - first_f) * ROW_H - sy + 0.5;
			const double sel_w = (vc1 - vc0 + 1) * COL_W - 1.0;
			const double sel_h = (f1 - f0 + 1) * ROW_H - 1.0;

			cr->set_source_rgb(blue_r, blue_g, blue_b);
			cr->set_line_width(2.0);
			cr->rectangle(sel_x, sel_y, sel_w, sel_h);
			cr->stroke();

			// Bottom-right corner hold-extend handle
			const double hx = sel_x + sel_w - HANDLE_SIZE + 2.0;
			const double hy = sel_y + sel_h - HANDLE_SIZE + 2.0;
			cr->set_source_rgb(blue_r, blue_g, blue_b);
			cr->rectangle(hx, hy, HANDLE_SIZE, HANDLE_SIZE);
			cr->fill();

			// Live drag-to-extend-hold preview box
			if (dragging_hold_ && hold_drag_to_frame_ > f1) {
				const double ext_y = HEADER_H + (f1 + 1 - first_f) * ROW_H - sy + 0.5;
				const double ext_h = (hold_drag_to_frame_ - f1) * ROW_H - 1.0;
				cr->set_source_rgba(pink_r, pink_g, pink_b, 0.22);
				cr->rectangle(sel_x, ext_y, sel_w, ext_h);
				cr->fill();
				cr->set_source_rgb(pink_r, pink_g, pink_b);
				cr->set_line_width(1.5);
				std::vector<double> dashes = {4.0, 3.0};
				cr->set_dash(dashes, 0.0);
				cr->rectangle(sel_x, ext_y, sel_w, ext_h);
				cr->stroke();
				cr->unset_dash();
			}
		}
		cr->restore();

		// 2. Frozen left Frame column
		cr->save();
		cr->rectangle(0, HEADER_H, FRAME_COL_W, std::max(0, h - HEADER_H));
		cr->clip();

		const double hdr_r = clamp_val(bg_r + hdr_delta, 0.0, 1.0);
		const double hdr_g = clamp_val(bg_g + hdr_delta, 0.0, 1.0);
		const double hdr_b = clamp_val(bg_b + hdr_delta, 0.0, 1.0);
		cr->set_source_rgb(hdr_r, hdr_g, hdr_b);
		cr->rectangle(0, HEADER_H, FRAME_COL_W, std::max(0, h - HEADER_H));
		cr->fill();

		for (int r = row_start; r <= row_end; ++r) {
			const int frame = first_f + r;
			const int y = HEADER_H + r * ROW_H - sy;
			if (frame == cur_frame) {
				cr->set_source_rgba(pink_r, pink_g, pink_b, 0.85);
				cr->rectangle(2, y + 2, FRAME_COL_W - 4, ROW_H - 4);
				cr->fill();
				// Dark ink text over Lullaby pink for crisp readability
				auto layout = create_pango_layout(std::to_string(frame));
				layout->set_font_description(bold_font);
				layout->set_width((FRAME_COL_W - 8) * PANGO_SCALE);
				layout->set_alignment(Pango::ALIGN_RIGHT);
				int tw = 0, th = 0;
				layout->get_pixel_size(tw, th);
				cr->set_source_rgb(0x1F / 255.0, 0x3A / 255.0, 0x42 / 255.0);
				cr->move_to(4, y + (ROW_H - th) * 0.5);
				layout->show_in_cairo_context(cr);
			} else {
				const bool is_beat = (r % 4 == 0);
				draw_text(std::to_string(frame), 4, y, FRAME_COL_W - 10, is_beat, true, is_beat ? 0.90 : 0.62);
			}
			cr->set_source_rgba(fg_r, fg_g, fg_b, (r % 4 == 0) ? beat_alpha : grid_alpha);
			cr->set_line_width(1.0);
			cr->move_to(0, y + 0.5);
			cr->line_to(FRAME_COL_W, y + 0.5);
			cr->stroke();
		}
		cr->restore();

		// 3. Frozen top Column Headers
		cr->save();
		cr->rectangle(FRAME_COL_W, 0, std::max(0, w - FRAME_COL_W), HEADER_H);
		cr->clip();
		cr->set_source_rgb(hdr_r, hdr_g, hdr_b);
		cr->rectangle(FRAME_COL_W, 0, std::max(0, w - FRAME_COL_W), HEADER_H);
		cr->fill();

		for (int vc = col_start; vc <= col_end; ++vc) {
			const int x = FRAME_COL_W + vc * COL_W - sx;
			const int model_col = visible_cols_[vc];
			const bool is_active_col = has_selection() && vc >= std::min(anchor_vcol_, cursor_vcol_) && vc <= std::max(anchor_vcol_, cursor_vcol_);
			if (is_active_col) {
				cr->set_source_rgba(blue_r, blue_g, blue_b, 0.25);
				cr->rectangle(x, 0, COL_W, HEADER_H);
				cr->fill();
			}
			auto layout = create_pango_layout(model_.columns()[model_col].name);
			layout->set_font_description(bold_font);
			layout->set_ellipsize(Pango::ELLIPSIZE_END);
			layout->set_width((COL_W - 10) * PANGO_SCALE);
			layout->set_alignment(Pango::ALIGN_CENTER);
			int tw = 0, th = 0;
			layout->get_pixel_size(tw, th);
			cr->set_source_rgba(fg_r, fg_g, fg_b, 0.92);
			cr->move_to(x + 5, (HEADER_H - th) * 0.5);
			layout->show_in_cairo_context(cr);

			cr->set_source_rgba(fg_r, fg_g, fg_b, beat_alpha);
			cr->set_line_width(1.0);
			cr->move_to(x + COL_W + 0.5, 0);
			cr->line_to(x + COL_W + 0.5, HEADER_H);
			cr->stroke();
		}
		cr->restore();

		// 4. Top-left corner ("Frame") + crisp header borders
		cr->set_source_rgb(hdr_r, hdr_g, hdr_b);
		cr->rectangle(0, 0, FRAME_COL_W, HEADER_H);
		cr->fill();
		{
			auto layout = create_pango_layout(_("Frame"));
			layout->set_font_description(bold_font);
			layout->set_width((FRAME_COL_W - 6) * PANGO_SCALE);
			layout->set_alignment(Pango::ALIGN_CENTER);
			int tw = 0, th = 0;
			layout->get_pixel_size(tw, th);
			cr->set_source_rgba(fg_r, fg_g, fg_b, 0.85);
			cr->move_to(3, (HEADER_H - th) * 0.5);
			layout->show_in_cairo_context(cr);
		}

		cr->set_source_rgba(fg_r, fg_g, fg_b, 0.35);
		cr->set_line_width(1.0);
		cr->move_to(0, HEADER_H + 0.5);
		cr->line_to(w, HEADER_H + 0.5);
		cr->move_to(FRAME_COL_W + 0.5, 0);
		cr->line_to(FRAME_COL_W + 0.5, h);
		cr->stroke();

		return true;
	}

	bool on_button_press_event(GdkEventButton* ev) override
	{
		if (inline_editing_)
			commit_inline_edit();
		grab_focus();

		if (visible_cols_.empty())
			return true;

		const int sx = static_cast<int>(hadj_->get_value());
		const int sy = static_cast<int>(vadj_->get_value());
		const double x = ev->x;
		const double y = ev->y;

		// Click on top column header -> select Switch Group layer in Canvas!
		if (y < HEADER_H && x >= FRAME_COL_W) {
			const int vcol = static_cast<int>((x - FRAME_COL_W + sx) / COL_W);
			if (vcol >= 0 && vcol < static_cast<int>(visible_cols_.size())) {
				const int mcol = visible_cols_[vcol];
				anchor_vcol_ = cursor_vcol_ = vcol;
				anchor_frame_ = model_.first_frame();
				cursor_frame_ = model_.last_frame();
				if (canvas_view_ && canvas_view_->get_selection_manager() && model_.columns()[mcol].layer) {
					canvas_view_->get_selection_manager()->set_selected_layer(model_.columns()[mcol].layer);
				}
				queue_draw();
				signal_selection_changed.emit();
			}
			return true;
		}

		// Click on Frame column -> scrub canvas playhead to that frame!
		if (x < FRAME_COL_W && y >= HEADER_H) {
			const int row = static_cast<int>((y - HEADER_H + sy) / ROW_H);
			const int frame = clamp_val(model_.first_frame() + row, model_.first_frame(), model_.last_frame());
			scrub_to_frame(frame);
			return true;
		}

		if (x < FRAME_COL_W || y < HEADER_H)
			return true;

		const int vcol = static_cast<int>((x - FRAME_COL_W + sx) / COL_W);
		const int row = static_cast<int>((y - HEADER_H + sy) / ROW_H);
		if (vcol < 0 || vcol >= static_cast<int>(visible_cols_.size()))
			return true;
		const int frame = clamp_val(model_.first_frame() + row, model_.first_frame(), model_.last_frame());

		// Right-click context menu
		if (ev->button == 3 && ev->type == GDK_BUTTON_PRESS) {
			if (!is_cell_in_selection(vcol, frame)) {
				anchor_vcol_ = cursor_vcol_ = vcol;
				anchor_frame_ = cursor_frame_ = frame;
				scrub_to_frame(frame);
				queue_draw();
				signal_selection_changed.emit();
			}
			show_context_menu(ev, vcol, frame);
			return true;
		}

		if (ev->button != 1)
			return true;

		// Double-click -> inline edit cell
		if (ev->type == GDK_2BUTTON_PRESS) {
			anchor_vcol_ = cursor_vcol_ = vcol;
			anchor_frame_ = cursor_frame_ = frame;
			scrub_to_frame(frame);
			start_inline_edit(vcol, frame, String(), false);
			return true;
		}

		// Check if user grabbed the bottom-right hold-extend drag handle!
		if (hit_hold_handle(x, y)) {
			int vc0, vc1, f0, f1;
			get_selection_bounds(vc0, vc1, f0, f1);
			dragging_hold_ = true;
			hold_drag_to_frame_ = f1;
			queue_draw();
			return true;
		}

		// Shift-click extends rectangular selection; normal click starts new selection.
		if (ev->state & Gdk::SHIFT_MASK && has_selection()) {
			cursor_vcol_ = vcol;
			cursor_frame_ = frame;
		} else {
			anchor_vcol_ = cursor_vcol_ = vcol;
			anchor_frame_ = cursor_frame_ = frame;
		}
		dragging_select_ = true;
		scrub_to_frame(frame);
		queue_draw();
		signal_selection_changed.emit();
		return true;
	}

	bool on_motion_notify_event(GdkEventMotion* ev) override
	{
		if (visible_cols_.empty())
			return true;

		const int sx = static_cast<int>(hadj_->get_value());
		const int sy = static_cast<int>(vadj_->get_value());

		if (dragging_hold_) {
			const int row = static_cast<int>((ev->y - HEADER_H + sy) / ROW_H);
			hold_drag_to_frame_ = clamp_val(model_.first_frame() + row, model_.first_frame(), model_.last_frame());
			queue_draw();
			return true;
		}

		if (dragging_select_) {
			const int vcol = clamp_val(
				static_cast<int>((ev->x - FRAME_COL_W + sx) / COL_W),
				0,
				static_cast<int>(visible_cols_.size()) - 1);
			const int row = static_cast<int>((ev->y - HEADER_H + sy) / ROW_H);
			const int frame = clamp_val(model_.first_frame() + row, model_.first_frame(), model_.last_frame());
			if (vcol != cursor_vcol_ || frame != cursor_frame_) {
				cursor_vcol_ = vcol;
				cursor_frame_ = frame;
				queue_draw();
				signal_selection_changed.emit();
			}
			return true;
		}

		// Hover cursor feedback over the bottom-right extend-hold handle
		if (auto win = get_window()) {
			if (hit_hold_handle(ev->x, ev->y)) {
				win->set_cursor(Gdk::Cursor::create(get_display(), "ns-resize"));
			} else {
				win->set_cursor();
			}
		}
		return true;
	}

	bool on_button_release_event(GdkEventButton* ev) override
	{
		if (ev->button != 1)
			return true;

		if (dragging_hold_) {
			dragging_hold_ = false;
			if (has_selection()) {
				int vc0, vc1, f0, f1;
				get_selection_bounds(vc0, vc1, f0, f1);
				if (hold_drag_to_frame_ > f1) {
					for (int vc = vc0; vc <= vc1; ++vc)
						model_.extend_hold(visible_cols_[vc], f0, hold_drag_to_frame_);
					anchor_frame_ = f0;
					cursor_frame_ = hold_drag_to_frame_;
					signal_selection_changed.emit();
				}
			}
			queue_draw();
			return true;
		}

		dragging_select_ = false;
		return true;
	}

	bool on_scroll_event(GdkEventScroll* ev) override
	{
		const bool horiz = (ev->state & Gdk::SHIFT_MASK) != 0;
		if (ev->direction == GDK_SCROLL_SMOOTH) {
			hadj_->set_value(clamp_val(hadj_->get_value() + smooth_scroll_pixels(ev->delta_x, COL_W * 0.5), hadj_->get_lower(), std::max(hadj_->get_lower(), hadj_->get_upper() - hadj_->get_page_size())));
			vadj_->set_value(clamp_val(vadj_->get_value() + smooth_scroll_pixels(ev->delta_y, ROW_H * 2.0), vadj_->get_lower(), std::max(vadj_->get_lower(), vadj_->get_upper() - vadj_->get_page_size())));
			return true;
		}

		auto adj = horiz ? hadj_ : vadj_;
		const double step = horiz ? COL_W * 0.5 : ROW_H * 3.0;
		double val = adj->get_value();
		if (ev->direction == GDK_SCROLL_UP || ev->direction == GDK_SCROLL_LEFT)
			val -= step;
		else if (ev->direction == GDK_SCROLL_DOWN || ev->direction == GDK_SCROLL_RIGHT)
			val += step;
		adj->set_value(clamp_val(val, adj->get_lower(), std::max(adj->get_lower(), adj->get_upper() - adj->get_page_size())));
		return true;
	}

	bool on_key_press_event(GdkEventKey* ev) override
	{
		if (visible_cols_.empty())
			return false;

		const bool accel = is_primary_accel(ev->state);
		const bool shift = (ev->state & Gdk::SHIFT_MASK) != 0;

		// Let Ctrl+Z / Cmd+Z / Ctrl+Y propagate to Studio's global Undo/Redo!
		if (accel && (ev->keyval == GDK_KEY_z || ev->keyval == GDK_KEY_Z || ev->keyval == GDK_KEY_y || ev->keyval == GDK_KEY_Y))
			return false;

		if (accel && (ev->keyval == GDK_KEY_c || ev->keyval == GDK_KEY_C)) {
			copy_selection();
			return true;
		}
		if (accel && (ev->keyval == GDK_KEY_v || ev->keyval == GDK_KEY_V)) {
			paste_at_selection();
			return true;
		}

		if (!has_selection()) {
			anchor_vcol_ = cursor_vcol_ = 0;
			anchor_frame_ = cursor_frame_ = model_.first_frame();
		}

		// Navigation
		int dcol = 0, drow = 0;
		if (ev->keyval == GDK_KEY_Left)       dcol = -1;
		else if (ev->keyval == GDK_KEY_Right) dcol = 1;
		else if (ev->keyval == GDK_KEY_Up)    drow = -1;
		else if (ev->keyval == GDK_KEY_Down)  drow = 1;
		else if (ev->keyval == GDK_KEY_Page_Up)   drow = -12;
		else if (ev->keyval == GDK_KEY_Page_Down) drow = 12;

		if (dcol != 0 || drow != 0) {
			cursor_vcol_ = clamp_val(cursor_vcol_ + dcol, 0, static_cast<int>(visible_cols_.size()) - 1);
			cursor_frame_ = clamp_val(cursor_frame_ + drow, model_.first_frame(), model_.last_frame());
			if (!shift) {
				anchor_vcol_ = cursor_vcol_;
				anchor_frame_ = cursor_frame_;
			}
			ensure_cell_visible(cursor_vcol_, cursor_frame_);
			if (drow != 0)
				scrub_to_frame(cursor_frame_);
			queue_draw();
			signal_selection_changed.emit();
			return true;
		}

		// Delete / BackSpace -> clear exposure key(s)
		if (ev->keyval == GDK_KEY_Delete || ev->keyval == GDK_KEY_BackSpace) {
			clear_selection();
			return true;
		}

		// '+' / '=' -> extend hold by 1 frame (classic Harmony shortcut!)
		if (ev->keyval == GDK_KEY_plus || ev->keyval == GDK_KEY_KP_Add || ev->keyval == GDK_KEY_equal) {
			extend_selection_hold_by(1);
			return true;
		}

		// Enter / F2 -> open inline editor
		if (ev->keyval == GDK_KEY_Return || ev->keyval == GDK_KEY_KP_Enter || ev->keyval == GDK_KEY_F2) {
			start_inline_edit(cursor_vcol_, cursor_frame_, String(), false);
			return true;
		}

		// Direct printable character -> start inline edit immediately (fast lip sync typing!)
		if (!accel && !(ev->state & Gdk::MOD1_MASK)) {
			const gunichar uc = gdk_keyval_to_unicode(ev->keyval);
			if (uc >= 32 && uc < 127) {
				const String seed(1, static_cast<char>(uc));
				start_inline_edit(cursor_vcol_, cursor_frame_, seed, true);
				return true;
			}
		}

		return false;
	}

private:
	XsheetModel& model_;
	etl::loose_handle<CanvasView> canvas_view_;
	Glib::RefPtr<Gtk::Adjustment> hadj_;
	Glib::RefPtr<Gtk::Adjustment> vadj_;
	String filter_;
	std::vector<int> visible_cols_;

	int anchor_vcol_;
	int anchor_frame_;
	int cursor_vcol_;
	int cursor_frame_;

	bool dragging_select_;
	bool dragging_hold_;
	int hold_drag_to_frame_;

	XsheetClipboard clipboard_;

	bool inline_editing_;
	int edit_vcol_;
	int edit_frame_;
	Gtk::Entry inline_entry_;
	CompletionColumns completion_cols_;
	Glib::RefPtr<Gtk::ListStore> completion_store_;
	Glib::RefPtr<Gtk::EntryCompletion> completion_;

	Gtk::Menu context_menu_;

	void rebuild_visible_columns()
	{
		visible_cols_.clear();
		const auto& cols = model_.columns();
		for (int i = 0; i < static_cast<int>(cols.size()); ++i) {
			if (filter_.empty()
			 || to_lower_ascii(cols[i].name).find(filter_) != String::npos
			 || to_lower_ascii(cols[i].path).find(filter_) != String::npos) {
				visible_cols_.push_back(i);
			}
		}
	}

	void clamp_selection()
	{
		if (visible_cols_.empty()) {
			anchor_vcol_ = cursor_vcol_ = -1;
			anchor_frame_ = cursor_frame_ = model_.first_frame();
			return;
		}
		const int max_vc = static_cast<int>(visible_cols_.size()) - 1;
		if (anchor_vcol_ < 0 || cursor_vcol_ < 0) {
			anchor_vcol_ = cursor_vcol_ = 0;
			anchor_frame_ = cursor_frame_ = model_.first_frame();
		} else {
			anchor_vcol_ = clamp_val(anchor_vcol_, 0, max_vc);
			cursor_vcol_ = clamp_val(cursor_vcol_, 0, max_vc);
			anchor_frame_ = clamp_val(anchor_frame_, model_.first_frame(), model_.last_frame());
			cursor_frame_ = clamp_val(cursor_frame_, model_.first_frame(), model_.last_frame());
		}
	}

	void update_adjustments()
	{
		const int w = std::max(1, get_allocated_width() - FRAME_COL_W);
		const int h = std::max(1, get_allocated_height() - HEADER_H);
		const int content_w = std::max(w, static_cast<int>(visible_cols_.size()) * COL_W);
		const int content_h = std::max(h, model_.frame_count() * ROW_H);

		hadj_->configure(
			clamp_val(hadj_->get_value(), 0.0, static_cast<double>(std::max(0, content_w - w))),
			0.0, content_w, COL_W * 0.5, w, w);
		vadj_->configure(
			clamp_val(vadj_->get_value(), 0.0, static_cast<double>(std::max(0, content_h - h))),
			0.0, content_h, ROW_H * 2.0, h, h);
	}

	void on_scroll_changed()
	{
		if (inline_editing_)
			cancel_inline_edit();
		queue_draw();
	}

	void ensure_cell_visible(int vcol, int frame)
	{
		const int view_w = std::max(1, get_allocated_width() - FRAME_COL_W);
		const int view_h = std::max(1, get_allocated_height() - HEADER_H);
		const int x0 = vcol * COL_W;
		const int x1 = x0 + COL_W;
		const int y0 = (frame - model_.first_frame()) * ROW_H;
		const int y1 = y0 + ROW_H;

		if (x0 < hadj_->get_value())
			hadj_->set_value(x0);
		else if (x1 > hadj_->get_value() + view_w)
			hadj_->set_value(x1 - view_w);

		if (y0 < vadj_->get_value())
			vadj_->set_value(y0);
		else if (y1 > vadj_->get_value() + view_h)
			vadj_->set_value(y1 - view_h);
	}

	void scrub_to_frame(int frame)
	{
		if (canvas_view_ && canvas_view_->time_model())
			canvas_view_->time_model()->set_time(model_.time_of_frame(frame));
	}

	bool is_cell_in_selection(int vcol, int frame) const
	{
		if (!has_selection())
			return false;
		int vc0, vc1, f0, f1;
		get_selection_bounds(vc0, vc1, f0, f1);
		return vcol >= vc0 && vcol <= vc1 && frame >= f0 && frame <= f1;
	}

	bool hit_hold_handle(double x, double y) const
	{
		if (!has_selection())
			return false;
		int vc0, vc1, f0, f1;
		get_selection_bounds(vc0, vc1, f0, f1);
		const int sx = static_cast<int>(hadj_->get_value());
		const int sy = static_cast<int>(vadj_->get_value());
		const double hx = FRAME_COL_W + (vc1 + 1) * COL_W - sx - HANDLE_SIZE;
		const double hy = HEADER_H + (f1 - model_.first_frame() + 1) * ROW_H - sy - HANDLE_SIZE;
		return x >= hx - 3 && x <= hx + HANDLE_SIZE + 4 && y >= hy - 3 && y <= hy + HANDLE_SIZE + 4;
	}

	void commit_inline_edit()
	{
		if (!inline_editing_)
			return;
		inline_editing_ = false;
		const String val = inline_entry_.get_text().raw();
		inline_entry_.hide();

		if (edit_vcol_ >= 0 && edit_vcol_ < static_cast<int>(visible_cols_.size())) {
			const int mcol = visible_cols_[edit_vcol_];
			if (val.empty()) {
				// Empty submission clears key if one exists, reverting to hold.
				model_.clear_cell(mcol, edit_frame_);
			} else {
				model_.set_cell(mcol, edit_frame_, val);
			}
			// Advance cursor one row down like a spreadsheet / Harmony Xsheet!
			if (edit_frame_ < model_.last_frame()) {
				anchor_frame_ = cursor_frame_ = edit_frame_ + 1;
				ensure_cell_visible(cursor_vcol_, cursor_frame_);
				scrub_to_frame(cursor_frame_);
			}
		}
		grab_focus();
		queue_draw();
		signal_selection_changed.emit();
	}

	bool on_inline_key_press(GdkEventKey* ev)
	{
		if (ev->keyval == GDK_KEY_Escape) {
			cancel_inline_edit();
			return true;
		}
		if (ev->keyval == GDK_KEY_Tab) {
			commit_inline_edit();
			if (cursor_vcol_ + 1 < static_cast<int>(visible_cols_.size())) {
				anchor_vcol_ = cursor_vcol_ = cursor_vcol_ + 1;
				anchor_frame_ = cursor_frame_ = edit_frame_;
				ensure_cell_visible(cursor_vcol_, cursor_frame_);
				queue_draw();
				signal_selection_changed.emit();
			}
			return true;
		}
		return false;
	}

	bool on_inline_focus_out(GdkEventFocus*)
	{
		if (inline_editing_)
			commit_inline_edit();
		return false;
	}

	void show_context_menu(GdkEventButton* ev, int vcol, int frame)
	{
		for (Gtk::Widget* child : context_menu_.get_children())
			context_menu_.remove(*child);

		const int mcol = visible_cols_[vcol];
		const auto& avail = model_.columns()[mcol].available_drawings;

		// Quick 1-click drawing choices (capped to 24 in root menu to keep popup manageable)
		const size_t direct_limit = std::min<size_t>(avail.size(), 24);
		for (size_t i = 0; i < direct_limit; ++i) {
			const String drawing = avail[i];
			auto* item = Gtk::manage(new Gtk::MenuItem(drawing));
			item->signal_activate().connect([this, drawing]() {
				apply_drawing_to_selection(drawing);
			});
			context_menu_.append(*item);
		}
		if (avail.size() > direct_limit) {
			auto* more_item = Gtk::manage(new Gtk::MenuItem(_("More Drawings...")));
			auto* sub = Gtk::manage(new Gtk::Menu());
			for (size_t i = direct_limit; i < avail.size(); ++i) {
				const String drawing = avail[i];
				auto* item = Gtk::manage(new Gtk::MenuItem(drawing));
				item->signal_activate().connect([this, drawing]() {
					apply_drawing_to_selection(drawing);
				});
				sub->append(*item);
			}
			more_item->set_submenu(*sub);
			context_menu_.append(*more_item);
		}

		{
			auto* new_item = Gtk::manage(new Gtk::MenuItem(_("New Drawing")));
			new_item->signal_activate().connect([this, mcol, frame]() {
				const String name = model_.add_drawing(mcol, frame);
				if (!name.empty())
					queue_draw();
			});
			context_menu_.append(*new_item);
		}

		{
			auto* blank_item = Gtk::manage(new Gtk::MenuItem(_("Set Blank (-)")));
			blank_item->signal_activate().connect([this]() {
				apply_drawing_to_selection("-");
			});
			context_menu_.append(*blank_item);
		}

		context_menu_.append(*Gtk::manage(new Gtk::SeparatorMenuItem()));

		{
			auto* edit_item = Gtk::manage(new Gtk::MenuItem(_("Edit Cell...")));
			edit_item->signal_activate().connect([this, vcol, frame]() {
				start_inline_edit(vcol, frame, String(), false);
			});
			context_menu_.append(*edit_item);

			auto* ext1 = Gtk::manage(new Gtk::MenuItem(_("Extend Hold (+1 frame)")));
			ext1->signal_activate().connect([this]() { extend_selection_hold_by(1); });
			context_menu_.append(*ext1);

			auto* ext2 = Gtk::manage(new Gtk::MenuItem(_("Extend Hold (+2 frames)")));
			ext2->signal_activate().connect([this]() { extend_selection_hold_by(2); });
			context_menu_.append(*ext2);

			auto* ext_cur = Gtk::manage(new Gtk::MenuItem(_("Extend Hold to Playhead")));
			ext_cur->signal_activate().connect([this]() { extend_selection_hold_to_playhead(); });
			context_menu_.append(*ext_cur);

			auto* clear_item = Gtk::manage(new Gtk::MenuItem(_("Clear Exposure Key")));
			clear_item->signal_activate().connect([this]() { clear_selection(); });
			context_menu_.append(*clear_item);
		}

		context_menu_.append(*Gtk::manage(new Gtk::SeparatorMenuItem()));

		{
			auto* copy_item = Gtk::manage(new Gtk::MenuItem(_("Copy")));
			copy_item->signal_activate().connect([this]() { copy_selection(); });
			context_menu_.append(*copy_item);

			auto* paste_item = Gtk::manage(new Gtk::MenuItem(_("Paste")));
			paste_item->signal_activate().connect([this]() { paste_at_selection(); });
			context_menu_.append(*paste_item);
		}

		context_menu_.show_all();
		context_menu_.popup(ev->button, ev->time);
	}
};

} // anonymous namespace

namespace studio {

class XsheetPanelWidget : public Gtk::Box
{
public:
	explicit XsheetPanelWidget(etl::loose_handle<CanvasView> canvas_view):
		Gtk::Box(Gtk::ORIENTATION_VERTICAL, 2),
		canvas_view_(canvas_view),
		model_(canvas_view ? etl::loose_handle<CanvasInterface>(canvas_view->canvas_interface()) : etl::loose_handle<CanvasInterface>()),
		grid_widget_(model_, canvas_view),
		hscroll_(grid_widget_.hadjustment(), Gtk::ORIENTATION_HORIZONTAL),
		vscroll_(grid_widget_.vadjustment(), Gtk::ORIENTATION_VERTICAL),
		updating_combo_(false),
		refresh_queued_(false)
	{
		set_hexpand(true);
		set_vexpand(true);

		// Compact top toolbar
		toolbar_.set_orientation(Gtk::ORIENTATION_HORIZONTAL);
		toolbar_.set_spacing(4);
		toolbar_.set_margin_start(4);
		toolbar_.set_margin_end(4);
		toolbar_.set_margin_top(2);

		filter_entry_.set_placeholder_text(_("Filter columns..."));
		filter_entry_.set_width_chars(14);
		filter_entry_.signal_search_changed().connect(sigc::mem_fun(*this, &XsheetPanelWidget::on_filter_changed));

		drawing_combo_.set_tooltip_text(_("Set drawing on selected Xsheet cell(s)"));
		drawing_combo_.signal_changed().connect(sigc::mem_fun(*this, &XsheetPanelWidget::on_drawing_combo_changed));

		btn_extend_.set_label(_("+Hold"));
		btn_extend_.set_tooltip_text(_("Extend hold by 1 frame (+)"));
		btn_extend_.signal_clicked().connect([this]() { grid_widget_.extend_selection_hold_by(1); });

		btn_clear_.set_label(_("Clear"));
		btn_clear_.set_tooltip_text(_("Clear selected exposure key(s) (Delete)"));
		btn_clear_.signal_clicked().connect([this]() { grid_widget_.clear_selection(); });

		btn_copy_.set_label(_("Copy"));
		btn_copy_.set_tooltip_text(_("Copy selected block (Ctrl+C)"));
		btn_copy_.signal_clicked().connect([this]() { grid_widget_.copy_selection(); });

		btn_paste_.set_label(_("Paste"));
		btn_paste_.set_tooltip_text(_("Paste block at selection (Ctrl+V)"));
		btn_paste_.signal_clicked().connect([this]() { grid_widget_.paste_at_selection(); });

		toolbar_.pack_start(filter_entry_, Gtk::PACK_SHRINK);
		toolbar_.pack_start(drawing_combo_, Gtk::PACK_SHRINK);
		toolbar_.pack_start(btn_extend_, Gtk::PACK_SHRINK);
		toolbar_.pack_start(btn_clear_, Gtk::PACK_SHRINK);
		toolbar_.pack_start(btn_copy_, Gtk::PACK_SHRINK);
		toolbar_.pack_start(btn_paste_, Gtk::PACK_SHRINK);
		pack_start(toolbar_, Gtk::PACK_SHRINK);

		// Grid + Overlay for inline entry + Scrollbars
		overlay_.add(grid_widget_);
		overlay_.add_overlay(grid_widget_.inline_entry());
		overlay_.set_hexpand(true);
		overlay_.set_vexpand(true);

		scroll_grid_.attach(overlay_, 0, 0, 1, 1);
		scroll_grid_.attach(vscroll_, 1, 0, 1, 1);
		scroll_grid_.attach(hscroll_, 0, 1, 1, 1);
		scroll_grid_.set_hexpand(true);
		scroll_grid_.set_vexpand(true);
		pack_start(scroll_grid_, Gtk::PACK_EXPAND_WIDGET);

		grid_widget_.signal_selection_changed.connect(sigc::mem_fun(*this, &XsheetPanelWidget::sync_drawing_combo));

		connect_canvas_signals();
		grid_widget_.sync_after_model_refresh();
		sync_drawing_combo();

		show_all();
		grid_widget_.inline_entry().hide();
	}

	~XsheetPanelWidget() override
	{
		idle_conn_.disconnect();
		for (auto& c : connections_)
			c.disconnect();
	}

private:
	etl::loose_handle<CanvasView> canvas_view_;
	XsheetModel model_;

	Gtk::Box toolbar_;
	Gtk::SearchEntry filter_entry_;
	Gtk::ComboBoxText drawing_combo_;
	Gtk::Button btn_extend_;
	Gtk::Button btn_clear_;
	Gtk::Button btn_copy_;
	Gtk::Button btn_paste_;

	Gtk::Overlay overlay_;
	XsheetGridWidget grid_widget_;
	Gtk::Scrollbar hscroll_;
	Gtk::Scrollbar vscroll_;
	Gtk::Grid scroll_grid_;

	std::vector<sigc::connection> connections_;
	sigc::connection idle_conn_;
	bool updating_combo_;
	bool refresh_queued_;
	bool full_rescan_pending_ = false;

	void connect_canvas_signals()
	{
		if (!canvas_view_)
			return;

		if (auto tm = canvas_view_->time_model()) {
			connections_.push_back(
				tm->signal_time_changed().connect(
					sigc::mem_fun(grid_widget_, &XsheetGridWidget::on_canvas_time_changed)));
		}

		auto ci = canvas_view_->canvas_interface();
		if (!ci)
			return;

		auto queue_full = [this]() { schedule_refresh(true); };
		auto queue_redraw = [this]() { schedule_refresh(false); };

		connections_.push_back(ci->signal_layer_inserted().connect(sigc::hide(sigc::hide(queue_full))));
		connections_.push_back(ci->signal_layer_removed().connect(sigc::hide(queue_full)));
		connections_.push_back(ci->signal_layer_moved().connect(sigc::hide(sigc::hide(sigc::hide(queue_full)))));
		connections_.push_back(ci->signal_layer_new_description().connect(sigc::hide(sigc::hide(queue_full))));
		connections_.push_back(ci->signal_rend_desc_changed().connect(queue_full));
		connections_.push_back(ci->signal_layer_param_changed().connect(sigc::hide(sigc::hide(queue_redraw))));
		connections_.push_back(ci->signal_value_node_replaced().connect(sigc::hide(sigc::hide(queue_redraw))));
		if (auto canvas = ci->get_canvas()) {
			connections_.push_back(canvas->signal_changed().connect(queue_redraw));
		}
	}

	void schedule_refresh(bool full_rescan)
	{
		if (full_rescan)
			full_rescan_pending_ = true;
		if (refresh_queued_)
			return;
		refresh_queued_ = true;
		idle_conn_ = Glib::signal_idle().connect(
			sigc::mem_fun(*this, &XsheetPanelWidget::on_idle_refresh));
	}

	bool on_idle_refresh()
	{
		refresh_queued_ = false;
		if (full_rescan_pending_) {
			full_rescan_pending_ = false;
			model_.refresh();
			grid_widget_.sync_after_model_refresh();
			sync_drawing_combo();
		} else {
			grid_widget_.queue_draw();
		}
		return false;
	}

	void on_filter_changed()
	{
		grid_widget_.set_filter(filter_entry_.get_text().raw());
	}

	void sync_drawing_combo()
	{
		updating_combo_ = true;
		drawing_combo_.remove_all();
		const int mcol = grid_widget_.active_model_column();
		if (mcol >= 0 && mcol < model_.column_count()) {
			drawing_combo_.set_sensitive(true);
			drawing_combo_.append("", _("Set drawing..."));
			for (const String& name : model_.columns()[mcol].available_drawings)
				drawing_combo_.append(name, name);
			drawing_combo_.append("-", _("- (Blank)"));
			drawing_combo_.set_active(0);
		} else {
			drawing_combo_.append("", _("No column"));
			drawing_combo_.set_active(0);
			drawing_combo_.set_sensitive(false);
		}
		updating_combo_ = false;
	}

	void on_drawing_combo_changed()
	{
		if (updating_combo_)
			return;
		const String id = drawing_combo_.get_active_id().raw();
		if (id.empty())
			return;
		grid_widget_.apply_drawing_to_selection(id);
		updating_combo_ = true;
		drawing_combo_.set_active(0);
		updating_combo_ = false;
	}
};

} // namespace studio

Dock_Xsheet::Dock_Xsheet():
	Dock_CanvasSpecific("xsheet", _("Xsheet"), "time_track_icon")
{
	set_name("xsheet_panel");
	set_use_scrolled(false);
	get_style_context()->add_class("synfigstudio-efficient-workspace");
}

Dock_Xsheet::~Dock_Xsheet() = default;

void
Dock_Xsheet::init_canvas_view_vfunc(etl::loose_handle<CanvasView> canvas_view)
{
	auto* panel = new XsheetPanelWidget(canvas_view);
	canvas_view->set_ext_widget(get_name(), panel);
}

void
Dock_Xsheet::changed_canvas_view_vfunc(etl::loose_handle<CanvasView> canvas_view)
{
	if (canvas_view) {
		Gtk::Widget* panel = canvas_view->get_ext_widget(get_name());
		if (panel) {
			panel->show();
			add(*panel);
		}
	}
}
