/* === S Y N F I G ========================================================= */
/*!	\file mesa.h
**	\brief The bottom section of the Pérola design ("mesa"): tools, transport, time views
**
**	This file is part of Lullaby, a fork of Synfig Studio.
**	Licensed under the GNU General Public License, version 3 or later.
*/
/* ========================================================================= */

#ifndef __SYNFIG_STUDIO_MESA_H
#define __SYNFIG_STUDIO_MESA_H

#include <map>
#include <string>

#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/label.h>
#include <gtkmm/togglebutton.h>

#include <synfig/handle.h>

namespace studio {

class CanvasView;
class DockBook;

//! Bottom card of the main window: a row of tools with their names and keys and the
//! options of the current tool, a transport row (play, current frame, frame steps, time
//! view tabs, play range, loop, new keyframe) and the time views (the layout's book).
class Mesa : public Gtk::Box
{
public:
	Mesa();

	//! The time views shown under the two rows (placed by the layout, "[mesa|...]")
	void set_content(Gtk::Widget* content);
	Gtk::Widget* get_content() const { return content_; }

	//! Chooses a tool of the design ("select", "transform", "brush"...)
	void select_tool(const std::string& id);

	//! Highlights the tool of this state (Smach state name, "" for none)
	void sync_tool(const std::string& state_name);

	//! The side panel closed: if it held the Xsheet, the time views come back
	void on_side_panel_hidden();

	//! The prototype's two sizes: wide (1920) and compact (1366)
	void set_wide(bool wide);

private:
	Gtk::Box* tools_row_ = nullptr;
	Gtk::Box* options_box_ = nullptr;
	Gtk::Widget* content_ = nullptr;
	std::map<std::string, Gtk::ToggleButton*> tool_buttons_;  //!< by tool id of the design
	std::map<std::string, Gtk::ToggleButton*> view_tabs_;     //!< by dock name
	Gtk::Label* frame_ = nullptr;
	Gtk::Label* frame_total_ = nullptr;
	Gtk::Label* range_ = nullptr;
	Gtk::ToggleButton* loop_ = nullptr;
	Gtk::Widget* play_icon_ = nullptr;
	bool syncing_ = false;
	bool playing_ = false;
	struct ToolLabels { Gtk::Label* name; Gtk::Label* key; std::string label, key_text; };
	std::vector<ToolLabels> tool_labels_;
	std::vector<Gtk::Box*> fields_;          //!< label and entry of each option
	std::vector<Gtk::Widget*> wide_only_;    //!< options shown only on wide windows
	std::vector<Gtk::Widget*> lowered_;      //!< buttons aligned with the entries under their labels
	Gtk::Box* tools_bar_ = nullptr;
	Gtk::Box* bottom_space_ = nullptr;
	Gtk::Box* transport_bar_ = nullptr;
	Gtk::Box* counter_ = nullptr;
	Gtk::Box* view_tabs_box_ = nullptr;
	bool wide_ = false;
	bool collapsed_ = false;      //!< the Xsheet is beside the stage: only the two rows show
	int saved_position_ = -1;     //!< of the split above, before collapsing
	bool select_flavour_ = false; //!< Select (V) is the transform tool without its box
	int saved_bbox_style_ = -1;
	sigc::connection time_connection_;
	sigc::connection bounds_connection_;

	void build_tools_row();
	void build_transport_row();
	void on_canvas_view_focus(etl::loose_handle<CanvasView> view);
	void refresh_time();
	bool on_timer();
	void show_view(const std::string& dock);
	void sync_view_tabs();
	void set_collapsed(bool collapsed);
};

} // namespace studio

#endif
