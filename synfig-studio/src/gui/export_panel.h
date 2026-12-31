/* === S Y N F I G ========================================================= */
/*!	\file export_panel.h
**	\brief The Export panel (Pérola screen 07): kind, format, size, range, file, progress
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

#ifndef __SYNFIG_STUDIO_EXPORT_PANEL_H
#define __SYNFIG_STUDIO_EXPORT_PANEL_H

#include <memory>
#include <string>
#include <vector>

#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/drawingarea.h>
#include <gtkmm/filechoosernative.h>
#include <gtkmm/label.h>
#include <gtkmm/stack.h>
#include <gtkmm/switch.h>

#include <synfig/handle.h>
#include <synfig/filesystem.h>

namespace studio {

class AsyncRenderer;
class CanvasView;

//! Right-hand panel that exports the open scene. The scene keeps working while it renders.
class ExportPanel : public Gtk::Box
{
public:
	//! Narrower on small windows
	void set_window_width(int width);
	ExportPanel();
	~ExportPanel() override;

	//! Fills the panel from the open scene; called when the panel is shown
	void refresh();
	bool exporting() const { return bool(renderer_); }
	sigc::signal<void>& signal_close() { return signal_close_; }

	//! Kinds and formats, as the design lists them (an index into kKinds / its formats)
	struct Format { const char* name; const char* preset; const char* ext; bool alpha; bool sound; };
	static const std::vector<Format>& formats(int kind);
	//! "passeio-na-chuva" from "Passeio na chuva.sifz"
	static std::string file_stem(const std::string& scene_file);

private:
	int kind_ = 0, format_ = 0;
	int size_ = 0;                 //!< 0..2 the presets, 3 the scene's own or a custom size
	int custom_w_ = 0, custom_h_ = 0;
	int range_ = 0;                //!< 0 whole scene, 1 the loop, 2 the current frame
	std::string folder_;
	int frames_total_ = 0;
	std::string last_file_;
	bool syncing_ = false;
	bool cancelled_ = false;

	std::vector<Gtk::Button*> kind_buttons_, size_buttons_, range_buttons_;
	Gtk::Box* format_row_ = nullptr;
	std::vector<Gtk::Button*> format_buttons_;
	Gtk::Label* range_info_ = nullptr;
	Gtk::Label* file_label_ = nullptr;
	Gtk::Label* sound_info_ = nullptr;
	Gtk::Label* alpha_info_ = nullptr;
	Gtk::Switch* sound_switch_ = nullptr;
	Gtk::Switch* alpha_switch_ = nullptr;
	Gtk::Stack* bottom_ = nullptr;
	Gtk::Button* start_button_ = nullptr;
	Gtk::Label* count_ = nullptr;
	Gtk::Label* count_of_ = nullptr;
	Gtk::DrawingArea* wave_ = nullptr;
	Gtk::Label* done_file_ = nullptr;
	double progress_ = 0;

	etl::handle<AsyncRenderer> renderer_;
	Glib::RefPtr<Gtk::FileChooserNative> chooser_;
	sigc::connection progress_connection_;
	sigc::signal<void> signal_close_;

	void build();
	void pick_kind(int kind);
	void pick_format(int format);
	void rebuild_formats();
	void set_segment_states(const std::vector<Gtk::Button*>& row, int active);
	void update_texts();
	std::string output_file() const;
	void choose_folder();
	void start();
	void cancel();
	void finished(const std::string& error);
};

} // namespace studio

#endif
