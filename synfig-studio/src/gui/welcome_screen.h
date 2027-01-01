/* === S Y N F I G ========================================================= */
/*!	\file welcome_screen.h
**	\brief The welcome screen (Pérola screen 01): new project, recent scenes, this version's news
**
**	\legal
**	Copyright (c) 2026 Lullaby contributors
**
**	This file is part of Lullaby, a fork of Synfig Studio.
**
**	Lullaby is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**	\endlegal
*/

#ifndef __SYNFIG_STUDIO_WELCOME_SCREEN_H
#define __SYNFIG_STUDIO_WELCOME_SCREEN_H

#include <map>
#include <string>
#include <vector>

#include <cairomm/surface.h>
#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/drawingarea.h>
#include <gtkmm/grid.h>

namespace studio {

//! Fills the window when no scene is open: it shows at start and when the last scene closes
class WelcomeScreen : public Gtk::Box
{
public:
	WelcomeScreen();
	~WelcomeScreen() override;

	//! Reads the recent scenes again; called each time the screen shows
	void refresh();

	struct Format { const char* name; int w, h; };
	static const std::vector<Format>& formats();
	//! "Today, 03:08", "Yesterday" or "28 December", for a file's time (seconds since 1970)
	static std::string when(long long seconds, long long now);

private:
	int format_ = 0;
	int fps_ = 1;
	std::vector<Gtk::Button*> format_buttons_, fps_buttons_;
	Gtk::Grid* recent_ = nullptr;
	Glib::RefPtr<Gdk::Pixbuf> art_, logo_;
	//! Thumbnails of the recent scenes, by file; at most the six shown
	std::map<std::string, Cairo::RefPtr<Cairo::ImageSurface>> thumbs_;
	std::vector<std::string> pending_;
	sigc::connection thumb_idle_, recent_connection_;
	bool narrow_ = false;
	Gtk::Box* fps_row_ = nullptr;
	Gtk::Box* create_row_ = nullptr;
	Gtk::Button* create_ = nullptr;
	void set_narrow(bool narrow);
	static bool is_harmony(const std::string& file);

	Gtk::Widget* build_left();
	Gtk::Widget* build_right();
	void set_states();
	void create_project();
	void open_file();
	bool make_next_thumbnail();
	static Cairo::RefPtr<Cairo::ImageSurface> render_thumbnail(const std::string& file);
	static std::string thumbnail_cache(const std::string& file);
};

} // namespace studio

#endif
