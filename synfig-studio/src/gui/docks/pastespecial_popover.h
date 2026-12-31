/* === L U L L A B Y ======================================================= */
/*!	\file gui/docks/pastespecial_popover.h
**	\brief Reusable GTK4-safe popovers for Paste Special and Paste/Create Cycle (T7.6).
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

#ifndef __SYNFIG_STUDIO_PASTESPECIAL_POPOVER_H
#define __SYNFIG_STUDIO_PASTESPECIAL_POPOVER_H

#include <cstdlib>
#include <functional>

#include <glibmm/markup.h>
#include <gtkmm/adjustment.h>
#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/checkbutton.h>
#include <gtkmm/comboboxtext.h>
#include <gtkmm/grid.h>
#include <gtkmm/label.h>
#include <gtkmm/popover.h>
#include <gtkmm/separator.h>
#include <gtkmm/spinbutton.h>

#include <gui/localization.h>
#include <synfig/string.h>
#include <synfigapp/pastespecial.h>

namespace studio {

class PasteSpecialPopover : public Gtk::Popover
{
	Gtk::ComboBoxText preset_combo_;
	Gtk::CheckButton exposures_check_;
	Gtk::CheckButton drawing_files_check_;
	Gtk::CheckButton pos_check_;
	Gtk::CheckButton rot_check_;
	Gtk::CheckButton scale_check_;
	Gtk::CheckButton skew_check_;
	Gtk::CheckButton deform_check_;
	Gtk::CheckButton other_check_;
	Gtk::CheckButton reversed_check_;
	Gtk::CheckButton additive_check_;
	Gtk::Button apply_btn_;
	bool syncing_ = false;
	std::function<void(const synfigapp::PasteSpecial::Options&)> on_apply_;

	void apply_preset_to_checks()
	{
		const int id = std::atoi(preset_combo_.get_active_id().c_str());
		synfigapp::PasteSpecial::Options opt;
		opt.preset = static_cast<synfigapp::PasteSpecial::PastePreset>(id);
		opt = opt.resolved();
		if (opt.preset == synfigapp::PasteSpecial::PRESET_CUSTOM)
			return;
		syncing_ = true;
		exposures_check_.set_active(opt.paste_exposures);
		if (opt.preset == synfigapp::PasteSpecial::PRESET_KEYFRAMES_ONLY)
			drawing_files_check_.set_active(false);
		pos_check_.set_active(opt.paste_position);
		rot_check_.set_active(opt.paste_rotation);
		scale_check_.set_active(opt.paste_scale);
		skew_check_.set_active(opt.paste_skew);
		deform_check_.set_active(opt.paste_deformation);
		other_check_.set_active(opt.paste_other);
		syncing_ = false;
	}

	void mark_custom()
	{
		if (!syncing_) {
			syncing_ = true;
			preset_combo_.set_active_id("3");
			syncing_ = false;
		}
	}

public:
	explicit PasteSpecialPopover(Gtk::Widget& relative_to):
		exposures_check_(_("Exposures")),
		drawing_files_check_(_("Copy drawing files")),
		pos_check_(_("Position")),
		rot_check_(_("Rotation")),
		scale_check_(_("Scale")),
		skew_check_(_("Skew")),
		deform_check_(_("Deformation")),
		other_check_(_("Other Keyframes")),
		reversed_check_(_("Reverse Order")),
		additive_check_(_("Additive (Accumulate Pose)")),
		apply_btn_(_("Paste Special"))
	{
		// gtkmm 3.24's Popover(relative_to) leaves the C++ side without its own reference, so it
		// dangles once the widget leaves the window: relate it after construction instead
		set_relative_to(relative_to);
		preset_combo_.append("0", _("All Drawings Attribute"));
		preset_combo_.append("1", _("Keyframes Only"));
		preset_combo_.append("2", _("Exposures Only"));
		preset_combo_.append("3", _("Custom"));
		preset_combo_.set_active_id("0");
		preset_combo_.signal_changed().connect([this]() {
			if (!syncing_)
				apply_preset_to_checks();
		});

		exposures_check_.set_active(true);
		drawing_files_check_.set_active(false);
		drawing_files_check_.set_tooltip_text(_("Leave unchecked to paste exposures without duplicating drawing files."));
		pos_check_.set_active(true);
		rot_check_.set_active(true);
		scale_check_.set_active(true);
		skew_check_.set_active(true);
		deform_check_.set_active(true);
		other_check_.set_active(true);

		for (Gtk::CheckButton* cb : { &exposures_check_, &pos_check_, &rot_check_, &scale_check_, &skew_check_, &deform_check_, &other_check_ })
			cb->signal_toggled().connect([this]() { mark_custom(); });

		apply_btn_.signal_clicked().connect([this]() {
			synfigapp::PasteSpecial::Options opt;
			opt.preset = static_cast<synfigapp::PasteSpecial::PastePreset>(std::atoi(preset_combo_.get_active_id().c_str()));
			opt.paste_exposures = exposures_check_.get_active();
			opt.paste_drawing_files = drawing_files_check_.get_active();
			opt.paste_position = pos_check_.get_active();
			opt.paste_rotation = rot_check_.get_active();
			opt.paste_scale = scale_check_.get_active();
			opt.paste_skew = skew_check_.get_active();
			opt.paste_deformation = deform_check_.get_active();
			opt.paste_other = other_check_.get_active();
			opt.paste_reversed = reversed_check_.get_active();
			opt.paste_additive = additive_check_.get_active();
			popdown();
			if (on_apply_)
				on_apply_(opt);
		});

		auto* grid = Gtk::manage(new Gtk::Grid());
		grid->set_border_width(8);
		grid->set_row_spacing(4);
		grid->set_column_spacing(8);

		int r = 0;
		grid->attach(*Gtk::manage(new Gtk::Label(_("Preset:"), Gtk::ALIGN_START)), 0, r, 1, 1);
		grid->attach(preset_combo_, 1, r++, 1, 1);
		grid->attach(*Gtk::manage(new Gtk::Separator(Gtk::ORIENTATION_HORIZONTAL)), 0, r++, 2, 1);
		grid->attach(exposures_check_, 0, r, 1, 1);
		grid->attach(drawing_files_check_, 1, r++, 1, 1);
		grid->attach(pos_check_, 0, r, 1, 1);
		grid->attach(rot_check_, 1, r++, 1, 1);
		grid->attach(scale_check_, 0, r, 1, 1);
		grid->attach(skew_check_, 1, r++, 1, 1);
		grid->attach(deform_check_, 0, r, 1, 1);
		grid->attach(other_check_, 1, r++, 1, 1);
		grid->attach(*Gtk::manage(new Gtk::Separator(Gtk::ORIENTATION_HORIZONTAL)), 0, r++, 2, 1);
		grid->attach(reversed_check_, 0, r++, 2, 1);
		grid->attach(additive_check_, 0, r++, 2, 1);
		grid->attach(apply_btn_, 0, r++, 2, 1);
		grid->show_all();
		add(*grid);
	}

	void open(const Gdk::Rectangle& rect, std::function<void(const synfigapp::PasteSpecial::Options&)> cb)
	{
		on_apply_ = std::move(cb);
		set_pointing_to(rect);
		popup();
	}
};

class CyclePopover : public Gtk::Popover
{
	Gtk::Label title_label_;
	Gtk::SpinButton cycles_spin_;
	Gtk::ComboBoxText mode_combo_;
	Gtk::CheckButton additive_check_;
	Gtk::Button apply_btn_;
	std::function<void(int, synfigapp::PasteSpecial::CycleMode, bool)> on_apply_;

public:
	explicit CyclePopover(Gtk::Widget& relative_to):
		cycles_spin_(Gtk::Adjustment::create(2, 1, 200, 1, 5, 0)),
		additive_check_(_("Additive (Walk / Offset)")),
		apply_btn_(_("Apply Cycle"))
	{
		// gtkmm 3.24's Popover(relative_to) leaves the C++ side without its own reference, so it
		// dangles once the widget leaves the window: relate it after construction instead
		set_relative_to(relative_to);
		cycles_spin_.set_digits(0);
		mode_combo_.append("0", _("Normal"));
		mode_combo_.append("1", _("Reverse"));
		mode_combo_.append("2", _("Forward > Reverse"));
		mode_combo_.append("3", _("Reverse > Forward"));
		mode_combo_.set_active_id("0");

		apply_btn_.signal_clicked().connect([this]() {
			const int cycles = std::max(1, cycles_spin_.get_value_as_int());
			const int m = std::atoi(mode_combo_.get_active_id().c_str());
			const auto mode = static_cast<synfigapp::PasteSpecial::CycleMode>(m >= 0 && m <= 3 ? m : 0);
			const bool additive = additive_check_.get_active();
			popdown();
			if (on_apply_)
				on_apply_(cycles, mode, additive);
		});

		auto* grid = Gtk::manage(new Gtk::Grid());
		grid->set_border_width(8);
		grid->set_row_spacing(4);
		grid->set_column_spacing(8);

		title_label_.set_halign(Gtk::ALIGN_START);
		int r = 0;
		grid->attach(title_label_, 0, r++, 2, 1);
		grid->attach(*Gtk::manage(new Gtk::Label(_("Number of Cycles:"), Gtk::ALIGN_START)), 0, r, 1, 1);
		grid->attach(cycles_spin_, 1, r++, 1, 1);
		grid->attach(*Gtk::manage(new Gtk::Label(_("Cycle Mode:"), Gtk::ALIGN_START)), 0, r, 1, 1);
		grid->attach(mode_combo_, 1, r++, 1, 1);
		grid->attach(additive_check_, 0, r++, 2, 1);
		grid->attach(apply_btn_, 0, r++, 2, 1);
		grid->show_all();
		add(*grid);
	}

	void open(
		const Gdk::Rectangle& rect,
		const synfig::String& title,
		std::function<void(int, synfigapp::PasteSpecial::CycleMode, bool)> cb)
	{
		title_label_.set_markup("<b>" + Glib::Markup::escape_text(title) + "</b>");
		on_apply_ = std::move(cb);
		set_pointing_to(rect);
		popup();
	}
};

} // namespace studio

#endif
