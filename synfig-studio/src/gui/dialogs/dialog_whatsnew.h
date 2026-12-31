/* === L U L L A B Y ======================================================= */
/*!	\file dialogs/dialog_whatsnew.h
**	\brief Window with the changes of each version (T8.16)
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

#ifndef __SYNFIG_STUDIO_DIALOG_WHATSNEW_H
#define __SYNFIG_STUDIO_DIALOG_WHATSNEW_H

#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/stack.h>
#include <gtkmm/switch.h>
#include <gtkmm/window.h>
#include <cairomm/context.h>

#include <synfig/string.h>
#include <vector>

namespace studio {

//! Help > What's New (Pérola screen 12). Opens by itself in the first run of each version.
//! Deletes itself when closed.
class Dialog_WhatsNew : public Gtk::Window
{
public:
	static void open(Gtk::Window& parent);
	//! Open it only if the news of this version were not shown yet
	static void open_if_new(Gtk::Window& parent);

	//! An item of the changelog: "{icon target} **Title**: text"
	struct Item { synfig::String icon, target, title, text; };
	static Item parse_item(const synfig::String& line);
	//! The highlights of this version (the cards of the first tab)
	static std::vector<Item> highlights();
	//! The art of a highlight card ("wave", "xsheet", "nodes") in a 300 x 100 box
	static void draw_art(const Cairo::RefPtr<Cairo::Context>& cr, const synfig::String& name);

private:
	explicit Dialog_WhatsNew(Gtk::Window& parent);
	~Dialog_WhatsNew();

	void fill_older(Gtk::Box& box);
	void show_tab(int tab);
public:
	void close_and(const synfig::String& target);
private:

	static Dialog_WhatsNew* instance_;
	Gtk::Stack pages_;
	std::vector<Gtk::Button*> tabs_;
	Gtk::Switch show_switch_;
	bool closing_ = false;
	GtkEventController* keys_ = nullptr;
};

}; // END of namespace studio

#endif
