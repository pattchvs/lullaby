/* === S Y N F I G ========================================================= */
/*!	\file docks/dock_soundprops.h
**	\brief The Pérola Sound screen's panel of a speech line: volume, fades, mouth detection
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

#ifndef __SYNFIG_STUDIO_DOCK_SOUNDPROPS_H
#define __SYNFIG_STUDIO_DOCK_SOUNDPROPS_H

#include <memory>
#include <vector>

#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/label.h>
#include <gtkmm/switch.h>

#include <gui/docks/dock_canvasspecific.h>
#include <synfig/layer.h>
#include <synfigapp/action.h>

namespace lullaby { class SliderRow; }

namespace studio {

//! Screen 11: the chosen sound. Volume and the fade in and out are the waypoints of its volume
//! (a fade rises from silence and falls back to it), so the file stays a Synfig file.
class Dock_SoundProps : public Dock_CanvasSpecific
{
public:
	Dock_SoundProps();
	~Dock_SoundProps();

	//! The selected sound, the one next to the lip sync, or the first of the scene
	static synfig::Layer::Handle scene_sound(etl::loose_handle<CanvasView> cv);

	//! How a sound plays, on its own time: from and to are where it starts and stops being heard
	struct Shape { double volume = 1, fade_in = 0, fade_out = 0, from = 0, to = 0; };
	static Shape read_shape(const synfig::Layer::Handle& sound);
	//! Seconds of the sound's file (or up to the end of the scene when it cannot be read)
	static double sound_length(const synfig::Layer::Handle& sound);
	//! Writes a shape as the sound's volume: one value, or waypoints with silence around it
	static void set_shape(etl::loose_handle<CanvasView> cv, const synfig::Layer::Handle& sound, Shape shape);
	//! Cuts the sound in two at a time of the scene: the second half is a new sound layer
	static synfig::Layer::Handle split(etl::loose_handle<CanvasView> cv, const synfig::Layer::Handle& sound, synfig::Time at);
	//! Stops the sound at a time of the scene
	static bool trim_end(etl::loose_handle<CanvasView> cv, const synfig::Layer::Handle& sound, synfig::Time at);
	//! Mouths from Rhubarb's cues ("0.00\tX" lines), named after the switch's own mouths
	static std::vector<std::pair<double, synfig::String>> cues_to_mouths(
		const std::string& tsv, const std::vector<synfig::String>& names);

protected:
	void changed_canvas_view_vfunc(etl::loose_handle<CanvasView> canvas_view) override;

private:
	Gtk::Box box_;
	Gtk::Label* title_ = nullptr;
	Gtk::Label* file_ = nullptr;
	Gtk::Box* body_ = nullptr;
	Gtk::Label* empty_ = nullptr;
	lullaby::SliderRow* volume_ = nullptr;
	lullaby::SliderRow* fade_in_ = nullptr;
	lullaby::SliderRow* fade_out_ = nullptr;
	Gtk::Switch* scrub_ = nullptr;
	std::vector<Gtk::Button*> languages_;
	Gtk::Button* detect_ = nullptr;
	Gtk::Label* status_ = nullptr;
	synfig::Layer::LooseHandle sound_;
	std::vector<sigc::connection> connections_;
	std::unique_ptr<synfigapp::Action::PassiveGrouper> group_;
	bool syncing_ = false, queued_ = false, detecting_ = false;

	void queue_refresh();
	void refresh();
	void set_language(const std::string& code);
	void apply_shape(Shape shape, bool done);
	void detect();
	void apply_cues(const std::string& tsv);
};

} // namespace studio

#endif
