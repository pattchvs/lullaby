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
#include <memory>
#include <string>

#include <gtkmm/box.h>
#include <gtkmm/entry.h>
#include <gtkmm/filechoosernative.h>
#include <gtkmm/button.h>
#include <gtkmm/label.h>
#include <gtkmm/togglebutton.h>

#include <synfig/handle.h>

namespace studio {

class SoundRecorder;

class CanvasView;
class DockBook;

//! Bottom card of the main window: a row of tools with their names and keys and the
//! options of the current tool, a transport row (play, current frame, frame steps, time
//! view tabs, play range, loop, new keyframe) and the time views (the layout's book).
class Mesa : public Gtk::Box
{
public:
	~Mesa() override;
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

	//! Drawing mode (screen 06): one bar with the drawing tools, size, opacity and frame
	void set_drawing(bool drawing);
	bool is_drawing() const { return drawing_; }
	//! Rig screen (05): the node view stands left of the stage, the mesa keeps its two rows
	void set_rig(bool rig);
	//! Compositing screen (10): camera, light, mask and particles tools, and the preview quality
	void set_compositing(bool on);
	//! Sound screen (11): the sound tools, the start and length of the sound, Import Sound
	void set_sound(bool on);
	//! The Export panel (07) leaves the mesa without its tools row
	void show_tools(bool show) { if (tools_bar_) tools_bar_->set_visible(show); }

	//! "Show All" (Tab) of the drawing bar
	sigc::signal<void>& signal_show_all() { return signal_show_all_; }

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
	bool drawing_ = false;
	bool rig_ = false;
	std::string active_tool_;
	Gtk::Box* bone_box_ = nullptr;
	Gtk::Box* mirror_group_ = nullptr;
	Gtk::Entry* influence_ = nullptr;
	void update_option_groups();
	bool compositing_ = false;
	std::vector<Gtk::Widget*> drawing_tools_, compositing_tools_;
	Gtk::Box* quality_box_ = nullptr;
	std::vector<Gtk::Button*> quality_buttons_;
	std::string pending_tool_;
	bool mask_settings_saved_ = false;
	std::map<std::string, std::string> saved_mask_settings_;
	void set_preview_quality(int quality);
	void sync_preview_quality();
	void compositing_tool(const std::string& id);
	void restore_mask_settings();
	bool sound_ = false;
	Gtk::Box* sound_tools_ = nullptr;
	Gtk::Box* sound_box_ = nullptr;
	Gtk::Entry* sound_start_ = nullptr;
	Gtk::Entry* sound_length_ = nullptr;
	Gtk::Button* more_button_ = nullptr;
	Gtk::Button* record_button_ = nullptr;
	Gtk::Label* record_label_ = nullptr;
	int record_frame_ = 0;
	std::unique_ptr<SoundRecorder> recorder_;
	Glib::RefPtr<Gtk::FileChooserNative> import_chooser_;
	sigc::connection sound_poll_;
	void build_sound_tools(Gtk::Box& row);
	void build_sound_fields(Gtk::Box& right);
	void sync_sound_fields();
	void sound_tool(const std::string& id, Gtk::Button* btn);
	void record();
	void import_sound();
	void activate_state(const std::string& state);
	void refresh_bone_influence();
	void set_bone_influence(double percent);
	Gtk::Box* drawing_bar_ = nullptr;
	std::map<std::string, Gtk::ToggleButton*> draw_buttons_; //!< tools of the drawing bar
	Gtk::Label* draw_frame_ = nullptr;
	Gtk::Label* size_value_ = nullptr;
	Gtk::Label* opacity_value_ = nullptr;
	Gtk::Widget* size_slider_ = nullptr;
	Gtk::Widget* opacity_slider_ = nullptr;
	Gtk::Box* sliders_box_ = nullptr;
	Gtk::ToggleButton* draw_onion_ = nullptr;
	sigc::signal<void> signal_show_all_;
	bool collapsed_ = false;      //!< the Xsheet is beside the stage: only the two rows show
	int saved_position_ = -1;     //!< of the split above, before collapsing
	bool select_flavour_ = false; //!< Select (V) is the transform tool without its box
	int saved_bbox_style_ = -1;
	sigc::connection time_connection_;
	sigc::connection bounds_connection_;

	void build_tools_row();
	void build_transport_row();
	void build_drawing_row();
	void refresh_drawing();
	void on_canvas_view_focus(etl::loose_handle<CanvasView> view);
	void refresh_time();
	bool on_timer();
	void show_view(const std::string& dock);
	void sync_view_tabs();
	void set_collapsed(bool collapsed);
};

} // namespace studio

#endif
