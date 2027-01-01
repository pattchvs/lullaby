/* === S Y N F I G ========================================================= */
/*!	\file mainwindow.cpp
**	\brief MainWindow
**
**	\legal
**	......... ... 2013 Ivan Mahonin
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

#include <gui/mainwindow.h>

#include <gtkmm/box.h>
#include <gtkmm/paned.h>
#include <gtkmm/button.h>
#include <gtkmm/button.h>
#include <gtkmm/comboboxtext.h>
#include <gtkmm/accelmap.h>
#include <gtkmm/label.h>
#include <gtkmm/scrolledwindow.h>
#include <gtkmm/separator.h>
#include <gtkmm/togglebutton.h>
#include <gtkmm/drawingarea.h>
#include <gtkmm/image.h>
#include <gtkmm/menu.h>
#include <gtkmm/menubutton.h>
#include <glib/gstdio.h>
#include <cmath>
#include <map>
#include <gui/instance.h>
#include <gui/resourcehelper.h>
#include <gui/lullaby_icons.h>
#include <gui/mesa.h>
#include <gui/export_panel.h>
#include <gui/welcome_screen.h>
#include <gtkmm/stack.h>
#include <gui/palettecolumn.h>
#include <gui/workarea.h>
#include <synfig/filesystem_path.h>
#include <synfigapp/exportpresets.h>
#include <gui/harmony_icons.h>
#include <gui/statemanager.h>
#include <gui/docks/dock_toolbox.h>
#include <gtkmm/messagedialog.h>
#include <gtkmm/stock.h>
#include <gtkmm/textview.h>

#include <gui/app.h>
#include <gui/canvasview.h>
#include <gui/dialogs/dialog_input.h>
#include <gui/dialogs/dialog_whatsnew.h>
#include <gui/dialogs/dialog_workspaces.h>
#include <gui/docks/dockable.h>
#include <gui/docks/dockbook.h>
#include <gui/docks/dockmanager.h>
#include <gui/exception_guard.h>
#include <gui/localization.h>
#include <gui/widgets/widget_link.h>
#include <gui/widgets/widget_time.h>
#include <gui/widgets/widget_vector.h>
#include <gui/workspacehandler.h>

#include <synfigapp/main.h>

#endif

/* === U S I N G =========================================================== */

using namespace synfig;
using namespace studio;

/* === M A C R O S ========================================================= */

/* === G L O B A L S ======================================================= */

std::unique_ptr<studio::WorkspaceHandler> studio::MainWindow::workspaces = nullptr;
static sigc::signal<void> signal_custom_workspaces_changed_;
static std::map<std::string, Gtk::ToggleButton*> s_harmony_left_tool_btns;
static bool s_harmony_left_syncing = false;

// The mode buttons of the top bar (Drawing, Animation, Rig, Compositing, Sound)
static std::map<std::string, Gtk::ToggleButton*> s_mode_buttons;
static bool s_mode_syncing = false;
static Gtk::Label* s_mode_menu_label = nullptr;   // the drop-down shown on narrow windows

static Gtk::Widget* s_rail = nullptr;

static void
sync_mode_buttons(const std::string& mode)
{
	s_mode_syncing = true;
	for (auto& kv : s_mode_buttons) {
		kv.second->set_active(kv.first == mode);
		if (kv.first == mode && s_mode_menu_label)
			s_mode_menu_label->set_text(kv.second->get_label());
	}
	s_mode_syncing = false;
	if (!s_mode_buttons.empty())
		synfigapp::Main::settings().set_value("pref.workspace_mode", mode);
	// The right rail belongs to the Animation screen of the design; the other modes
	// bring their own panels
	if (s_rail) s_rail->set_visible(mode == "animation" && !(App::main_window && App::main_window->export_open()));
	if (mode != "animation" && App::main_window) App::main_window->hide_side_panel();
	if (App::main_window) App::main_window->mode_ = mode;
	for (const etl::handle<Instance>& instance : App::instance_list)
		for (const etl::handle<CanvasView>& view : instance->canvas_view_list())
			if (view) view->apply_screen(mode);
	if (App::main_window) App::main_window->signal_mode_changed().emit(mode);
	if (App::main_window) App::main_window->set_drawing_focus(mode == "drawing");
	if (App::main_window) App::main_window->mesa().set_rig(mode == "rig");
	if (App::main_window) App::main_window->mesa().set_compositing(mode == "compositing");
	if (App::main_window) App::main_window->mesa().set_sound(mode == "sound");
}

/* === P R O C E D U R E S ================================================= */

// replace _ in menu item labels with __ or it won't show up in the menu
static std::string
escape_underline(const std::string& raw)
{
	std::string quoted;
	size_t pos = 0, last_pos = 0;
	for (pos = last_pos = 0; (pos = raw.find('_', pos)) != std::string::npos; last_pos = pos)
		quoted += raw.substr(last_pos, ++pos - last_pos) + '_';
	quoted += raw.substr(last_pos);
	return quoted;
}

/* === M E T H O D S ======================================================= */


MainWindow::MainWindow(const Glib::RefPtr<Gtk::Application>& application)
	: Gtk::ApplicationWindow(application),
	  save_workspace_merge_id(0), custom_workspaces_merge_id(0)
{
	register_custom_widget_types();

	set_default_size(1440, 860);

	main_dock_book_ = manage(new DockBook());
	main_dock_book_->allow_empty = true;
	main_dock_book_->show();
	main_dock_book_->get_style_context()->add_class("lb-stage");
	// Document tabs only when more than one scene is open
	main_dock_book_->set_show_tabs(false);
	main_dock_book_->set_show_border(false);
	main_dock_book_->signal_page_added().connect([this](Gtk::Widget*, guint) {
		main_dock_book_->set_show_tabs(main_dock_book_->get_n_pages() > 1); });
	main_dock_book_->signal_page_removed().connect([this](Gtk::Widget*, guint) {
		main_dock_book_->set_show_tabs(main_dock_book_->get_n_pages() > 1); });

	// Stage row: stage | side panel | rail (the rail is packed below, once built)
	// 8 px of the window's background between the cards, as in the design
	stage_row_ = manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 8));
	stage_row_->get_style_context()->add_class("lb-stage-row");
	stage_row_->pack_start(*main_dock_book_, true, true, 0);
	lullaby_icons::round_corners(*main_dock_book_, 28);
	{
		side_panel_ = manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 8));
		side_panel_->get_style_context()->add_class("lb-side-panel");
		side_panel_->set_size_request(264, -1);
		side_panel_->set_no_show_all(true);
		// Stop hexpand of the panels inside from reaching the row: only the stage grows
		side_panel_->set_hexpand(false);
		Gtk::Box* panel = side_panel_;

		auto head = manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 8));
		side_title_ = manage(new Gtk::Label());
		side_title_->get_style_context()->add_class("lb-side-title");
		side_title_->set_halign(Gtk::ALIGN_START);
		side_title_->set_ellipsize(Pango::ELLIPSIZE_END);
		head->pack_start(*side_title_, true, true, 0);
		auto close = manage(new Gtk::Button());
		close->get_style_context()->add_class("lb");
		close->get_style_context()->add_class("icone");
		close->set_relief(Gtk::RELIEF_NONE);
		close->set_valign(Gtk::ALIGN_CENTER);
		close->set_tooltip_text(_("Close panel"));
		close->add(*lullaby_icons::make_icon("close", 16));
		close->signal_clicked().connect([this]() { hide_side_panel(); });
		head->pack_end(*close, false, false, 0);
		panel->pack_start(*head, false, false, 0);
		side_head_ = head;

		side_book_ = manage(new DockBook());
		side_book_->allow_empty = true;
		side_book_->set_show_tabs(false);
		side_book_->set_show_border(false);
		side_book_->get_style_context()->add_class("lb-side-book");
		side_book_->signal_page_removed().connect([this](Gtk::Widget*, guint) {
			if (side_book_->get_n_pages() == 0) hide_side_panel();
		});
		side_book_->signal_switch_page().connect([this](Gtk::Widget* w, guint) {
			if (auto d = dynamic_cast<Dockable*>(w)) follow_side_title(*d);
			sync_rail_buttons();
		});
		// The panel keeps its width: a wider panel inside is clipped, never pushes the stage
		auto scroll = manage(new Gtk::ScrolledWindow());
		scroll->set_policy(Gtk::POLICY_EXTERNAL, Gtk::POLICY_NEVER);
		scroll->set_propagate_natural_width(false);
		scroll->add(*side_book_);
		panel->pack_start(*scroll, true, true, 0);
		head->show_all();
		scroll->show_all();
		stage_row_->pack_start(*side_panel_, false, false, 0);
		lullaby_icons::round_corners(*side_panel_, 28);
	}
	// Drawing mode (screen 06): the colours of the palette beside the stage
	palette_column_ = manage(new PaletteColumn());
	palette_column_->set_no_show_all(true);
	stage_row_->pack_end(*palette_column_, false, false, 0);
	stage_row_->show();

	mesa_ = manage(new Mesa());
	mesa_->show();
	mesa_->signal_show_all().connect([this]() { leave_drawing_focus(); });
	App::signal_canvas_view_focus().connect(sigc::hide(sigc::mem_fun(*this, &MainWindow::apply_drawing_focus_to_stage)));

	class Bin : public Gtk::Bin {
	public:
		Bin() = default;
	protected:
		void on_size_allocate(Gtk::Allocation &allocation) override {
			Gtk::Bin::on_size_allocate(allocation);
			if (get_child() != nullptr)
				get_child()->size_allocate(allocation);
		}
	};

	bin_ = manage((Gtk::Bin*)new Bin());
	bin_->add(*stage_row_);
	bin_->show();

	auto visible_vbox = manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL));
	auto hidden_box   = manage(new Gtk::Box());

	auto visible_menubar = App::ui_manager()->get_widget("/menubar-main");
	auto hidden_menubar  = App::ui_manager()->get_widget("/menubar-hidden");
	if (visible_menubar)
	{
		hidden_box->add(*hidden_menubar);
		hidden_box->hide();

		visible_vbox->add(*hidden_box);

		// Top bar: symbol and menus | scene title and save status | modes, theme, Export
		auto top_header = manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 8));
		top_header->get_style_context()->add_class("lb-topbar");

		// The Lullaby symbol, from the prototype's SVG, in the theme colours
		auto logo = manage(new Gtk::DrawingArea());
		logo->set_size_request(30, 30);
		logo->set_valign(Gtk::ALIGN_CENTER);
		logo->set_tooltip_text("Lullaby");
		logo->signal_draw().connect([logo](const Cairo::RefPtr<Cairo::Context>& cr) {
			const Gdk::RGBA crescent = App::color_theme == "light"
				? lullaby_icons::theme_color(*logo, "lb_azul", "#73A7B3")
				: lullaby_icons::theme_color(*logo, "lb_texto", "#FFF7EE");
			lullaby_icons::draw_logo(cr, 30, crescent, lullaby_icons::theme_color(*logo, "lb_rosa", "#E596C4"));
			return true;
		});
		top_header->pack_start(*logo, false, false, 0);
		top_header->pack_start(*visible_menubar, false, false, 0);

		// Scene title and how long ago it was saved
		auto title_box = manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 8));
		auto title_label = manage(new Gtk::Label());
		title_label->get_style_context()->add_class("lb-scene-title");
		title_label->set_ellipsize(Pango::ELLIPSIZE_MIDDLE);
		title_label->set_max_width_chars(28);
		auto status_label = manage(new Gtk::Label());
		status_label->get_style_context()->add_class("lb-apoio");
		title_box->pack_start(*title_label, false, false, 0);
		title_box->pack_start(*status_label, false, false, 0);
		top_header->set_center_widget(*title_box);
		auto update_title = [title_label, status_label]() {
			etl::loose_handle<Instance> inst = App::get_selected_instance();
			if (!inst) { title_label->set_text(""); status_label->set_text(""); return true; }
			// A scene not saved yet goes by the file it came from: an imported Harmony scene by its
			// .xstage, a new one by its "Lullaby Animation 1"
			std::string source = inst->get_file_name();
			if (!inst->has_real_filename() && inst->get_canvas() && !inst->get_canvas()->get_file_name().empty())
				source = inst->get_canvas()->get_file_name();
			const std::string name = synfig::filesystem::Path::filename_sans_extension(synfig::filesystem::Path::basename(source));
			if (title_label->get_text() != name) title_label->set_text(name);
			Glib::ustring status;
			if (!inst->has_real_filename())
				status = _("Not saved");
			else if (inst->get_action_count() != 0)
				status = _("Unsaved changes");
			else {
				GStatBuf st;
				const gint64 now = g_get_real_time() / G_USEC_PER_SEC;
				if (g_stat(inst->get_file_name().c_str(), &st) == 0) {
					const long minutes = (long)((now - (gint64)st.st_mtime) / 60);
					if (minutes < 1)       status = _("Saved just now");
					else if (minutes < 60) status = strprintf(_("Saved %ld min ago"), minutes);
					else                   status = _("Saved");
				} else
					status = _("Saved");
			}
			if (status_label->get_text() != status) status_label->set_text(status);
			return true;
		};
		update_title();
		Glib::signal_timeout().connect_seconds(update_title, 1);
		App::signal_instance_selected().connect([update_title](etl::handle<Instance>) { update_title(); });

		// Export: opens the Export panel (screen 07); File > Export As keeps the full dialog
		auto export_btn = manage(new Gtk::Button());
		{
			auto box = manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 8));
			box->pack_start(*lullaby_icons::make_icon("export", 18), false, false, 0);
			box->pack_start(*manage(new Gtk::Label(_("Export"))), false, false, 0);
			export_btn->add(*box);
		}
		export_btn->set_relief(Gtk::RELIEF_NONE);
		export_btn->set_focus_on_click(false);
		export_btn->get_style_context()->add_class("lb");
		export_btn->get_style_context()->add_class("principal");
		export_btn->set_tooltip_text(_("Export the scene as video or images"));
		export_btn->signal_clicked().connect([this]() { show_export_panel(!export_panel_->get_visible()); });
		export_btn->set_valign(Gtk::ALIGN_CENTER);
		top_header->pack_end(*export_btn, false, false, 0);

		// Theme: dark, light, calm, then dark again. The icon shows the current theme.
		auto theme_btn = manage(new Gtk::Button());
		theme_btn->get_style_context()->add_class("lb");
		theme_btn->get_style_context()->add_class("icone");
		// Dark shows the sun, light and calm show the moon (as in the prototype)
		auto theme_icon = lullaby_icons::make_icon([]() {
			return std::string(App::color_theme == "dark" ? "sun" : "moon");
		}, 20);
		theme_btn->add(*theme_icon);
		auto theme_tip = []() {
			if (App::color_theme == "light") return String(_("Theme: Light"));
			if (App::color_theme == "calm")  return String(_("Theme: Calm"));
			return String(_("Theme: Dark"));
		};
		theme_btn->set_tooltip_text(theme_tip() + " · " + _("click for the next theme"));
		theme_btn->signal_clicked().connect([theme_btn, theme_icon, theme_tip]() {
			const String next = App::color_theme == "dark" ? "light" : (App::color_theme == "light" ? "calm" : "dark");
			App::set_color_theme(next);
			theme_btn->set_tooltip_text(theme_tip() + " · " + _("click for the next theme"));
			synfigapp::Main::settings().set_value("pref.color_theme", App::color_theme);
			synfigapp::Main::settings().set_value("pref.use_dark_theme", App::use_dark_theme ? "1" : "0");
			App::apply_gtk_settings();
			theme_icon->queue_draw();
			if (auto top = theme_btn->get_toplevel()) top->queue_draw();
		});
		theme_btn->set_valign(Gtk::ALIGN_CENTER);
		top_header->pack_end(*theme_btn, false, false, 0);

		// Modes: each one is a workspace layout
		auto modes = manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 3));
		modes->get_style_context()->add_class("lb-grupo");
		struct ModeDef { const char* id; const char* label; const char* tip; void (*apply)(); };
		static const ModeDef kModes[] = {
			{ "drawing",     N_("Drawing"),     N_("Big stage, colours and drawings at hand"), &MainWindow::set_workspace_hand_drawn },
			{ "animation",   N_("Animation"),   N_("Stage, layers and a wide timeline"),       &MainWindow::set_workspace_default },
			{ "rig",         N_("Rig"),         N_("Skeleton, parameters and nodes"),          &MainWindow::set_workspace_rig },
			{ "compositing", N_("Compositing"), N_("Stage beside the node view"),               &MainWindow::set_workspace_compositing },
			{ "sound",       N_("Sound"),       N_("Sound wave, timeline and lip sync"),        &MainWindow::set_workspace_sound },
		};
		s_mode_buttons.clear();
		for (const ModeDef& m : kModes) {
			auto b = manage(new Gtk::ToggleButton(_(m.label)));
			b->set_tooltip_text(_(m.tip));
			const std::string id = m.id;
			void (*apply)() = m.apply;
			b->signal_toggled().connect([b, id, apply]() {
				if (s_mode_syncing) return;
				if (!b->get_active()) { // stays pressed, like a radio button
					s_mode_syncing = true; b->set_active(true); s_mode_syncing = false;
					return;
				}
				apply();
			});
			s_mode_buttons[id] = b;
			modes->pack_start(*b, false, false, 0);
		}
		// Narrow windows: one button with the current mode and a list of the others
		auto mode_menu = manage(new Gtk::MenuButton());
		mode_menu->get_style_context()->add_class("lb-mode-menu");
		{
			auto box = manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 8));
			s_mode_menu_label = manage(new Gtk::Label());
			box->pack_start(*s_mode_menu_label, false, false, 0);
			box->pack_start(*lullaby_icons::make_icon("chevron-down", 14), false, false, 0);
			mode_menu->add(*box);
			auto list = manage(new Gtk::Menu());
			list->get_style_context()->add_class("lb-mode-list");
			for (const ModeDef& m : kModes) {
				auto item = manage(new Gtk::MenuItem(_(m.label)));
				void (*apply)() = m.apply;
				// After the menu has closed and let go of the pointer: rebuilding the window while the
				// menu still held it left the window frozen on macOS
				item->signal_activate().connect([apply]() { Glib::signal_idle().connect_once([apply]() { apply(); }); });
				list->append(*item);
			}
			list->show_all();
			mode_menu->set_popup(*list);
		}
		sync_mode_buttons(synfigapp::Main::settings().get_value("pref.workspace_mode", "animation"));
		modes->set_valign(Gtk::ALIGN_CENTER);
		top_header->pack_end(*modes, false, false, 0);
		mode_menu->set_valign(Gtk::ALIGN_CENTER);
		top_header->pack_end(*mode_menu, false, false, 0);

		top_header->show_all();

		// From 1600 px on, the window uses the prototype's wide sizes and shows every mode
		auto apply_width = [this, modes, mode_menu](int width) {
			const bool wide = width >= 1600;
			if (wide) get_style_context()->add_class("lb-largo");
			else      get_style_context()->remove_class("lb-largo");
			modes->set_visible(wide);
			mode_menu->set_visible(!wide);
			if (mesa_) mesa_->set_wide(wide);
			// the rail: 84 px with 76 x 74 buttons, or 72 px with 64 x 52
			for (Gtk::Widget* pill : rail_pills_) pill->set_size_request(wide ? 56 : 44, wide ? 34 : 28);
			for (Gtk::Widget* button : rail_btns_) button->set_size_request(wide ? 76 : 64, wide ? 74 : 52);
			if (rail_box_) { rail_box_->set_spacing(wide ? 4 : 2); rail_box_->set_margin_top(wide ? 10 : 8); }
		};
		apply_width_ = apply_width;
		apply_width(get_width());
		// Change only when the width crosses 1600 px, and outside the size allocation
		auto last_wide = std::make_shared<int>(-1);
		signal_size_allocate().connect([apply_width, last_wide](Gtk::Allocation& a) {
			const int wide = a.get_width() >= 1600 ? 1 : 0;
			if (wide == *last_wide) return;
			*last_wide = wide;
			const int width = a.get_width();
			Glib::signal_idle().connect_once([apply_width, width]() { apply_width(width); });
		});
		visible_vbox->pack_start(*top_header, false, false, 0);
		top_bar_ = top_header;
	}

	// Authentic Toon Boom Harmony shell:
	// [Always-visible Left Tools Sidebar] | [Dockable Stage + Right Panels + Timeline] | [Always-visible Right Quick-View Sidebar]
	auto main_hbox = manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 0));

	// The tools live in the mesa (bottom section); the classic left column is gone.

	// 2. Center Dockable Workspace Area (Camera View + Right Side Panels + Bottom Timeline)
	main_hbox->pack_start(*bin_, true, true, 0);
	export_panel_ = manage(new ExportPanel());
	export_panel_->set_no_show_all(true);
	export_panel_->signal_close().connect([this]() { show_export_panel(false); });
	main_hbox->pack_end(*export_panel_, false, false, 0);

	// 3. Right rail: colour, library, sound, camera, particles, guides, metadata.
	//    Colour and metadata open their panels; the others open the stage's popover beside the rail.
	{
		auto right_scroll = manage(new Gtk::ScrolledWindow());
		right_scroll->set_policy(Gtk::POLICY_NEVER, Gtk::POLICY_AUTOMATIC);
		right_scroll->get_style_context()->add_class("lb-right-sidebar");

		auto right_box = manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 2));
		right_box->set_margin_top(8);
		right_box->set_margin_bottom(8);
		right_box->set_halign(Gtk::ALIGN_CENTER);
		rail_box_ = right_box;

		struct RailItem { const char* id; const char* label; const char* tip; const char* dock; };
		static const RailItem kRail[] = {
			{ "color",     N_("Colour"),    N_("Colours and palettes"),               "pal_edit"  },
			{ "poses",     N_("Poses"),     N_("Drawings of each piece of the rig"),  "poses"     },
			{ "library",   N_("Library"),   N_("Symbols of this scene"),              nullptr     },
			{ "sound",     N_("Sound"),     N_("Sound of the scene"),                 nullptr     },
			{ "camera",    N_("Camera"),    N_("Camera moves"),                       nullptr     },
			{ "particles", N_("Particles"), N_("Rain, snow and other particles"),     nullptr     },
			{ "guides",    N_("Guides"),    N_("Guides and grid"),                    nullptr     },
			{ "metadata",  N_("Metadata"),  N_("Notes and data saved with the scene"), "meta_data" },
		};

		for (const RailItem& item : kRail) {
			auto btn = manage(new Gtk::Button());
			btn->set_relief(Gtk::RELIEF_NONE);
			btn->get_style_context()->add_class("lb-rail-btn");
			btn->set_tooltip_text(_(item.tip));

			auto col = manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 2));
			const std::string id = item.id;
			// Icon in a 44 x 28 pill (blue when its panel is open), label below
			auto pill = manage(new Gtk::Box());
			pill->get_style_context()->add_class("lb-rail-pill");
			pill->set_size_request(44, 28);
			rail_pills_.push_back(pill);
			rail_btns_.push_back(btn);
			pill->set_halign(Gtk::ALIGN_CENTER);
			pill->pack_start(*lullaby_icons::make_icon(id, 20), true, true, 0);
			auto label = manage(new Gtk::Label(_(item.label)));
			col->pack_start(*pill, false, false, 0);
			col->pack_start(*label, false, false, 0);
			btn->add(*col);

			const std::string dock = item.dock ? item.dock : "";
			btn->signal_clicked().connect([this, btn, id, dock]() {
				if (!dock.empty()) {
					if (side_panel_shows(dock)) { hide_side_panel(); return; }
					if (App::dock_manager)
						try { show_side_panel(App::dock_manager->find_dockable(dock)); } catch (...) {}
					return;
				}
				MainWindow::show_stage_popover(id, btn);
			});
			if (!dock.empty()) rail_buttons_[dock] = btn;
			right_box->pack_start(*btn, false, false, 0);
		}

		right_scroll->add(*right_box);
		right_scroll->show_all();
		right_scroll->set_hexpand(false);
		stage_row_->pack_end(*right_scroll, false, false, 0);
		s_rail = right_scroll;
	}

	main_hbox->set_margin_start(8);
	main_hbox->set_margin_end(8);
	main_hbox->set_margin_bottom(8);
	main_hbox->show();
	visible_vbox->pack_end(*main_hbox, true, true, 0);
	visible_vbox->show();
	if(!App::enable_mainwin_menubar && visible_menubar) visible_menubar->hide();

	// The welcome screen (01) fills the window while no scene is open
	root_stack_ = manage(new Gtk::Stack());
	root_stack_->set_transition_type(Gtk::STACK_TRANSITION_TYPE_CROSSFADE);
	root_stack_->add(*visible_vbox, "work");
	welcome_ = manage(new WelcomeScreen());
	root_stack_->add(*welcome_, "welcome");
	root_stack_->show();
	welcome_->show();
	root_stack_->set_visible_child("work");
	add(*root_stack_);
	App::signal_instance_created().connect(sigc::hide(sigc::mem_fun(*this, &MainWindow::update_welcome)));
	App::signal_instance_deleted().connect(sigc::hide(sigc::mem_fun(*this, &MainWindow::update_welcome)));

	init_menus();
	window_action_group = Gtk::ActionGroup::create("mainwindow-window");
	App::ui_manager()->insert_action_group(window_action_group);

	App::signal_recent_files_changed().connect(
		sigc::mem_fun(*this, &MainWindow::on_recent_files_changed) );

	signal_custom_workspaces_changed().connect(
		sigc::mem_fun(*this, &MainWindow::on_custom_workspaces_changed) );

	signal_delete_event().connect(
		sigc::ptr_fun(App::shutdown_request) );

	App::dock_manager->signal_dockable_registered().connect(
		sigc::mem_fun(*this,&MainWindow::on_dockable_registered) );

	App::dock_manager->signal_dockable_unregistered().connect(
		sigc::mem_fun(*this,&MainWindow::on_dockable_unregistered) );

	set_type_hint(Gdk::WindowTypeHint(synfigapp::Main::settings().get_value("pref.mainwindow_hints", Gdk::WindowTypeHint())));
}

MainWindow::~MainWindow() { side_title_connection_.disconnect(); }

void
MainWindow::show_dialog_input()
{
	App::dialog_input->reset();
	App::dialog_input->present();
}

void
MainWindow::init_menus()
{
	Glib::RefPtr<Gtk::ActionGroup> action_group = Gtk::ActionGroup::create("mainwindow");

	// file
	action_group->add( Gtk::Action::create_with_icon_name("new", "action_doc_new_icon", _("New"), _("Create a new document")),
		sigc::hide_return(sigc::ptr_fun(&studio::App::new_instance))
	);
	action_group->add( Gtk::Action::create_with_icon_name("open", "action_doc_open_icon", _("Open"), _("Open an existing document")),
		sigc::hide_return(sigc::bind(sigc::ptr_fun(&studio::App::dialog_open), filesystem::Path{}))
	);
	action_group->add( Gtk::Action::create_with_icon_name("save-all", "action_doc_saveall_icon", _("Save All"), _("Save all opened documents")),
		sigc::ptr_fun(&save_all)
	);
	action_group->add( Gtk::Action::create_with_icon_name("quit", "application-exit", _("_Quit"), _("Quit")),
		sigc::hide_return(sigc::ptr_fun(&studio::App::quit))
	);

	// Edit menu
	action_group->add( Gtk::Action::create("input-devices", _("Input Devices...")),
		sigc::ptr_fun(&MainWindow::show_dialog_input)
	);
	action_group->add( Gtk::Action::create("preferences", _("Preferences...")),
		sigc::ptr_fun(&studio::App::show_setup)
	);

	// View menu
	Glib::RefPtr<Gtk::ToggleAction> toggle_menubar = Gtk::ToggleAction::create("toggle-mainwin-menubar", _("Show Menubar"));
	toggle_menubar->set_active(App::enable_mainwin_menubar);
	action_group->add(toggle_menubar, sigc::mem_fun(*this, &studio::MainWindow::toggle_show_menubar));

	Glib::RefPtr<Gtk::ToggleAction> toggle_toolbar = Gtk::ToggleAction::create("toggle-mainwin-toolbar", _("Toolbar"));
	toggle_toolbar->set_active(App::enable_mainwin_toolbar);
	action_group->add(toggle_toolbar, sigc::mem_fun(*this, &studio::MainWindow::toggle_show_toolbar));
	
	// pre defined workspace (Toon Boom Harmony-style layouts)
	action_group->add( Gtk::Action::create("workspace-compositing", _("Compositing")),
		sigc::ptr_fun(MainWindow::set_workspace_compositing)
	);
	action_group->add( Gtk::Action::create("workspace-animating", _("Animating")),
		sigc::ptr_fun(MainWindow::set_workspace_animating)
	);
	action_group->add( Gtk::Action::create("workspace-hand-drawn", _("Hand-Drawn")),
		sigc::ptr_fun(MainWindow::set_workspace_hand_drawn)
	);
	// Select tool of the design (V): the transform tool without its box
	action_group->add( Gtk::Action::create("set-tool-select", _("Select Tool")),
		[]() { if (App::main_window) App::main_window->mesa().select_tool("select"); });
	// Stage options that live in popovers (the stage has no icon bar in the Pérola design)
	action_group->add( Gtk::Action::create("show-view-options", _("View Options...")),
		[]() { MainWindow::show_stage_popover("view"); });
	action_group->add( Gtk::Action::create("show-onion-options", _("Onion Skin Options...")),
		[]() { MainWindow::show_stage_popover("onion"); });
	action_group->add( Gtk::Action::create("show-morph-options", _("Morphing...")),
		[]() { MainWindow::show_stage_popover("morph"); });
	action_group->add( Gtk::Action::create("show-workspace-options", _("Workspace Options...")),
		[]() { MainWindow::show_stage_popover("workspace"); });
	action_group->add( Gtk::Action::create("workspace-rig", _("Rig")),
		sigc::ptr_fun(MainWindow::set_workspace_rig)
	);
	action_group->add( Gtk::Action::create("workspace-sound", _("Sound")),
		sigc::ptr_fun(MainWindow::set_workspace_sound)
	);
	action_group->add( Gtk::Action::create("workspace-scripting", _("Scripting")),
		sigc::ptr_fun(MainWindow::set_workspace_scripting)
	);
	action_group->add( Gtk::Action::create("workspace-default", _("Default")),
		sigc::ptr_fun(MainWindow::set_workspace_default)
	);
	action_group->add( Gtk::Action::create_with_icon_name("save-workspace", "action_doc_saveas_icon", _("Save workspace..."), _("Save workspace...")),
		sigc::mem_fun(*this, &MainWindow::save_custom_workspace)
	);

	action_group->add( Gtk::Action::create("edit-workspacelist", _("Edit workspaces...")),
		sigc::ptr_fun(MainWindow::edit_custom_workspace_list)
	);

	//animation tabs
	for (int i = 1; i <= 8; ++i) {
		const std::string tab = std::to_string(i);
		action_group->add(Gtk::Action::create("switch-to-tab-" + tab, _("Switch to Tab ") + tab),
			sigc::track_obj([this, i]() { main_dock_book().set_current_page(i-1); }, this)
		);
	}
	action_group->add(Gtk::Action::create("switch-to-rightmost-tab", _("Switch to Rightmost Tab")),
		sigc::track_obj([this]() { main_dock_book().set_current_page(-1); }, this)
	);

	// help
	#define URL(action_name,title,url) \
		action_group->add( Gtk::Action::create(action_name, title), \
			sigc::bind(sigc::ptr_fun(&studio::App::open_uri),url))
	#define WIKI(action_name,title,page) \
		URL(action_name,title, "https://wiki.synfig.org/" + String(page))

	action_group->add( Gtk::Action::create("help", Gtk::Stock::HELP),
		sigc::ptr_fun(studio::App::dialog_help)
	);

#if GTK_CHECK_VERSION(3, 20, 0)
	action_group->add( Gtk::Action::create(
			"help-shortcuts", _("Keyboard Shortcuts")),
		sigc::ptr_fun(studio::App::window_shortcuts)
	);
#endif

	// TRANSLATORS:         | Help menu entry:              | A wiki page:          |
	URL("help-tutorials",	_("Tutorials"),					_("https://synfig.readthedocs.io/en/latest/tutorials.html"));
	WIKI("help-reference",	_("Reference"),					_("Category:Reference"));
	URL("help-faq",		_("Frequently Asked Questions"),	_("https://wiki.synfig.org/FAQ")				);
	URL("help-support",		_("Get Support"),				_("https://forums.synfig.org/")	);

	action_group->add( Gtk::Action::create("help-whats-new", _("What's New")),
		sigc::track_obj([this]() { Dialog_WhatsNew::open(*this); }, this)
	);

	action_group->add( Gtk::Action::create_with_icon_name(
			"about", "about_icon", _("About Synfig Studio"), _("About Synfig Studio")),
		sigc::ptr_fun(studio::App::dialog_about)
	);

	// TODO: open recent
	//filemenu->items().push_back(Gtk::Menu_Helpers::MenuElem(_("Open Recent"),*recent_files_menu));

	App::ui_manager()->insert_action_group(action_group);

	add_custom_workspace_menu_item_handlers();
}

void MainWindow::register_custom_widget_types()
{
	Widget_Link::register_type();
	Widget_Time::register_type();
	Widget_Vector::register_type();
}

void
MainWindow::toggle_show_menubar()
{
	Gtk::Widget* menubar = App::ui_manager()->get_widget("/menubar-main");

	App::enable_mainwin_menubar = !App::enable_mainwin_menubar;

	if(App::enable_mainwin_menubar)
		menubar->show();
	else
		menubar->hide();
}

void
MainWindow::toggle_show_toolbar()
{
	App::enable_mainwin_toolbar = !App::enable_mainwin_toolbar;
	synfigapp::Main::settings().set_value("pref.enable_mainwin_toolbar", App::enable_mainwin_toolbar ? "1" : "0");
	
	for (const auto& instance : App::instance_list) {
		const Instance::CanvasViewList& views = instance->canvas_view_list();
		for (auto& canvas_view : views)
			canvas_view->set_show_toolbars(App::enable_mainwin_toolbar);
	}
}

void
MainWindow::save_all()
{
	for (auto& instance : App::instance_list)
		instance->save();
}

void MainWindow::add_custom_workspace_menu_item_handlers()
{
	std::string ui_info_menu =
			"<menu action='menu-window'>"
			"	<menu action='menu-workspace'>"
			"		<menuitem action='workspace-hand-drawn' />"
			"		<menuitem action='workspace-scripting' />"
			"	    <separator name='sep-window2'/>"
			"		<menuitem action='save-workspace' />"
			"		<menuitem action='edit-workspacelist' />"
			"	</menu>"
			"</menu>";

	std::string ui_info =
			"<ui>"
			"  <popup name='menu-main' action='menu-main'>" + ui_info_menu + "</popup>"
			"  <menubar name='menubar-main' action='menubar-main'>" + ui_info_menu + "</menubar>"
			"</ui>";

	save_workspace_merge_id = App::ui_manager()->add_ui_from_string(ui_info);
}

void MainWindow::remove_custom_workspace_menu_item_handlers()
{
	App::ui_manager()->remove_ui(save_workspace_merge_id);
}

const std::vector<std::string>
MainWindow::get_workspaces()
{
	std::vector<std::string> list;
	if (workspaces)
		workspaces->get_name_list(list);
	return list;
}

bool
MainWindow::on_key_press_event(GdkEventKey* key_event)
{
	SYNFIG_EXCEPTION_GUARD_BEGIN()
	Gtk::Widget * widget = get_focus();
	// Function keys go to the shortcuts first: GtkPaned binds F6 and F8 to
	// focus cycling and would eat Add Keyframe (F6) and Properties (F8)
	const bool function_key = key_event->keyval >= GDK_KEY_F1 && key_event->keyval <= GDK_KEY_F12;
	// Tab: Drawing mode with only the stage, the colours and the drawing bar, and back
	const guint mods = key_event->state & (GDK_CONTROL_MASK | GDK_MOD1_MASK | GDK_SHIFT_MASK | GDK_SUPER_MASK);
	if (key_event->keyval == GDK_KEY_Tab && !mods
	 && !(widget && (dynamic_cast<Gtk::Editable*>(widget) || dynamic_cast<Gtk::TextView*>(widget)))) {
		if (widget && dynamic_cast<Gtk::DrawingArea*>(widget)
		 && gtk_window_propagate_key_event(GTK_WINDOW(this->gobj()), key_event))
			return true; // the Xsheet moves between its cells with Tab
		if (drawing_focus_) leave_drawing_focus();
		else {
			mode_before_drawing_ = synfigapp::Main::settings().get_value("pref.workspace_mode", "animation");
			set_workspace_hand_drawn();
		}
		return true;
	}
	if (widget && !function_key && (dynamic_cast<Gtk::Editable*>(widget) || dynamic_cast<Gtk::TextView*>(widget) || dynamic_cast<Gtk::DrawingArea*>(widget))) {
		bool handled = gtk_window_propagate_key_event(GTK_WINDOW(this->gobj()), key_event);
		if (handled)
			return true;
	}
	return Gtk::Window::on_key_press_event(key_event);
	SYNFIG_EXCEPTION_GUARD_END_BOOL(true)
}

void
MainWindow::make_short_filenames(
	const std::vector<synfig::filesystem::Path> &fullnames,
	std::vector<synfig::String> &shortnames )
{
	if (fullnames.size() == 1)
	{
		shortnames.resize(1);
		shortnames[0] = fullnames[0].filename().u8string();
		return;
	}

	const int count = (int)fullnames.size();
	std::vector< std::vector<String> > dirs(count);
	std::vector< std::vector<bool> > dirflags(count);
	shortnames.clear();
	shortnames.resize(count);

	// build dir lists
	for(int i = 0; i < count; ++i) {
		int j = 0;
		String fullname = fullnames[i].u8string();
		if (fullname.substr(0, 7) == "file://")
			fullname = fullname.substr(7);
		while(j < (int)fullname.size())
		{
			size_t dir_separator_pos = fullname.find_first_of("/\\", j);
			if (dir_separator_pos == std::string::npos) dir_separator_pos = fullname.size();
			std::string sub = fullname.substr(j, dir_separator_pos - j);
			if (!sub.empty() && sub != "...")
				dirs[i].insert(dirs[i].begin(), sub);
			j = (int)dir_separator_pos + 1;
		}

		dirflags[i].resize(dirs[i].size(), false);
	}

	// find shortest paths which shows that files are different
	for(int i = 0; i < count; ++i) {
		for(int j = 0; j < count; ++j) {
			if (i == j) continue;
			for(int k = 0; k < (int)dirs[i].size(); ++k) {
				dirflags[i][k] = true;
				if (k >= (int)dirs[j].size() || dirs[i][k] != dirs[j][k])
					break;
			}
		}
	}

	// remove non-informative dirs from middle of shortest paths
	// holes will shown as "/.../" at final stage
	for(int i = 0; i < count; ++i) {
		for(int k = 1; k < (int)dirs[i].size() && dirflags[i][k]; ++k) {
			dirflags[i][k] = false;
			for(int j = 0; j < count; ++j) {
				if (i == j) continue;
				int index = -1;
				for(int l = 0; l < (int)dirs[i].size(); ++l) {
					if (dirflags[i][l]) {
						++index;
						while(index < (int)dirs[j].size() && dirs[i][l] != dirs[j][index])
							++index;
					}
				}
				if (index < (int)dirs[j].size()) {
					dirflags[i][k] = true;
					break;
				}
			}
		}
	}

	// concatenate dir-lists to short names
	for(int i = 0; i < count; ++i) {
		int prevk = 0;
		for(int k = 0; k < (int)dirs[i].size(); ++k) {
			if (dirflags[i][k]) {
				if (prevk < k) shortnames[i] = "/"+shortnames[i];
				if (prevk < k-1) shortnames[i] = "/..."+shortnames[i];
				shortnames[i] = dirs[i][k] + shortnames[i];
				prevk = k;
			}
		}
	}
}

void
MainWindow::on_recent_files_changed()
{
	// TODO(ice0): switch to GtkRecentChooserMenu?
	Glib::RefPtr<Gtk::ActionGroup> action_group = Gtk::ActionGroup::create("mainwindow-recentfiles");

	std::vector<filesystem::Path> fullnames(App::get_recent_files().begin(), App::get_recent_files().end());
	std::vector<String> shortnames;
	make_short_filenames(fullnames, shortnames);

	std::string menu_items;
	for(int i = 0; i < (int)fullnames.size(); ++i)
	{
		std::string raw = shortnames[i];
		std::string quoted = escape_underline(raw);

		const std::string action_name = synfig::strprintf("file-recent-%d", i);
		menu_items += "<menuitem action='" + action_name +"' />";

		filesystem::Path filename = fullnames[i];
		action_group->add( Gtk::Action::create(action_name, quoted, filename.u8string()),
			[filename](){App::open_recent(filename);}
		);
	}

	std::string ui_info =
		"<menu action='menu-file'><menu action='menu-open-recent'>"
	  + menu_items
	  + "</menu></menu>";
	std::string ui_info_popup =
		"<ui><popup action='menu-main'>" + ui_info + "</popup></ui>";
	std::string ui_info_menubar =
		"<ui><menubar action='menubar-main'>" + ui_info + "</menubar></ui>";

	// remove group if exists
	typedef std::vector< Glib::RefPtr<Gtk::ActionGroup> > ActionGroupList;
	ActionGroupList groups = App::ui_manager()->get_action_groups();
	for(ActionGroupList::const_iterator i = groups.begin(); i != groups.end(); ++i)
		if ((*i)->get_name() == action_group->get_name())
			App::ui_manager()->remove_action_group(*i);
	groups.clear();

	App::ui_manager()->insert_action_group(action_group);
	App::ui_manager()->add_ui_from_string(ui_info_popup);
	App::ui_manager()->add_ui_from_string(ui_info_menubar);
}

void
MainWindow::sync_left_toolbar_state(const std::string &state_name)
{
	if (App::main_window) App::main_window->mesa().sync_tool(state_name);
	s_harmony_left_syncing = true;
	for (auto &kv : s_harmony_left_tool_btns) {
		if (!kv.second) continue;
		const bool active = (kv.first == state_name);
		if (kv.second->get_active() != active)
			kv.second->set_active(active);
	}
	s_harmony_left_syncing = false;
}

void
MainWindow::go_to(const std::string& where)
{
	// What's New "See": a screen, a theme or the Export panel
	if (where == "light" || where == "calm" || where == "dark") {
		App::set_color_theme(where);
		synfigapp::Main::settings().set_value("pref.color_theme", App::color_theme);
		synfigapp::Main::settings().set_value("pref.use_dark_theme", App::use_dark_theme ? "1" : "0");
		App::apply_gtk_settings();
		queue_draw();
		return;
	}
	if (where == "export") { show_export_panel(true); return; }
	const std::string mode = where == "xsheet" ? std::string("animation") : where;
	auto found = s_mode_buttons.find(mode);
	if (found != s_mode_buttons.end() && !found->second->get_active()) found->second->set_active(true);
	if (where == "xsheet" && App::dock_manager)
		try { App::dock_manager->find_dockable("xsheet").present(); } catch (...) {}
}

void
MainWindow::show_welcome(bool show)
{
	if (!root_stack_) return;
	if (show) welcome_->refresh();
	root_stack_->set_visible_child(show ? "welcome" : "work");
}

void
MainWindow::update_welcome()
{
	// After the instance list has changed
	Glib::signal_idle().connect_once([this]() { show_welcome(App::instance_list.empty()); });
}

bool
MainWindow::export_open() const { return export_panel_ && export_panel_->get_visible(); }

void
MainWindow::show_export_panel(bool show)
{
	if (!export_panel_ || show == export_panel_->get_visible()) return;
	if (show) {
		// The panel takes the right side: the rail and the side panel make room
		hide_side_panel();
		if (s_rail) s_rail->hide();
		mesa().show_tools(false);
		export_panel_->set_window_width(get_width());
		export_panel_->refresh();
		export_panel_->show();
	} else {
		export_panel_->hide();
		mesa().show_tools(true);
		if (s_rail) s_rail->set_visible(synfigapp::Main::settings().get_value("pref.workspace_mode", "animation") == "animation");
	}
}

void
MainWindow::set_workspace_default()
{
	sync_mode_buttons("animation");
	// Pérola Animation screen: the stage row (stage, side panel, rail) on top and the
	// bottom section across the whole width. Panels left out of the layout open in the
	// side panel (rail, Window menu).
	std::string tpl =
	"[mainwindow|%0X|%0Y|%100x|%92y|"
		"[vert|%61y"
			"|[mainnotebook]"
			"|[mesa|[book|timeline|xsheet|node_view|curves|value_graph|soundwave|timetrack|keyframes|breakdown|python_console]]"
		"]"
	"]";

	set_workspace_from_template(tpl);
}

void
MainWindow::set_workspace_hand_drawn()
{
	// Pérola Drawing screen ("drawing in focus"): the stage and the colours on top, the
	// drawing bar of the mesa below; the time views wait in the mesa for the other modes
	std::string tpl =
	"[mainwindow|%0X|%0Y|%100x|%92y|"
		"[vert|%90y"
			"|[mainnotebook]"
			"|[mesa|[book|timeline|xsheet|node_view|curves|value_graph|soundwave|timetrack|keyframes|breakdown|python_console]]"
		"]"
	"]";

	set_workspace_from_template(tpl);
	sync_mode_buttons("drawing");
}

void
MainWindow::set_drawing_focus(bool on)
{
	if (on == drawing_focus_) return;
	drawing_focus_ = on;
	if (on) hide_side_panel();
	if (top_bar_) top_bar_->set_visible(!on);
	if (palette_column_) palette_column_->set_visible(on);
	if (mesa_) mesa_->set_drawing(on);
	apply_drawing_focus_to_stage();
	// The stage cards come back for a stage without the Xsheet beside it
	if (!on) signal_wide_panel_.emit(false);
}

void
MainWindow::apply_drawing_focus_to_stage()
{
	for (const auto& instance : App::instance_list)
		for (const auto& view : instance->canvas_view_list())
			if (view && view->get_work_area()) view->get_work_area()->set_focus_mode(drawing_focus_);
}

void
MainWindow::leave_drawing_focus()
{
	const std::string mode = mode_before_drawing_.empty() || mode_before_drawing_ == "drawing"
		? std::string("animation") : mode_before_drawing_;
	if (mode == "rig") set_workspace_rig();
	else if (mode == "compositing") set_workspace_compositing();
	else if (mode == "sound") set_workspace_sound();
	else set_workspace_default();
}

//! After the layout is built: put the split right of a panel at a share of the two panels
//! The panel right of the split keeps at least min_right px: on a 1440 px window the design's share
//! left the speech panel too narrow for its controls
static void
split_beside(const char* dock, double share, int min_right = 0)
{
	const std::string name = dock;
	Glib::signal_timeout().connect_once([name, share, min_right]() {
		if (!App::dock_manager) return;
		try {
			Gtk::Widget& panel = App::dock_manager->find_dockable(name);
			for (Gtk::Widget* w = panel.get_parent(); w; w = w->get_parent())
				if (auto paned = dynamic_cast<Gtk::Paned*>(w)) {
					if (paned->get_orientation() == Gtk::ORIENTATION_HORIZONTAL && paned->get_allocated_width() > 200) {
						const int w = paned->get_allocated_width();
						int pos = int(w * share);
						if (min_right > 0) pos = std::max(w / 3, std::min(pos, w - min_right));
						paned->set_position(pos);
						// The two panels are cards on the background, as in the design
						paned->get_style_context()->add_class("lb-cartoes");
					}
					break;
				}
		} catch (...) {}
	}, 300);
}

void
MainWindow::set_workspace_compositing()
{
	// Pérola Compositing screen (10): the stage, Effects and Camera beside it; the mesa below
	// with its time views (Depth first)
	std::string tpl =
	"[mainwindow|%0X|%0Y|%100x|%92y|"
		"[vert|%62y"
			"|[hor|%56x"
				"|[mainnotebook]"
				"|[hor|%51x|[book|effects]|[book|camera_props]]"
			"]"
			"|[mesa|[book|depth_view|timeline|xsheet|node_view|curves|value_graph|soundwave|timetrack|keyframes|breakdown|python_console]]"
		"]"
	"]";

	set_workspace_from_template(tpl);
	sync_mode_buttons("compositing");
	// Effects 424 and Camera 408 wide, as in the design
	split_beside("effects", 424.0 / 840.0, 320);
}

void
MainWindow::set_workspace_animating()
{
	sync_mode_buttons("animation");
	// Harmony Animating Workspace:
	// Large Camera View | Right: Tool Properties + Coordinates + Node View | Bottom: Wide Timeline + Function + Xsheet
	std::string tpl =
	"[mainwindow|%0X|%0Y|%100x|%92y|"
		"[vert|%62y"
			"|[hor|%76x"
				"|[mainnotebook]"
				"|[vert|%45y"
					"|[book|tool_options|coordinates|substitutions|pal_edit|toolbox]"
					"|[book|node_view|groups|layers|params]"
				"]"
			"]"
			"|[book|timeline|value_graph|curves|xsheet|soundwave|timetrack|keyframes|breakdown]"
		"]"
	"]";

	set_workspace_from_template(tpl);
}

void
MainWindow::set_workspace_scripting()
{
	sync_mode_buttons("");
	// Harmony Scripting Workspace:
	// Camera View + Script Editor (Python Console) side by side | Right: Node View + Params | Bottom: Timeline
	std::string tpl =
	"[mainwindow|%0X|%0Y|%100x|%92y|"
		"[vert|%72y"
			"|[hor|%76x"
				"|[hor|%55x|[mainnotebook]|[book|python_console]]"
				"|[vert|%50y"
					"|[book|node_view|groups|layers]"
					"|[book|params|tool_options|meta_data|toolbox]"
				"]"
			"]"
			"|[book|timeline|timetrack|xsheet|soundwave]"
		"]"
	"]";

	set_workspace_from_template(tpl);
}

void
MainWindow::show_side_panel(Dockable& dockable)
{
	// Drawing mode keeps the stage alone: tools present their options panel on every start
	if (drawing_focus_) return;
	// Rig keeps its side for the Node Properties: tool options open from More Options only
	if (mode_ == "rig" && dockable.get_name() == "tool_options" && !asked_for_tool_options_) return;
	asked_for_tool_options_ = false;
	if (dockable.get_parent() != side_book_)
		side_book_->add(dockable);
	dockable.show();
	// The Xsheet is a wide panel with a head of its own
	const bool wide = dockable.get_name() == "xsheet";
	side_head_->set_visible(!wide);
	side_panel_->set_size_request(wide ? (get_width() >= 1700 ? 612 : 470) : 264, -1);
	if (wide) side_panel_->get_style_context()->add_class("largo");
	else side_panel_->get_style_context()->remove_class("largo");
	// Another panel in place of the Xsheet: it goes back to the mesa
	if (!wide && mesa_) mesa_->on_side_panel_hidden();
	signal_wide_panel_.emit(wide);
	side_book_->set_current_page(side_book_->page_num(dockable));
	follow_side_title(dockable);
	side_panel_->show();
	sync_rail_buttons();
}

void
MainWindow::present_tool_options()
{
	asked_for_tool_options_ = true;
	if (App::dock_manager)
		try { App::dock_manager->find_dockable("tool_options").present(); } catch (...) {}
	asked_for_tool_options_ = false;
}

void
MainWindow::hide_side_panel()
{
	side_panel_->hide();
	sync_rail_buttons();
	if (mesa_) mesa_->on_side_panel_hidden();
	signal_wide_panel_.emit(false);
}

bool
MainWindow::side_panel_shows(const std::string& dock_name) const
{
	if (!side_panel_->get_visible()) return false;
	const Dockable* d = dynamic_cast<const Dockable*>(side_book_->get_nth_page(side_book_->get_current_page()));
	return d && d->get_name() == dock_name;
}

void
MainWindow::sync_rail_buttons()
{
	for (auto& kv : rail_buttons_) {
		auto ctx = kv.second->get_style_context();
		if (side_panel_shows(kv.first)) ctx->add_class("aberto"); else ctx->remove_class("aberto");
	}
}

bool
MainWindow::show_stage_popover(const std::string& id, Gtk::Widget* anchor)
{
	CanvasView::LooseHandle cv = App::get_selected_canvas_view();
	Gtk::Popover* pop = cv ? cv->get_side_popover(id) : nullptr;
	if (!pop) return false;
	// Borrow the popover from its (possibly hidden) toolbar button and give it back on close
	Gtk::Widget* owner = pop->get_relative_to();
	const Gtk::PositionType owner_pos = pop->get_position();
	if (anchor) {
		pop->set_relative_to(*anchor);
		pop->set_position(Gtk::POS_LEFT);
	} else if (Gtk::Widget* stage = cv->get_work_area()) {
		// From a menu: point at the top middle of the stage
		pop->set_relative_to(*stage);
		Gdk::Rectangle r(stage->get_allocated_width() / 2, 8, 1, 1);
		pop->set_pointing_to(r);
		pop->set_position(Gtk::POS_BOTTOM);
	}
	auto conn = std::make_shared<sigc::connection>();
	*conn = pop->signal_closed().connect([pop, owner, owner_pos, conn]() {
		conn->disconnect();
		if (owner) pop->set_relative_to(*owner);
		pop->set_position(owner_pos);
	});
	pop->popup();
	return true;
}

void
MainWindow::set_workspace_rig()
{
	// Pérola Rig screen (05): the nodes on the left; the stage over the node's properties on
	// the right; the mesa below with its two rows (Nodes is its current view)
	std::string tpl =
	"[mainwindow|%0X|%0Y|%100x|%92y|"
		"[vert|%84y"
			"|[hor|%70x"
				"|[book|node_view]"
				"|[vert|%46y"
					"|[mainnotebook]"
					"|[book|node_props]"
				"]"
			"]"
			"|[mesa|[book|timeline|xsheet|curves|value_graph|soundwave|timetrack|keyframes|breakdown|python_console]]"
		"]"
	"]";

	set_workspace_from_template(tpl);
	sync_mode_buttons("rig");
	// The stage takes 46% of the right column, as in the design (once the mesa has its rows)
	Glib::signal_timeout().connect_once([]() {
		if (!App::main_window) return;
		if (auto paned = dynamic_cast<Gtk::Paned*>(App::main_window->stage_row().get_parent()))
			if (paned->get_orientation() == Gtk::ORIENTATION_VERTICAL && paned->get_allocated_height() > 100)
				paned->set_position(int(paned->get_allocated_height() * 0.46));
	}, 300);
}

void
MainWindow::set_workspace_sound()
{
	// Pérola Sound screen (11): the stage, Mouths and the speech beside it; the mesa below
	// with the sound tracks
	std::string tpl =
	"[mainwindow|%0X|%0Y|%100x|%92y|"
		"[vert|%50y"
			"|[hor|%44x"
				"|[mainnotebook]"
				"|[hor|%51x|[book|mouths]|[book|sound_props]]"
			"]"
			"|[mesa|[book|timeline|xsheet|node_view|curves|value_graph|soundwave|timetrack|keyframes|breakdown|python_console]]"
		"]"
	"]";

	set_workspace_from_template(tpl);
	sync_mode_buttons("sound");
	// Mouths 540 and the speech 492 wide, as in the design
	split_beside("mouths", 540.0 / 1032.0, 340);
}

void
MainWindow::set_workspace_from_template(const std::string& tpl)
{
	Glib::RefPtr<Gdk::Display> display(Gdk::Display::get_default());
	Glib::RefPtr<const Gdk::Screen> screen(display->get_default_screen());
	Gdk::Rectangle rect;
	// A proper way to obtain the primary monitor is to use the
	// Gdk::Screen::get_primary_monitor () const member. But as it
	// was introduced in gtkmm 2.20 I assume that the monitor 0 is the
	// primary one.
	screen->get_monitor_geometry(0,rect);
	float dx = (float)rect.get_x();
	float dy = (float)rect.get_y();
	float sx = (float)rect.get_width();
	float sy = (float)rect.get_height();

	std::string layout = DockManager::layout_from_template(tpl, dx, dy, sx, sy);
	App::dock_manager->load_layout_from_string(layout);
	App::dock_manager->show_all_dock_dialogs();
}

void
MainWindow::set_workspace_from_name(const std::string& name)
{
	if (!workspaces)
		return;
	std::string tpl;
	bool ok = workspaces->get_workspace(name, tpl);
	if (!ok)
		return;
	set_workspace_from_template(tpl);
}

void
MainWindow::save_custom_workspace()
{
	if (!App::dock_manager || !workspaces) {
		Gtk::MessageDialog dialog(*this, _("Internal error: Dock Manager or Workspace Handler not set"), false, Gtk::MESSAGE_ERROR, Gtk::BUTTONS_NONE, true);
		return;
	}

	Gtk::MessageDialog dialog(*this, _("Type a name for this custom workspace:"), false, Gtk::MESSAGE_QUESTION, Gtk::BUTTONS_NONE);

	dialog.add_button(_("Cancel"), Gtk::RESPONSE_CANCEL);
	Gtk::Button * ok_button = dialog.add_button(_("Ok"), Gtk::RESPONSE_OK);
	ok_button->set_sensitive(false);

	Gtk::Entry * name_entry = Gtk::manage(new Gtk::Entry());
	name_entry->set_margin_start(16);
	name_entry->set_margin_end(16);
	name_entry->signal_changed().connect(sigc::track_obj([&](){
		std::string name = synfig::trim(name_entry->get_text());
		bool has_equal_sign = name.find('=') != std::string::npos;
		ok_button->set_sensitive(!name.empty() && !has_equal_sign);
		if (ok_button->is_sensitive())
			ok_button->grab_default();
	}, dialog));
	name_entry->signal_activate().connect(sigc::mem_fun(*ok_button, &Gtk::Button::clicked));

	dialog.get_content_area()->set_spacing(12);
	dialog.get_content_area()->add(*name_entry);

	ok_button->set_can_default(true);

	dialog.show_all();

	int response = dialog.run();
	if (response != Gtk::RESPONSE_OK)
		return;

	std::string name = synfig::trim(name_entry->get_text());

	std::string tpl = App::dock_manager->save_layout_to_string();
	if (!workspaces->has_workspace(name))
		workspaces->add_workspace(name, tpl);
	else {
		Gtk::MessageDialog confirm_dlg(dialog, _("Do you want to overwrite this workspace?"), false, Gtk::MESSAGE_QUESTION, Gtk::BUTTONS_OK_CANCEL);
		if (confirm_dlg.run() != Gtk::RESPONSE_OK)
			return;
		workspaces->set_workspace(name, tpl);
	}
}

void
MainWindow::load_custom_workspaces()
{
	if (!workspaces) {
		workspaces = std::unique_ptr<WorkspaceHandler>(new WorkspaceHandler());
		workspaces->signal_list_changed().connect( sigc::mem_fun(signal_custom_workspaces_changed_, &sigc::signal<void>::emit) );
	}
	workspaces->clear();
	filesystem::Path filename = App::get_config_file("workspaces");
	workspaces->load(filename);
}

void
MainWindow::save_custom_workspaces()
{
	if (workspaces) {
		filesystem::Path filename = App::get_config_file("workspaces");
		workspaces->save(filename);
	}
}

sigc::signal<void>&
MainWindow::signal_custom_workspaces_changed()
{
	return signal_custom_workspaces_changed_;
}

void
MainWindow::edit_custom_workspace_list()
{
	Dialog_Workspaces* dlg = Dialog_Workspaces::create(*App::main_window);
	if (!dlg) {
		synfig::warning("Can't load Dialog_Workspaces");
		return;
	}
	dlg->run();
	delete dlg;
}

void
MainWindow::on_custom_workspaces_changed()
{
	Glib::RefPtr<Gtk::ActionGroup> action_group = Gtk::ActionGroup::create("mainwindow-customworkspaces");

	std::vector<std::string> workspaces = get_workspaces();

	std::string menu_items;
	unsigned int num_custom_workspaces = 0;
	for (auto it = workspaces.cbegin(); it != workspaces.cend(); ++it, ++num_custom_workspaces) {
		std::string raw = *it;
		std::string quoted = escape_underline(raw);

		std::string action_name = synfig::strprintf("custom-workspace-%d", num_custom_workspaces);
		menu_items += "<menuitem action='" + action_name +"' />";

		action_group->add( Gtk::Action::create(action_name, quoted),
			sigc::bind(sigc::ptr_fun(&MainWindow::set_workspace_from_name), workspaces[num_custom_workspaces])
		);
	}
	if (num_custom_workspaces > 0)
		menu_items = "<separator name='sep-window1' />" + menu_items;

	remove_custom_workspace_menu_item_handlers();
	if (custom_workspaces_merge_id)
		App::ui_manager()->remove_ui(custom_workspaces_merge_id);

	std::string ui_info =
		"<menu action='menu-window'><menu action='menu-workspace'>"
	  + menu_items
	  + "</menu></menu>";
	std::string ui_info_popup =
		"<popup action='menu-main'>" + ui_info + "</popup>";
	std::string ui_info_menubar =
		"<menubar action='menubar-main'>" + ui_info + "</menubar>";

	// remove group if exists
	typedef std::vector< Glib::RefPtr<Gtk::ActionGroup> > ActionGroupList;
	ActionGroupList groups = App::ui_manager()->get_action_groups();
	for(ActionGroupList::const_iterator it = groups.begin(); it != groups.end(); ++it)
		if ((*it)->get_name() == action_group->get_name()) {
			App::ui_manager()->remove_action_group(*it);
			break;
		}
	groups.clear();
	App::ui_manager()->ensure_update();

	App::ui_manager()->insert_action_group(action_group);
	custom_workspaces_merge_id = App::ui_manager()->add_ui_from_string("<ui>" + ui_info_popup + ui_info_menubar + "</ui>");

	add_custom_workspace_menu_item_handlers();
}

void
MainWindow::on_dockable_registered(Dockable* dockable)
{
	std::string raw = dockable->get_local_name();
	std::string quoted = escape_underline(raw);

	window_action_group->add( Gtk::Action::create("panel-" + dockable->get_name(), quoted),
		sigc::mem_fun(*dockable, &Dockable::present)
	);

	const std::string ui_info =
		"<menu action='menu-window'>"
	    "<menuitem action='panel-" + dockable->get_name() + "' />"
	    "</menu>";
	const std::string ui_info_popup =
		"<ui><popup action='menu-main'>" + ui_info + "</popup></ui>";
	const std::string ui_info_menubar =
		"<ui><menubar action='menubar-main'>" + ui_info + "</menubar></ui>";

	Gtk::UIManager::ui_merge_id merge_id_popup = App::ui_manager()->add_ui_from_string(ui_info_popup);
	Gtk::UIManager::ui_merge_id merge_id_menubar = App::ui_manager()->add_ui_from_string(ui_info_menubar);

	// record CanvasView toolbar and popup id's
	CanvasView *canvas_view = dynamic_cast<CanvasView*>(dockable);
	if(canvas_view)
	{
		canvas_view->set_popup_id(merge_id_popup);
		canvas_view->set_toolbar_id(merge_id_menubar);
	}
}

void
MainWindow::on_dockable_unregistered(Dockable* dockable)
{
	// remove the document from the menus
	CanvasView *canvas_view = dynamic_cast<CanvasView*>(dockable);
	if(canvas_view)
	{
		App::ui_manager()->remove_ui(canvas_view->get_popup_id());
		App::ui_manager()->remove_ui(canvas_view->get_toolbar_id());
	}
}
/* === E N T R Y P O I N T ================================================= */

void
MainWindow::follow_side_title(Dockable& dockable)
{
	side_title_->set_text(dockable.get_local_name());
	// The tool options change their name with the tool
	side_title_connection_.disconnect();
	Dockable* shown = &dockable;
	side_title_connection_ = dockable.signal_icon_changed().connect([this, shown]() {
		side_title_->set_text(shown->get_local_name());
	});
}
