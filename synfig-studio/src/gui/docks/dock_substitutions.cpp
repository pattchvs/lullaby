/* === L U L L A B Y ======================================================= */
/*!	\file dock_substitutions.cpp
**	\brief Panel with the drawings of the selected piece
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

#include <gui/docks/dock_substitutions.h>

#include <algorithm>
#include <map>
#include <memory>
#include <set>

#include <gdk/gdkkeysyms.h>
#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/checkbutton.h>
#include <gtkmm/comboboxtext.h>
#include <gtkmm/dialog.h>
#include <gtkmm/drawingarea.h>
#include <gtkmm/entry.h>
#include <gtkmm/popover.h>
#include <gtkmm/scale.h>
#include <gtkmm/scrolledwindow.h>

#include <gui/canvasview.h>
#include <gui/layerthumbnail.h>
#include <gui/localization.h>

#include <synfig/context.h>
#include <synfig/layers/layer_switch.h>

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

const char* const kCreateKey = "substitutions.create_key";
const int kThumbW = 96, kThumbH = 72;
const int kTileW = kThumbW + 10, kTileH = kThumbH + 26;
const size_t kMaxThumbs = 200; // 4 bytes a pixel, so less than 6 MB

//! Columns of the selected layers. A Peg or a group gives the pieces inside it.
std::vector<int> selected_columns(const XsheetModel& model, CanvasView& canvas_view)
{
	std::vector<int> columns;
	for (const Layer::Handle& layer : canvas_view.get_selection_manager()->get_selected_layers()) {
		const int column = model.find_column(layer);
		for (int i : column >= 0 ? std::vector<int>(1, column) : model.find_columns_inside(layer))
			if (std::find(columns.begin(), columns.end(), i) == columns.end())
				columns.push_back(i);
	}
	return columns;
}

class SubstitutionsPanel : public Gtk::Box
{
	struct Thumb {
		Cairo::RefPtr<Cairo::ImageSurface> image;
		bool dirty;
	};

	etl::loose_handle<CanvasView> canvas_view_;
	XsheetModel model_;
	Layer::Handle piece_;          //!< its drawings are in the panel
	std::vector<Layer::Handle> pieces_;
	std::vector<String> names_;
	String current_;
	std::map<String, Thumb> thumbs_; //!< of the drawings of piece_

	Gtk::ComboBoxText piece_combo_;
	Gtk::Box swap_row_, button_row_;
	Gtk::Button prev_button_, next_button_, new_button_, duplicate_button_, rename_button_;
	Gtk::Scale scale_;
	Gtk::Entry name_entry_;
	Gtk::ScrolledWindow scroll_;
	Gtk::DrawingArea area_;
	Gtk::CheckButton key_check_;
	Gtk::Popover rename_popover_;
	Gtk::Entry rename_entry_;

	bool updating_;
	bool rescan_;
	bool show_current_; //!< scroll to it
	std::unique_ptr<Action::PassiveGrouper> drag_; //!< one undo for the whole drag of the slider
	sigc::connection conn_refresh_, conn_thumbs_;
	std::vector<sigc::connection> connections_;

	int column() const { return piece_ ? model_.find_column(piece_) : -1; }
	int frame() const { return model_.frame_of_time(canvas_view_->canvas_interface()->get_time()); }
	int tiles_in_row() const { return std::max(1, area_.get_allocated_width()/kTileW); }

	void queue_refresh(bool rescan)
	{
		rescan_ = rescan_ || rescan;
		if (!get_mapped() || conn_refresh_.connected())
			return;
		// The selection is cleared before it is set, so wait for the end.
		conn_refresh_ = Glib::signal_idle().connect([this]() { refresh(); return false; });
	}

	void refresh()
	{
		updating_ = true;
		if (rescan_) {
			rescan_ = false;
			model_.refresh();
			std::vector<Layer::Handle> pieces;
			piece_combo_.remove_all();
			for (int i : selected_columns(model_, *canvas_view_)) {
				pieces.push_back(model_.columns()[i].layer);
				piece_combo_.append(model_.columns()[i].name);
			}
			// Keep the drawings in view while nothing else has been chosen.
			if (pieces.empty() && column() >= 0) {
				pieces.push_back(piece_);
				piece_combo_.append(model_.columns()[column()].name);
			}
			auto found = std::find(pieces.begin(), pieces.end(), piece_);
			if (found == pieces.end())
				found = pieces.begin();
			pieces_ = pieces;
			set_piece(pieces.empty() ? Layer::Handle() : *found);
			piece_combo_.set_active(pieces.empty() ? -1 : int(found - pieces.begin()));
			piece_combo_.set_sensitive(pieces.size() > 1);
			names_ = model_.sorted_drawings(column());
			resize_area();
			queue_thumbs();
		}
		const int col = column();
		const String current = col >= 0 ? model_.cell_at(col, frame()).drawing : String();
		const auto it = std::find(names_.begin(), names_.end(), current);
		bool shown = it == names_.end();
		if (current != current_ || show_current_) {
			area_.queue_draw();
			if (it != names_.end()) {
				const double y = double(int(it - names_.begin())/tiles_in_row()*kTileH);
				scroll_.get_vadjustment()->clamp_page(y, y + kTileH);
				shown = scroll_.get_vadjustment()->get_upper() >= y + kTileH;
			}
		}
		current_ = current;
		show_current_ = show_current_ && !shown; // the area may still have the old size
		scale_.set_range(1.0, std::max(2.0, double(names_.size())));
		scale_.set_value(it == names_.end() ? 1.0 : double(it - names_.begin() + 1));
		if (!name_entry_.has_focus())
			name_entry_.set_text(current_);
		const bool is_switch = col >= 0 && !model_.columns()[col].is_raster_anim;
		swap_row_.set_sensitive(!names_.empty());
		new_button_.set_sensitive(is_switch);
		duplicate_button_.set_sensitive(is_switch && it != names_.end());
		rename_button_.set_sensitive(is_switch && it != names_.end());
		updating_ = false;
	}

	void set_piece(const Layer::Handle& piece)
	{
		if (piece != piece_) {
			thumbs_.clear();
			show_current_ = true;
		}
		piece_ = piece;
		area_.queue_draw();
	}

	void resize_area()
	{
		const int rows = (int(names_.size()) + tiles_in_row() - 1)/tiles_in_row();
		area_.set_size_request(kTileW, std::max(1, rows)*kTileH);
	}

	void swap(const String& name)
	{
		if (column() < 0 || name.empty())
			return;
		model_.swap_drawing(column(), frame(), name, key_check_.get_active());
		queue_refresh(false);
	}

	void step(int step)
	{
		if (column() < 0)
			return;
		model_.step_drawing(column(), frame(), step, key_check_.get_active());
		queue_refresh(false);
	}

	Cairo::RefPtr<Cairo::ImageSurface> render(const String& name)
	{
		return render_drawing_thumbnail(piece_, name, canvas_view_->canvas_interface()->get_time(), kThumbW, kThumbH);
	}

	void queue_thumbs()
	{
		if (get_mapped() && !conn_thumbs_.connected())
			conn_thumbs_ = Glib::signal_timeout().connect([this]() { return draw_next_thumb(); }, 20, Glib::PRIORITY_LOW);
	}

	//! One at a time, and only those in view.
	bool draw_next_thumb()
	{
		if (!get_mapped() || canvas_view_->is_playing() || drag_)
			return false;
		const int top = int(scroll_.get_vadjustment()->get_value());
		const int bottom = top + scroll_.get_allocated_height();
		for (size_t i = 0; i < names_.size(); ++i) {
			const int y = int(i)/tiles_in_row()*kTileH;
			const auto found = thumbs_.find(names_[i]);
			if (y + kTileH < top || y > bottom || (found != thumbs_.end() && !found->second.dirty))
				continue;
			if (found == thumbs_.end() && thumbs_.size() >= kMaxThumbs)
				thumbs_.clear();
			thumbs_[names_[i]] = { render(names_[i]), false };
			area_.queue_draw();
			return true;
		}
		return false;
	}

	//! A layer changed: draw again the drawing that holds it.
	void on_layer_changed(const Layer::Handle& layer, const String& param)
	{
		queue_refresh(false);
		if (!piece_)
			return;
		if (layer == piece_) {
			if (param == "layer_name" || param == "drawing")
				return;
			for (auto& thumb : thumbs_)
				thumb.second.dirty = true;
			queue_thumbs();
			return;
		}
		for (Layer::Handle l = layer, parent; l; l = parent) {
			parent = Layer::Handle(l->get_parent_paste_canvas_layer());
			if (parent != piece_)
				continue;
			const auto found = thumbs_.find(l->get_description());
			if (found != thumbs_.end())
				found->second.dirty = true;
			queue_thumbs();
			return;
		}
	}

	bool on_area_draw(const Cairo::RefPtr<Cairo::Context>& cr)
	{
		double x0, y0, x1, y1;
		cr->get_clip_extents(x0, y0, x1, y1);
		Glib::RefPtr<Pango::Layout> layout = area_.create_pango_layout("");
		layout->set_width((kTileW - 8)*Pango::SCALE);
		layout->set_ellipsize(Pango::ELLIPSIZE_MIDDLE);
		layout->set_alignment(Pango::ALIGN_CENTER);
		const Gdk::RGBA text = area_.get_style_context()->get_color(area_.get_state_flags());
		if (names_.empty()) {
			layout->set_width(std::max(1, area_.get_allocated_width() - 16)*Pango::SCALE);
			layout->set_ellipsize(Pango::ELLIPSIZE_NONE);
			layout->set_wrap(Pango::WRAP_WORD);
			layout->set_text(_("Select a piece with drawings"));
			cr->set_source_rgba(text.get_red(), text.get_green(), text.get_blue(), 0.7);
			cr->move_to(8.0, 12.0);
			layout->show_in_cairo_context(cr);
			return true;
		}
		for (size_t i = 0; i < names_.size(); ++i) {
			const double x = int(i)%tiles_in_row()*kTileW, y = int(i)/tiles_in_row()*kTileH;
			if (y + kTileH < y0 || y > y1)
				continue;
			// Light, so that dark lines show.
			cr->set_source_rgb(1.0, 0.97, 0.93);
			cr->rectangle(x + 5.0, y + 5.0, kThumbW, kThumbH);
			cr->fill();
			const auto thumb = thumbs_.find(names_[i]);
			if (thumb != thumbs_.end() && thumb->second.image) {
				cr->set_source(thumb->second.image, x + 5.0, y + 5.0);
				cr->paint();
			}
			if (names_[i] == current_) {
				cr->set_source_rgb(0.90, 0.59, 0.77);
				cr->set_line_width(3.0);
				cr->rectangle(x + 3.5, y + 3.5, kThumbW + 3.0, kThumbH + 3.0);
				cr->stroke();
			}
			cr->set_source_rgba(text.get_red(), text.get_green(), text.get_blue(), text.get_alpha());
			layout->set_text(names_[i]);
			cr->move_to(x + 4.0, y + kThumbH + 8.0);
			layout->show_in_cairo_context(cr);
		}
		return true;
	}

	int tile_at(double x, double y) const
	{
		const int col = int(x)/kTileW;
		const int i = int(y)/kTileH*tiles_in_row() + col;
		return x < 0.0 || y < 0.0 || col >= tiles_in_row() || i >= int(names_.size()) ? -1 : i;
	}

	void end_drag()
	{
		if (!drag_)
			return;
		drag_.reset();
		queue_refresh(false);
		queue_thumbs();
	}

	void show_error(const char* text) { canvas_view_->get_ui_interface()->warning(text); }

	void rename()
	{
		const String name = rename_entry_.get_text();
		rename_popover_.popdown();
		if (name != current_ && !model_.rename_drawing(column(), current_, name))
			show_error(_("This name is empty or in use."));
		queue_refresh(true);
	}

public:
	explicit SubstitutionsPanel(const etl::loose_handle<CanvasView>& canvas_view):
		Gtk::Box(Gtk::ORIENTATION_VERTICAL, 4),
		canvas_view_(canvas_view),
		model_(canvas_view->canvas_interface()),
		swap_row_(Gtk::ORIENTATION_HORIZONTAL, 2),
		button_row_(Gtk::ORIENTATION_HORIZONTAL, 2),
		new_button_(_("New")),
		duplicate_button_(_("Duplicate")),
		rename_button_(_("Rename")),
		scale_(Gtk::ORIENTATION_HORIZONTAL),
		updating_(false),
		rescan_(true),
		show_current_(true)
	{
		// gtkmm 3.24's Popover(relative_to) leaves the C++ side without its own reference, so it
		// dangles once the widget leaves the window: relate it after construction instead
		rename_popover_.set_relative_to(rename_button_);
		set_border_width(4);
		piece_combo_.set_tooltip_text(_("Pieces in the selection"));
		piece_combo_.signal_changed().connect([this]() {
			const int i = piece_combo_.get_active_row_number();
			if (updating_ || i < 0 || i >= int(pieces_.size()))
				return;
			set_piece(pieces_[i]);
			queue_refresh(true);
		});

		prev_button_.set_image_from_icon_name("go-previous", Gtk::ICON_SIZE_MENU);
		next_button_.set_image_from_icon_name("go-next", Gtk::ICON_SIZE_MENU);
		prev_button_.set_tooltip_text(_("Previous Drawing"));
		next_button_.set_tooltip_text(_("Next Drawing"));
		prev_button_.signal_clicked().connect([this]() { step(-1); });
		next_button_.signal_clicked().connect([this]() { step(1); });
		name_entry_.set_width_chars(8);
		name_entry_.set_tooltip_text(_("Type the name of a drawing and press Enter"));
		name_entry_.signal_activate().connect([this]() {
			const String name = name_entry_.get_text();
			if (std::find(names_.begin(), names_.end(), name) != names_.end())
				swap(name);
			else
				show_error(_("This piece has no drawing with this name."));
			area_.grab_focus();
		});
		scale_.set_digits(0);
		scale_.set_increments(1.0, 1.0);
		scale_.set_draw_value(false);
		scale_.set_tooltip_text(_("Drag to go through the drawings"));
		scale_.signal_button_press_event().connect([this](GdkEventButton*) {
			if (!drag_)
				drag_.reset(new Action::PassiveGrouper(canvas_view_->get_instance().get(), _("Swap Drawing")));
			return false;
		}, false);
		scale_.signal_button_release_event().connect([this](GdkEventButton*) { end_drag(); return false; });
		scale_.signal_grab_broken_event().connect([this](GdkEventGrabBroken*) { end_drag(); return false; });
		scale_.signal_value_changed().connect([this]() {
			const int i = int(scale_.get_value() + 0.5) - 1;
			if (!updating_ && i >= 0 && i < int(names_.size()) && names_[i] != current_)
				swap(names_[i]);
		});
		swap_row_.pack_start(prev_button_, false, false);
		swap_row_.pack_start(next_button_, false, false);
		swap_row_.pack_start(scale_, true, true);
		swap_row_.pack_start(name_entry_, false, false);

		area_.set_can_focus();
		area_.add_events(Gdk::BUTTON_PRESS_MASK);
		area_.set_has_tooltip();
		area_.signal_draw().connect(sigc::mem_fun(*this, &SubstitutionsPanel::on_area_draw));
		area_.signal_size_allocate().connect([this](Gtk::Allocation&) {
			resize_area();
			queue_thumbs();
			if (show_current_)
				queue_refresh(false);
		});
		area_.signal_query_tooltip().connect([this](int x, int y, bool, const Glib::RefPtr<Gtk::Tooltip>& tooltip) {
			const int i = tile_at(x, y);
			if (i >= 0)
				tooltip->set_text(names_[i]);
			return i >= 0;
		});
		area_.signal_button_press_event().connect([this](GdkEventButton* event) {
			const int i = tile_at(event->x, event->y);
			if (event->type != GDK_BUTTON_PRESS || event->button != 1)
				return false;
			area_.grab_focus();
			if (i >= 0)
				swap(names_[i]);
			return true;
		});
		scroll_.set_policy(Gtk::POLICY_NEVER, Gtk::POLICY_AUTOMATIC);
		scroll_.get_vadjustment()->signal_value_changed().connect([this]() { queue_thumbs(); });
		scroll_.add(area_);

		new_button_.set_tooltip_text(_("Add an empty drawing and show it from this frame on"));
		duplicate_button_.set_tooltip_text(_("Copy this drawing and show the copy from this frame on"));
		rename_button_.set_tooltip_text(_("Rename this drawing in all frames"));
		new_button_.signal_clicked().connect([this]() { model_.add_drawing(column(), frame()); queue_refresh(true); });
		duplicate_button_.signal_clicked().connect([this]() { model_.duplicate_drawing(column(), frame()); queue_refresh(true); });
		rename_entry_.signal_activate().connect(sigc::mem_fun(*this, &SubstitutionsPanel::rename));
		rename_entry_.show();
		rename_popover_.add(rename_entry_);
		rename_button_.signal_clicked().connect([this]() {
			rename_entry_.set_text(current_);
			rename_popover_.popup();
			rename_entry_.grab_focus();
		});
		for (Gtk::Button* button : { &new_button_, &duplicate_button_, &rename_button_ })
			button_row_.pack_start(*button, true, true);

		key_check_.set_label(_("Create Key Exposure"));
		key_check_.set_tooltip_text(_("On: always start a new exposure in this frame.\nOff: a drawing equal to the one in the previous frame joins its exposure."));
		key_check_.set_active(Dock_Substitutions::get_create_key());
		key_check_.signal_toggled().connect([this]() {
			synfigapp::Main::settings().set_value(kCreateKey, key_check_.get_active());
		});

		pack_start(piece_combo_, false, false);
		pack_start(swap_row_, false, false);
		pack_start(scroll_, true, true);
		pack_start(button_row_, false, false);
		pack_start(key_check_, false, false);

		const etl::loose_handle<CanvasInterface> ci = canvas_view->canvas_interface();
		auto rescan = [this]() { queue_refresh(true); };
		connections_.push_back(canvas_view->signal_layer_selection_changed().connect(rescan));
		connections_.push_back(ci->signal_layer_inserted().connect(sigc::hide(sigc::hide(rescan))));
		connections_.push_back(ci->signal_layer_removed().connect(sigc::hide(rescan)));
		connections_.push_back(ci->signal_layer_new_description().connect(sigc::hide(sigc::hide(rescan))));
		connections_.push_back(ci->signal_rend_desc_changed().connect(rescan));
		connections_.push_back(ci->signal_time_changed().connect([this]() {
			if (!canvas_view_->is_playing())
				queue_refresh(false);
		}));
		connections_.push_back(ci->signal_layer_param_changed().connect(sigc::mem_fun(*this, &SubstitutionsPanel::on_layer_changed)));
		connections_.push_back(ci->signal_value_node_changed().connect(sigc::hide([this]() { queue_refresh(false); })));
		signal_map().connect([this]() {
			key_check_.set_active(Dock_Substitutions::get_create_key());
			for (auto& thumb : thumbs_)
				thumb.second.dirty = true;
			queue_refresh(true);
		});
		show_all_children();
	}

	const Layer::Handle& get_piece() const { return piece_; }

	~SubstitutionsPanel() override
	{
		drag_.reset();
		conn_refresh_.disconnect();
		conn_thumbs_.disconnect();
		for (sigc::connection& connection : connections_)
			connection.disconnect();
	}
};

} // anonymous namespace

Dock_Substitutions::Dock_Substitutions():
	Dock_CanvasSpecific("substitutions", _("Drawing Substitutions"), "layer_other_switch_icon")
{
	set_name("substitutions_panel");
	set_use_scrolled(false);
}

bool
Dock_Substitutions::get_create_key()
{
	return synfigapp::Main::settings().get_value(kCreateKey, true);
}

namespace {

//! Columns of the selected pieces. Warns when there is none.
std::vector<int> find_selected_columns(CanvasView& canvas_view, const XsheetModel& model)
{
	std::vector<int> columns;
	for (const Layer::Handle& layer : canvas_view.get_selection_manager()->get_selected_layers()) {
		// A Peg with one piece stands for it. A whole character does not.
		std::vector<int> inside = model.find_columns_inside(layer);
		const int column = model.find_column(layer);
		if (column >= 0 || inside.size() == 1)
			columns.push_back(column >= 0 ? column : inside.front());
	}
	// The panel keeps the last piece in view when nothing is selected.
	SubstitutionsPanel* panel = dynamic_cast<SubstitutionsPanel*>(canvas_view.get_ext_widget("substitutions"));
	if (columns.empty() && panel && panel->get_mapped() && model.find_column(panel->get_piece()) >= 0)
		columns.push_back(model.find_column(panel->get_piece()));
	std::sort(columns.begin(), columns.end());
	columns.erase(std::unique(columns.begin(), columns.end()), columns.end());
	if (columns.empty())
		canvas_view.get_ui_interface()->warning(_("Select a piece with drawings"));
	return model.skip_synced(columns);
}

} // anonymous namespace

void
Dock_Substitutions::new_drawing_selected(CanvasView& canvas_view, bool duplicate)
{
	XsheetModel model(canvas_view.canvas_interface());
	XsheetBlock block;
	block.frame0 = block.frame1 = model.frame_of_time(canvas_view.canvas_interface()->get_time());
	block.columns = find_selected_columns(canvas_view, model);
	Action::PassiveGrouper group(canvas_view.get_instance().get(), duplicate ? _("Duplicate Drawing") : _("New Drawing"));
	if (duplicate)
		model.duplicate_drawings(block, false);
	else
		for (int column : block.columns)
			model.add_drawing(column, block.frame0);
}

void
Dock_Substitutions::extend_exposure_selected(CanvasView& canvas_view)
{
	XsheetModel model(canvas_view.canvas_interface());
	const int frame = model.frame_of_time(canvas_view.canvas_interface()->get_time());
	const std::vector<int> columns = find_selected_columns(canvas_view, model);
	if (columns.empty())
		return;
	Action::PassiveGrouper group(canvas_view.get_instance().get(), _("Extend Exposure"));
	bool done = false;
	for (int column : columns) {
		if (!model.cell_at(column, frame).drawing.empty())
			continue; // already on screen here
		int from = frame - 1;
		while (from >= model.first_frame() && model.cell_at(column, from).drawing.empty())
			--from;
		if (from < model.first_frame())
			continue;
		XsheetBlock block;
		block.columns = {column};
		block.frame0 = block.frame1 = from;
		done = model.extend_exposure(block, frame, false) || done;
	}
	if (!done) {
		group.cancel();
		canvas_view.get_ui_interface()->warning(_("Put the playhead on an empty cell after a drawing to extend its exposure up to it."));
	}
}

void
Dock_Substitutions::rename_drawing_selected(CanvasView& canvas_view)
{
	XsheetModel model(canvas_view.canvas_interface());
	const int frame = model.frame_of_time(canvas_view.canvas_interface()->get_time());
	const std::vector<int> columns = find_selected_columns(canvas_view, model);
	if (columns.empty())
		return;
	const int column = columns.front();
	const String name = model.cell_at(column, frame).drawing;
	if (name.empty()) {
		canvas_view.get_ui_interface()->warning(_("There is no drawing at this frame."));
		return;
	}
	// Not modal-run: GTK 4 has no Dialog::run()
	Gtk::Dialog* dialog = new Gtk::Dialog(_("Rename Drawing"), true);
	if (Gtk::Window* top = dynamic_cast<Gtk::Window*>(canvas_view.get_toplevel()))
		dialog->set_transient_for(*top);
	Gtk::Entry* entry = Gtk::manage(new Gtk::Entry());
	entry->set_text(name);
	entry->set_activates_default(true);
	entry->set_margin_start(12);
	entry->set_margin_end(12);
	entry->set_margin_top(12);
	entry->set_margin_bottom(12);
	dialog->get_content_area()->pack_start(*entry, true, true, 0);
	dialog->add_button(_("_Cancel"), Gtk::RESPONSE_CANCEL);
	dialog->add_button(_("_Rename"), Gtk::RESPONSE_OK);
	dialog->set_default_response(Gtk::RESPONSE_OK);
	const etl::loose_handle<CanvasView> view(&canvas_view);
	const String column_id = model.columns()[column].id;
	dialog->signal_response().connect([dialog, entry, view, column_id, name](int response) {
		const String new_name = entry->get_text();
		dialog->hide();
		Glib::signal_idle().connect_once([dialog]() { delete dialog; });
		if (response != Gtk::RESPONSE_OK || new_name == name || !view)
			return;
		XsheetModel model(view->canvas_interface());
		int index = -1;
		for (int i = 0; i < model.column_count(); ++i)
			if (model.columns()[i].id == column_id)
				index = i;
		if (index < 0 || !model.rename_drawing(index, name, new_name))
			view->get_ui_interface()->warning(_("This name is empty or in use."));
	});
	dialog->show_all();
	entry->grab_focus();
}

void
Dock_Substitutions::seek_exposure(CanvasView& canvas_view, int step)
{
	XsheetModel model(canvas_view.canvas_interface());
	const int frame = model.frame_of_time(canvas_view.canvas_interface()->get_time());
	// With several pieces, the nearest change.
	int best = -1;
	const std::vector<int> columns = find_selected_columns(canvas_view, model);
	for (int column : columns) {
		const int found = model.find_exposure(column, frame, step);
		if (found >= 0 && (best < 0 || (step > 0 ? found < best : found > best)))
			best = found;
	}
	if (best >= 0)
		canvas_view.set_time(model.time_of_frame(best));
	else if (!columns.empty())
		canvas_view.get_ui_interface()->warning(step > 0 ? _("There is no exposure after this frame.") : _("There is no exposure before this frame."));
}

void
Dock_Substitutions::step_selected(CanvasView& canvas_view, int step)
{
	XsheetModel model(canvas_view.canvas_interface());
	const int frame = model.frame_of_time(canvas_view.canvas_interface()->get_time());
	const std::vector<int> columns = find_selected_columns(canvas_view, model);
	if (columns.empty())
		return;
	Action::PassiveGrouper group(canvas_view.get_instance().get(), _("Swap Drawing"));
	String text;
	for (int column : columns)
		text += (text.empty() ? "" : ", ") + model.columns()[column].name + ": " + model.step_drawing(column, frame, step, get_create_key());
	canvas_view.get_ui_interface()->task(text);
}

void
Dock_Substitutions::init_canvas_view_vfunc(etl::loose_handle<CanvasView> canvas_view)
{
	canvas_view->set_ext_widget(get_name(), new SubstitutionsPanel(canvas_view));
}

void
Dock_Substitutions::changed_canvas_view_vfunc(etl::loose_handle<CanvasView> canvas_view)
{
	if (!canvas_view)
		return;
	if (Gtk::Widget* panel = canvas_view->get_ext_widget(get_name())) {
		panel->show();
		add(*panel);
	}
}
