/* === S Y N F I G ========================================================= */
/*!	\file docks/dock_poses.h
**	\brief Poses: every drawing swap of the scene, grouped by the part of the body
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

#ifndef __SYNFIG_STUDIO_DOCK_POSES_H
#define __SYNFIG_STUDIO_DOCK_POSES_H

#include <map>
#include <set>
#include <vector>

#include <cairomm/surface.h>
#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/checkbutton.h>
#include <gtkmm/drawingarea.h>
#include <gtkmm/label.h>
#include <gtkmm/revealer.h>
#include <gtkmm/scrolledwindow.h>
#include <gtkmm/searchentry.h>

#include <gui/docks/dock_canvasspecific.h>
#include <synfig/layer.h>
#include <synfigapp/xsheetmodel.h>

namespace studio {

/*!	Every piece of the rig that swaps drawings (hand, eyes, mouth, sleeve…), grouped by the part
**	marked on it, each with its drawings side by side. A click puts that drawing on the current
**	frame; the piece selected on the stage is highlighted, and a click on a name selects it.
*/
class Dock_Poses : public Dock_CanvasSpecific
{
public:
	Dock_Poses();
	~Dock_Poses();

protected:
	void changed_canvas_view_vfunc(etl::loose_handle<CanvasView> canvas_view) override;

private:
	struct Tile {
		synfig::String drawing;
		Gtk::Button* button = nullptr;
		Gtk::DrawingArea* picture = nullptr;
	};
	struct Piece {
		int column = -1;
		synfig::Layer::LooseHandle layer;
		synfig::String name;   //!< readable, for the search
		Gtk::Box* row = nullptr;
		Gtk::Button* title = nullptr;
		std::vector<Tile> tiles;
	};
	struct Group {
		std::string part;
		Gtk::Box* box = nullptr;
		Gtk::Revealer* revealer = nullptr;
		std::vector<int> pieces; //!< indexes into pieces_
	};

	Gtk::Box box_;
	Gtk::SearchEntry search_;
	Gtk::ScrolledWindow scroll_;
	Gtk::Box list_;
	Gtk::Label empty_;
	Gtk::CheckButton key_check_;
	Gtk::Label hint_;

	synfigapp::XsheetModel model_;
	std::vector<Piece> pieces_;
	std::vector<Group> groups_;
	std::set<std::string> collapsed_;
	std::map<std::pair<synfig::Layer*, synfig::String>, Cairo::RefPtr<Cairo::ImageSurface>> thumbs_;
	std::vector<sigc::connection> connections_;
	sigc::connection conn_thumbs_;
	bool rebuild_queued_ = false, sync_queued_ = false;

	void queue_rebuild();
	void queue_sync();
	void rebuild();
	void sync();
	void filter();
	void queue_thumbs();
	bool draw_next_thumb();
	void pick(int piece, const synfig::String& drawing);
	void select(int piece);
	int piece_of(const synfig::Layer::Handle& layer) const;
};

} // namespace studio

#endif
