/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/xsheetmodel.h
**	\brief Exposure sheet (Xsheet) data model and undo-backed edit controller.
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

#ifndef __SYNFIG_APP_XSHEETMODEL_H
#define __SYNFIG_APP_XSHEETMODEL_H

#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <synfig/canvas.h>
#include <synfig/handle.h>
#include <synfig/layers/layer_bitmap.h>
#include <synfig/layers/layer_switch.h>
#include <synfig/string.h>
#include <synfig/time.h>
#include <synfig/valuenodes/valuenode_animated.h>

namespace synfigapp {

class CanvasInterface;

struct XsheetColumn
{
	enum Kind { DRAWING, BITMAP, ANNOTATION, SOUND, FUNCTION };
	Kind kind = DRAWING;
	//! Name of the column in the data of the Xsheet that the scene keeps.
	synfig::String id;
	//! Layer of a SOUND or FUNCTION column. Only columns with exposures have `layer`, so the cell commands skip the others.
	synfig::Layer::Handle source;
	synfig::ValueNode_Animated::Handle function;
	bool in_pixels = false;        //!< the function is a place, not a factor
	int note = 0;                  //!< number of an ANNOTATION column
	synfig::String name;
	synfig::String path;
	synfig::Layer::Handle layer;
	synfig::String exposure_param; // "layer_name" for Layer_Switch, "drawing" for lullaby_raster_anim
	bool is_raster_anim = false;
	bool in_graph = false;         //!< has a node in a Node Graph
	synfig::String color;          //!< color of its node ("#RRGGBB"), or empty
	std::vector<synfig::String> available_drawings;
};

/*!	What the scene keeps for the Xsheet, in the metadata of the canvas ("lullaby_xsheet").
**	One line for each thing, with tabs between its parts. Synfig ignores it and keeps it when it saves.
*/
struct XsheetData
{
	struct Note
	{
		synfig::String name;
		std::map<int, synfig::String> text; //!< by frame
	};
	std::map<synfig::String, synfig::String> colors; //!< by column id, for columns without a node
	std::map<int, Note> notes;

	synfig::String to_string() const;
	static XsheetData from_string(const synfig::String& text);
};

struct XsheetCell
{
	synfig::String drawing;
	bool is_key = false; // Explicit waypoint at this frame (or start of static switch)
};

//! A column from the first frame on.
typedef std::vector<XsheetCell> XsheetCells;

//! Selected cells.
struct XsheetBlock
{
	std::vector<int> columns;
	int frame0 = 0;
	int frame1 = 0;
};

struct XsheetFill
{
	int hold = 1;             //!< frames of each drawing
	bool key_after = false;   //!< the cell after the block starts an exposure, even if it has the same drawing
	bool insert = false;      //!< push the cells down instead of replacing them
};

struct XsheetSequence : XsheetFill
{
	synfig::String start = "1"; //!< a number, or a drawing to go on from in the order of sorted_drawings()
	int increment = 1;
	int cycle = 0;              //!< drawings before it starts again, 0 for no cycle
	int padding = 0;            //!< digits of the numbers
	bool create_missing = false;
};

struct XsheetClipboardCell
{
	bool is_key = false;
	synfig::String drawing;
};

struct XsheetClipboard
{
	int rows = 0;
	int cols = 0;
	// Row-major: cells[r * cols + c]
	std::vector<XsheetClipboardCell> cells;

	bool empty() const { return rows <= 0 || cols <= 0 || cells.empty(); }

	synfig::String to_tsv() const;
	static XsheetClipboard from_tsv(const synfig::String& text);
};

/*!	\class XsheetModel
**	\brief Non-GUI exposure sheet controller over a canvas's Switch Groups.
**
**	Semantics match the T1.4 Xsheet CSV plugins: each Switch Group in the canvas
**	hierarchy is a column, each frame is a row, and edits write Constant waypoints
**	on `layer_name` using existing synfigapp::Action classes so Ctrl+Z / Ctrl+Y
**	undo works automatically.
*/
class XsheetModel
{
public:
	XsheetModel() = default;
	explicit XsheetModel(etl::loose_handle<CanvasInterface> canvas_interface);

	void set_canvas_interface(etl::loose_handle<CanvasInterface> canvas_interface);
	etl::loose_handle<CanvasInterface> get_canvas_interface() const { return canvas_interface_; }

	//! Re-scan Switch Groups and frame range from the current canvas.
	void refresh();

	//! Also list the annotations, the sounds, and the animated values of these layers, after the columns with drawings.
	void set_extra_columns(bool x) { extra_columns_ = x; }
	void set_function_layers(const std::vector<synfig::Layer::Handle>& layers) { function_layers_ = layers; }

	//! Ids of the hidden columns. The scene keeps them.
	std::set<synfig::String> get_hidden() const;
	void set_hidden(const std::set<synfig::String>& ids);

	float fps() const { return fps_; }
	int first_frame() const { return first_frame_; }
	int last_frame() const { return last_frame_; }
	int frame_count() const { return last_frame_ >= first_frame_ ? (last_frame_ - first_frame_ + 1) : 0; }

	synfig::Time time_of_frame(int frame) const;
	int frame_of_time(const synfig::Time& t) const;

	const std::vector<XsheetColumn>& columns() const { return columns_; }
	int column_count() const { return static_cast<int>(columns_.size()); }

	//! Query the exposed drawing and key state at (col_index, frame).
	XsheetCell cell_at(int col_index, int frame) const;

	//! Normalize user input ("-" -> "" unless "-" is an existing child drawing).
	synfig::String normalize_drawing_input(int col_index, const synfig::String& raw) const;

	//! Set a single exposure key at (col_index, frame). Wrapped in one Undo step.
	bool set_cell(int col_index, int frame, const synfig::String& raw_drawing);

	//! Add an empty drawing to a Switch column and expose it from `frame` on. Returns its name.
	synfig::String add_drawing(int col_index, int frame);

	//! Column of a layer, or of the nearest layer around it that has drawings. -1 if there is none.
	int find_column(const synfig::Layer::Handle& layer) const;
	//! Columns at any depth inside a layer, in the order of columns().
	std::vector<int> find_columns_inside(const synfig::Layer::Handle& layer) const;
	//! Drawings of a column by name, with 2 before 10.
	std::vector<synfig::String> sorted_drawings(int col_index) const;

	/*!	Show another drawing from `frame` to the end of its exposure.
	**	Without `create_key`, a drawing equal to the one of the previous frame joins its exposure.
	*/
	bool swap_drawing(int col_index, int frame, const synfig::String& drawing, bool create_key);
	//! Show the drawing `step` places after the one at `frame`, going around at the ends. Returns its name.
	synfig::String step_drawing(int col_index, int frame, int step, bool create_key);
	//! Copy the drawing at `frame` and expose the copy from there on. Returns its name.
	synfig::String duplicate_drawing(int col_index, int frame);
	//! Rename a drawing of a Switch column everywhere it is exposed.
	bool rename_drawing(int col_index, const synfig::String& name, const synfig::String& new_name);

	/*! \name Cell commands
	**	Each one is a single undo step and returns false if it changed nothing.
	**	Cells pushed after the end of the scene stay there. When cells are pulled, the last drawing holds to the end.
	*/
	//!@{
	XsheetCells read_cells(int col_index) const;
	bool write_cells(const std::map<int, XsheetCells>& columns, const synfig::String& name);

	bool insert_blank(const XsheetBlock& block);
	bool clear_and_pull(const XsheetBlock& block);
	//! Make blank the whole exposures that touch the block.
	bool clear_exposures(const XsheetBlock& block);
	//! Every exposure that touches the block gets longer or shorter, and the next ones move.
	bool change_exposure(const XsheetBlock& block, int delta);
	bool set_exposure(const XsheetBlock& block, int length);
	/*!	Move the last frame of the exposure at `frame`. With `ripple` the next exposures move too.
	**	Without it they stay, and the next one starts earlier or later.
	*/
	bool move_exposure_end(int col_index, int frame, int new_end, bool ripple);
	//! Hold the first drawing of the block until a frame, over the next cells or pushing them.
	bool extend_exposure(const XsheetBlock& block, int to_frame, bool insert);
	bool fill(const XsheetBlock& block, const synfig::String& drawing, const XsheetFill& options);
	bool fill_sequence(const XsheetBlock& block, const XsheetSequence& options);
	//! Drawings between two, in the order of sorted_drawings(). Empty names are the first and the last one.
	bool fill_random(const XsheetBlock& block, const synfig::String& first, const synfig::String& last, const XsheetFill& options);
	//! Blank cells get the drawing before them.
	bool fill_empty(const XsheetBlock& block);
	bool add_keys(const XsheetBlock& block);
	//! Join exposures of the same drawing.
	bool remove_keys(const XsheetBlock& block);
	//! Put the cells in other columns and frames. `columns` has one for each column of the block, or -1.
	bool move_cells(const XsheetBlock& block, const std::vector<int>& columns, int to_frame, bool insert, bool copy);
	//! Show the next or previous drawing in all cells of the block. A single cell changes to the end of its exposure.
	bool step_block(const XsheetBlock& block, int step);
	//! Frame where another exposure starts, or -1.
	int find_exposure(int col_index, int frame, int step) const;

	//! The commands below are for Switch columns.
	typedef std::pair<synfig::Layer::Handle, synfig::String> Drawing; //!< layer of the column and name
	//! Drawings that no frame shows, not even after the end of the scene. Clones and their original count together.
	std::vector<Drawing> find_unused_drawings() const;
	bool delete_unused_drawings(const std::vector<Drawing>& drawings);

	//! Move annotation text at or after \a frame by \a delta frames (text in removed frames goes away). Used when frames are inserted or removed.
	bool shift_annotations(int frame, int delta);
	bool delete_drawings(const XsheetBlock& block);
	bool duplicate_drawings(const XsheetBlock& block, bool add_pose_keys);
	bool prefix_drawings(const XsheetBlock& block, const synfig::String& prefix);
	//! Each drawing gets the number of the first frame of the block where it is.
	bool rename_drawings_by_frame(const XsheetBlock& block);
	//!@}

	/*! \name Column commands
	**	Each one is a single undo step.
	**	Synced columns share the value that picks the drawing, so they always have the same timing.
	**	New, duplicated, renamed and deleted drawings are the same in all of them.
	*/
	//!@{
	//! The other columns synced with this one.
	std::vector<int> synced_columns(int col_index) const;
	//! Columns with the same timing or the same drawings, and those that depend on them in the same way.
	std::vector<int> related_columns(int col_index) const;
	//! Only the first of the columns that are synced with each other.
	std::vector<int> skip_synced(const std::vector<int>& columns) const;
	//! The column takes the timing of `parent`, and empty drawings for the names it does not have.
	bool sync_column(int col_index, int parent);
	//! Stop sharing the timing, which stays as it is.
	bool unsync_columns(const std::vector<int>& columns);

	/*!	Add a column with one drawing next to another, or in front of everything when `near_column` is -1.
	**	Without whole_scene, the drawing is exposed only in the first frame. Returns its layer.
	*/
	synfig::Layer::Handle add_column(
		const synfig::String& name, int near_column, bool whole_scene, bool synced, bool in_front_of_near = false);
	/*!	Add a column with the drawings of another one. A change in a drawing shows in both.
	**	It starts with a copy of the timing, or with no drawing exposed. Synced, it has the same timing for good.
	**	Returns its layer.
	*/
	synfig::Layer::Handle clone_column(int col_index, const synfig::String& name, bool synced, bool blank = false);
	//! Columns that use the same drawings.
	std::vector<int> cloned_columns(int col_index) const;
	//! A column for drawings made of pixels. It goes in front of everything, outside the Node Graph.
	synfig::Layer::Handle add_bitmap_column(const synfig::String& name);
	bool add_note_column(const synfig::String& name);
	bool remove_columns(const std::vector<int>& columns);
	bool rename_column(int col_index, const synfig::String& name);
	//! The color of the node, for columns of a Node Graph. Empty for the default one.
	bool set_column_color(const std::vector<int>& columns, const synfig::String& color);
	//!@}

	//! When a drawing is created in a blank cell, the drawing before it fills the blank cells between them.
	static bool extend_previous_drawing;

	//! Clear an exposure key at (col_index, frame) so it reverts to holding the previous drawing.
	bool clear_cell(int col_index, int frame);

	//! Clear all exposure keys in the inclusive rectangle [col0..col1] x [frame0..frame1].
	bool clear_block(int col0, int col1, int frame0, int frame1);

	//! Extend the exposure active at `from_frame` through `to_frame` (inclusive),
	//! clearing intermediate keys and preserving whatever was exposed at `to_frame + 1`.
	bool extend_hold(int col_index, int from_frame, int to_frame);

	//! Fill [col0..col1] x [frame0..frame1] with `raw_drawing` held cleanly across the range,
	//! preserving whatever was exposed at `frame1 + 1`.
	bool fill_block(int col0, int col1, int frame0, int frame1, const synfig::String& raw_drawing);

	//! Copy the inclusive rectangle [col0..col1] x [frame0..frame1] into a clipboard block.
	XsheetClipboard copy_block(int col0, int col1, int frame0, int frame1) const;

	//! Paste a clipboard block starting at (dest_col, dest_frame) in a single Undo step.
	bool paste_block(int dest_col, int dest_frame, const XsheetClipboard& clip);

	//! Expand a clipboard block into \a num_cycles cycles (mode: 0=Normal, 1=Reverse, 2=Forward>Reverse, 3=Reverse>Forward).
	static XsheetClipboard expand_cycle(const XsheetClipboard& clip, int num_cycles, int cycle_mode);

	//! Paste a clipboard block repeated \a num_cycles times starting at (dest_col, dest_frame) in a single Undo step.
	bool paste_cycle(int dest_col, int dest_frame, const XsheetClipboard& clip, int num_cycles, int cycle_mode = 0);

	//! Repeat the exposure block \a block for \a num_cycles cycles immediately after block.frame1 in a single Undo step.
	bool create_cycle(const XsheetBlock& block, int num_cycles, int cycle_mode = 0);

	//! Ensures a lullaby_raster_anim layer has an active cel surface ready to paint at `time`.
	//! If the frame is blank or holding an earlier cel (no explicit key at `time`),
	//! allocates a fresh blank cel and creates a Constant waypoint on `drawing` (undoable).
	static synfig::String prepare_raster_frame_for_paint(
		const etl::loose_handle<CanvasInterface>& canvas_interface,
		const synfig::Layer_Bitmap::Handle& layer,
		const synfig::Time& time);

private:
	etl::loose_handle<CanvasInterface> canvas_interface_;
	std::vector<XsheetColumn> columns_;
	float fps_ = 24.0f;
	int first_frame_ = 0;
	int last_frame_ = 0;
	bool extra_columns_ = false;
	std::vector<synfig::Layer::Handle> function_layers_;

	XsheetData get_data() const;
	bool set_meta_data(const synfig::String& key, const synfig::String& text, const synfig::String& name);
	bool set_data(const XsheetData& data, const synfig::String& name);
	void follow_renamed(const std::vector<XsheetColumn>& old);
	void add_extra_columns();
	synfig::String function_text(const XsheetColumn& column, const synfig::ValueBase& value) const;
	bool set_function_cell(const XsheetColumn& column, int frame, const synfig::String& text);
	bool clear_extra_cells(const XsheetColumn& column, int frame0, int frame1);

	synfig::ValueNode_Animated::Handle ensure_animated_param(
		const synfig::Layer::Handle& layer,
		const synfig::String& param_name,
		int seed_frame);

	bool set_waypoint_at_frame(
		const synfig::ValueNode_Animated::Handle& anim,
		int frame,
		const synfig::String& drawing);

	bool remove_waypoint_at_frame(
		const synfig::ValueNode_Animated::Handle& anim,
		int frame,
		bool allow_blank_fallback);

	typedef std::function<void(XsheetCells& cells, int first, int last, int col_index)> CellEdit;
	typedef std::function<bool(int col_index, int step, synfig::String& drawing)> Filler;
	bool edit_block(const XsheetBlock& block, const synfig::String& name, const CellEdit& edit);
	bool fill_block_with(const XsheetBlock& block, const XsheetFill& options, const Filler& filler, const synfig::String& name);
	bool create_drawing(int col_index, const synfig::String& name);
	bool create_drawing_in(const synfig::Layer::Handle& column_layer, const synfig::String& name);
	bool connect_timing(const synfig::Layer::Handle& column_layer, const synfig::ValueNode::Handle& node);
	int index_of(const synfig::Layer::Handle& column_layer) const;
	void fill_gap_before(int col_index, int frame);

	void notify_column_changed(const synfig::Layer::Handle& layer, const synfig::String& param_name);
};

} // namespace synfigapp

#endif
