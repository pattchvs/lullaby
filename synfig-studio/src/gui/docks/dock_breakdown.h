/* === L U L L A B Y ======================================================= */
/*!	\file docks/dock_breakdown.h
**	\brief Breakdown Assistant live dock panel and toolbar (T8.3).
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

#ifndef __SYNFIG_STUDIO_DOCK_BREAKDOWN_H
#define __SYNFIG_STUDIO_DOCK_BREAKDOWN_H

#include <utility>
#include <vector>

#include <gtkmm/adjustment.h>
#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/checkbutton.h>
#include <gtkmm/comboboxtext.h>
#include <gtkmm/label.h>
#include <gtkmm/menubutton.h>
#include <gtkmm/popover.h>
#include <gtkmm/scale.h>
#include <gtkmm/spinbutton.h>

#include <synfigapp/breakdown.h>

#include <gui/docks/dock_canvasspecific.h>

namespace studio {

/*!	Harmony-style Breakdown Assistant dock: live slider with overshoot (-125%..+125%),
**	snap handle, slider size toggle, auto-apply, position buttons, nudge buttons,
**	and Auto / Timeline / Node selection modes. */
class Dock_Breakdown : public Dock_CanvasSpecific
{
	Gtk::Box box_;
	Gtk::Label status_;

	// Selection mode & options popover
	Gtk::ComboBoxText mode_combo_;
	Gtk::MenuButton options_btn_;
	Gtk::Popover options_popover_;
	Gtk::Box options_box_;
	Gtk::CheckButton overshoot_;
	Gtk::CheckButton snap_handle_;
	Gtk::CheckButton auto_apply_;
	Gtk::CheckButton large_slider_;

	// Main slider + numeric value + nudge controls
	Glib::RefPtr<Gtk::Adjustment> adj_;
	Gtk::Scale slider_;
	Gtk::SpinButton percent_spin_;
	Gtk::Button nudge_minus_;
	Gtk::Button nudge_plus_;
	Gtk::ComboBoxText nudge_step_combo_;
	Gtk::Button apply_btn_;

	// Position preset buttons (-125, -75, -25, 0, 25, 50, 75, 100, 125)
	std::vector<std::pair<int, Gtk::Button*>> pos_buttons_;

	std::vector<sigc::connection> connections_;
	sigc::connection refresh_conn_;
	bool updating_ui_ = false;
	bool slider_dragging_ = false;

	synfigapp::BreakdownSelectionMode current_mode() const;
	double current_nudge_step() const;
	std::vector<synfig::Layer::Handle> target_layers();

	void update_slider_range();
	void update_slider_size();
	void queue_refresh();
	void refresh();
	void apply_percent(double percent, bool announce_empty);
	void set_percent_and_maybe_apply(double percent, bool announce_empty);
	void nudge(double delta);

protected:
	void init_canvas_view_vfunc(etl::loose_handle<CanvasView> canvas_view) override;
	void changed_canvas_view_vfunc(etl::loose_handle<CanvasView> canvas_view) override;

public:
	Dock_Breakdown();
	~Dock_Breakdown() override;
};

} // namespace studio

#endif
