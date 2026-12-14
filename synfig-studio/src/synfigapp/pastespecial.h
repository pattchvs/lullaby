/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/pastespecial.h
**	\brief Headless Paste Special and Paste/Create Cycle engine (T7.6).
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

#ifndef __SYNFIG_APP_PASTESPECIAL_H
#define __SYNFIG_APP_PASTESPECIAL_H

#include <map>
#include <vector>

#include <synfig/handle.h>
#include <synfig/layer.h>
#include <synfig/string.h>
#include <synfig/time.h>
#include <synfig/value.h>
#include <synfig/waypoint.h>

namespace synfigapp {

class CanvasInterface;

namespace PasteSpecial {

enum CycleMode {
	CYCLE_NORMAL = 0,          //!< Repeat forward each cycle
	CYCLE_REVERSE = 1,         //!< Repeat reversed each cycle
	CYCLE_FORWARD_REVERSE = 2, //!< Ping-pong: forward, reverse, forward...
	CYCLE_REVERSE_FORWARD = 3  //!< Ping-pong: reverse, forward, reverse...
};

enum PastePreset {
	PRESET_ALL_DRAWINGS_ATTR = 0, //!< Exposures and all keyframed attributes
	PRESET_KEYFRAMES_ONLY = 1,    //!< Only keyframes (no exposures or drawing files)
	PRESET_EXPOSURES_ONLY = 2,    //!< Only drawing exposures (no transform/effect keyframes)
	PRESET_CUSTOM = 3             //!< Use individual channel flags as set
};

enum ChannelKind {
	CHANNEL_EXPOSURE = 0,
	CHANNEL_POSITION = 1,
	CHANNEL_ROTATION = 2,
	CHANNEL_SCALE = 3,
	CHANNEL_SKEW = 4,
	CHANNEL_DEFORMATION = 5,
	CHANNEL_OTHER = 6
};

struct CopiedWaypoint {
	int rel_frame = 0; //!< Frame offset from start of copied block
	synfig::ValueBase value;
	synfig::Waypoint::Interpolation before = synfig::INTERPOLATION_TCB;
	synfig::Waypoint::Interpolation after = synfig::INTERPOLATION_TCB;
	synfig::Real tension = 0.0;
	synfig::Real continuity = 0.0;
	synfig::Real bias = 0.0;
	synfig::Real temporal_tension_in = 0.0;
	synfig::Real temporal_tension_out = 0.0;
};

struct CopiedChannel {
	synfig::String key; //!< Canonical parameter path, e.g. "transformation.offset", "layer_name", "origin"
	ChannelKind kind = CHANNEL_OTHER;
	std::vector<CopiedWaypoint> waypoints;
};

struct CopiedLayerTrack {
	synfig::String layer_desc;
	synfig::String layer_type;
	synfig::Layer::LooseHandle source_layer;
	std::vector<CopiedChannel> channels;
};

struct KeyframeClipboard {
	int frame0 = 0;
	int frame1 = 0;
	float fps = 24.0f;
	std::vector<CopiedLayerTrack> tracks;

	bool empty() const { return tracks.empty(); }
	int span_frames() const { return frame1 >= frame0 ? (frame1 - frame0 + 1) : 0; }
};

struct Options {
	PastePreset preset = PRESET_ALL_DRAWINGS_ATTR;
	bool paste_exposures = true;
	bool paste_drawing_files = false; //!< False = Paste Special without duplicating drawing layers
	bool paste_position = true;
	bool paste_rotation = true;
	bool paste_scale = true;
	bool paste_skew = true;
	bool paste_deformation = true;
	bool paste_other = true;
	bool paste_reversed = false;
	bool paste_additive = false; //!< Accumulate relative delta across cycles / onto current pose
	bool overwrite_range = true;
	int num_cycles = 1;
	CycleMode cycle_mode = CYCLE_NORMAL;

	//! Apply preset flags (when preset != PRESET_CUSTOM) and return effective copy.
	Options resolved() const;
	bool accepts(ChannelKind kind) const;
};

//! Copy all animated channels (exposures + keyframes) of \a layers within inclusive [frame0..frame1].
KeyframeClipboard copy_range(
	etl::handle<CanvasInterface> ci,
	const std::vector<synfig::Layer::Handle>& layers,
	int frame0,
	int frame1 );

//! Paste \a clip onto \a target_layers starting at \a dest_frame according to \a options in one undo step.
//! Returns count of waypoints written.
int paste_special(
	etl::handle<CanvasInterface> ci,
	const std::vector<synfig::Layer::Handle>& target_layers,
	int dest_frame,
	const KeyframeClipboard& clip,
	const Options& options );

//! Copy [frame0..frame1] from \a layers and append \a num_cycles cycles starting at frame1 + 1 in one undo step.
//! Returns count of waypoints written.
int create_cycle(
	etl::handle<CanvasInterface> ci,
	const std::vector<synfig::Layer::Handle>& layers,
	int frame0,
	int frame1,
	int num_cycles,
	CycleMode mode = CYCLE_NORMAL,
	bool additive = false,
	bool include_exposures = true,
	bool include_keyframes = true );

//! Shared process-wide clipboard used across Timeline, Timetrack, and Xsheet docks.
KeyframeClipboard& shared_clipboard();

} // namespace PasteSpecial

} // namespace synfigapp

#endif
