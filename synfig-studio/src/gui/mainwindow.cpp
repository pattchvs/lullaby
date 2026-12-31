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

// Line icons of the right rail, drawn in the text colour of the theme (22 x 22)
static void
draw_rail_icon(const Cairo::RefPtr<Cairo::Context>& cr, const std::string& id, double r, double g, double b)
{
	cr->set_source_rgb(r, g, b);
	cr->set_line_width(1.6);
	cr->set_line_cap(Cairo::LINE_CAP_ROUND);
	cr->set_line_join(Cairo::LINE_JOIN_ROUND);
	if (id == "color") {             // palette: ring with paint dots
		cr->arc(11, 11, 8, 0, 2 * M_PI); cr->stroke();
		const double dots[][2] = { {7.5, 8}, {11, 6}, {14.5, 8}, {15, 12} };
		for (auto& d : dots) { cr->arc(d[0], d[1], 1.4, 0, 2 * M_PI); cr->fill(); }
	} else if (id == "library") {    // three squares and a plus
		cr->rectangle(3.5, 3.5, 6, 6); cr->rectangle(12.5, 3.5, 6, 6); cr->rectangle(3.5, 12.5, 6, 6); cr->stroke();
		cr->move_to(15.5, 12.5); cr->line_to(15.5, 18.5); cr->move_to(12.5, 15.5); cr->line_to(18.5, 15.5); cr->stroke();
	} else if (id == "sound") {      // wave bars
		const double h[] = { 4, 9, 14, 8, 12, 5 };
		for (int i = 0; i < 6; ++i) { const double x = 3.5 + i * 3; cr->move_to(x, 11 - h[i] / 2); cr->line_to(x, 11 + h[i] / 2); }
		cr->stroke();
	} else if (id == "camera") {     // body and lens
		cr->rectangle(2.5, 6.5, 11, 9); cr->stroke();
		cr->move_to(13.5, 9.5); cr->line_to(19.5, 6.5); cr->line_to(19.5, 15.5); cr->line_to(13.5, 12.5); cr->close_path(); cr->stroke();
	} else if (id == "particles") {  // sparkles
		auto star = [&](double x, double y, double s) {
			cr->move_to(x - s, y); cr->line_to(x + s, y); cr->move_to(x, y - s); cr->line_to(x, y + s);
		};
		star(8, 13, 4); star(15.5, 6.5, 2.5); star(16, 16, 2); cr->stroke();
	} else if (id == "guides") {     // set square
		cr->move_to(4, 18); cr->line_to(11, 4); cr->line_to(18, 18); cr->close_path(); cr->stroke();
		cr->move_to(11, 11); cr->line_to(11, 15); cr->stroke();
	} else {                         // metadata: circled i
		cr->arc(11, 11, 8, 0, 2 * M_PI); cr->stroke();
		cr->move_to(11, 10); cr->line_to(11, 15); cr->stroke();
		cr->arc(11, 7, 1.1, 0, 2 * M_PI); cr->fill();
	}
}

static void
sync_mode_buttons(const std::string& mode)
{
	s_mode_syncing = true;
	for (auto& kv : s_mode_buttons)
		kv.second->set_active(kv.first == mode);
	s_mode_syncing = false;
	if (!s_mode_buttons.empty())
		synfigapp::Main::settings().set_value("pref.workspace_mode", mode);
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
	bin_->add(*main_dock_book_);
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

		try {
			auto pix = Gdk::Pixbuf::create_from_file(ResourceHelper::get_image_path("topbar-symbol.png"), 28, 28, true);
			auto logo = manage(new Gtk::Image(pix));
			logo->set_margin_start(6);
			logo->set_tooltip_text("Lullaby");
			top_header->pack_start(*logo, false, false, 0);
		} catch (...) {}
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
			const std::string name = synfig::filesystem::Path::filename_sans_extension(synfig::filesystem::Path::basename(inst->get_file_name()));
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

		// Export: the same list as File > Export Video or Images
		auto export_btn = manage(new Gtk::MenuButton());
		export_btn->set_label(_("Export"));
		export_btn->get_style_context()->add_class("lb");
		export_btn->get_style_context()->add_class("principal");
		export_btn->set_tooltip_text(_("Export the scene as video or images"));
		export_btn->set_margin_end(6);
		auto export_menu = manage(new Gtk::Menu());
		for (const synfigapp::ExportPreset& preset : synfigapp::export_presets()) {
			auto item = manage(new Gtk::MenuItem(_(preset.label.c_str())));
			const std::string path = "/menubar-main/menu-file/menu-export-as/export-as-" + preset.id;
			item->signal_activate().connect([path]() {
				if (auto action = App::ui_manager()->get_action(path))
					action->activate();
			});
			export_menu->append(*item);
		}
		export_menu->show_all();
		export_btn->set_popup(*export_menu);
		top_header->pack_end(*export_btn, false, false, 0);

		// Theme: dark, light, calm, then dark again. The icon shows the current theme.
		auto theme_btn = manage(new Gtk::Button());
		theme_btn->get_style_context()->add_class("lb");
		theme_btn->get_style_context()->add_class("icone");
		auto theme_icon = manage(new Gtk::DrawingArea());
		theme_icon->set_size_request(20, 20);
		theme_icon->signal_draw().connect([theme_icon](const Cairo::RefPtr<Cairo::Context>& cr) {
			const Gdk::RGBA fg = theme_icon->get_style_context()->get_color(theme_icon->get_state_flags());
			const double cx = 10, cy = 10;
			cr->set_source_rgba(fg.get_red(), fg.get_green(), fg.get_blue(), fg.get_alpha());
			cr->set_line_width(1.8);
			cr->set_line_cap(Cairo::LINE_CAP_ROUND);
			if (App::color_theme == "light") {          // sun
				cr->arc(cx, cy, 4, 0, 2 * M_PI);
				cr->stroke();
				for (int i = 0; i < 8; ++i) {
					const double t = i * M_PI / 4;
					cr->move_to(cx + 6.5 * cos(t), cy + 6.5 * sin(t));
					cr->line_to(cx + 8.5 * cos(t), cy + 8.5 * sin(t));
				}
				cr->stroke();
			} else if (App::color_theme == "calm") {    // half-filled circle
				cr->arc(cx, cy, 7, 0, 2 * M_PI);
				cr->stroke();
				cr->arc(cx, cy, 7, M_PI / 2, 3 * M_PI / 2);
				cr->close_path();
				cr->fill();
			} else {                                    // moon
				cr->arc(cx, cy, 7, 0, 2 * M_PI);
				cr->arc_negative(cx + 4, cy - 3, 6, 2 * M_PI, 0);
				cr->set_fill_rule(Cairo::FILL_RULE_EVEN_ODD);
				cr->fill();
			}
			return true;
		});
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
		});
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
		sync_mode_buttons(synfigapp::Main::settings().get_value("pref.workspace_mode", "animation"));
		top_header->pack_end(*modes, false, false, 0);

		top_header->show_all();
		visible_vbox->pack_start(*top_header, false, false, 0);
	}

	// Authentic Toon Boom Harmony shell:
	// [Always-visible Left Tools Sidebar] | [Dockable Stage + Right Panels + Timeline] | [Always-visible Right Quick-View Sidebar]
	auto main_hbox = manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 0));

	// 1. Far-Left Vertical Harmony Tools Sidebar (always visible, official Harmony top-to-bottom order)
	{
		s_harmony_left_tool_btns.clear();
		auto left_scroll = manage(new Gtk::ScrolledWindow());
		left_scroll->set_policy(Gtk::POLICY_NEVER, Gtk::POLICY_AUTOMATIC);
		left_scroll->get_style_context()->add_class("lb-left-sidebar");
		left_scroll->set_size_request(38, -1);

		auto left_box = manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 2));
		left_box->set_margin_top(4);
		left_box->set_margin_bottom(4);
		left_box->set_margin_start(3);
		left_box->set_margin_end(3);

		struct HarmonyToolDef { const char* id; const char* tip; bool sep_after; };
		// Tooltips name the tool only; the real shortcut is read from the accel map below.
		static const HarmonyToolDef kLeftTools[] = {
			{ "normal",      N_("Transform Tool"),       false },
			{ "smooth_move", N_("Smooth Move Tool"),     false },
			{ "cutter",      N_("Cutter Tool"),          true  },
			{ "brush",       N_("Brush Tool"),           false },
			{ "draw",        N_("Draw Tool"),            false },
			{ "eraser",      N_("Eraser Tool"),          false },
			{ "fill",        N_("Fill Tool"),            false },
			{ "eyedrop",     N_("Eyedropper Tool"),         false },
			{ "gradient",    N_("Gradient Tool"),        false },
			{ "text",        N_("Text Tool"),            true  },
			{ "bline",       N_("Spline Tool"),          false },
			{ "rectangle",   N_("Rectangle Tool"),       false },
			{ "circle",      N_("Circle Tool"),          false },
			{ "polygon",     N_("Polygon Tool"),         false },
			{ "star",        N_("Star Tool"),            false },
			{ "width",       N_("Width Tool"),           false },
			{ "sketch",      N_("Sketch Tool"),          true  },
			{ "lasso",       N_("Cutout Tool"),           false },
			{ "pivot",       N_("Pivot Tool"),           false },
			{ "bone",        N_("Skeleton Tool"),        false },
			{ "deformer",    N_("Curve Deformer Tool"),  false },
			{ "scale",       N_("Scale Tool"),           false },
			{ "rotate",      N_("Rotate Tool"),          false },
			{ "mirror",      N_("Mirror Tool"),          true  },
			{ "zoom",        N_("Zoom Tool"),            false }
		};


		for (size_t i = 0; i < sizeof(kLeftTools) / sizeof(kLeftTools[0]); ++i) {
			const std::string tool_id(kLeftTools[i].id);
			auto btn = manage(new Gtk::ToggleButton());
			btn->set_relief(Gtk::RELIEF_NONE);
			btn->get_style_context()->add_class("lb-sidebar-btn");
			{
				// Show the shortcut the user can actually press, as configured in the accel map.
				Glib::ustring tip = _(kLeftTools[i].tip);
				Gtk::AccelKey key;
				if (Gtk::AccelMap::lookup_entry("<Actions>/action_group_state_manager/set-state-" + tool_id, key)
				 && key.get_key() != 0)
					tip += " (" + Gtk::AccelGroup::get_label(key.get_key(), key.get_mod()) + ")";
				btn->set_tooltip_text(tip);
			}
			if (Gtk::Image *img = HarmonyIcons::create_tool_icon_widget(tool_id, 20))
				btn->set_image(*img);
			btn->signal_toggled().connect([btn, tool_id]() {
				if (s_harmony_left_syncing) return;
				if (!btn->get_active()) {
					// Keep active tool highlighted like a radio group when clicking the already-active button
					studio::CanvasView::Handle cv(studio::App::get_selected_canvas_view());
					const char *cur = cv ? cv->get_smach().get_state_name() : nullptr;
					if (cur && tool_id == cur) {
						s_harmony_left_syncing = true;
						btn->set_active(true);
						s_harmony_left_syncing = false;
					}
					return;
				}
				if (auto sm = App::get_state_manager()) {
					if (auto act = sm->get_action_group()->get_action("set-state-" + tool_id)) {
						act->activate();
						MainWindow::sync_left_toolbar_state(tool_id);
						return;
					}
				}
				if (App::dock_toolbox) {
					App::dock_toolbox->change_state(tool_id);
				}
			});
			s_harmony_left_tool_btns[tool_id] = btn;
			left_box->pack_start(*btn, false, false, 0);
			if (kLeftTools[i].sep_after) {
				auto sep = manage(new Gtk::Separator(Gtk::ORIENTATION_HORIZONTAL));
				sep->set_margin_top(2);
				sep->set_margin_bottom(2);
				left_box->pack_start(*sep, false, false, 0);
			}
		}

		left_scroll->add(*left_box);
		left_scroll->show_all();
		main_hbox->pack_start(*left_scroll, false, false, 0);
	}

	// 2. Center Dockable Workspace Area (Camera View + Right Side Panels + Bottom Timeline)
	main_hbox->pack_start(*bin_, true, true, 0);

	// 3. Right rail: colour, library, sound, camera, particles, guides, metadata.
	//    Colour and metadata open their panels; the others open the stage's popover beside the rail.
	{
		auto right_scroll = manage(new Gtk::ScrolledWindow());
		right_scroll->set_policy(Gtk::POLICY_NEVER, Gtk::POLICY_AUTOMATIC);
		right_scroll->get_style_context()->add_class("lb-right-sidebar");

		auto right_box = manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 4));
		right_box->set_margin_top(6);
		right_box->set_margin_bottom(6);
		right_box->set_margin_start(4);
		right_box->set_margin_end(4);

		struct RailItem { const char* id; const char* label; const char* tip; const char* dock; };
		static const RailItem kRail[] = {
			{ "color",     N_("Colour"),    N_("Colours and palettes"),               "pal_edit"  },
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
			auto icon = manage(new Gtk::DrawingArea());
			icon->set_size_request(22, 22);
			icon->set_halign(Gtk::ALIGN_CENTER);
			const std::string id = item.id;
			icon->signal_draw().connect([icon, id](const Cairo::RefPtr<Cairo::Context>& cr) {
				const Gdk::RGBA fg = icon->get_style_context()->get_color(icon->get_state_flags());
				draw_rail_icon(cr, id, fg.get_red(), fg.get_green(), fg.get_blue());
				return true;
			});
			auto label = manage(new Gtk::Label(_(item.label)));
			col->pack_start(*icon, false, false, 0);
			col->pack_start(*label, false, false, 0);
			btn->add(*col);

			const std::string dock = item.dock ? item.dock : "";
			btn->signal_clicked().connect([btn, id, dock]() {
				if (!dock.empty()) {
					if (App::dock_manager)
						try { App::dock_manager->find_dockable(dock).present(); } catch (...) {}
					return;
				}
				CanvasView::LooseHandle cv = App::get_selected_canvas_view();
				Gtk::Popover* pop = cv ? cv->get_side_popover(id) : nullptr;
				if (!pop) return;
				// Borrow the stage popover, then give it back to its toolbar button when it closes
				Gtk::Widget* owner = pop->get_relative_to();
				const Gtk::PositionType owner_pos = pop->get_position();
				pop->set_relative_to(*btn);
				pop->set_position(Gtk::POS_LEFT);
				auto conn = std::make_shared<sigc::connection>();
				*conn = pop->signal_closed().connect([pop, owner, owner_pos, conn]() {
					conn->disconnect();
					if (owner) pop->set_relative_to(*owner);
					pop->set_position(owner_pos);
				});
				pop->popup();
			});
			right_box->pack_start(*btn, false, false, 0);
		}

		right_scroll->add(*right_box);
		right_scroll->show_all();
		main_hbox->pack_end(*right_scroll, false, false, 0);
	}

	main_hbox->show();
	visible_vbox->pack_end(*main_hbox, true, true, 0);
	visible_vbox->show();
	if(!App::enable_mainwin_menubar && visible_menubar) visible_menubar->hide();

	add(*visible_vbox);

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

MainWindow::~MainWindow() = default;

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
MainWindow::set_workspace_default()
{
	sync_mode_buttons("animation");
	// Harmony Default Workspace (Left Tools Sidebar & Right Quick-View Sidebar frame the window):
	// Center Camera View (74%) | Right top: Tool Properties + Colour + Library + Substitutions | Right bottom: Node View + Sets + Layers + Params
	// Full-width bottom: Timeline (primary) + Xsheet + Function + Curves + Sound + Keyframes
	std::string tpl =
	"[mainwindow|%0X|%0Y|%100x|%92y|"
		"[vert|%68y"
			"|[hor|%74x"
				"|[mainnotebook]"
				"|[vert|%48y"
					"|[book|tool_options|pal_edit|children|substitutions|coordinates|navigator|info|toolbox]"
					"|[book|node_view|groups|layers|params|history|canvases]"
				"]"
			"]"
			"|[book|timeline|xsheet|value_graph|curves|soundwave|timetrack|keyframes|breakdown|meta_data|python_console]"
		"]"
	"]";

	set_workspace_from_template(tpl);
}

void
MainWindow::set_workspace_hand_drawn()
{
	sync_mode_buttons("drawing");
	// Harmony Hand-Drawn Workspace:
	// Wide Camera View (76%) | Right: Colour + Tool Properties + Drawing Substitutions + Xsheet | Bottom: Timeline + Sound Wave
	std::string tpl =
	"[mainwindow|%0X|%0Y|%100x|%92y|"
		"[vert|%72y"
			"|[hor|%76x"
				"|[mainnotebook]"
				"|[vert|%50y"
					"|[book|pal_edit|tool_options|substitutions|children|toolbox]"
					"|[book|xsheet|layers|groups|node_view]"
				"]"
			"]"
			"|[book|timeline|soundwave|value_graph|timetrack|params]"
		"]"
	"]";

	set_workspace_from_template(tpl);
}

void
MainWindow::set_workspace_compositing()
{
	sync_mode_buttons("compositing");
	// Harmony Compositing Workspace:
	// Split Camera View + Large Node View | Right: Layer Properties (Params) + Layers | Bottom: Timeline
	std::string tpl =
	"[mainwindow|%0X|%0Y|%100x|%92y|"
		"[vert|%70y"
			"|[hor|%78x"
				"|[hor|%50x|[mainnotebook]|[book|node_view|groups]]"
				"|[vert|%50y"
					"|[book|params|tool_options|pal_edit|children|toolbox]"
					"|[book|layers|canvases|history|meta_data]"
				"]"
			"]"
			"|[book|timeline|value_graph|curves|xsheet|soundwave|timetrack]"
		"]"
	"]";

	set_workspace_from_template(tpl);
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
MainWindow::set_workspace_rig()
{
	sync_mode_buttons("rig");
	// Rig: stage | parameters and skeleton tools on top, layers and nodes below | timeline and curves
	std::string tpl =
	"[mainwindow|%0X|%0Y|%100x|%92y|"
		"[vert|%66y"
			"|[hor|%70x"
				"|[mainnotebook]"
				"|[vert|%50y"
					"|[book|params|tool_options|coordinates|toolbox]"
					"|[book|layers|node_view|groups|children]"
				"]"
			"]"
			"|[book|timeline|curves|value_graph|xsheet|keyframes]"
		"]"
	"]";

	set_workspace_from_template(tpl);
}

void
MainWindow::set_workspace_sound()
{
	sync_mode_buttons("sound");
	// Sound: stage | layers and parameters | a tall bottom with the sound wave and the timeline
	std::string tpl =
	"[mainwindow|%0X|%0Y|%100x|%92y|"
		"[vert|%52y"
			"|[hor|%74x"
				"|[mainnotebook]"
				"|[vert|%50y"
					"|[book|tool_options|params|toolbox]"
					"|[book|layers|children|groups]"
				"]"
			"]"
			"|[vert|%40y"
				"|[book|soundwave|timetrack]"
				"|[book|timeline|xsheet|keyframes|curves]"
			"]"
		"]"
	"]";

	set_workspace_from_template(tpl);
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
