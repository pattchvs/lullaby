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
#include "pastespecial_popover.h"
#include <synfigapp/pastespecial.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>
#include <climits>
#include <clocale>
#include <map>
#include <memory>
#include <set>
#include <vector>

#include <gdk/gdkkeysyms.h>
#include <gdkmm/cursor.h>
#include <glibmm/main.h>
#include <gtkmm/adjustment.h>
#include <gtkmm/box.h>
#include <glibmm/convert.h>
#include <gtkmm/button.h>
#include <gtkmm/colorchooserdialog.h>
#include <gtkmm/checkbutton.h>
#include <gtkmm/checkmenuitem.h>
#include <gtkmm/clipboard.h>
#include <gtkmm/comboboxtext.h>
#include <gtkmm/dialog.h>
#include <gtkmm/drawingarea.h>
#include <gtkmm/entry.h>
#include <gtkmm/entrycompletion.h>
#include <gtkmm/grid.h>
#include <gtkmm/label.h>
#include <gtkmm/liststore.h>
#include <gtkmm/menu.h>
#include <gtkmm/menuitem.h>
#include <gtkmm/menubutton.h>
#include <gtkmm/overlay.h>
#include <gtkmm/printoperation.h>
#include <gtkmm/scrollbar.h>
#include <gtkmm/scrolledwindow.h>
#include <gtkmm/searchentry.h>
#include <gtkmm/separatormenuitem.h>
#include <gtkmm/spinbutton.h>
#include <gtkmm/stylecontext.h>
#include <pangomm/layout.h>

#include <gui/app.h>
#ifndef WITHOUT_MLT
#	include <Mlt.h>
#endif
#include <gui/canvasview.h>
#include <gui/layerthumbnail.h>
#include <gui/localization.h>
#include <gui/lullaby_icons.h>
#include <gui/smoothscroll.h>
#include <gui/timemodel.h>
#include <synfig/canvasfilenaming.h>
#include <synfigapp/action.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>
#include <synfigapp/selectionmanager.h>
#include <synfigapp/settings.h>
#include <synfigapp/xsheetmodel.h>

#endif

using namespace synfig;
using namespace synfigapp;
using namespace studio;

namespace {

constexpr int HEADER_H = 140;   // group bands and the column cards
constexpr int FRAME_COL_W = 52;
constexpr int COL_W = 62;
constexpr int ROW_H = 20;
constexpr int HANDLE_SIZE = 7;
constexpr int PAD_W = 11; // strip at the left of the selection, to drag the cells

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

//! Loudness of a sound file, from 0 to 1, for each 1/25 of a second.
std::vector<float> load_loudness(const String& filename)
{
	std::vector<float> peaks;
#ifndef WITHOUT_MLT
	Mlt::Profile profile;
	profile.set_frame_rate(25, 1);
	for (const char* loader : { "avformat:", "vorbis:" }) {
		Mlt::Producer track(profile, (loader + filename).c_str());
		if (!track.get_producer() || track.get_length() <= 0 || track.get_length() == INT_MAX)
			continue;
		const int length = std::min(track.get_length(), 25*3600);
		for (int i = 0; i < length; ++i) {
			std::unique_ptr<Mlt::Frame> frame(track.get_frame(0));
			if (!frame)
				break;
			mlt_audio_format format = mlt_audio_s16;
			int frequency = 22050, channels = 1, samples = frequency/25;
			const int16_t* buffer = static_cast<const int16_t*>(frame->get_audio(format, frequency, channels, samples));
			int peak = 0;
			for (int j = 0; buffer && format == mlt_audio_s16 && j < samples*channels; ++j)
				peak = std::max(peak, std::abs(int(buffer[j])));
			peaks.push_back(peak/32768.0f);
		}
		break;
	}
#endif
	return peaks;
}

//! A small window with a column of fields.
class CellDialog : public Gtk::Dialog
{
	Gtk::Grid grid_;
	int row_ = 0;
	bool focus_ok_ = false;

public:
	explicit CellDialog(const char* title): Gtk::Dialog(title, *App::main_window, true)
	{
		add_button(_("_Cancel"), Gtk::RESPONSE_CANCEL);
		add_button(_("_OK"), Gtk::RESPONSE_OK);
		set_default_response(Gtk::RESPONSE_OK);
		set_resizable(false);
		grid_.set_border_width(12);
		grid_.set_row_spacing(6);
		grid_.set_column_spacing(12);
		get_content_area()->pack_start(grid_);
	}

	void add_field(const char* text, Gtk::Widget& widget)
	{
		Gtk::Label* label = Gtk::manage(new Gtk::Label(text));
		label->set_halign(Gtk::ALIGN_START);
		widget.set_hexpand();
		grid_.attach(*label, 0, row_, 1, 1);
		grid_.attach(widget, 1, row_++, 1, 1);
	}

	Gtk::Entry& add_entry(const char* text, const String& value)
	{
		Gtk::Entry* entry = Gtk::manage(new Gtk::Entry());
		entry->set_text(value);
		entry->set_activates_default();
		add_field(text, *entry);
		return *entry;
	}

	Gtk::SpinButton& add_number(const char* text, int value, int lower, int upper)
	{
		Gtk::SpinButton* spin = Gtk::manage(new Gtk::SpinButton(Gtk::Adjustment::create(value, lower, upper, 1, 10, 0)));
		spin->set_activates_default();
		add_field(text, *spin);
		return *spin;
	}

	Gtk::ComboBoxText& add_choice(const char* text, const std::vector<String>& names, int active)
	{
		Gtk::ComboBoxText* combo = Gtk::manage(new Gtk::ComboBoxText());
		focus_ok_ = focus_ok_ || row_ == 0; // Enter would open the list
		for (const String& name : names)
			combo->append(name);
		combo->set_active(active);
		add_field(text, *combo);
		return *combo;
	}

	Gtk::CheckButton& add_check(const char* text, bool value)
	{
		Gtk::CheckButton* check = Gtk::manage(new Gtk::CheckButton(text));
		check->set_active(value);
		grid_.attach(*check, 0, row_++, 2, 1);
		return *check;
	}

	bool ask()
	{
		show_all_children();
		if (focus_ok_)
			get_widget_for_response(Gtk::RESPONSE_OK)->grab_focus();
		return run() == Gtk::RESPONSE_OK;
	}
};

class XsheetGridWidget : public Gtk::DrawingArea
{
public:
	sigc::signal<void> signal_selection_changed;
	sigc::signal<void> signal_clear_filter;
	sigc::signal<void> signal_kinds_changed;
	sigc::signal<void> signal_filter_request;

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
		edit_frame_(0),
		paste_special_popover_(*this),
		cycle_popover_(*this)
	{
		set_size(
			synfigapp::Main::settings().get_value("xsheet.zoom", 100),
			synfigapp::Main::settings().get_value("xsheet.column_width", COL_W) == 96 ? COL_W
				: synfigapp::Main::settings().get_value("xsheet.column_width", COL_W) );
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
		completion_->set_inline_selection(true);
		completion_->set_minimum_key_length(0);

		inline_entry_.set_completion(completion_);
		inline_entry_.set_has_frame(false);
		inline_entry_.set_halign(Gtk::ALIGN_START);
		inline_entry_.set_valign(Gtk::ALIGN_START);
		inline_entry_.signal_activate().connect(sigc::mem_fun(*this, &XsheetGridWidget::commit_inline_edit));
		inline_entry_.signal_key_press_event().connect(sigc::mem_fun(*this, &XsheetGridWidget::on_inline_key_press), false);
		inline_entry_.signal_focus_out_event().connect(sigc::mem_fun(*this, &XsheetGridWidget::on_inline_focus_out));
		// The column of the selected layer is wider
		if (canvas_view_)
			selection_conn_ = canvas_view_->signal_layer_selection_changed().connect([this]() { update_adjustments(); queue_draw(); });
	}

	~XsheetGridWidget() override
	{
		thumbs_conn_.disconnect();
		selection_conn_.disconnect();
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
		// Follow the playhead, also while playing: once it leaves the rows in view,
		// turn the page so it shows near the top again
		if (canvas_view_ && get_allocated_height() > HEADER_H) {
			const int r = model_.frame_of_time(canvas_view_->time_model()->get_time()) - model_.first_frame();
			const int view_h = get_allocated_height() - HEADER_H;
			const int y0 = row_y(r), y1 = y0 + row_height(r);
			if (y0 < vadj_->get_value() || y1 > vadj_->get_value() + view_h)
				vadj_->set_value(clamp_val(double(y0 - 2 * row_h_), vadj_->get_lower(),
					std::max(vadj_->get_lower(), vadj_->get_upper() - vadj_->get_page_size())));
		}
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

	XsheetBlock get_block() const
	{
		XsheetBlock block;
		if (has_selection()) {
			int vc0, vc1;
			get_selection_bounds(vc0, vc1, block.frame0, block.frame1);
			block.columns.assign(visible_cols_.begin() + vc0, visible_cols_.begin() + vc1 + 1);
		}
		return block;
	}

	void warn(const char* text) const
	{
		if (canvas_view_)
			canvas_view_->get_ui_interface()->warning(text);
	}

	//! Tells the user to select cells when there are none
	bool need_selection() const
	{
		if (has_selection())
			return true;
		warn(_("Select cells in the Xsheet first."));
		return false;
	}

	//! One of the cell commands of the model, on the selected cells. \a tell: say so when nothing changes.
	void edit(const std::function<bool(const XsheetBlock&)>& command, bool tell = true)
	{
		if (!need_selection())
			return;
		const XsheetBlock block = get_block();
		if (!command(block) && tell)
			warn(_("There is nothing to change in the selected cells."));
		clamp_selection();
		update_adjustments();
		queue_draw();
		signal_selection_changed.emit();
	}

	void set_insert_mode(bool x) { insert_mode_ = x; }
	bool get_insert_mode() const { return insert_mode_; }
	//! Frames of each typed drawing. 0: until the next exposure.
	void set_hold(int x) { hold_ = x; }

	void apply_drawing_to_selection(const String& drawing)
	{
		if (is_text_column()) {
			edit([&](const XsheetBlock& block) { return model_.set_cell(active_model_column(), block.frame0, drawing); }, false);
			return;
		}
		edit([&](const XsheetBlock& block) {
			if (block.columns.size() == 1 && block.frame0 == block.frame1 && !insert_mode_ && !hold_)
				return model_.set_cell(block.columns.front(), block.frame0, drawing);
			XsheetBlock filled(block);
			if (block.frame0 == block.frame1 && hold_)
				filled.frame1 = std::min(model_.last_frame(), block.frame0 + hold_ - 1);
			XsheetFill options;
			options.insert = insert_mode_;
			return model_.fill(filled, drawing, options);
		}, false); // the same drawing again is fine
	}

	void change_exposure(int delta) { edit([&](const XsheetBlock& block) { return model_.change_exposure(block, delta); }); }

	void extend_selection_hold_to_playhead()
	{
		if (!canvas_view_ || !canvas_view_->time_model())
			return;
		const int playhead = model_.frame_of_time(canvas_view_->time_model()->get_time());
		edit([&](const XsheetBlock& block) { return model_.extend_exposure(block, playhead, insert_mode_); });
	}

	void clear_selection()
	{
		edit([&](const XsheetBlock& block) {
			if (insert_mode_ && !is_text_column())
				return model_.clear_and_pull(block);
			Action::PassiveGrouper group(model_.get_canvas_interface()->get_instance().get(), _("Clear Xsheet Exposure"));
			bool changed = false;
			for (int column : block.columns)
				changed = model_.clear_block(column, column, block.frame0, block.frame1) || changed;
			return changed;
		});
	}

	void cut_selection()
	{
		copy_selection();
		if (is_text_column()) {
			clear_selection();
			return;
		}
		edit([&](const XsheetBlock& block) { return insert_mode_ ? model_.clear_and_pull(block) : model_.fill(block, "-", XsheetFill()); });
	}

	void ask_fill()
	{
		if (!need_selection())
			return;
		CellDialog dialog(_("Fill Selection"));
		Gtk::Entry& value = dialog.add_entry(_("Drawing:"), model_.cell_at(get_block().columns.front(), get_block().frame0).drawing);
		Gtk::CheckButton& key_after = dialog.add_check(_("Add Key Exposure After"), false);
		if (!dialog.ask())
			return;
		XsheetFill options;
		options.key_after = key_after.get_active();
		options.insert = insert_mode_;
		edit([&](const XsheetBlock& block) { return model_.fill(block, value.get_text().raw(), options); });
	}

	void ask_sequence()
	{
		if (!need_selection())
			return;
		const String current = model_.cell_at(get_block().columns.front(), get_block().frame0).drawing;
		CellDialog dialog(_("Sequence Fill"));
		Gtk::Entry& start = dialog.add_entry(_("Starting Value:"), current.empty() ? "1" : current);
		start.set_tooltip_text(_("A number, or the name of a drawing to go on from there in the order of the list"));
		Gtk::SpinButton& increment = dialog.add_number(_("Increment:"), 1, -999, 999);
		Gtk::SpinButton& hold = dialog.add_number(_("Hold:"), std::max(1, hold_), 1, 999);
		Gtk::SpinButton& cycle = dialog.add_number(_("Drawings per Cycle:"), 0, 0, 999);
		cycle.set_tooltip_text(_("The sequence starts again after this number of drawings. 0 for no cycle"));
		Gtk::SpinButton& end = dialog.add_number(_("End Frame:"), get_block().frame1, get_block().frame0, model_.last_frame());
		Gtk::SpinButton& padding = dialog.add_number(_("Digits:"), 1, 1, 6);
		Gtk::CheckButton& create = dialog.add_check(_("Create Missing Drawings"), false);
		Gtk::CheckButton& key_after = dialog.add_check(_("Add Key Exposure After"), false);
		if (!dialog.ask())
			return;
		XsheetSequence options;
		options.start = start.get_text().raw();
		options.increment = increment.get_value_as_int();
		options.hold = hold.get_value_as_int();
		options.cycle = cycle.get_value_as_int();
		options.padding = padding.get_value_as_int();
		options.create_missing = create.get_active();
		options.key_after = key_after.get_active();
		options.insert = insert_mode_;
		edit([&](XsheetBlock block) {
			block.frame1 = end.get_value_as_int();
			return model_.fill_sequence(block, options);
		});
	}

	void ask_random()
	{
		if (!need_selection())
			return;
		const std::vector<String> names = model_.sorted_drawings(active_model_column());
		if (names.empty()) {
			warn(_("This column has no drawings."));
			return;
		}
		CellDialog dialog(_("Fill Cells Randomly"));
		Gtk::ComboBoxText& first = dialog.add_choice(_("First Drawing:"), names, 0);
		Gtk::ComboBoxText& last = dialog.add_choice(_("Last Drawing:"), names, int(names.size()) - 1);
		Gtk::SpinButton& hold = dialog.add_number(_("Hold:"), std::max(1, hold_), 1, 999);
		Gtk::CheckButton& key_after = dialog.add_check(_("Add Key Exposure After"), false);
		if (!dialog.ask())
			return;
		XsheetFill options;
		options.hold = hold.get_value_as_int();
		options.key_after = key_after.get_active();
		options.insert = insert_mode_;
		// Other columns have other drawings, so with several columns the whole list means all of each one.
		const bool all = first.get_active_row_number() == 0 && last.get_active_row_number() == int(names.size()) - 1;
		edit([&](const XsheetBlock& block) {
			return model_.fill_random(block, all ? String() : first.get_active_text().raw(), all ? String() : last.get_active_text().raw(), options); });
	}

	void ask_extend()
	{
		if (!need_selection())
			return;
		CellDialog dialog(_("Extend Exposure"));
		Gtk::SpinButton& to = dialog.add_number(_("Extend to Frame:"), model_.last_frame(), get_block().frame0, 99999);
		Gtk::CheckButton& insert = dialog.add_check(_("Push the next cells"), insert_mode_);
		if (dialog.ask())
			edit([&](const XsheetBlock& block) { return model_.extend_exposure(block, to.get_value_as_int(), insert.get_active()); });
	}

	void ask_exposure()
	{
		if (!need_selection())
			return;
		CellDialog dialog(_("Set Exposure"));
		Gtk::SpinButton& length = dialog.add_number(_("Frames:"), 2, 1, 999);
		if (dialog.ask())
			edit([&](const XsheetBlock& block) { return model_.set_exposure(block, length.get_value_as_int()); });
	}

	void ask_rename()
	{
		if (!need_selection())
			return;
		const String name = model_.cell_at(active_model_column(), get_block().frame0).drawing;
		if (name.empty()) {
			warn(_("The selected cell has no drawing."));
			return;
		}
		CellDialog dialog(_("Rename Drawing"));
		Gtk::Entry& entry = dialog.add_entry(_("New Name:"), name);
		if (dialog.ask() && !model_.rename_drawing(active_model_column(), name, entry.get_text().raw()) && entry.get_text().raw() != name)
			canvas_view_->get_ui_interface()->warning(_("This name cannot be used."));
		queue_draw();
	}

	void ask_prefix()
	{
		if (!need_selection())
			return;
		CellDialog dialog(_("Rename Drawings with Prefix"));
		Gtk::Entry& entry = dialog.add_entry(_("Prefix to Add:"), String());
		if (dialog.ask())
			edit([&](const XsheetBlock& block) { return model_.prefix_drawings(block, entry.get_text().raw()); });
	}

	void rename_by_frame()
	{
		edit([&](const XsheetBlock& block) {
			const bool ok = model_.rename_drawings_by_frame(block);
			if (!ok)
				warn(_("Another drawing of the column already has one of these numbers."));
			return ok;
		}, false);
	}

	//! A command on the selected columns, which may change the list of columns.
	void edit_columns(const std::function<bool(const std::vector<int>&)>& command)
	{
		const std::vector<int> columns = get_block().columns;
		if (!columns.empty() && command(columns))
			sync_after_model_refresh();
	}

	void set_size(int zoom, int column_width)
	{
		zoom_ = clamp_val(zoom, 50, 200);
		column_width_ = clamp_val(column_width, 30, 400);
		col_w_ = column_width_*zoom_/100;
		row_h_ = ROW_H*zoom_/100;
		synfigapp::Main::settings().set_value("xsheet.zoom", zoom_);
		synfigapp::Main::settings().set_value("xsheet.column_width", column_width_);
		update_adjustments();
		queue_draw();
	}

	String frame_text(int frame) const
	{
		// 16 frames of 35 mm film
		return feet_ && frame >= 0 ? strprintf("%d+%02d", frame/16, frame%16) : std::to_string(frame);
	}

	static const char* kind_name(XsheetColumn::Kind kind)
	{
		switch (kind) {
		case XsheetColumn::DRAWING: return _("Drawing");
		case XsheetColumn::BITMAP: return _("Bitmap");
		case XsheetColumn::ANNOTATION: return _("Annotation");
		case XsheetColumn::SOUND: return _("Sound");
		default: return _("Function");
		}
	}

	void show_kind(XsheetColumn::Kind kind, bool show)
	{
		kinds_ = show ? kinds_ | 1 << kind : kinds_ & ~(1 << kind);
		synfigapp::Main::settings().set_value("xsheet.kinds", kinds_);
		sync_after_model_refresh();
		signal_kinds_changed.emit();
	}
	bool shows_kind(XsheetColumn::Kind kind) const { return kinds_ & 1 << kind; }

	void ask_add_column(bool synced)
	{
		CellDialog dialog(synced ? _("Add Synced Column") : _("Add Column"));
		Gtk::Entry& name = dialog.add_entry(_("Name:"), _("Drawing"));
		Gtk::ComboBoxText* type = nullptr;
		Gtk::CheckButton* whole = nullptr;
		Gtk::ComboBoxText* element = nullptr;
		std::vector<Layer::Handle> elements;
		if (!synced) {
			type = &dialog.add_choice(_("Type:"), {
				kind_name(XsheetColumn::DRAWING), kind_name(XsheetColumn::BITMAP), kind_name(XsheetColumn::ANNOTATION), kind_name(XsheetColumn::SOUND) }, 0);
			std::vector<String> names(1, _("New"));
			for (const XsheetColumn& column : model_.columns())
				if (column.kind == XsheetColumn::DRAWING) {
					names.push_back(column.name);
					elements.push_back(column.layer);
				}
			element = &dialog.add_choice(_("Drawings:"), names, 0);
			element->set_tooltip_text(_("Use the drawings of another column. A change in a drawing shows in both."));
			whole = &dialog.add_check(_("Extend Exposure for Scene Duration"), true);
		}
		Gtk::CheckButton& in_front = dialog.add_check(_("In front of the selected column, not of everything"), new_in_front_);
		// A column with the drawings of another one starts in front of it, with no drawing exposed.
		auto update_options = [&]() {
			const bool is_new = type->get_active_row_number() == XsheetColumn::DRAWING && element->get_active_row_number() <= 0;
			whole->set_sensitive(is_new);
			in_front.set_sensitive(is_new);
		};
		if (element)
			element->signal_changed().connect(update_options);
		// The name follows the type until it is edited.
		if (type)
			type->signal_changed().connect([&]() {
				const XsheetColumn::Kind kind = XsheetColumn::Kind(type->get_active_row_number());
				element->set_sensitive(kind == XsheetColumn::DRAWING);
				update_options();
				name.set_sensitive(kind != XsheetColumn::SOUND);
				for (int i = 0; i <= XsheetColumn::SOUND; ++i)
					if (name.get_text() == kind_name(XsheetColumn::Kind(i))) {
						name.set_text(kind_name(kind));
						break;
					}
			});
		if (!dialog.ask())
			return;
		const XsheetColumn::Kind kind = type ? XsheetColumn::Kind(type->get_active_row_number()) : XsheetColumn::DRAWING;
		const int reused = element ? element->get_active_row_number() - 1 : -1;
		dialog.hide();

		std::set<String> old;
		for (const XsheetColumn& column : model_.columns())
			old.insert(column.id);
		bool ok = false;
		if (kind == XsheetColumn::DRAWING && reused >= 0) {
			for (int i = 0; i < model_.column_count() && !ok; ++i)
				if (model_.columns()[i].layer == elements[reused])
					ok = bool(model_.clone_column(i, name.get_text().raw(), false, true));
		} else if (kind == XsheetColumn::DRAWING) {
			new_in_front_ = in_front.get_active();
			synfigapp::Main::settings().set_value("xsheet.new_in_front_of_selected", new_in_front_);
			ok = bool(model_.add_column(name.get_text().raw(), active_model_column(), !whole || whole->get_active(), synced, new_in_front_));
		} else if (kind == XsheetColumn::BITMAP) {
			ok = bool(model_.add_bitmap_column(name.get_text().raw()));
		} else if (kind == XsheetColumn::ANNOTATION) {
			ok = model_.add_note_column(name.get_text().raw());
		} else {
			synfig::filesystem::Path filename("*.*");
			String errors, warnings;
			if (!App::dialog_open_file_audio(_("Please choose an audio file"), filename, ANIMATION_DIR_PREFERENCE))
				return;
			ok = bool(model_.get_canvas_interface()->import(filename, errors, warnings));
			if (!errors.empty())
				canvas_view_->get_ui_interface()->error(errors);
			model_.refresh();
		}
		if (!ok)
			return;
		filter_.clear(); // it could hide the new column
		signal_clear_filter.emit();
		if (!shows_kind(kind))
			show_kind(kind, true);
		rebuild_visible_columns();
		for (int i = 0; i < int(visible_cols_.size()); ++i)
			if (!old.count(model_.columns()[visible_cols_[i]].id)) {
				anchor_vcol_ = cursor_vcol_ = i;
				anchor_frame_ = cursor_frame_ = model_.first_frame();
				break;
			}
		sync_after_model_refresh();
		ensure_cell_visible(cursor_vcol_, cursor_frame_);
	}

	void clone_columns(bool synced)
	{
		edit_columns([&](const std::vector<int>& columns) {
			Action::PassiveGrouper group(model_.get_canvas_interface()->get_instance().get(), _("Clone Column"));
			std::vector<Layer::Handle> layers;
			for (int column : columns)
				layers.push_back(model_.columns()[column].layer);
			bool changed = false;
			for (const Layer::Handle& layer : layers)
				for (int i = 0; i < model_.column_count(); ++i)
					if (model_.columns()[i].layer == layer) {
						changed = model_.clone_column(i, String(), synced) || changed;
						break;
					}
			return changed;
		});
	}

	//! Bars of a sound, one for each visible frame.
	void draw_sound(const Cairo::RefPtr<Cairo::Context>& cr, const XsheetColumn& column, int x, int col_w, int row0, int row1)
	{
		const Canvas::Handle canvas = model_.get_canvas_interface()->get_canvas();
		String filename = CanvasFileNaming::make_full_filename(canvas->get_file_name(), column.source->get_param("filename").get(String()));
		if (!canvas->get_file_system() || filename.empty())
			return;
		try {
			filename = Glib::filename_from_uri(canvas->get_file_system()->get_real_uri(filename));
		} catch (const Glib::Error&) {
			return;
		}
		auto found = loudness_.find(filename);
		if (found == loudness_.end())
			found = loudness_.insert(std::make_pair(filename, load_loudness(filename))).first;
		const std::vector<float>& peaks = found->second;
		const Time delay = column.source->get_param("delay").get(Time());
		// A smooth shape, mirrored about the middle of the column
		std::vector<std::pair<double, double> > half; // y, half width
		for (int r = std::max(0, row0 - 1); r <= row1 + 1; ++r) {
			const double from = double(model_.time_of_frame(model_.first_frame() + r) - delay)*25.0;
			const double to = from + 25.0/model_.fps();
			float peak = 0.0f;
			for (int i = int(std::floor(from)); i < to; ++i)
				if (i >= 0 && i < int(peaks.size()))
					peak = std::max(peak, peaks[i]);
			const double y = HEADER_H + row_y(r) - vadj_->get_value() + row_height(r)*0.5;
			half.emplace_back(y, std::max(2.5, peak*(col_w - 8.0)*0.5));
		}
		if (half.size() < 2)
			return;
		const double mid = x + col_w*0.5;
		cr->move_to(mid + half[0].second, half[0].first);
		for (size_t i = 1; i < half.size(); ++i) {
			const double ym = (half[i - 1].first + half[i].first)*0.5;
			cr->curve_to(mid + half[i - 1].second, ym, mid + half[i].second, ym, mid + half[i].second, half[i].first);
		}
		for (size_t i = half.size() - 1; i > 0; --i) {
			const double ym = (half[i - 1].first + half[i].first)*0.5;
			cr->curve_to(mid - half[i].second, ym, mid - half[i - 1].second, ym, mid - half[i - 1].second, half[i - 1].first);
		}
		cr->close_path();
		Gdk::RGBA azul("#73A7B3");
		get_style_context()->lookup_color("lb_azul", azul);
		cr->set_source_rgba(azul.get_red(), azul.get_green(), azul.get_blue(), 1.0);
		cr->fill();
	}

	//! The active column has text or values, not drawings.
	bool is_text_column() const
	{
		const int column = active_model_column();
		return column >= 0 && !model_.columns()[column].layer;
	}

	void ask_properties()
	{
		const int column = active_model_column();
		if (column < 0)
			return;
		const XsheetColumn info = model_.columns()[column];
		CellDialog dialog(_("Column Properties"));
		Gtk::Entry& name = dialog.add_entry(_("Name:"), info.kind == XsheetColumn::DRAWING || info.kind == XsheetColumn::BITMAP ? info.layer->get_description() : info.name);
		auto add_text = [&dialog](const char* title, const String& text) {
			Gtk::Label* label = Gtk::manage(new Gtk::Label(text));
			label->set_halign(Gtk::ALIGN_START);
			label->set_selectable();
			label->set_line_wrap();
			label->set_max_width_chars(50);
			dialog.add_field(title, *label);
		};
		add_text(_("Type:"), kind_name(info.kind));
		add_text(_("Path:"), info.path);
		if (info.layer)
			add_text(_("Drawings:"), std::to_string(info.available_drawings.size()));
		String synced;
		for (int other : model_.synced_columns(column))
			synced += (synced.empty() ? "" : ", ") + model_.columns()[other].name;
		if (!synced.empty())
			add_text(_("Synced with:"), synced);
		const Layer::Handle layer = info.layer ? info.layer : info.source;
		Gtk::CheckButton* enabled = layer ? &dialog.add_check(_("Enable the layer"), layer->active()) : nullptr;
		if (!dialog.ask())
			return;
		const etl::loose_handle<CanvasInterface> interface = model_.get_canvas_interface();
		Action::PassiveGrouper group(interface->get_instance().get(), _("Column Properties"));
		if (enabled && enabled->get_active() != layer->active()) {
			Action::Handle action = Action::create("LayerActivate");
			action->set_param("canvas", Canvas::Handle(layer->get_canvas()));
			action->set_param("canvas_interface", etl::handle<CanvasInterface>(interface));
			action->set_param("layer", layer);
			action->set_param("new_status", enabled->get_active());
			if (action->is_ready())
				interface->get_instance()->perform_action(action);
		}
		if (model_.rename_column(column, name.get_text().raw()))
			sync_after_model_refresh();
	}

	void ask_sync()
	{
		const std::vector<int> children = get_block().columns;
		std::vector<int> parents;
		std::vector<String> names;
		for (int i = 0; i < model_.column_count(); ++i)
			if (model_.columns()[i].kind == XsheetColumn::DRAWING && std::find(children.begin(), children.end(), i) == children.end()) {
				parents.push_back(i);
				names.push_back(model_.columns()[i].name);
			}
		if (parents.empty()) {
			warn(_("There is no other drawing column to sync with."));
			return;
		}
		CellDialog dialog(_("Sync Layers With"));
		Gtk::ComboBoxText& parent = dialog.add_choice(_("Parent column:"), names, 0);
		parent.set_tooltip_text(_("The selected columns take the timing of this one"));
		if (!dialog.ask() || parent.get_active_row_number() < 0)
			return;
		const Layer::Handle parent_layer = model_.columns()[parents[parent.get_active_row_number()]].layer;
		edit_columns([&](const std::vector<int>& columns) {
			Action::PassiveGrouper group(model_.get_canvas_interface()->get_instance().get(), _("Sync Layers"));
			bool changed = false;
			for (int column : columns)
				changed = model_.sync_column(column, model_.find_column(parent_layer)) || changed;
			return changed;
		});
	}

	void ask_color()
	{
		const int column = active_model_column();
		if (column < 0)
			return;
		Gtk::ColorChooserDialog dialog(_("Color"), *App::main_window);
		dialog.set_use_alpha(false);
		const String color = model_.columns()[column].color;
		dialog.set_rgba(Gdk::RGBA(color.empty() ? "#73A7B3" : color));
		if (dialog.run() != Gtk::RESPONSE_OK)
			return;
		const Gdk::RGBA c = dialog.get_rgba();
		const String text = strprintf("#%02X%02X%02X", int(std::round(c.get_red()*255)), int(std::round(c.get_green()*255)), int(std::round(c.get_blue()*255)));
		edit_columns([&](const std::vector<int>& columns) { return model_.set_column_color(columns, text); });
	}

	void hide_columns(bool others)
	{
		const std::vector<int> selected = get_block().columns;
		std::set<String> hidden = model_.get_hidden();
		for (int i = 0; i < model_.column_count(); ++i)
			if ((std::find(selected.begin(), selected.end(), i) == selected.end()) == others)
				hidden.insert(model_.columns()[i].id);
		model_.set_hidden(hidden);
		sync_after_model_refresh();
	}

	void ask_hidden()
	{
		CellDialog dialog(_("Show or Hide Columns"));
		const std::set<String> old = model_.get_hidden();
		Gtk::ScrolledWindow scroll;
		Gtk::Box list(Gtk::ORIENTATION_VERTICAL);
		std::vector<Gtk::CheckButton*> checks;
		for (const XsheetColumn& column : model_.columns()) {
			checks.push_back(Gtk::manage(new Gtk::CheckButton(column.name)));
			checks.back()->set_active(!old.count(column.id));
			list.pack_start(*checks.back(), Gtk::PACK_SHRINK);
		}
		scroll.add(list);
		scroll.set_size_request(320, 320);
		dialog.add_field("", scroll);
		if (!dialog.ask())
			return;
		std::set<String> hidden;
		for (size_t i = 0; i < checks.size(); ++i)
			if (!checks[i]->get_active())
				hidden.insert(model_.columns()[i].id);
		model_.set_hidden(hidden);
		sync_after_model_refresh();
	}

	void ask_width()
	{
		CellDialog dialog(_("Xsheet Column Width"));
		Gtk::SpinButton& width = dialog.add_number(_("Column width (pixels):"), column_width_, 30, 400);
		if (dialog.ask())
			set_size(zoom_, width.get_value_as_int());
	}

	//! Print the visible columns, or save them as PDF.
	void print()
	{
		if (visible_cols_.empty()) {
			warn(_("There are no columns to print."));
			return;
		}
		const double margin_w = 40.0, cell_w = 62.0, cell_h = 11.0, top = 30.0;
		int rows = 1, cols = 1, down = 1;
		Glib::RefPtr<Gtk::PrintOperation> operation = Gtk::PrintOperation::create();
		operation->set_job_name(_("Xsheet"));
		operation->set_unit(Gtk::UNIT_POINTS);
		operation->signal_begin_print().connect([&](const Glib::RefPtr<Gtk::PrintContext>& context) {
			rows = std::max(1, int((context->get_height() - top)/cell_h));
			cols = std::max(1, int((context->get_width() - margin_w)/cell_w));
			down = (model_.frame_count() + rows - 1)/rows;
			operation->set_n_pages(down*((int(visible_cols_.size()) + cols - 1)/cols));
		});
		operation->signal_draw_page().connect([&](const Glib::RefPtr<Gtk::PrintContext>& context, int page) {
			const Cairo::RefPtr<Cairo::Context> cr = context->get_cairo_context();
			const int row0 = page%down*rows, col0 = page/down*cols;
			const int row1 = std::min(model_.frame_count(), row0 + rows), col1 = std::min(int(visible_cols_.size()), col0 + cols);
			auto text = [&](const String& value, double x, double y, double width, const char* font) {
				Glib::RefPtr<Pango::Layout> layout = context->create_pango_layout();
				layout->set_font_description(Pango::FontDescription(font));
				layout->set_text(value);
				layout->set_ellipsize(Pango::ELLIPSIZE_END);
				layout->set_width(int(width*PANGO_SCALE));
				cr->move_to(x, y);
				layout->show_in_cairo_context(cr);
			};
			cr->set_source_rgb(0.0, 0.0, 0.0);
			text(strprintf("%s  %d", model_.get_canvas_interface()->get_canvas()->get_name().c_str(), page + 1), 0.0, 0.0, context->get_width(), "Sans Bold 9");
			for (int c = col0; c < col1; ++c)
				text(model_.columns()[visible_cols_[c]].name, margin_w + (c - col0)*cell_w + 3.0, top - 12.0, cell_w - 5.0, "Sans Bold 7");
			for (int r = row0; r < row1; ++r) {
				const double y = top + (r - row0)*cell_h;
				text(frame_text(model_.first_frame() + r), 2.0, y, margin_w - 4.0, "Sans 7");
				for (int c = col0; c < col1; ++c) {
					const XsheetCell cell = model_.cell_at(visible_cols_[c], model_.first_frame() + r);
					const double x = margin_w + (c - col0)*cell_w;
					const bool is_text = !model_.columns()[visible_cols_[c]].layer;
					if (cell.drawing.empty()) {
						if (!is_text && (empty_x_ || cell.is_key))
							text("X", x + cell_w*0.5 - 3.0, y, 12.0, "Sans 7");
					} else if (cell.is_key || held_value_ || is_text || r == row0) {
						text(cell.drawing, x + 3.0, y, cell_w - 5.0, cell.is_key ? "Sans Bold 7" : "Sans 7");
					} else {
						cr->set_line_width(0.6);
						cr->move_to(x + cell_w*0.5, y + 1.0);
						cr->line_to(x + cell_w*0.5, y + cell_h - 1.0);
						cr->stroke();
					}
				}
			}
			const double right = margin_w + (col1 - col0)*cell_w, bottom = top + (row1 - row0)*cell_h;
			for (int r = row0; r <= row1; ++r) {
				cr->set_line_width(r%8 == 0 ? 0.8 : 0.2);
				cr->move_to(0.0, top + (r - row0)*cell_h);
				cr->line_to(right, top + (r - row0)*cell_h);
				cr->stroke();
			}
			cr->set_line_width(0.5);
			for (int c = col0; c <= col1; ++c) {
				cr->move_to(margin_w + (c - col0)*cell_w, top - 13.0);
				cr->line_to(margin_w + (c - col0)*cell_w, bottom);
			}
			cr->stroke();
		});
		try {
			operation->run(Gtk::PRINT_OPERATION_ACTION_PRINT_DIALOG, *App::main_window);
		} catch (const Glib::Error& error) {
			canvas_view_->get_ui_interface()->error(error.what());
		}
	}

	void show_column_menu(guint button, guint32 time)
	{
		for (Gtk::Widget* child : context_menu_.get_children())
			context_menu_.remove(*child);
		auto add = [](Gtk::Menu& menu, const char* text, bool enabled, const std::function<void()>& command) {
			auto* item = Gtk::manage(new Gtk::MenuItem(text));
			item->signal_activate().connect(command);
			item->set_sensitive(enabled);
			menu.append(*item);
		};
		auto separator = [this]() { context_menu_.append(*Gtk::manage(new Gtk::SeparatorMenuItem())); };
		const std::vector<int> selected = get_block().columns;
		const bool any = !selected.empty();
		bool synced = false, drawings = any, colored = any, functions = false;
		for (int column : selected) {
			synced = synced || !model_.synced_columns(column).empty();
			drawings = drawings && model_.columns()[column].kind == XsheetColumn::DRAWING;
			colored = colored && model_.columns()[column].layer;
			functions = functions || model_.columns()[column].function;
		}

		add(context_menu_, _("Add Column..."), true, [this]() { ask_add_column(false); });
		add(context_menu_, _("Add Synced Column..."), drawings, [this]() { ask_add_column(true); });
		add(context_menu_, _("Column Properties..."), any, [this]() { ask_properties(); });
		add(context_menu_, _("Delete Columns"), any && !functions, [this]() {
			edit_columns([this](const std::vector<int>& columns) { return model_.remove_columns(columns); }); });
		separator();
		add(context_menu_, _("Clone Columns"), drawings, [this]() { clone_columns(true); });
		add(context_menu_, _("Clone Columns: Drawings Only"), drawings, [this]() { clone_columns(false); });
		separator();
		add(context_menu_, _("Sync Layers With..."), drawings && int(selected.size()) < model_.column_count(), [this]() { ask_sync(); });
		add(context_menu_, _("Unsync Layers"), synced, [this]() {
			edit_columns([this](const std::vector<int>& columns) { return model_.unsync_columns(columns); }); });
		separator();
		add(context_menu_, _("Change Column Color..."), colored, [this]() { ask_color(); });
		add(context_menu_, _("Default Column Color"), colored, [this]() {
			edit_columns([this](const std::vector<int>& columns) { return model_.set_column_color(columns, String()); }); });
		separator();
		add(context_menu_, _("Hide Columns"), any, [this]() { hide_columns(false); });
		add(context_menu_, _("Hide Other Columns"), any, [this]() { hide_columns(true); });
		add(context_menu_, _("Show or Hide Columns..."), model_.column_count() > 0, [this]() { ask_hidden(); });
		{
			auto* item = Gtk::manage(new Gtk::MenuItem(_("Column Types")));
			auto* menu = Gtk::manage(new Gtk::Menu());
			item->set_submenu(*menu);
			context_menu_.append(*item);
			for (int i = XsheetColumn::DRAWING; i <= XsheetColumn::FUNCTION; ++i) {
				const XsheetColumn::Kind kind = XsheetColumn::Kind(i);
				auto* option = Gtk::manage(new Gtk::CheckMenuItem(kind == XsheetColumn::FUNCTION ? _("Functions of the Selected Layer") : kind_name(kind)));
				option->set_active(shows_kind(kind));
				option->signal_toggled().connect([this, option, kind]() { show_kind(kind, option->get_active()); });
				menu->append(*option);
			}
		}
		add(context_menu_, _("Show All Columns"), !model_.get_hidden().empty(), [this]() { model_.set_hidden(std::set<String>()); sync_after_model_refresh(); });
		add(context_menu_, _("Filter Columns..."), true, [this]() { signal_filter_request.emit(); });
		separator();
		{
			auto* item = Gtk::manage(new Gtk::MenuItem(_("View")));
			auto* menu = Gtk::manage(new Gtk::Menu());
			item->set_submenu(*menu);
			context_menu_.append(*item);
			add(*menu, _("Zoom In (Ctrl+Wheel)"), zoom_ < 200, [this]() { set_size(zoom_ + 25, column_width_); });
			add(*menu, _("Zoom Out"), zoom_ > 50, [this]() { set_size(zoom_ - 25, column_width_); });
			add(*menu, _("Reset Zoom"), zoom_ != 100, [this]() { set_size(100, column_width_); });
			add(*menu, _("Set Column Width..."), true, [this]() { ask_width(); });
			add(*menu, _("Default Column Width"), column_width_ != COL_W, [this]() { set_size(zoom_, COL_W); });
			auto add_option = [this, menu](const char* text, const char* key, bool& value) {
				auto* option = Gtk::manage(new Gtk::CheckMenuItem(text));
				option->set_active(value);
				option->signal_toggled().connect([this, option, key, &value]() {
					value = option->get_active();
					synfigapp::Main::settings().set_value(String("xsheet.") + key, value);
					queue_draw();
				});
				menu->append(*option);
			};
			add_option(_("Empty Cells with an X"), "empty_x", empty_x_);
			add_option(_("Rows in Feet"), "feet", feet_);
			add_option(_("Held Exposures with the Name"), "held_value", held_value_);
		}
		add(context_menu_, _("Print Xsheet..."), !visible_cols_.empty(), [this]() { print(); });
		context_menu_.show_all();
		context_menu_.popup(button, time);
	}

	void new_drawing() { edit([&](const XsheetBlock& block) { return !model_.add_drawing(active_model_column(), block.frame0).empty(); }); }

	void copy_selection()
	{
		if (!need_selection())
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

		// Also populate shared PasteSpecial keyframe/exposure clipboard for the selected columns
		std::vector<Layer::Handle> layers;
		for (int c = vc0; c <= vc1; ++c) {
			const int col_idx = visible_cols_[c];
			if (col_idx >= 0 && col_idx < model_.column_count() && model_.columns()[col_idx].layer)
				layers.push_back(model_.columns()[col_idx].layer);
		}
		if (!layers.empty() && model_.get_canvas_interface())
			synfigapp::PasteSpecial::shared_clipboard() =
				synfigapp::PasteSpecial::copy_range(model_.get_canvas_interface(), layers, f0, f1);
	}

	std::vector<Layer::Handle> selected_column_layers(int vc0, int vc1) const
	{
		std::vector<Layer::Handle> layers;
		for (int c = vc0; c <= vc1; ++c) {
			if (c < 0 || c >= static_cast<int>(visible_cols_.size()))
				continue;
			const int col_idx = visible_cols_[c];
			if (col_idx >= 0 && col_idx < model_.column_count() && model_.columns()[col_idx].layer)
				layers.push_back(model_.columns()[col_idx].layer);
		}
		return layers;
	}

	Gdk::Rectangle selection_anchor_rect() const
	{
		int vc0 = 0, vc1 = 0, f0 = model_.first_frame(), f1 = model_.first_frame();
		if (has_selection())
			get_selection_bounds(vc0, vc1, f0, f1);
		const int x = FRAME_COL_W + col_x(vc0) - static_cast<int>(hadj_->get_value());
		const int y = HEADER_H + row_y(f0 - model_.first_frame()) - static_cast<int>(vadj_->get_value());
		return Gdk::Rectangle(std::max(FRAME_COL_W, x), std::max(HEADER_H, y), col_width(vc0), row_height(f0 - model_.first_frame()));
	}

	void open_paste_special()
	{
		if (!need_selection())
			return;
		int vc0, vc1, f0, f1;
		get_selection_bounds(vc0, vc1, f0, f1);
		const auto& kf_clip = synfigapp::PasteSpecial::shared_clipboard();
		if (clipboard_.empty() && kf_clip.empty()) {
			warn(_("There is nothing to paste. Copy some cells first."));
			return;
		}
		paste_special_popover_.open(selection_anchor_rect(), [this, vc0, vc1, f0](const synfigapp::PasteSpecial::Options& raw_opt) {
			const auto opt = raw_opt.resolved();
			const std::vector<Layer::Handle> targets = selected_column_layers(vc0, vc1);
			const auto& shared = synfigapp::PasteSpecial::shared_clipboard();
			if (!shared.empty() && !targets.empty()) {
				const int written = synfigapp::PasteSpecial::paste_special(
					model_.get_canvas_interface(), targets, f0, shared, opt);
				if (written > 0) {
					model_.refresh();
					update_adjustments();
					queue_draw();
					signal_selection_changed.emit();
					return;
				}
			}
			// Fallback to Xsheet exposure-only clipboard (without duplicating drawing files)
			if (opt.paste_exposures && !clipboard_.empty()) {
				const XsheetClipboard effective = opt.paste_reversed
					? XsheetModel::expand_cycle(clipboard_, 1, 1)
					: clipboard_;
				model_.paste_block(visible_cols_[vc0], f0, effective);
				update_adjustments();
				queue_draw();
				signal_selection_changed.emit();
			}
		});
	}

	void open_create_cycle()
	{
		if (!need_selection())
			return;
		int vc0, vc1, f0, f1;
		get_selection_bounds(vc0, vc1, f0, f1);
		cycle_popover_.open(selection_anchor_rect(), _("Create Cycle"),
			[this, vc0, vc1, f0, f1](int num_cycles, synfigapp::PasteSpecial::CycleMode mode, bool additive) {
				XsheetBlock block;
				for (int c = vc0; c <= vc1; ++c)
					block.columns.push_back(visible_cols_[c]);
				block.frame0 = f0;
				block.frame1 = f1;
				Action::PassiveGrouper group(model_.get_canvas_interface()->get_instance().get(), _("Create Cycle"));
				bool changed = model_.create_cycle(block, num_cycles, int(mode));
				const std::vector<Layer::Handle> targets = selected_column_layers(vc0, vc1);
				if (!targets.empty()) {
					if (synfigapp::PasteSpecial::create_cycle(
							model_.get_canvas_interface(), targets, f0, f1, num_cycles, mode, additive, false, true) > 0)
						changed = true;
				}
				if (changed) {
					model_.refresh();
					update_adjustments();
					queue_draw();
					signal_selection_changed.emit();
				}
			});
	}

	void open_paste_cycle()
	{
		if (!need_selection())
			return;
		int vc0, vc1, f0, f1;
		get_selection_bounds(vc0, vc1, f0, f1);
		const auto& shared = synfigapp::PasteSpecial::shared_clipboard();
		if (clipboard_.empty() && shared.empty()) {
			warn(_("There is nothing to paste. Copy some cells first."));
			return;
		}
		cycle_popover_.open(selection_anchor_rect(), _("Paste Cycle"),
			[this, vc0, vc1, f0](int num_cycles, synfigapp::PasteSpecial::CycleMode mode, bool additive) {
				Action::PassiveGrouper group(model_.get_canvas_interface()->get_instance().get(), _("Paste Cycle"));
				bool changed = false;
				if (!clipboard_.empty()) {
					if (model_.paste_cycle(visible_cols_[vc0], f0, clipboard_, num_cycles, int(mode)))
						changed = true;
				}
				const std::vector<Layer::Handle> targets = selected_column_layers(vc0, vc1);
				const auto& clip = synfigapp::PasteSpecial::shared_clipboard();
				if (!targets.empty() && !clip.empty()) {
					synfigapp::PasteSpecial::Options opt;
					opt.preset = synfigapp::PasteSpecial::PRESET_KEYFRAMES_ONLY;
					opt.paste_additive = additive;
					opt.num_cycles = num_cycles;
					opt.cycle_mode = mode;
					if (synfigapp::PasteSpecial::paste_special(model_.get_canvas_interface(), targets, f0, clip, opt) > 0)
						changed = true;
				}
				if (changed) {
					model_.refresh();
					update_adjustments();
					queue_draw();
					signal_selection_changed.emit();
				}
			});
	}

	void paste_at_selection()
	{
		if (!need_selection())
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
		if (clip.empty()) {
			warn(_("There is nothing to paste. Copy some cells first."));
			return;
		}

		Action::PassiveGrouper group(model_.get_canvas_interface()->get_instance().get(), _("Paste Xsheet Cells"));
		if (insert_mode_) {
			XsheetBlock block;
			block.columns.assign(visible_cols_.begin() + vc0, visible_cols_.begin() + std::min(int(visible_cols_.size()), vc0 + clip.cols));
			block.frame0 = f0;
			block.frame1 = f0 + clip.rows - 1;
			model_.insert_blank(block);
		}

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
		const int cell_x = FRAME_COL_W + col_x(vcol) - sx;
		const int cell_y = HEADER_H + row_y(frame - model_.first_frame()) - sy;

		inline_entry_.set_margin_start(std::max(FRAME_COL_W, cell_x + 1));
		inline_entry_.set_margin_top(std::max(HEADER_H, cell_y + 1));
		inline_entry_.set_size_request(col_width(vcol) - 2, row_height(frame - model_.first_frame()) - 2);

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

	// Geometry (Pérola): columns have their own widths, wider when their layer is
	// selected, and the row of the current frame is taller than the others.
	int col_x(int vc) const { return col_x_.empty() ? 0 : col_x_[clamp_val(vc, 0, int(col_x_.size()) - 1)]; }
	int col_width(int vc) const { return col_x(vc + 1) - col_x(vc); }
	int content_width() const { return col_x_.empty() ? 0 : col_x_.back(); }
	//! Column at a point of the content (no scroll): -1 before the first, the count after the last
	int col_at(double content_x) const
	{
		if (content_x < 0) return -1;
		for (int vc = 0; vc + 1 < int(col_x_.size()); ++vc)
			if (content_x < col_x_[vc + 1]) return vc;
		return int(visible_cols_.size());
	}
	int cur_frame() const
	{
		return (canvas_view_ && canvas_view_->time_model())
			? model_.frame_of_time(canvas_view_->time_model()->get_time()) : model_.first_frame();
	}
	int cur_row() const { return cur_frame() - model_.first_frame(); }
	int extra_h() const { return 12*zoom_/100; }
	int row_y(int r) const { const int c = cur_row(); return r*row_h_ + (c >= 0 && r > c ? extra_h() : 0); }
	int row_height(int r) const { return r == cur_row() ? row_h_ + extra_h() : row_h_; }
	int row_at(double content_y) const
	{
		const int c = cur_row();
		if (content_y < 0) return int(std::floor(content_y/row_h_));
		const double top = double(c)*row_h_;
		if (c < 0 || content_y < top) return int(content_y/row_h_);
		if (content_y < top + row_h_ + extra_h()) return c;
		return int((content_y - extra_h())/row_h_);
	}
	int content_height() const { return model_.frame_count()*row_h_ + extra_h(); }

	//! Lip sync columns: drawings named with one or two letters
	static bool is_mouth(const XsheetColumn& column)
	{
		if (column.kind != XsheetColumn::DRAWING || column.available_drawings.empty())
			return false;
		// mouth shapes are letters: A, B, C... X; numbered drawings are not mouths
		for (const String& name : column.available_drawings)
			if (name.empty() || name.size() > 2 || !std::isalpha(static_cast<unsigned char>(name[0]))) return false;
		return true;
	}

	//! How a value reads in the design: a true minus, and degrees on angles
	static String value_text(const XsheetColumn& column, String text)
	{
		if (!column.function)
			return text;
		if (!text.empty() && text[0] == '-')
			text = "\xe2\x88\x92" + text.substr(1); // U+2212
		if (column.function->get_type() == type_angle && text.find("\xc2\xb0") == String::npos)
			text += "\xc2\xb0";
		return text;
	}

	Layer::Handle layer_of(const XsheetColumn& column) const { return column.layer ? column.layer : column.source; }

	void layout_columns()
	{
		std::set<Layer::Handle> selected;
		if (canvas_view_ && canvas_view_->get_selection_manager())
			for (const Layer::Handle& layer : canvas_view_->get_selection_manager()->get_selected_layers())
				selected.insert(layer);
		col_x_.assign(1, 0);
		for (int model_col : visible_cols_) {
			const XsheetColumn& column = model_.columns()[model_col];
			int w = column_width_;
			if (column.kind == XsheetColumn::SOUND || column.kind == XsheetColumn::ANNOTATION || is_mouth(column))
				w = 50;
			else if (column.kind == XsheetColumn::FUNCTION)
				w = 66;
			const Layer::Handle layer = layer_of(column);
			if (layer && selected.count(layer))
				w = std::max(w, 84);
			col_x_.push_back(col_x_.back() + std::max(20, w*zoom_/100));
		}
	}

	//! Small picture of a column's layer, for its header card (made lazily, a few at a time)
	Cairo::RefPtr<Cairo::ImageSurface> header_thumb(const Layer::Handle& layer)
	{
		const auto found = thumbs_.find(layer->get_guid());
		if (found != thumbs_.end())
			return found->second;
		if (!thumbs_conn_.connected())
			thumbs_conn_ = Glib::signal_timeout().connect([this]() {
				if (!get_mapped() || (canvas_view_ && canvas_view_->is_playing()))
					return false;
				for (int model_col : visible_cols_) {
					const Layer::Handle layer = layer_of(model_.columns()[model_col]);
					if (!layer || model_.columns()[model_col].kind == XsheetColumn::SOUND || thumbs_.count(layer->get_guid()))
						continue;
					if (thumbs_.size() > 300)
						thumbs_.clear();
					thumbs_[layer->get_guid()] = render_layer_thumbnail(layer, 72, 72);
					queue_draw();
					return true;
				}
				return false;
			}, 30, Glib::PRIORITY_LOW);
		return Cairo::RefPtr<Cairo::ImageSurface>();
	}

	static void rounded(const Cairo::RefPtr<Cairo::Context>& cr, double x, double y, double w, double h, double r_top, double r_bottom)
	{
		r_top = std::min(r_top, std::min(w, h)*0.5);
		r_bottom = std::min(r_bottom, std::min(w, h)*0.5);
		cr->begin_new_sub_path();
		cr->arc(x + w - r_top, y + r_top, r_top, -PI*0.5, 0.0);
		cr->arc(x + w - r_bottom, y + h - r_bottom, r_bottom, 0.0, PI*0.5);
		cr->arc(x + r_bottom, y + h - r_bottom, r_bottom, PI*0.5, PI);
		cr->arc(x + r_top, y + r_top, r_top, PI, PI*1.5);
		cr->close_path();
	}

	//! Colour of a column: its own, or one of the design's track colours by place
	static Gdk::RGBA column_color(const XsheetColumn& column, int index)
	{
		static const char* const kColors[] = { "#F4A9A8", "#F7CE72", "#7FB6DC", "#F0B035", "#D09A75", "#9BD3AE", "#B9A3E3" };
		if (!column.color.empty()) return Gdk::RGBA(column.color);
		return Gdk::RGBA(kColors[index % (sizeof(kColors)/sizeof(kColors[0]))]);
	}

	bool on_draw(const Cairo::RefPtr<Cairo::Context>& cr) override
	{
		const int w = get_allocated_width();
		const int h = get_allocated_height();
		if (w <= 0 || h <= 0)
			return true;
		layout_columns();

		auto style = get_style_context();
		Gdk::RGBA mesa("#172B32"), faixa("#0F1E23"), controle("#29454E"), texto("#FFF7EE"), texto2("#C2D2D6"),
			azul("#73A7B3"), sobre_azul("#10242A"), azul_tom("#2F5E6B"), rosa("#E596C4"), rosa_tom("#5B3350"), sobre_rosa_tom("#FFE1F0");
		style->lookup_color("lb_mesa", mesa);
		style->lookup_color("lb_faixa", faixa);
		style->lookup_color("lb_controle", controle);
		style->lookup_color("lb_texto", texto);
		style->lookup_color("lb_texto_2", texto2);
		style->lookup_color("lb_azul", azul);
		style->lookup_color("lb_sobre_azul", sobre_azul);
		style->lookup_color("lb_azul_tom", azul_tom);
		style->lookup_color("lb_rosa", rosa);
		style->lookup_color("lb_rosa_tom", rosa_tom);
		style->lookup_color("lb_sobre_rosa_tom", sobre_rosa_tom);
		auto set = [&cr](const Gdk::RGBA& c, double a = 1.0) { cr->set_source_rgba(c.get_red(), c.get_green(), c.get_blue(), c.get_alpha()*a); };

		set(mesa);
		cr->paint();

		if (visible_cols_.empty()) {
			auto layout = create_pango_layout(
				model_.column_count() == 0
					? _("No Switch Groups in this scene.\nAdd a Switch Group layer (or import a lip sync file) to time drawings in the Xsheet.")
					: _("No Switch Groups match the current filter."));
			layout->set_alignment(Pango::ALIGN_CENTER);
			layout->set_width(std::max(120, w - 32) * PANGO_SCALE);
			int tw = 0, th = 0;
			layout->get_pixel_size(tw, th);
			set(texto2);
			cr->move_to((w - tw) * 0.5, std::max(24.0, (h - th) * 0.42));
			layout->show_in_cairo_context(cr);
			return true;
		}

		const int sx = static_cast<int>(hadj_->get_value());
		const int sy = static_cast<int>(vadj_->get_value());
		const int first_f = model_.first_frame();
		const int total_rows = model_.frame_count();
		const int total_cols = static_cast<int>(visible_cols_.size());
		const int cur_frame_ = cur_frame();
		const int cur_r = cur_frame_ - first_f;
		const int fps = std::max(1, int(std::round(model_.fps())));
		const int beat = std::max(1, int(std::round(fps/4.0)));

		const int row_start = clamp_val(row_at(sy), 0, std::max(0, total_rows - 1));
		const int row_end = clamp_val(row_at(sy + std::max(0, h - HEADER_H)) + 1, 0, total_rows - 1);
		const int col_start = clamp_val(col_at(sx), 0, total_cols - 1);
		const int col_end = clamp_val(col_at(sx + std::max(0, w - FRAME_COL_W)), 0, total_cols - 1);
		auto X = [&](int vc) { return FRAME_COL_W + col_x(vc) - sx; };
		auto Y = [&](int r) { return HEADER_H + row_y(r) - sy; };

		const Pango::FontDescription base_font = style->get_font(Gtk::STATE_FLAG_NORMAL);
		auto font_px = [&](double px, Pango::Weight weight, const char* family = nullptr) {
			Pango::FontDescription f = base_font;
			if (family) f.set_family(family);
			f.set_absolute_size(px*PANGO_SCALE);
			f.set_weight(weight);
			return f;
		};
		const double z = zoom_/100.0;
		auto text_in = [&](const String& text, double x, double y, double width, double height, const Pango::FontDescription& font,
		                   const Gdk::RGBA& color, Pango::Alignment align = Pango::ALIGN_CENTER) {
			auto layout = create_pango_layout(text);
			layout->set_font_description(font);
			layout->set_ellipsize(Pango::ELLIPSIZE_END);
			layout->set_width(std::max(4, int(width))*PANGO_SCALE);
			layout->set_alignment(align);
			int tw = 0, th = 0;
			layout->get_pixel_size(tw, th);
			set(color);
			cr->move_to(x, y + (height - th)*0.5);
			layout->show_in_cairo_context(cr);
		};
		const Pango::FontDescription cell_font = font_px(12*z, Pango::WEIGHT_NORMAL);
		const Pango::FontDescription pill_font = font_px(12*z, Pango::WEIGHT_BOLD);

		// 1. Cells
		cr->save();
		cr->rectangle(FRAME_COL_W, HEADER_H, std::max(0, w - FRAME_COL_W), std::max(0, h - HEADER_H));
		cr->clip();
		set(faixa);
		cr->paint();
		const int content_bottom = std::min(h, HEADER_H + content_height() - sy);

		std::set<Layer::Handle> selected_layers;
		if (canvas_view_ && canvas_view_->get_selection_manager())
			for (const Layer::Handle& layer : canvas_view_->get_selection_manager()->get_selected_layers())
				selected_layers.insert(layer);

		for (int vc = col_start; vc <= col_end; ++vc) {
			const XsheetColumn& column = model_.columns()[visible_cols_[vc]];
			const Layer::Handle layer = layer_of(column);
			if (layer && selected_layers.count(layer)) {
				set(azul_tom);
				cr->rectangle(X(vc) + 1, HEADER_H, col_width(vc) - 2, content_bottom - HEADER_H);
				cr->fill();
			}
		}

		// Selection fill
		if (has_selection()) {
			int vc0, vc1, f0, f1;
			get_selection_bounds(vc0, vc1, f0, f1);
			set(azul, 0.22);
			cr->rectangle(X(vc0), Y(f0 - first_f), col_x(vc1 + 1) - col_x(vc0), row_y(f1 - first_f + 1) - row_y(f0 - first_f));
			cr->fill();
		}

		for (int vc = col_start; vc <= col_end; ++vc) {
			const int model_col = visible_cols_[vc];
			const XsheetColumn& column = model_.columns()[model_col];
			const int cx = X(vc), cw = col_width(vc);
			if (column.kind == XsheetColumn::SOUND) {
				draw_sound(cr, column, cx, cw, row_start, row_end);
				continue;
			}
			if (column.function) {
				// A line in the layer's colour, value pills on the keys and half moons on the eases
				const double mid = cx + cw*0.5;
				const Gdk::RGBA color = column_color(column, vc);
				std::vector<int> keys;
				for (const Waypoint& waypoint : column.function->waypoint_list())
					keys.push_back(model_.frame_of_time(waypoint.get_time()) - first_f);
				const int top_r = keys.empty() ? 0 : std::max(0, *std::min_element(keys.begin(), keys.end()));
				set(color);
				cr->rectangle(mid - 1.5, Y(top_r) + 10*z, 3, content_bottom - (Y(top_r) + 10*z));
				cr->fill();
				std::vector<double> moons;
				for (const Waypoint& waypoint : column.function->waypoint_list()) {
					const int r = model_.frame_of_time(waypoint.get_time()) - first_f;
					if (waypoint.get_before() == INTERPOLATION_HALT) moons.push_back(r - beat);
					if (waypoint.get_after() == INTERPOLATION_HALT) moons.push_back(r + beat);
				}
				std::sort(moons.begin(), moons.end());
				// two moons close together (a short segment) meet halfway
				std::vector<double> merged;
				for (double r : moons)
					if (!merged.empty() && r - merged.back() < beat*0.5) merged.back() = std::ceil((merged.back() + r)*0.5);
					else merged.push_back(r);
				for (double r : merged) {
					if (r < 0 || r >= total_rows) continue;
					const double cy = Y(int(r)) + row_height(int(r))*0.5;
					set(texto);
					cr->move_to(mid, cy - 7*z);
					cr->arc_negative(mid, cy, 7*z, -PI*0.5, PI*0.5);
					cr->close_path();
					cr->fill();
				}
				for (int r : keys) {
					if (r < row_start - 1 || r > row_end + 1 || r == cur_r) continue;
					const double pw = std::min(52.0*z, cw - 6.0), ph = 20*z, py = Y(r) + (row_height(r) - ph)*0.5;
					set(texto);
					rounded(cr, mid - pw*0.5, py, pw, ph, ph*0.5, ph*0.5);
					cr->fill();
					text_in(value_text(column, model_.cell_at(model_col, first_f + r).drawing), mid - pw*0.5, py, pw, ph, pill_font, sobre_azul);
				}
				continue;
			}
			// Exposures: one rounded block for each run of the same drawing
			int r = row_start;
			while (r <= row_end) {
				const XsheetCell cell = model_.cell_at(model_col, first_f + r);
				int run0 = r;
				if (r == row_start)
					while (run0 > 0) {
						const XsheetCell before = model_.cell_at(model_col, first_f + run0 - 1);
						if (before.drawing != cell.drawing || model_.cell_at(model_col, first_f + run0).is_key) break;
						--run0;
					}
				int run1 = r;
				while (run1 + 1 < total_rows) {
					const XsheetCell next = model_.cell_at(model_col, first_f + run1 + 1);
					if (next.is_key || next.drawing != cell.drawing) break;
					++run1;
					if (run1 > row_end + 400) break; // long holds: enough to fill the view
				}
				const bool empty = cell.drawing.empty();
				if (!empty || (empty_x_ && column.layer)) {
					const double by = Y(run0) + 1, bh = Y(run1) + row_height(run1) - Y(run0) - 2;
					if (!empty) {
						set(controle);
						rounded(cr, cx + 2, by, cw - 4, bh, 8*z, 8*z);
						cr->fill();
					}
					const double ty = std::max<double>(by, HEADER_H);
					if (ty + 18*z <= by + bh)
						text_in(empty ? "X" : cell.drawing, cx + 2, ty, cw - 4, 18*z, cell_font, empty ? texto2 : texto);
				}
				r = run1 + 1;
			}
		}

		// Selection border and the handle to extend the hold
		if (has_selection()) {
			int vc0, vc1, f0, f1;
			get_selection_bounds(vc0, vc1, f0, f1);
			const double sel_x = X(vc0) + 1.0;
			const double sel_y = Y(f0 - first_f) + 1.0;
			const double sel_w = col_x(vc1 + 1) - col_x(vc0) - 2.0;
			const double sel_h = row_y(f1 - first_f + 1) - row_y(f0 - first_f) - 2.0;
			set(azul);
			cr->set_line_width(2.0);
			rounded(cr, sel_x, sel_y, sel_w, sel_h, 8*z, 8*z);
			cr->stroke();
			const double hx = sel_x + sel_w - HANDLE_SIZE + 2.0;
			const double hy = sel_y + sel_h - HANDLE_SIZE + 2.0;
			cr->arc(hx + HANDLE_SIZE*0.5, hy + HANDLE_SIZE*0.5, HANDLE_SIZE*0.7, 0, 2*PI);
			cr->fill();

			if (gestural_drag_) {
				set(azul, 0.55);
				cr->rectangle(sel_x, sel_y, PAD_W, sel_h);
				cr->fill();
				set(sobre_azul);
				for (double y = sel_y + 5.0; y < sel_y + sel_h - 3.0; y += 4.0)
					for (double x = sel_x + 3.0; x < sel_x + PAD_W - 2.0; x += 4.0)
						cr->rectangle(x, y, 1.5, 1.5);
				cr->fill();
			}
			if (dragging_cells_) {
				set(rosa);
				cr->set_line_width(2.0);
				const double top = Y(drop_frame_ - first_f) + 0.5;
				const double left = X(drop_vcol_) + 0.5;
				if (drop_insert_) {
					cr->move_to(left, top);
					cr->line_to(left + sel_w, top);
				} else {
					cr->rectangle(left, top, sel_w, sel_h);
				}
				cr->stroke();
			}
			if (dragging_hold_ && hold_drag_to_frame_ > f1) {
				const double ext_y = Y(f1 + 1 - first_f) + 0.5;
				const double ext_h = row_y(hold_drag_to_frame_ - first_f + 1) - row_y(f1 + 1 - first_f) - 1.0;
				set(rosa, 0.22);
				cr->rectangle(sel_x, ext_y, sel_w, ext_h);
				cr->fill();
				set(rosa);
				cr->set_line_width(1.5);
				std::vector<double> dashes = {4.0, 3.0};
				cr->set_dash(dashes, 0.0);
				cr->rectangle(sel_x, ext_y, sel_w, ext_h);
				cr->stroke();
				cr->unset_dash();
			}
		}
		cr->restore();

		// 2. Frame column, the play range and the seconds
		cr->save();
		cr->rectangle(0, HEADER_H, w, std::max(0, h - HEADER_H));
		cr->clip();
		set(faixa);
		cr->rectangle(0, HEADER_H, FRAME_COL_W, h - HEADER_H);
		cr->fill();
		const Pango::FontDescription num_font = font_px(12, Pango::WEIGHT_MEDIUM), beat_font = font_px(12, Pango::WEIGHT_BOLD);
		for (int r = row_start; r <= row_end; ++r) {
			const int frame = first_f + r;
			if (r == cur_r) continue;
			const bool on_beat = frame % beat == 0;
			text_in(frame_text(frame), 10, Y(r), 32, row_height(r), on_beat ? beat_font : num_font, on_beat ? texto : texto2, Pango::ALIGN_RIGHT);
			if (frame % fps == 0 && r > 0) {
				set(azul);
				cr->rectangle(0, Y(r) - 1, w, 2);
				cr->fill();
			}
		}
		if (canvas_view_ && canvas_view_->time_model() && canvas_view_->time_model()->get_play_bounds_enabled()) {
			const etl::handle<TimeModel> tm = canvas_view_->time_model();
			const int r0 = model_.frame_of_time(tm->get_play_bounds_lower()) - first_f;
			const int r1 = model_.frame_of_time(tm->get_play_bounds_upper()) - first_f;
			if (r1 >= r0) {
				set(azul);
				rounded(cr, 0, Y(r0), 6, Y(r1) + row_height(r1) - Y(r0), 3, 3);
				cr->fill();
			}
		}
		// The current frame: a pink band with the frame and what each column shows
		if (cur_r >= row_start && cur_r <= row_end) {
			const double y = Y(cur_r), bh = row_height(cur_r);
			set(rosa);
			cr->rectangle(0, y, w, bh);
			cr->fill();
			Gdk::RGBA ink("#10242A");
			style->lookup_color("lb_sobre_rosa", ink);
			text_in(frame_text(cur_frame_), 6, y, 40, bh, font_px(25*std::min(1.0, z + 0.2), Pango::WEIGHT_SEMIBOLD, "Fredoka"), ink);
			cr->save();
			cr->rectangle(FRAME_COL_W, y, w - FRAME_COL_W, bh);
			cr->clip();
			const Pango::FontDescription band_font = font_px(15*z, Pango::WEIGHT_BOLD);
			for (int vc = col_start; vc <= col_end; ++vc) {
				const int model_col = visible_cols_[vc];
				if (model_.columns()[model_col].kind == XsheetColumn::SOUND) continue;
				String value = value_text(model_.columns()[model_col], model_.cell_at(model_col, cur_frame_).drawing);
				if (value.empty() && empty_x_ && model_.columns()[model_col].layer) value = "X";
				text_in(value, X(vc), y, col_width(vc), bh, band_font, ink);
			}
			cr->restore();
		}
		cr->restore();

		// 3. Header: group bands and a card for each column
		cr->save();
		cr->rectangle(0, 0, w, HEADER_H);
		cr->clip();
		set(mesa);
		cr->paint();
		text_in(_("Frame"), 6, HEADER_H - 22, FRAME_COL_W + 4, 16, font_px(12, Pango::WEIGHT_NORMAL), texto2, Pango::ALIGN_LEFT);
		cr->rectangle(FRAME_COL_W, 0, w - FRAME_COL_W, HEADER_H);
		cr->clip();
		{
			// Bands over the columns of the same group
			int vc = col_start;
			while (vc <= col_end) {
				const Layer::Handle layer = layer_of(model_.columns()[visible_cols_[vc]]);
				const Layer::Handle group = layer ? Layer::Handle(layer->get_parent_paste_canvas_layer()) : Layer::Handle();
				int last = vc;
				if (group)
					while (last + 1 < total_cols) {
						const Layer::Handle next = layer_of(model_.columns()[visible_cols_[last + 1]]);
						if (!next || Layer::Handle(next->get_parent_paste_canvas_layer()) != group) break;
						++last;
					}
				if (group) {
					const double bx = X(vc) + 1, bw = col_x(last + 1) - col_x(vc) - 2;
					set(rosa_tom);
					rounded(cr, bx, 0, bw, 24, 12, 12);
					cr->fill();
					text_in(group->get_non_empty_description(), bx + 8, 0, bw - 16, 24, font_px(13, Pango::WEIGHT_NORMAL), sobre_rosa_tom);
				}
				vc = last + 1;
			}
		}
		const std::vector<int> synced = model_.synced_columns(active_model_column());
		for (int vc = col_start; vc <= col_end; ++vc) {
			const int model_col = visible_cols_[vc];
			const XsheetColumn& column = model_.columns()[model_col];
			const Layer::Handle layer = layer_of(column);
			const bool sel = layer && selected_layers.count(layer);
			const double x = X(vc) + 1, cw = col_width(vc) - 2, top = 26, ch = HEADER_H - 26;
			set(sel ? azul : controle);
			rounded(cr, x, top, cw, ch, sel ? 20 : 14, 0);
			cr->fill();
			const Gdk::RGBA fg = sel ? sobre_azul : texto;
			// picture: the layer on a light tile, or an icon for sounds, notes and mouths
			const double ix = x + (cw - 36)*0.5, iy = top + 8;
			const char* icon = column.kind == XsheetColumn::SOUND ? "sound"
				: column.kind == XsheetColumn::ANNOTATION ? "tool-text" : is_mouth(column) ? "mouth" : nullptr;
			if (icon) {
				cr->save();
				cr->translate(ix + 6, iy + 6);
				lullaby_icons::draw_line_icon(cr, icon, 24, fg);
				cr->restore();
			} else if (layer) {
				cr->save();
				rounded(cr, ix, iy, 36, 36, 12, 12);
				cr->set_source_rgb(0xE6/255.0, 0xEA/255.0, 0xE8/255.0);
				cr->fill_preserve();
				cr->clip();
				const Cairo::RefPtr<Cairo::ImageSurface> img = header_thumb(layer);
				if (img && img->get_width() > 0) {
					const double s = 36.0/std::max(img->get_width(), img->get_height());
					cr->translate(ix, iy);
					cr->scale(s, s);
					cr->set_source(img, 0, 0);
					cr->paint();
				}
				cr->restore();
			}
			// name, in up to two lines
			{
				String name = column.name;
				if (column.function && column.source)
					name = column.source->get_non_empty_description();
				auto layout = create_pango_layout(name);
				layout->set_font_description(font_px(12, Pango::WEIGHT_BOLD));
				layout->set_width(int(std::max(8.0, cw - 6))*PANGO_SCALE);
				layout->set_wrap(Pango::WRAP_WORD_CHAR);
				layout->set_height(-2);
				layout->set_ellipsize(Pango::ELLIPSIZE_END);
				layout->set_alignment(Pango::ALIGN_CENTER);
				layout->set_spacing(0);
				int tw = 0, th = 0;
				layout->get_pixel_size(tw, th);
				set(fg);
				cr->move_to(x + 3, top + 50 + (30 - th)*0.5);
				layout->show_in_cairo_context(cr);
			}
			// eye and depth
			{
				String depth;
				if (layer && layer->get_param("z_depth").get_type() == type_real) {
					depth = strprintf("%.1f", layer->get_param("z_depth").get(Real()));
					const char* dp = localeconv()->decimal_point;
					if (dp && *dp == ',') for (char& c : depth) if (c == '.') c = ',';
				}
				const Pango::FontDescription small = font_px(12, Pango::WEIGHT_NORMAL);
				auto layout = create_pango_layout(depth);
				layout->set_font_description(small);
				int tw = 0, th = 0;
				layout->get_pixel_size(tw, th);
				const double total = 16 + (depth.empty() ? 0 : 4 + tw);
				const double ex = x + (cw - total)*0.5, ey = top + ch - 14;
				Gdk::RGBA eye = fg;
				if (layer && !layer->active()) eye.set_alpha(0.4);
				cr->save();
				cr->translate(ex, ey - 8);
				lullaby_icons::draw_line_icon(cr, "eye", 16, eye);
				cr->restore();
				if (!depth.empty()) {
					set(fg);
					cr->move_to(ex + 20, ey - th*0.5);
					layout->show_in_cairo_context(cr);
				}
			}
			// chain on the columns synced with the selected one
			if (std::find(synced.begin(), synced.end(), model_col) != synced.end()) {
				set(rosa);
				cr->set_line_width(1.5);
				for (double ring : { 7.0, 12.0 }) {
					cr->begin_new_sub_path();
					cr->arc(x + ring, top + 10, 3.2, 0.0, 2.0*PI);
				}
				cr->stroke();
			}
		}
		cr->restore();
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
			const int vcol = col_at(x - FRAME_COL_W + sx);
			if (vcol >= 0 && vcol < static_cast<int>(visible_cols_.size())) {
				const int mcol = visible_cols_[vcol];
				const bool in_selection = has_selection() && vcol >= std::min(anchor_vcol_, cursor_vcol_) && vcol <= std::max(anchor_vcol_, cursor_vcol_);
				if (ev->button == 3 && in_selection) {
					show_column_menu(ev->button, ev->time);
					return true;
				}
				if ((ev->state & Gdk::SHIFT_MASK) && anchor_vcol_ >= 0)
					cursor_vcol_ = vcol;
				else
					anchor_vcol_ = cursor_vcol_ = vcol;
				anchor_frame_ = model_.first_frame();
				cursor_frame_ = model_.last_frame();
				if (canvas_view_ && canvas_view_->get_selection_manager() && model_.columns()[mcol].layer) {
					if (!(ev->state & Gdk::SHIFT_MASK))
						canvas_view_->get_selection_manager()->clear_selected_layers();
					canvas_view_->get_selection_manager()->set_selected_layer(model_.columns()[mcol].layer);
				}
				queue_draw();
				signal_selection_changed.emit();
				if (ev->button == 3)
					show_column_menu(ev->button, ev->time);
				else if (ev->type == GDK_2BUTTON_PRESS)
					ask_properties();
			}
			return true;
		}

		// Click on Frame column -> scrub canvas playhead to that frame!
		if (x < FRAME_COL_W && y >= HEADER_H) {
			const int row = row_at(y - HEADER_H + sy);
			const int frame = clamp_val(model_.first_frame() + row, model_.first_frame(), model_.last_frame());
			scrub_to_frame(frame);
			return true;
		}

		if (x < FRAME_COL_W || y < HEADER_H)
			return true;

		const int vcol = col_at(x - FRAME_COL_W + sx);
		const int row = row_at(y - HEADER_H + sy);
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

		if (hit_drag_pad(x, y)) {
			dragging_cells_ = true;
			grab_vcol_ = vcol;
			grab_frame_ = frame;
			update_drop(ev->x, ev->y, ev->state);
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
			const int row = row_at(ev->y - HEADER_H + sy);
			hold_drag_to_frame_ = clamp_val(model_.first_frame() + row, model_.first_frame(), model_.last_frame());
			queue_draw();
			return true;
		}

		if (dragging_cells_) {
			update_drop(ev->x, ev->y, ev->state);
			return true;
		}

		if (dragging_select_) {
			const int vcol = clamp_val(
				col_at(ev->x - FRAME_COL_W + sx),
				0,
				static_cast<int>(visible_cols_.size()) - 1);
			const int row = row_at(ev->y - HEADER_H + sy);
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
			} else if (hit_drag_pad(ev->x, ev->y)) {
				win->set_cursor(Gdk::Cursor::create(get_display(), "grab"));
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
			const int to = hold_drag_to_frame_;
			const bool sequence = (ev->state & Gdk::SHIFT_MASK) != 0;
			if (has_selection() && to > get_block().frame1) {
				edit([&](XsheetBlock block) {
					if (!sequence)
						return model_.extend_exposure(block, to, insert_mode_);
					XsheetSequence options;
					options.start = model_.cell_at(block.columns.front(), block.frame0).drawing;
					block.frame1 = to;
					return model_.fill_sequence(block, options);
				});
				anchor_frame_ = std::min(anchor_frame_, cursor_frame_);
				cursor_frame_ = to;
				signal_selection_changed.emit();
			}
			queue_draw();
			return true;
		}

		if (dragging_cells_) {
			update_drop(ev->x, ev->y, ev->state);
			dragging_cells_ = false;
			const XsheetBlock block = get_block();
			const int vc0 = std::min(anchor_vcol_, cursor_vcol_);
			if (drop_vcol_ != vc0 || drop_frame_ != block.frame0) {
				std::vector<int> columns;
				for (int i = 0; i < int(block.columns.size()); ++i)
					columns.push_back(drop_vcol_ + i < int(visible_cols_.size()) ? visible_cols_[drop_vcol_ + i] : -1);
				if (model_.move_cells(block, columns, drop_frame_, drop_insert_, is_primary_accel(ev->state))) {
					anchor_vcol_ = drop_vcol_;
					cursor_vcol_ = drop_vcol_ + int(block.columns.size()) - 1;
					anchor_frame_ = drop_frame_;
					cursor_frame_ = drop_frame_ + block.frame1 - block.frame0;
					clamp_selection();
					update_adjustments();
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
		if (is_primary_accel(ev->state)) {
			const double delta = ev->direction == GDK_SCROLL_SMOOTH ? smooth_scroll_steps(ev->delta_y)
				: ev->direction == GDK_SCROLL_DOWN ? 1.0 : ev->direction == GDK_SCROLL_UP ? -1.0 : 0.0;
			zoom_scroll_ += delta; // a trackpad sends many small steps
			if (std::fabs(zoom_scroll_) >= 1.0) {
				set_size(zoom_ + (zoom_scroll_ < 0.0 ? 10 : -10), column_width_);
				zoom_scroll_ = 0.0;
			}
			return true;
		}
		const bool horiz = (ev->state & Gdk::SHIFT_MASK) != 0;
		if (ev->direction == GDK_SCROLL_SMOOTH) {
			hadj_->set_value(clamp_val(hadj_->get_value() + smooth_scroll_pixels(ev->delta_x, col_w_ * 0.5), hadj_->get_lower(), std::max(hadj_->get_lower(), hadj_->get_upper() - hadj_->get_page_size())));
			vadj_->set_value(clamp_val(vadj_->get_value() + smooth_scroll_pixels(ev->delta_y, row_h_ * 2.0), vadj_->get_lower(), std::max(vadj_->get_lower(), vadj_->get_upper() - vadj_->get_page_size())));
			return true;
		}

		auto adj = horiz ? hadj_ : vadj_;
		const double step = horiz ? col_w_ * 0.5 : row_h_ * 3.0;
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
		if (accel && (ev->keyval == GDK_KEY_b || ev->keyval == GDK_KEY_B)) {
			open_paste_special();
			return true;
		}
		const guint key = gdk_keyval_to_lower(ev->keyval);
		const bool alt = (ev->state & Gdk::MOD1_MASK) != 0;
		if (accel && has_selection()) {
			if (key == GDK_KEY_x) { cut_selection(); return true; }
			if (key == GDK_KEY_t) { ask_fill(); return true; }
			if (key == GDK_KEY_m) { ask_sequence(); return true; }
			if (key == GDK_KEY_d) { ask_rename(); return true; }
			if (key == GDK_KEY_bracketleft || key == GDK_KEY_bracketright) {
				edit([&](const XsheetBlock& block) { return model_.step_block(block, key == GDK_KEY_bracketright ? 1 : -1); });
				return true;
			}
			if (key == GDK_KEY_Delete || key == GDK_KEY_BackSpace) {
				edit([&](const XsheetBlock& block) { return model_.clear_and_pull(block); });
				return true;
			}
		}
		if (alt && shift && has_selection()) {
			if (key == GDK_KEY_r) { new_drawing(); return true; }
			if (key == GDK_KEY_d) { edit([&](const XsheetBlock& block) { return model_.duplicate_drawings(block, false); }); return true; }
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

		if (ev->keyval == GDK_KEY_F5) {
			ask_extend();
			return true;
		}
		if (shift && !accel && !alt && key == GDK_KEY_j && !is_text_column()) {
			edit([&](const XsheetBlock& block) { return model_.insert_blank(block); });
			return true;
		}
		if (ev->keyval == GDK_KEY_Insert) {
			insert_mode_ = !insert_mode_;
			signal_selection_changed.emit();
			return true;
		}
		if (shift && ev->keyval == GDK_KEY_Delete) {
			edit([&](const XsheetBlock& block) { return model_.fill(block, "-", XsheetFill()); });
			return true;
		}

		// Delete / BackSpace -> clear exposure key(s)
		if (ev->keyval == GDK_KEY_Delete || ev->keyval == GDK_KEY_BackSpace) {
			clear_selection();
			return true;
		}

		// As in Harmony, the next cells move.
		if (is_text_column()) {
			// They are typed here.
		} else if (ev->keyval == GDK_KEY_plus || ev->keyval == GDK_KEY_KP_Add || ev->keyval == GDK_KEY_equal) {
			change_exposure(1);
			return true;
		}
		else if (ev->keyval == GDK_KEY_minus || ev->keyval == GDK_KEY_KP_Subtract) {
			change_exposure(-1);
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
	std::vector<String> visible_ids_;

	int anchor_vcol_;
	int anchor_frame_;
	int cursor_vcol_;
	int cursor_frame_;

	bool dragging_select_;
	bool dragging_hold_;
	int hold_drag_to_frame_;

	bool insert_mode_ = false;
	int hold_ = 0;

	int zoom_ = 100; // percent
	double zoom_scroll_ = 0.0;
	int column_width_ = COL_W;
	int col_w_ = COL_W, row_h_ = ROW_H; // with the zoom
	std::vector<int> col_x_;              //!< left of each visible column, and the right of the last
	std::map<GUID, Cairo::RefPtr<Cairo::ImageSurface> > thumbs_;
	sigc::connection thumbs_conn_, selection_conn_;
	bool empty_x_ = synfigapp::Main::settings().get_value("xsheet.empty_x", false);
	bool feet_ = synfigapp::Main::settings().get_value("xsheet.feet", false);
	bool held_value_ = synfigapp::Main::settings().get_value("xsheet.held_value", false);
	int kinds_ = synfigapp::Main::settings().get_value("xsheet.kinds",
		1 << XsheetColumn::DRAWING | 1 << XsheetColumn::BITMAP | 1 << XsheetColumn::ANNOTATION
		| 1 << XsheetColumn::SOUND | 1 << XsheetColumn::FUNCTION); // Pérola: speech and the selected layer's functions too
	bool new_in_front_ = synfigapp::Main::settings().get_value("xsheet.new_in_front_of_selected", false);
	std::map<String, std::vector<float> > loudness_; // by file
	bool gestural_drag_ = synfigapp::Main::settings().get_value("xsheet.gestural_drag", true);
	bool dragging_cells_ = false;
	int grab_vcol_ = 0, grab_frame_ = 0;
	int drop_vcol_ = 0, drop_frame_ = 0;
	bool drop_insert_ = false;

	XsheetClipboard clipboard_;

	bool inline_editing_;
	int edit_vcol_;
	int edit_frame_;
	Gtk::Entry inline_entry_;
	CompletionColumns completion_cols_;
	Glib::RefPtr<Gtk::ListStore> completion_store_;
	Glib::RefPtr<Gtk::EntryCompletion> completion_;

	Gtk::Menu context_menu_;
	studio::PasteSpecialPopover paste_special_popover_;
	studio::CyclePopover cycle_popover_;

	void rebuild_visible_columns()
	{
		const std::vector<String> old_ids(std::move(visible_ids_));
		visible_ids_.clear();
		visible_cols_.clear();
		const std::set<String> hidden = model_.get_hidden();
		const auto& cols = model_.columns();
		// Text and sound stay at the left, also when the filter looks for a piece.
		for (int i = 0; i < int(cols.size()); ++i)
			if (!cols[i].layer && shows_kind(cols[i].kind) && !hidden.count(cols[i].id))
				visible_cols_.push_back(i);
		for (int i = 0; i < int(cols.size()); ++i)
			if (cols[i].layer && shows_kind(cols[i].kind) && !hidden.count(cols[i].id)
			 && (filter_.empty()
			  || to_lower_ascii(cols[i].name).find(filter_) != String::npos
			  || to_lower_ascii(cols[i].path).find(filter_) != String::npos))
				visible_cols_.push_back(i);

		// The selection stays on the same columns.
		for (int column : visible_cols_)
			visible_ids_.push_back(cols[column].id);
		auto find_again = [&](int vcol) {
			const auto found = vcol >= 0 && vcol < int(old_ids.size())
				? std::find(visible_ids_.begin(), visible_ids_.end(), old_ids[vcol]) : visible_ids_.end();
			return found == visible_ids_.end() ? -1 : int(found - visible_ids_.begin());
		};
		const int anchor = find_again(anchor_vcol_), cursor = find_again(cursor_vcol_);
		if (anchor >= 0 && cursor >= 0) {
			anchor_vcol_ = anchor;
			cursor_vcol_ = cursor;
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
		layout_columns();
		const int content_w = std::max(w, content_width());
		const int content_h = std::max(h, content_height());

		hadj_->configure(
			clamp_val(hadj_->get_value(), 0.0, static_cast<double>(std::max(0, content_w - w))),
			0.0, content_w, col_w_ * 0.5, w, w);
		vadj_->configure(
			clamp_val(vadj_->get_value(), 0.0, static_cast<double>(std::max(0, content_h - h))),
			0.0, content_h, row_h_ * 2.0, h, h);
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
		const int x0 = col_x(vcol);
		const int x1 = col_x(vcol + 1);
		const int y0 = row_y(frame - model_.first_frame());
		const int y1 = y0 + row_height(frame - model_.first_frame());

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
		const double hx = FRAME_COL_W + col_x(vc1 + 1) - sx - HANDLE_SIZE;
		const double hy = HEADER_H + row_y(f1 - model_.first_frame() + 1) - sy - HANDLE_SIZE;
		return x >= hx - 3 && x <= hx + HANDLE_SIZE + 4 && y >= hy - 3 && y <= hy + HANDLE_SIZE + 4;
	}

	bool hit_drag_pad(double x, double y) const
	{
		if (!gestural_drag_ || !has_selection())
			return false;
		int vc0, vc1, f0, f1;
		get_selection_bounds(vc0, vc1, f0, f1);
		const double left = FRAME_COL_W + col_x(vc0) - hadj_->get_value();
		const double top = HEADER_H - vadj_->get_value();
		return x >= std::max<double>(left, FRAME_COL_W) && x < left + PAD_W && y >= HEADER_H
			&& y >= top + row_y(f0 - model_.first_frame()) && y < top + row_y(f1 + 1 - model_.first_frame());
	}

	void update_drop(double x, double y, guint state)
	{
		int vc0, vc1, f0, f1;
		get_selection_bounds(vc0, vc1, f0, f1);
		const int vcol = col_at(x - FRAME_COL_W + hadj_->get_value());
		const int frame = model_.first_frame() + row_at(y - HEADER_H + vadj_->get_value());
		drop_vcol_ = clamp_val(vc0 + vcol - grab_vcol_, 0, int(visible_cols_.size()) - 1);
		drop_frame_ = clamp_val(f0 + frame - grab_frame_, model_.first_frame(), model_.last_frame());
		drop_insert_ = insert_mode_ != ((state & Gdk::SHIFT_MASK) != 0);
		queue_draw();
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
				anchor_vcol_ = cursor_vcol_ = edit_vcol_;
				anchor_frame_ = cursor_frame_ = edit_frame_;
				apply_drawing_to_selection(val);
			}
			// Advance cursor one row down like a spreadsheet / Harmony Xsheet!
			if (edit_frame_ < model_.last_frame()) {
				anchor_frame_ = cursor_frame_ = std::min(model_.last_frame(), edit_frame_ + std::max(1, hold_));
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
		// One Enter is enough, even with the suggestions open.
		if (ev->keyval == GDK_KEY_Return || ev->keyval == GDK_KEY_KP_Enter) {
			commit_inline_edit();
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

		}

		auto add = [](Gtk::Menu& menu, const char* text, const std::function<void()>& command) {
			auto* item = Gtk::manage(new Gtk::MenuItem(text));
			item->signal_activate().connect(command);
			menu.append(*item);
		};
		auto add_menu = [this](const char* text) -> Gtk::Menu& {
			auto* item = Gtk::manage(new Gtk::MenuItem(text));
			auto* menu = Gtk::manage(new Gtk::Menu());
			item->set_submenu(*menu);
			context_menu_.append(*item);
			return *menu;
		};
		// The command of the model runs on the cells selected when the item is clicked.
		auto add_edit = [&](Gtk::Menu& menu, const char* text, const std::function<bool(const XsheetBlock&)>& command) {
			add(menu, text, [this, command]() { edit(command); });
		};
		{
			Gtk::Menu& menu = add_menu(_("Exposure"));
			add(menu, _("Increase Exposure (+)"), [this]() { change_exposure(1); });
			add(menu, _("Decrease Exposure (-)"), [this]() { change_exposure(-1); });
			for (int i = 1; i <= 3; ++i)
				add_edit(menu, strprintf(_("Set Exposure to %d"), i).c_str(), [this, i](const XsheetBlock& block) { return model_.set_exposure(block, i); });
			add(menu, _("Set Exposure..."), [this]() { ask_exposure(); });
			add(menu, _("Extend Exposure... (F5)"), [this]() { ask_extend(); });
			add(menu, _("Extend Hold to Playhead"), [this]() { extend_selection_hold_to_playhead(); });
			menu.append(*Gtk::manage(new Gtk::SeparatorMenuItem()));
			add_edit(menu, _("Insert Blank Cells (Shift+J)"), [this](const XsheetBlock& block) { return model_.insert_blank(block); });
			add_edit(menu, _("Clear Exposure"), [this](const XsheetBlock& block) { return model_.clear_exposures(block); });
			add_edit(menu, _("Clear Exposure and Pull (Ctrl+Delete)"), [this](const XsheetBlock& block) { return model_.clear_and_pull(block); });
			add(menu, _("Clear Exposure Key"), [this]() { clear_selection(); });
			menu.append(*Gtk::manage(new Gtk::SeparatorMenuItem()));
			add_edit(menu, _("Add Key Exposure"), [this](const XsheetBlock& block) { return model_.add_keys(block); });
			add_edit(menu, _("Remove Key Exposure"), [this](const XsheetBlock& block) { return model_.remove_keys(block); });
		}
		{
			Gtk::Menu& menu = add_menu(_("Fill"));
			add(menu, _("Fill Selection... (Ctrl+T)"), [this]() { ask_fill(); });
			add(menu, _("Sequence Fill... (Ctrl+M)"), [this]() { ask_sequence(); });
			add(menu, _("Fill Cells Randomly..."), [this]() { ask_random(); });
			add_edit(menu, _("Fill Empty Cells"), [this](const XsheetBlock& block) { return model_.fill_empty(block); });
		}
		{
			Gtk::Menu& menu = add_menu(_("Drawings"));
			add(menu, _("New Drawing (Alt+Shift+R)"), [this]() { new_drawing(); });
			add_edit(menu, _("Duplicate Drawings (Alt+Shift+D)"), [this](const XsheetBlock& block) { return model_.duplicate_drawings(block, false); });
			add_edit(menu, _("Duplicate Drawings and Add Keyframe"), [this](const XsheetBlock& block) { return model_.duplicate_drawings(block, true); });
			add(menu, _("Rename Drawing... (Ctrl+D)"), [this]() { ask_rename(); });
			add(menu, _("Rename Drawings with Prefix..."), [this]() { ask_prefix(); });
			add(menu, _("Rename Drawings by Frame"), [this]() { rename_by_frame(); });
			add_edit(menu, _("Delete Drawings"), [this](const XsheetBlock& block) { return model_.delete_drawings(block); });
		}
		{
			Gtk::Menu& menu = add_menu(_("Options"));
			auto add_option = [&menu](const char* text, bool value, const std::function<void(bool)>& set) {
				auto* item = Gtk::manage(new Gtk::CheckMenuItem(text));
				item->set_active(value);
				item->signal_toggled().connect([item, set]() { set(item->get_active()); });
				menu.append(*item);
			};
			add_option(_("Insert Mode (Insert)"), insert_mode_, [this](bool x) {
				insert_mode_ = x;
				signal_selection_changed.emit();
			});
			add_option(_("Drag Cells"), gestural_drag_, [this](bool x) {
				gestural_drag_ = x;
				synfigapp::Main::settings().set_value("xsheet.gestural_drag", x);
				queue_draw();
			});
			add_option(_("New Drawings Fill the Blank Cells Before Them"), XsheetModel::extend_previous_drawing, [](bool x) {
				XsheetModel::extend_previous_drawing = x;
				synfigapp::Main::settings().set_value("xsheet.extend_previous_drawing", x);
			});
		}

		context_menu_.append(*Gtk::manage(new Gtk::SeparatorMenuItem()));

		{
			add(context_menu_, _("Cut"), [this]() { cut_selection(); });

			auto* copy_item = Gtk::manage(new Gtk::MenuItem(_("Copy")));
			copy_item->signal_activate().connect([this]() { copy_selection(); });
			context_menu_.append(*copy_item);

			auto* paste_item = Gtk::manage(new Gtk::MenuItem(_("Paste")));
			paste_item->signal_activate().connect([this]() { paste_at_selection(); });
			context_menu_.append(*paste_item);

			add(context_menu_, _("Paste Special... (Ctrl+B)"), [this]() { open_paste_special(); });
			add(context_menu_, _("Create Cycle..."), [this]() { open_create_cycle(); });
			add(context_menu_, _("Paste Cycle..."), [this]() { open_paste_cycle(); });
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
		Gtk::Box(Gtk::ORIENTATION_VERTICAL, 0),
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

		btn_extend_.set_label("+");
		btn_extend_.set_tooltip_text(_("Increase Exposure (+)"));
		btn_extend_.signal_clicked().connect([this]() { grid_widget_.change_exposure(1); });
		btn_reduce_.set_label("\u2212");
		btn_reduce_.set_tooltip_text(_("Decrease Exposure (-)"));
		btn_reduce_.signal_clicked().connect([this]() { grid_widget_.change_exposure(-1); });

		hold_combo_.set_tooltip_text(_("Frames of each drawing that you type"));
		hold_combo_.append(_("Hold: auto"));
		for (int i = 1; i <= 6; ++i)
			hold_combo_.append(strprintf(_("Hold: %d"), i));
		hold_combo_.set_active(0);
		hold_combo_.signal_changed().connect([this]() { grid_widget_.set_hold(std::max(0, hold_combo_.get_active_row_number())); });

		btn_insert_.set_label(_("Insert"));
		btn_insert_.set_tooltip_text(_("Typed, pasted and filled cells push the next ones, and deleted cells pull them (Insert key)"));
		btn_insert_.signal_toggled().connect([this]() { grid_widget_.set_insert_mode(btn_insert_.get_active()); });
		grid_widget_.signal_selection_changed.connect([this]() { btn_insert_.set_active(grid_widget_.get_insert_mode()); });

		btn_clear_.set_label(_("Clear"));
		btn_clear_.set_tooltip_text(_("Clear selected exposure key(s) (Delete)"));
		btn_clear_.signal_clicked().connect([this]() { grid_widget_.clear_selection(); });

		btn_copy_.set_label(_("Copy"));
		btn_copy_.set_tooltip_text(_("Copy selected block (Ctrl+C)"));
		btn_copy_.signal_clicked().connect([this]() { grid_widget_.copy_selection(); });

		btn_paste_.set_label(_("Paste"));
		btn_paste_.set_tooltip_text(_("Paste block at selection (Ctrl+V)"));
		btn_paste_.signal_clicked().connect([this]() { grid_widget_.paste_at_selection(); });

		btn_columns_.set_label(_("Columns"));
		btn_columns_.set_tooltip_text(_("Commands for the selected columns, also with a right click on their names"));
		btn_columns_.signal_clicked().connect([this]() { grid_widget_.show_column_menu(0, gtk_get_current_event_time()); });

		toolbar_.pack_start(filter_entry_, Gtk::PACK_SHRINK);
		toolbar_.pack_start(btn_columns_, Gtk::PACK_SHRINK);
		toolbar_.pack_start(drawing_combo_, Gtk::PACK_SHRINK);
		toolbar_.pack_start(btn_reduce_, Gtk::PACK_SHRINK);
		toolbar_.pack_start(btn_extend_, Gtk::PACK_SHRINK);
		toolbar_.pack_start(hold_combo_, Gtk::PACK_SHRINK);
		toolbar_.pack_start(btn_insert_, Gtk::PACK_SHRINK);
		toolbar_.pack_start(btn_clear_, Gtk::PACK_SHRINK);
		toolbar_.pack_start(btn_copy_, Gtk::PACK_SHRINK);
		toolbar_.pack_start(btn_paste_, Gtk::PACK_SHRINK);
		pack_start(toolbar_, Gtk::PACK_SHRINK);

		// Pérola: a title with the hold, clear and new column; the rest of the
		// classic toolbar is on the right-click menus of the cells and the columns
		if (!App::enable_mainwin_toolbar) {
			toolbar_.set_no_show_all(true);
			toolbar_.remove(filter_entry_);
			head_.get_style_context()->add_class("lb-xsheet-cabeca");
			head_.set_size_request(-1, 60);
			auto title = Gtk::manage(new Gtk::Label(_("Xsheet")));
			title->get_style_context()->add_class("lb-xsheet-titulo");
			title->set_halign(Gtk::ALIGN_START);
			head_.pack_start(*title, true, true, 0);
			auto group = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 3));
			group->get_style_context()->add_class("lb-grupo");
			hold_button_.get_style_context()->add_class("lb");
			hold_button_.get_style_context()->add_class("primeiro");
			hold_button_.set_tooltip_text(_("Frames of each drawing that you type"));
			hold_button_.set_menu(hold_menu_);
			for (int i = 0; i <= 6; ++i) {
				auto item = Gtk::manage(new Gtk::MenuItem(i == 0 ? _("Hold: auto") : strprintf(_("Hold: %d"), i)));
				item->signal_activate().connect([this, i]() { hold_combo_.set_active(i); });
				hold_menu_.append(*item);
			}
			hold_menu_.show_all();
			hold_combo_.signal_changed().connect([this]() { sync_hold_label(); });
			sync_hold_label();
			auto clear = Gtk::manage(new Gtk::Button(_("Clear")));
			clear->get_style_context()->add_class("lb");
			clear->get_style_context()->add_class("ultimo");
			clear->set_tooltip_text(_("Clear selected exposure key(s) (Delete)"));
			clear->signal_clicked().connect([this]() { grid_widget_.clear_selection(); });
			group->pack_start(hold_button_, false, false, 0);
			group->pack_start(*clear, false, false, 0);
			auto add = Gtk::manage(new Gtk::Button(_("New Column")));
			add->get_style_context()->add_class("lb");
			add->get_style_context()->add_class("pilula");
			add->set_tooltip_text(_("Add a column of drawings"));
			add->signal_clicked().connect([this]() { grid_widget_.ask_add_column(false); });
			for (Gtk::Widget* widget : std::vector<Gtk::Widget*>{ group, add })
				widget->set_valign(Gtk::ALIGN_CENTER);
			head_.pack_end(*add, false, false, 0);
			head_.pack_end(*group, false, false, 0);
			pack_start(head_, Gtk::PACK_SHRINK);
			// the filter shows on request, from the columns' menu
			filter_row_.set_no_show_all(true);
			filter_row_.pack_start(filter_entry_, true, true, 0);
			filter_entry_.show();
			filter_entry_.signal_stop_search().connect([this]() { filter_entry_.set_text(""); filter_row_.hide(); });
			pack_start(filter_row_, Gtk::PACK_SHRINK);
			grid_widget_.signal_filter_request.connect([this]() { filter_row_.show(); filter_entry_.grab_focus(); });
		}

		// Grid + Overlay for inline entry + Scrollbars
		overlay_.add(grid_widget_);
		overlay_.add_overlay(grid_widget_.inline_entry());
		overlay_.set_hexpand(true);
		overlay_.set_vexpand(true);

		scroll_grid_.attach(overlay_, 0, 0, 1, 1);
		scroll_grid_.attach(vscroll_, 1, 0, 1, 1);
		scroll_grid_.attach(hscroll_, 0, 1, 1, 1);
		if (!App::enable_mainwin_toolbar)
			for (Gtk::Scrollbar* bar : { &hscroll_, &vscroll_ }) { bar->set_no_show_all(true); bar->hide(); }
		scroll_grid_.set_hexpand(true);
		scroll_grid_.set_vexpand(true);
		pack_start(scroll_grid_, Gtk::PACK_EXPAND_WIDGET);

		grid_widget_.signal_selection_changed.connect(sigc::mem_fun(*this, &XsheetPanelWidget::sync_drawing_combo));

		grid_widget_.signal_clear_filter.connect([this]() { filter_entry_.set_text(""); });

		model_.set_extra_columns(true);
		model_.refresh();
		grid_widget_.signal_kinds_changed.connect(sigc::mem_fun(*this, &XsheetPanelWidget::update_functions));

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
	Gtk::Box head_ { Gtk::ORIENTATION_HORIZONTAL, 6 };
	Gtk::Box filter_row_ { Gtk::ORIENTATION_HORIZONTAL, 0 };
	Gtk::MenuButton hold_button_;
	Gtk::Menu hold_menu_;
	Gtk::SearchEntry filter_entry_;
	Gtk::ComboBoxText drawing_combo_;
	Gtk::Button btn_columns_;
	Gtk::Button btn_extend_;
	Gtk::Button btn_reduce_;
	Gtk::ComboBoxText hold_combo_;
	Gtk::ToggleButton btn_insert_;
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
	std::vector<Layer::Handle> function_layers_;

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

		connections_.push_back(canvas_view_->signal_layer_selection_changed().connect(sigc::mem_fun(*this, &XsheetPanelWidget::update_functions)));

		auto queue_full = [this]() { schedule_refresh(true); };
		auto queue_redraw = [this]() { schedule_refresh(false); };

		connections_.push_back(ci->signal_layer_inserted().connect(sigc::hide(sigc::hide(queue_full))));
		connections_.push_back(ci->signal_layer_removed().connect(sigc::hide(queue_full)));
		connections_.push_back(ci->signal_layer_moved().connect(sigc::hide(sigc::hide(sigc::hide(queue_full)))));
		connections_.push_back(ci->signal_layer_new_description().connect(sigc::hide(sigc::hide(queue_full))));
		connections_.push_back(ci->signal_rend_desc_changed().connect(queue_full));
		connections_.push_back(ci->signal_layer_param_changed().connect([this](Layer::Handle, String param) {
			// The colors are in the graph.
			schedule_refresh(param == "graph_xml" || grid_widget_.shows_kind(XsheetColumn::FUNCTION));
		}));
		connections_.push_back(ci->signal_value_node_replaced().connect(sigc::hide(sigc::hide(queue_redraw))));
		if (auto canvas = ci->get_canvas()) {
			connections_.push_back(canvas->signal_changed().connect(queue_redraw));
			connections_.push_back(canvas->signal_meta_data_changed().connect([this](String key) {
				if (key.compare(0, 14, "lullaby_xsheet") == 0)
					schedule_refresh(true);
			}));
		}
	}

	void sync_hold_label()
	{
		const int hold = std::max(0, hold_combo_.get_active_row_number());
		hold_button_.set_label(hold == 0 ? _("Hold auto") : strprintf(_("Hold %d"), hold));
	}

	void update_functions()
	{
		std::vector<Layer::Handle> layers;
		if (grid_widget_.shows_kind(XsheetColumn::FUNCTION))
			for (const Layer::Handle& layer : canvas_view_->get_selection_manager()->get_selected_layers())
				layers.push_back(layer);
		if (layers == function_layers_)
			return;
		function_layers_ = layers;
		model_.set_function_layers(layers);
		schedule_refresh(true);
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
	XsheetModel::extend_previous_drawing = synfigapp::Main::settings().get_value("xsheet.extend_previous_drawing", false);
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
