/* === S Y N F I G ========================================================= */
/*!	\file modules/mod_palette/dock_paledit.cpp
**	\brief Template File
**
**	\legal
**	Copyright (c) 2002-2005 Robert B. Quattlebaum Jr., Adrian Bentley
**	Copyright (c) 2007 Chris Moore
**	Copyright (c) 2010 Nikita Kitaev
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
#include "dock_paledit.h"

#include <errno.h>
#include <sys/stat.h>

#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/comboboxtext.h>
#include <gtkmm/entry.h>
#include <gtkmm/grid.h>
#include <gtkmm/label.h>
#include <gtkmm/menubutton.h>
#include <gtkmm/messagedialog.h>
#include <gtkmm/image.h>
#include <gtkmm/imagemenuitem.h>
#include <gtkmm/menu.h>
#include <gtkmm/popover.h>
#include <gtkmm/scrolledwindow.h>
#include <gtkmm/separator.h>
#include <gtkmm/spinbutton.h>
#include <gtkmm/stylecontext.h>

#include <gui/app.h>
#include <gui/canvasview.h>
#include <gui/dialogs/dialog_color.h>
#include <gui/localization.h>
#include <gui/widgets/widget_color.h>

#include <synfig/general.h>
#include <synfigapp/main.h>
#include <synfigapp/palettemanager.h>
#include <synfigapp/uimanager.h>

#endif

studio::Dock_PalEdit* studio::Dock_PalEdit::instance = nullptr;

/* === U S I N G =========================================================== */

using namespace synfig;
using namespace studio;

/* === M A C R O S ========================================================= */

/* === G L O B A L S ======================================================= */
/*
class studio::PaletteSettings : public synfigapp::Settings
{
	Dock_PalEdit* dialog_palette;
	synfig::String name;
public:
	PaletteSettings(Dock_PalEdit* window,const synfig::String& name):
		dialog_palette(window),
		name(name)
	{
		dialog_palette->dialog_settings.add_domain(this,name);
	}

	virtual ~PaletteSettings()
	{
		dialog_palette->dialog_settings.remove_domain(name);
	}

	virtual bool get_value(const synfig::String& key, synfig::String& value)const override
	{
		int i(atoi(key.c_str()));
		if(i<0 || i>=dialog_palette->size())
			return false;
		Color c(dialog_palette->get_color(i));
		value=strprintf("%f %f %f %f",c.get_r(),c.get_g(),c.get_b(),c.get_a());
		return true;
	}

	virtual bool set_value(const synfig::String& key,const synfig::String& value) override
	{
		int i(atoi(key.c_str()));
		if(i<0)
			return false;
		if(i>=dialog_palette->size())
			dialog_palette->palette_.resize(i+1);
		float r,g,b,a;
		if(!strscanf(value,"%f %f %f %f",&r,&g,&b,&a))
			return false;
		dialog_palette->set_color(Color(r,g,b,a),i);
		return true;
	}

	virtual KeyList get_key_list()const override
	{
		synfigapp::Settings::KeyList ret(synfigapp::Settings::get_key_list());

		int i;
		for(i=0;i<dialog_palette->size();i++)
			ret.push_back(strprintf("%03d",i));
		return ret;
	}
};
*/
/* === P R O C E D U R E S ================================================= */

/* === M E T H O D S ======================================================= */

Dock_PalEdit::Dock_PalEdit():
	Dockable("pal_edit",_("Colour"),"palette_icon"),
	//palette_settings(new PaletteSettings(this,"colors")),
	table(2,2,false)
{
	if (instance) {
		synfig::warning("Dock_PalEdit: only one instance should exist.");
		return;
	}
	instance = this;
	
	// Make Colour View toolbar buttons compact like Toon Boom Harmony
	get_style_context()->add_class("synfigstudio-efficient-workspace");
	get_style_context()->add_class("lb-colour-view");

	action_group=Gtk::ActionGroup::create("action_group_pal_edit");
	action_group->add(Gtk::Action::create_with_icon_name(
		"palette-add-color",
		"list-add",
		_("Add Color"),
		_("Add current fill color\nto the palette")
	),
		sigc::mem_fun(
			*this,
			&Dock_PalEdit::on_add_pressed
		)
	);
	action_group->add(Gtk::Action::create_with_icon_name(
		"palette-add-from-clipboard",
		"hex_icon",
		_("Add clipboard color"),
		_("Add hex color from clipboard")
	),
		sigc::mem_fun(
			*this,
			&Dock_PalEdit::add_from_clipboard
		)
	);
	action_group->add(Gtk::Action::create_with_icon_name(
		"palette-save",
		"document-save",
		_("Save palette"),
		_("Save the current palette")
	),
		sigc::mem_fun(
			*this,
			&Dock_PalEdit::on_save_pressed
		)
	);
	action_group->add(Gtk::Action::create_with_icon_name(
		"palette-load",
		"document-open",
		_("Open a palette"),
		_("Open a saved palette")
	),
		sigc::mem_fun(
			*this,
			&Dock_PalEdit::on_open_pressed
		)
	);
	action_group->add(Gtk::Action::create_with_icon_name(
		"palette-set-default",
		"view-refresh",
		_("Load default"),
		_("Load default palette")
	),
		sigc::mem_fun(
			*this,
			&Dock_PalEdit::set_default_palette
		)
	);


	App::ui_manager()->insert_action_group(action_group);

    Glib::ustring ui_info =
	"<ui>"
	"	<toolbar action='toolbar-palette'>"
	"	<toolitem action='palette-add-color' />"
	"	<toolitem action='palette-add-from-clipboard' />"
	"	<toolitem action='palette-save' />"
	"	<toolitem action='palette-load' />"
	"	<toolitem action='palette-set-default' />"
	"	</toolbar>"
	"</ui>"
	;

	App::ui_manager()->add_ui_from_string(ui_info);

	if (Gtk::Toolbar* toolbar = dynamic_cast<Gtk::Toolbar*>(App::ui_manager()->get_widget("/toolbar-palette"))) {
		set_toolbar(*toolbar);
	}

	/*
	add_button(
		"list-add",
		_("Add current outline color\nto the palette")
	)->signal_clicked().connect(
		sigc::mem_fun(
			*this,
			&Dock_PalEdit::on_add_pressed
		)
	);
	*/

	Gtk::Box* root_vbox = manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 4));
	root_vbox->set_border_width(2);

	// T8.5 Harmony Palette Manager bar + GTK 4-safe Palette Operations Popover
	{
		Gtk::Box* top_row = manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 3));
		Gtk::ComboBoxText* pal_combo = manage(new Gtk::ComboBoxText());
		Gtk::ComboBoxText* filter_cb = manage(new Gtk::ComboBoxText());
		filter_cb->append("0", _("All Palettes"));
		filter_cb->append("1", _("Colour Palettes"));
		filter_cb->append("2", _("Pencil Textures"));
		filter_cb->set_active(0);

		Gtk::ComboBoxText* disp_cb = manage(new Gtk::ComboBoxText());
		disp_cb->append("0", _("Swatch View"));
		disp_cb->append("1", _("List View"));
		disp_cb->append("2", _("RGB Values"));
		disp_cb->set_active(0);

		Gtk::Button* up_btn = manage(new Gtk::Button("↑"));
		up_btn->set_tooltip_text(_("Move palette higher in priority order"));
		Gtk::Button* down_btn = manage(new Gtk::Button("↓"));
		down_btn->set_tooltip_text(_("Move palette lower in priority order"));

		Gtk::MenuButton* ops_btn = manage(new Gtk::MenuButton());
		ops_btn->set_label(_("Palette Ops..."));
		Gtk::Popover* ops_pop = manage(new Gtk::Popover(*ops_btn));
		ops_btn->set_popover(*ops_pop);

		auto sync_palette_view = [this, pal_combo, filter_cb]() {
			synfigapp::PaletteManager& pm = synfigapp::PaletteManager::instance();
			const synfigapp::PaletteFilterMode fm =
				static_cast<synfigapp::PaletteFilterMode>(std::max(0, filter_cb->get_active_row_number()));
			std::vector<synfigapp::HarmonyPalette> list = pm.list_palettes(fm);
			pal_combo->remove_all();
			for (size_t i = 0; i < list.size(); ++i)
				pal_combo->append(list[i].palette_id, list[i].name);
			if (!pm.active_palette_id().empty())
				pal_combo->set_active_id(pm.active_palette_id());
			else if (!list.empty())
				pal_combo->set_active(0);

			if (const synfigapp::HarmonyPalette* cur = pm.find_palette(pm.active_palette_id())) {
				synfig::Palette sp;
				for (size_t i = 0; i < cur->swatches.size(); ++i)
					sp.push_back(synfig::PaletteItem(cur->swatches[i].color, cur->swatches[i].name));
				if (!sp.empty()) {
					palette_ = sp;
					design_colours_ = default_size_ = 0;
					refresh();
				}
			}
		};

		pal_combo->signal_changed().connect([this, pal_combo]() {
			synfig::String pid = pal_combo->get_active_id();
			if (pid.empty()) return;
			synfigapp::PaletteManager& pm = synfigapp::PaletteManager::instance();
			pm.set_active_palette_id(pid);
			if (const synfigapp::HarmonyPalette* cur = pm.find_palette(pid)) {
				synfig::Palette sp;
				for (size_t i = 0; i < cur->swatches.size(); ++i)
					sp.push_back(synfig::PaletteItem(cur->swatches[i].color, cur->swatches[i].name));
				if (!sp.empty()) {
					palette_ = sp;
					design_colours_ = default_size_ = 0;
					refresh();
				}
			}
		});
		filter_cb->signal_changed().connect([sync_palette_view]() { sync_palette_view(); });
		disp_cb->signal_changed().connect([disp_cb]() {
			synfigapp::PaletteManager::instance().set_display_mode(
				static_cast<synfigapp::SwatchDisplayMode>(std::max(0, disp_cb->get_active_row_number())));
		});
		up_btn->signal_clicked().connect([sync_palette_view]() {
			synfigapp::PaletteManager& pm = synfigapp::PaletteManager::instance();
			if (pm.move_palette_order(pm.active_palette_id(), -1))
				sync_palette_view();
		});
		down_btn->signal_clicked().connect([sync_palette_view]() {
			synfigapp::PaletteManager& pm = synfigapp::PaletteManager::instance();
			if (pm.move_palette_order(pm.active_palette_id(), +1))
				sync_palette_view();
		});

		// Build Palette Operations & Colour Space Popover
		Gtk::Grid* og = manage(new Gtk::Grid());
		og->set_border_width(8);
		og->set_row_spacing(4);
		og->set_column_spacing(6);
		int r = 0;

		Gtk::Entry* name_en = manage(new Gtk::Entry());
		name_en->set_placeholder_text(_("New / Clone / Rename name"));
		og->attach(*name_en, 0, r++, 2, 1);

		Gtk::Button* new_col_btn = manage(new Gtk::Button(_("New Colour Palette")));
		Gtk::Button* new_tex_btn = manage(new Gtk::Button(_("New Pencil Texture Palette")));
		Gtk::Button* clone_btn   = manage(new Gtk::Button(_("Clone Palette (Keep IDs)")));
		Gtk::Button* dup_btn     = manage(new Gtk::Button(_("Duplicate Palette (New IDs)")));
		Gtk::Button* ren_btn     = manage(new Gtk::Button(_("Rename Palette")));
		Gtk::Button* rem_btn     = manage(new Gtk::Button(_("Remove Palette")));
		Gtk::Button* sel_btn     = manage(new Gtk::Button(_("Create Palette from Selection")));
		Gtk::Button* bind_btn    = manage(new Gtk::Button(_("Bind Scene Colour IDs")));
		Gtk::Button* over_btn    = manage(new Gtk::Button(_("Apply Whole Palette Override")));
		Gtk::SpinButton* fade_sp = manage(new Gtk::SpinButton(Gtk::Adjustment::create(0.5, 0.0, 1.0, 0.05, 0.1), 0.05, 2));
		Gtk::Button* fade_btn    = manage(new Gtk::Button(_("Fade to Cloned Palette")));
		Gtk::Button* opt_c_btn   = manage(new Gtk::Button(_("Optimize Colours (Unused/Dup)")));
		Gtk::Button* opt_p_btn   = manage(new Gtk::Button(_("Optimize Palettes")));

		Gtk::ComboBoxText* cs_cb = manage(new Gtk::ComboBoxText());
		cs_cb->append("0", _("Space: sRGB"));
		cs_cb->append("1", _("Space: Linear Rec.709"));
		cs_cb->append("2", _("Space: Rec.2020"));
		cs_cb->append("3", _("Space: ACEScg"));
		cs_cb->append("4", _("Space: Display P3"));
		cs_cb->set_active(static_cast<int>(synfigapp::ColourSpaceManager::instance().get_working_space()));

		Gtk::ComboBoxText* bd_cb = manage(new Gtk::ComboBoxText());
		bd_cb->append("8",  _("8-bit"));
		bd_cb->append("16", _("16-bit"));
		bd_cb->append("32", _("32-bit float"));
		bd_cb->set_active_id("16");

		new_col_btn->signal_clicked().connect([name_en, sync_palette_view]() {
			synfigapp::PaletteManager::instance().create_palette(name_en->get_text(), synfigapp::PALETTE_COLOUR);
			sync_palette_view();
		});
		new_tex_btn->signal_clicked().connect([name_en, sync_palette_view]() {
			synfigapp::PaletteManager::instance().create_palette(name_en->get_text(), synfigapp::PALETTE_PENCIL_TEXTURE);
			sync_palette_view();
		});
		clone_btn->signal_clicked().connect([name_en, sync_palette_view]() {
			synfigapp::PaletteManager& pm = synfigapp::PaletteManager::instance();
			synfig::String cid = pm.clone_palette(pm.active_palette_id(), name_en->get_text());
			if (!cid.empty()) pm.set_active_palette_id(cid);
			sync_palette_view();
		});
		dup_btn->signal_clicked().connect([name_en, sync_palette_view]() {
			synfigapp::PaletteManager& pm = synfigapp::PaletteManager::instance();
			synfig::String did = pm.duplicate_palette(pm.active_palette_id(), name_en->get_text());
			if (!did.empty()) pm.set_active_palette_id(did);
			sync_palette_view();
		});
		ren_btn->signal_clicked().connect([name_en, sync_palette_view]() {
			synfigapp::PaletteManager& pm = synfigapp::PaletteManager::instance();
			pm.rename_palette(pm.active_palette_id(), name_en->get_text());
			sync_palette_view();
		});
		rem_btn->signal_clicked().connect([sync_palette_view]() {
			synfigapp::PaletteManager& pm = synfigapp::PaletteManager::instance();
			pm.remove_palette(pm.active_palette_id(), false);
			sync_palette_view();
		});
		sel_btn->signal_clicked().connect([name_en, sync_palette_view]() {
			if (CanvasView::Handle cv = App::get_selected_canvas_view()) {
				synfigapp::SelectionManager::LayerList sl = cv->get_selection_manager()->get_selected_layers();
				std::vector<synfig::Layer::Handle> layers(sl.begin(), sl.end());
				synfigapp::PaletteManager::instance().create_palette_from_selection(layers, name_en->get_text());
				sync_palette_view();
			}
		});
		bind_btn->signal_clicked().connect([]() {
			if (CanvasView::Handle cv = App::get_selected_canvas_view()) {
				synfigapp::PaletteManager& pm = synfigapp::PaletteManager::instance();
				pm.bind_canvas_to_palette(cv->canvas_interface(), pm.active_palette_id());
			}
		});
		over_btn->signal_clicked().connect([]() {
			if (CanvasView::Handle cv = App::get_selected_canvas_view()) {
				synfigapp::PaletteManager& pm = synfigapp::PaletteManager::instance();
				pm.apply_palette_override(cv->canvas_interface(), pm.active_palette_id(), cv->get_time());
			}
		});
		fade_btn->signal_clicked().connect([fade_sp]() {
			if (CanvasView::Handle cv = App::get_selected_canvas_view()) {
				synfigapp::PaletteManager& pm = synfigapp::PaletteManager::instance();
				if (const synfigapp::HarmonyPalette* cur = pm.find_palette(pm.active_palette_id())) {
					if (!cur->clone_of_id.empty())
						pm.fade_to_palette(cv->canvas_interface(), cur->clone_of_id, cur->palette_id, fade_sp->get_value(), cv->get_time());
				}
			}
		});
		opt_c_btn->signal_clicked().connect([sync_palette_view]() {
			if (CanvasView::Handle cv = App::get_selected_canvas_view()) {
				synfigapp::PaletteManager& pm = synfigapp::PaletteManager::instance();
				pm.optimize_colors(cv->canvas_interface(), pm.active_palette_id(), true, true);
				sync_palette_view();
			}
		});
		opt_p_btn->signal_clicked().connect([sync_palette_view]() {
			if (CanvasView::Handle cv = App::get_selected_canvas_view()) {
				synfigapp::PaletteManager::instance().optimize_palettes(cv->canvas_interface(), true, true);
				sync_palette_view();
			}
		});
		auto apply_cs = [cs_cb, bd_cb]() {
			const synfigapp::WorkingColorSpace cs =
				static_cast<synfigapp::WorkingColorSpace>(std::max(0, cs_cb->get_active_row_number()));
			const int bd_i = std::atoi(bd_cb->get_active_id().c_str());
			const synfigapp::SceneBitDepth bd = (bd_i == 8) ? synfigapp::BIT_DEPTH_8
			                                  : (bd_i == 32 ? synfigapp::BIT_DEPTH_32 : synfigapp::BIT_DEPTH_16);
			synfig::Canvas::Handle c;
			if (CanvasView::Handle cv = App::get_selected_canvas_view())
				c = cv->get_canvas();
			synfigapp::ColourSpaceManager::apply_to_canvas(c, cs, bd);
		};
		cs_cb->signal_changed().connect(apply_cs);
		bd_cb->signal_changed().connect(apply_cs);

		og->attach(*new_col_btn, 0, r, 1, 1); og->attach(*new_tex_btn, 1, r++, 1, 1);
		og->attach(*clone_btn,   0, r, 1, 1); og->attach(*dup_btn,     1, r++, 1, 1);
		og->attach(*ren_btn,     0, r, 1, 1); og->attach(*rem_btn,     1, r++, 1, 1);
		og->attach(*sel_btn,     0, r++, 2, 1);
		og->attach(*bind_btn,    0, r, 1, 1); og->attach(*over_btn,    1, r++, 1, 1);
		og->attach(*fade_sp,     0, r, 1, 1); og->attach(*fade_btn,    1, r++, 1, 1);
		og->attach(*opt_c_btn,   0, r, 1, 1); og->attach(*opt_p_btn,   1, r++, 1, 1);
		og->attach(*cs_cb,       0, r, 1, 1); og->attach(*bd_cb,       1, r++, 1, 1);
		og->show_all();
		ops_pop->add(*og);

		top_row->pack_start(*pal_combo, true, true, 0);
		top_row->pack_start(*up_btn, false, false, 0);
		top_row->pack_start(*down_btn, false, false, 0);
		top_row->pack_start(*ops_btn, false, false, 0);

		Gtk::Box* sub_row = manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 3));
		sub_row->pack_start(*filter_cb, true, true, 0);
		sub_row->pack_start(*disp_cb, true, true, 0);

		root_vbox->pack_start(*top_row, false, false, 0);
		root_vbox->pack_start(*sub_row, false, false, 0);
		sync_palette_view();
	}

	root_vbox->pack_start(table, true, true, 0);
	add(*root_vbox);
	table.set_homogeneous(true);

	set_default_palette();

	show_all_children();
}

Dock_PalEdit::~Dock_PalEdit()
{
	instance = nullptr;
	//delete palette_settings;

}

void
Dock_PalEdit::set_palette(const synfig::Palette& x)
{
	palette_=x;
	refresh();
}

void
Dock_PalEdit::on_add_pressed()
{
	add_color(synfigapp::Main::get_fill_color());
}

void
Dock_PalEdit::on_save_pressed()
{
	// it would be nice to have initial spal file name same as current canvas name, 
	// use "My Palette" as temporary spal file name as a hack.
	//synfig::String filename = selected_instance->get_file_name();
	synfig::filesystem::Path filename("My Palette");
	while (App::dialog_save_file_spal(_("Please choose a file name"), filename, ANIMATION_DIR_PREFERENCE))
	{
		// If the filename still has wildcards, then we should
		// continue looking for the file we want
		if (filename.filename().u8string().find('*') != std::string::npos) {
			continue;
		}

		{
#if _WIN32
			struct _stat s;
			int stat_return = _wstat(filename.c_str(), &s);
#else
			struct stat s;
			int stat_return = stat(filename.c_str(), &s);
#endif

			// if stat() fails with something other than 'file doesn't exist', there's been a real
			// error of some kind.  let's give up now and ask for a new path.
			if (stat_return == -1 && errno != ENOENT)
			{
				perror(filename.u8_str());
				std::string msg(synfig::strprintf(_("Unable to check whether '%s' exists."), filename.c_str()));
				App::dialog_message_1b("ERROR", msg, "details", _("Close"));
				continue;
			}

			// if the file exists and the user doesn't want to overwrite it, keep prompting for a filename
			std::string message = synfig::strprintf(_("A file named \"%s\" already exists. "
							"Do you want to replace it?"),
							filename.filename().u8_str());

			std::string details = synfig::strprintf(_("The file already exists in \"%s\". "
							"Replacing it will overwrite its contents."),
							filename.parent_path().filename().u8_str());

			if ((stat_return == 0) && !App::dialog_message_2b(
				message,
				details,
				Gtk::MESSAGE_QUESTION,
				_("Use Another Name…"),
				_("Replace"))
			)
				continue;
		}
		try {
			palette_.save_to_file(filename);
		} catch (const std::string& err) {
			synfig::error(err);
			App::dialog_message_1b("ERROR", err, "details", _("Close"));
		}
		return;
	}
}

void
Dock_PalEdit::on_open_pressed()
{
	synfig::filesystem::Path filename("*.spal");
	while(App::dialog_open_file_spal(_("Please select a palette file"), filename, ANIMATION_DIR_PREFERENCE))
	{
		// If the filename still has wildcards, then we should
		// continue looking for the file we want
		if (filename.u8string().find('*') != std::string::npos) {
			continue;
		}

		try	{
			palette_=synfig::Palette::load_from_file(filename);
			design_colours_ = default_size_ = 0;
		} catch (const std::string& err) {
			App::get_ui_interface()->error(err);
			break;
		} catch (...) {
			App::get_ui_interface()->error(std::string(_("Unable to open file")) + " " + _("Unknown error"));
			break;
		}
		break;
	}
	refresh();
}

static Gtk::MenuItem*
image_menu_item(const std::string& icon_name, const Glib::ustring& label_text, bool mnemonic = false)
{
	Gtk::Image* icon = Gtk::manage(new Gtk::Image());
	icon->set_from_icon_name(icon_name, Gtk::BuiltinIconSize::ICON_SIZE_BUTTON);
	Gtk::MenuItem* item = Gtk::manage(new Gtk::ImageMenuItem(*icon, label_text, mnemonic));
	item->show_all();
	return item;
}

void
Dock_PalEdit::show_menu(int i)
{
	Gtk::Menu* menu(manage(new Gtk::Menu()));
	menu->signal_hide().connect(sigc::bind(sigc::ptr_fun(&delete_widget), menu));

	Gtk::MenuItem *item = image_menu_item("type_color_icon", _("_Color"), true);
	item->signal_activate().connect(
		sigc::bind(
			sigc::mem_fun(*this,&studio::Dock_PalEdit::edit_color),
			i ));
	menu->append(*item);

	item = image_menu_item("hex_icon", _("Copy hex color code"));
	item->signal_activate().connect(
		sigc::bind(
			sigc::mem_fun(*this,&studio::Dock_PalEdit::copy_color),
			i ));
	item->show_all();
	menu->append(*item);

	item = image_menu_item("edit-delete", _("_Delete"), true);
	item->signal_activate().connect(
		sigc::bind(
			sigc::mem_fun(*this,&studio::Dock_PalEdit::erase_color),
			i ));
	menu->append(*item);

	item = image_menu_item("type_color_icon", _("Apply to selected layer"), true);
	item->signal_activate().connect(
		sigc::bind(
			sigc::mem_fun(*this, &studio::Dock_PalEdit::apply_color_to_selected_layer),
			i ));
	menu->append(*item);

	item = Gtk::manage(new Gtk::MenuItem(_("Rename"), true));
	item->signal_activate().connect(
		sigc::bind(
			sigc::mem_fun(*this, &studio::Dock_PalEdit::rename_color),
			i ));
	item->show_all();
	menu->append(*item);

#if GTK_CHECK_VERSION(3, 22, 0)
	menu->popup_at_pointer(nullptr);
#else
	menu->popup(3, gtk_get_current_event_time());
#endif
}

int
Dock_PalEdit::add_color(const synfig::Color& x)
{
	// Check for duplicate color addition to trigger confirmation dialog
	if (palette_.is_color_present(x) && !confirm_duplicate_color_addition())
		return -1;

	palette_.push_back(x);
	signal_changed()();
	refresh();
	return size()-1;
}

bool
Dock_PalEdit::check_hex_format(const std::string& hexcolor)
{
	const int strsize = hexcolor.size();

	// Check size is correct for the format: #ffffff or #fff or #f
	// these are the sizes supported by Color::set_hex()
	if (strsize != 7 && strsize != 4 && strsize != 2)
		return false;

	// Check if first character is a # for the correct format
	if (hexcolor[0] != '#')
		return false;

	// Checking if all characters are between 0-F uppercase or lowercase in ascii
	for (int i=1; i < strsize; ++i)
		if (!std::isxdigit(hexcolor[i]))
			return false;

	return true;
}

void
Dock_PalEdit::add_from_clipboard()
{
	Glib::RefPtr<Gtk::Clipboard> refClipboard = Gtk::Clipboard::get();
	std::string hexcolor = refClipboard->wait_for_text();

	// Clipboard is in hexformat. Add the color.
	if (check_hex_format(hexcolor)) {
		hexcolor = hexcolor.substr(1, 6);
		
		synfig::Color col;
		col.set_hex(hexcolor);
		col.set_a(1.0f);

		// Check for duplicate color addition to trigger confirmation dialog
		if (palette_.is_color_present(col) && !confirm_duplicate_color_addition())
			return;

		palette_.push_back(col);
		signal_changed()();
		refresh();
	}
}

void
Dock_PalEdit::copy_color(int i)
{
	if (i < 0 || i >= palette_.size()) {
		synfig::error(_("Trying to get hex code from an invalid index for the palette: %i"), i);
		return;
	}
	// Taking first 7 characters of the color string as they contain the formatted #hexadecimal color
	Glib::RefPtr<Gtk::Clipboard> refClipboard = Gtk::Clipboard::get();
	refClipboard->set_text(palette_[i].color.get_string().substr(0, 7));
}

void
Dock_PalEdit::set_color(synfig::Color x, int i)
{
	// Check for duplicate color addition to trigger confirmation dialog
	if (palette_.is_color_present(x) && !confirm_duplicate_color_addition())
		return;

	palette_[i].color=x;
	signal_changed()();
	refresh();
}

Color
Dock_PalEdit::get_color(int i)const
{
	return palette_[i].color;
}

void
Dock_PalEdit::erase_color(int i)
{
	palette_.erase(palette_.begin()+i);
	signal_changed()();
	refresh();
}

void
Dock_PalEdit::refresh()
{
	const int width(12);

	// Free table children from memory
	std::vector<Widget*> children = table.get_children();
	for(Widget* child : children)
		delete child;

	// Clear the table
	table.foreach(sigc::mem_fun(table,&Gtk::Table::remove));

	for(int i=0;i<size();i++)
	{
		Widget_Color* widget_color(manage(new Widget_Color()));
		widget_color->set_value(get_color(i));
		widget_color->set_size_request(12,12);
		if (!palette_[i].name.empty())
			widget_color->set_tooltip_text(strprintf(_("%s"), palette_[i].name.c_str()));
		widget_color->signal_activate().connect(
			sigc::bind(
				sigc::mem_fun(*this,&studio::Dock_PalEdit::select_fill_color),
				i
			)
		);
		widget_color->signal_middle_click().connect(
			sigc::bind(
				sigc::mem_fun(*this,&studio::Dock_PalEdit::select_outline_color),
				i
			)
		);
		widget_color->signal_right_click().connect(
			sigc::bind(
				sigc::mem_fun(*this,&studio::Dock_PalEdit::show_menu),
				i
			)
		);
		int c(i%width),r(i/width);
		table.attach(*widget_color, c, c+1, r, r+1, Gtk::EXPAND|Gtk::FILL, Gtk::EXPAND|Gtk::FILL, 0, 0);
	}
	table.show_all();
	queue_draw();
}


void
Dock_PalEdit::edit_color(int i)
{
	App::dialog_color->reset();
	App::dialog_color->set_color(get_color(i));
	App::dialog_color->signal_edited().connect(
		sigc::bind(
			sigc::mem_fun(*this,&studio::Dock_PalEdit::set_color),
			i
		)
	);
	App::dialog_color->present();
}

void
Dock_PalEdit::rename_color(int i)
{
	String new_name = palette_[i].name;
	while (open_dialog_rename_color(i, new_name))
	{
		new_name = trim(new_name);

		// Check if name already exists
		if (new_name.empty() || !palette_.is_color_present(new_name)) {
			palette_[i].name = new_name;
			refresh();
			return;
		}

		App::dialog_message_1b("ERROR",
							   _("Color name already exists"),
							   strprintf(_("The color name '%s' already exists in this palette.\n"
										   "Please choose another name."),
										 new_name.c_str()),
							   _("OK"));
	}
}

void
Dock_PalEdit::select_fill_color(int i)
{
	synfigapp::Main::set_fill_color(get_color(i));
}

void
Dock_PalEdit::select_outline_color(int i)
{
	synfigapp::Main::set_outline_color(get_color(i));
}

void
Dock_PalEdit::apply_color_to_selected_layer(int i) const
{
	Color color = get_color(i);

	CanvasView::Handle canvas_view = App::get_selected_canvas_view();
	if (!canvas_view)
		return;
	etl::handle<Instance> instance = canvas_view->get_instance();
	if (!instance)
		return;

	// Get ALL selected layers
	synfigapp::SelectionManager::LayerList layers = canvas_view->get_selection_manager()->get_selected_layers();
	if (layers.empty())
		return;

	synfigapp::Action::PassiveGrouper group(instance.get(), _("Apply palette color"));

	for (const synfig::Layer::Handle& layer : layers) {
		if (!layer)
			continue;

		synfig::ValueBase color_param = layer->get_param("color");
		if (color_param.get_type() == type_nil)
			continue;

		synfig::Canvas::Handle canvas = layer->get_canvas();
		synfigapp::Action::Handle action = synfigapp::Action::create("LayerParamSet");
		if (!action)
			continue;

		action->set_param("canvas", canvas);
		action->set_param("canvas_interface", canvas_view->canvas_interface());
		action->set_param("layer", layer);
		action->set_param("param", std::string("color"));
		action->set_param("new_value", synfig::ValueBase(color));

		if (!action->is_ready())
			continue;

		instance->perform_action(action);
	}
}

void
Dock_PalEdit::set_default_palette()
{
	// Lullaby: the colours of the Pérola design (screen 06) first, then Synfig's ramps
	palette_.clear();
	static const char* kDesign[] = { "#D94F45", "#F7E7CF", "#F0B035", "#D8922A", "#CF8C5E", "#B87449",
	                                 "#35211F", "#3B2E4A", "#D9483B", "#A93228", "#E6EAE8", "#5E94A3" };
	for (const char* hex : kDesign) {
		Gdk::RGBA rgba(hex);
		palette_.push_back(App::get_selected_canvas_gamma().apply(
			Color(rgba.get_red(), rgba.get_green(), rgba.get_blue(), 1.0)));
	}
	design_colours_ = palette_.size();
	int width=12;


	// Greys
	palette_.push_back(Color::alpha());
	for(int i=0;i<width-1;i++)
	{
		Color c(
			float(i)/(float)(width-2),
			float(i)/(float)(width-2),
			float(i)/(float)(width-2)
		);
		palette_.push_back(c);
	}

	// Tans
	for(int i=0;i<width;i++)
	{
		float x(float(i)/(float)(width-1));
		const Color tan1(0.2,0.05,0);
		const Color tan2(0.85,0.64,0.20);

		palette_.push_back(Color::blend(tan2,tan1,x));
	}

	// Solids
	palette_.push_back(Color::red());
	palette_.push_back(Color(1.0f,0.25f,0.0f));	// Orange
	palette_.push_back(Color::yellow());
	palette_.push_back(Color(0.25f,1.00f,0.0f));	// yellow-green
	palette_.push_back(Color::green());
	palette_.push_back(Color(0.0f,1.00f,0.25f));	// green-blue
	palette_.push_back(Color::cyan());
	palette_.push_back(Color(0.0f,0.25f,1.0f));	// Sea Blue
	palette_.push_back(Color::blue());
	palette_.push_back(Color(0.25f,0.0f,1.0f));
	palette_.push_back(Color::magenta());
	palette_.push_back(Color(1.0f,0.0f,0.25f));


	const int levels(3);

	// Colors
	for(int j=0;j<levels;j++)
	for(int i=0;i<width;i++)
	{
		Color c(Color::red());
		c.set_hue(c.get_hue()-Angle::rot(float(i)/(float)(width)));
		c=c.clamped();
		float s(float(levels-j)/float(levels));
		s*=s;
		c.set_r(c.get_r()*s);
		c.set_g(c.get_g()*s);
		c.set_b(c.get_b()*s);
		palette_.push_back(c);
	}


	/*
	const int levels(3);

	for(int i=0;i<levels*levels*levels;i++)
	{
		Color c(
			float(i%levels)/(float)(levels-1),
			float(i/levels%levels)/(float)(levels-1),
			float(i/(levels*levels))/(float)(levels-1)
		);
		palette_.push_back(c);
	}
	*/
	refresh();
	default_size_ = palette_.size();
}

int
Dock_PalEdit::size()const
{
	return palette_.size();
}

bool
Dock_PalEdit::confirm_duplicate_color_addition() const
{
	return App::get_ui_interface()->confirmation(
			_("The color already exists in the palette."),
			_("Do you want to add the color again"),
			_("Add"),
			_("Cancel")
		) == synfigapp::UIInterface::RESPONSE_OK;
}

bool
Dock_PalEdit::open_dialog_rename_color(int i, String& new_name)
{
	const synfig::Color& color = palette_[i].color;
	const synfig::String& current_name = palette_[i].name;

	Gtk::MessageDialog dialog(
		*App::main_window,
		_("Set Palette Color Name"),
		false,
		Gtk::MESSAGE_QUESTION,
		Gtk::BUTTONS_NONE,
		true
		);

	Gtk::Grid* grid = manage (new Gtk::Grid());
	dialog.get_content_area()->pack_start(*grid);
	dialog.add_button(_("Cancel"), Gtk::RESPONSE_CANCEL);
	Gtk::Button* rename_button = dialog.add_button(_("Rename"), Gtk::RESPONSE_OK);

	dialog.set_default_response(Gtk::RESPONSE_OK);


	const int DIALOG_ENTRY_MARGIN = 18;
	const int GRID_COL_SPACING = 6;

	Gtk::Label* label = manage (new Gtk::Label(_("New color name")));
	// label->set_margin_start(DIALOG_ENTRY_MARGIN);

	Gtk::Label* error_label = manage (new Gtk::Label());
	error_label->get_style_context()->add_class("error");
	error_label->set_line_wrap_mode(Pango::WRAP_WORD);
	error_label->set_line_wrap();

	Gtk::Entry* entry = manage(new Gtk::Entry());
	entry->set_text(current_name);
	std::string tooltip;
	if (current_name.empty())
		tooltip = _("This color is currently unnamed");
	else
		tooltip = strprintf(_("Current color name: %s"), current_name.c_str());
	entry->set_tooltip_text(tooltip);
	entry->set_placeholder_text(current_name);
	// entry->set_margin_end(DIALOG_ENTRY_MARGIN);
	entry->set_activates_default(true);
	entry->set_hexpand(TRUE);
	entry->set_halign(Gtk::ALIGN_FILL);

	Widget_Color* widget_color = Gtk::manage(new Widget_Color());
	widget_color->set_value(color);
	widget_color->set_size_request(18, -1);

	grid->set_margin_start(DIALOG_ENTRY_MARGIN);
	grid->set_margin_end(DIALOG_ENTRY_MARGIN);
	grid->set_column_spacing(6);
	grid->attach(*widget_color, 0, 0, 1, 1);
	grid->attach(*label, 1, 0, 1, 1);
	grid->attach(*entry, 2, 0, 1, 1);
	grid->attach(*error_label, 0, 1, 3, 1);

	grid->show_all();

	std::function<void()> validate_entry = sigc::track_obj([&]() {
		const String proposed_name = synfig::trim(entry->get_text());
		bool enable_ok = true;
		String error_text;

		if (proposed_name == current_name) {
			enable_ok = false;
		} else if (!proposed_name.empty() && palette_.is_color_present(proposed_name)) {
			enable_ok = false;
			error_text = _("Color name already exists.");
		}
		rename_button->set_sensitive(enable_ok);
		error_label->set_text(error_text);
	}, dialog);

	entry->signal_changed().connect(validate_entry);
	entry->signal_activate().connect(sigc::bind(sigc::mem_fun(dialog, &Gtk::Dialog::response), Gtk::RESPONSE_OK));

	validate_entry();

	dialog.show();

	if (dialog.run() != Gtk::RESPONSE_OK)
		return false;

	new_name = entry->get_text();

	return true;
}
