/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/layerkeys.h
**	\brief Animation menu commands on the selected layers: keys, reset, flip.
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

#ifndef __SYNFIG_APP_LAYERKEYS_H
#define __SYNFIG_APP_LAYERKEYS_H

#include <vector>

#include <synfig/handle.h>
#include <synfig/layer.h>
#include <synfig/time.h>

#include "value_desc.h"

namespace synfigapp {

class CanvasInterface;

//! Harmony's Animation menu over Synfig layers. Each edit is one undo step.
namespace LayerKeys {

typedef std::vector<synfig::Layer::Handle> LayerList;

//! Animated values of \a layer, through converted values; each node once.
std::vector<synfigapp::ValueDesc> animated_values(synfig::Layer::Handle layer);

//! Time of the previous (or next) waypoint or activepoint of \a layers, their contents included; \a time itself when there is none.
synfig::Time neighbour_key(const LayerList& layers, const synfig::Time& time, bool next);

//! Add a waypoint at \a time to every animated value of \a layers; static position or transformation gets animated.
bool key_all(etl::handle<CanvasInterface> ci, const LayerList& layers, const synfig::Time& time);

//! Add a waypoint at \a time to ONLY the position (transformation.offset or origin) of \a layers.
bool key_position(etl::handle<CanvasInterface> ci, const LayerList& layers, const synfig::Time& time);

enum ResetMode {
	RESET_TRANSFORM,   //!< position, rotation, scale and skew
	RESET_ALL,         //!< also the pivot (origin) and Z depth
	RESET_ALL_EXCEPT_Z //!< also the pivot, not the Z depth
};
//! Set the transformation values of \a layers back to their defaults at \a time (a waypoint in Animation mode).
bool reset(etl::handle<CanvasInterface> ci, const LayerList& layers, const synfig::Time& time, ResetMode mode);

//! Remove every animation of \a layers: each animated value keeps its value at \a time.
bool clear_values(etl::handle<CanvasInterface> ci, const LayerList& layers, const synfig::Time& time);

//! Remove the keyframes of \a layers at \a time (Harmony F7). The drawing exposures of a Switch stay.
bool remove_keys(etl::handle<CanvasInterface> ci, const LayerList& layers, const synfig::Time& time);

/*!	Insert (\a frames > 0) or remove (\a frames < 0) frames right after \a time in \a layers only, like
**	Harmony's + and - in the Timeline: every key later than \a time moves. Removing a frame also removes
**	the keys on the frames that go away. Returns false when nothing moved.
*/
bool shift_keys(etl::handle<CanvasInterface> ci, const LayerList& layers, const synfig::Time& time, int frames);

//! Mirror the transformation of \a layers at \a time (a waypoint in Animation mode).
bool flip(etl::handle<CanvasInterface> ci, const LayerList& layers, const synfig::Time& time, bool horizontal);

//! How the two numbers of a position or a scale are animated
enum PairType {
	PAIR_TOGETHER, //!< one curve, with the same keys for X and Y
	PAIR_SEPARATE, //!< X and Y have their own curves
	PAIR_LOCKED    //!< one number: Y follows X in the proportion it has now (scale only)
};

//! Change how the position of \a layers is animated; the keys stay.
bool set_position_type(etl::handle<CanvasInterface> ci, const LayerList& layers, const synfig::Time& time, PairType type);

//! Change how the scale of \a layers is animated; the keys stay. PAIR_LOCKED drops the keys of Y that differ from X.
bool set_scale_type(etl::handle<CanvasInterface> ci, const LayerList& layers, const synfig::Time& time, PairType type);

//! True when \a layer or any ancestor PasteCanvas group is locked.
bool is_effectively_locked(const synfig::Layer::Handle& layer);

//! Lock or unlock \a layers in one undo step. Returns count of layers changed.
int set_layers_locked(etl::handle<CanvasInterface> ci, const LayerList& layers, bool locked, const synfig::String& label = synfig::String());

//! Lock or unlock every layer in the canvas (except \a except, for "Lock All Others") in one undo step.
int set_all_layers_locked(etl::handle<CanvasInterface> ci, bool locked, const LayerList& except = {});

//! Enable or disable every layer in the canvas in one undo step.
int set_all_layers_enabled(etl::handle<CanvasInterface> ci, bool enabled);

//! Return every layer in the canvas that is not currently selected.
LayerList invert_layer_selection(etl::handle<CanvasInterface> ci);

//! Translate unlocked \a layers in XY by \a delta at \a time in one undo step.
bool nudge_xy(etl::handle<CanvasInterface> ci, const LayerList& layers, const synfig::Time& time, const synfig::Vector& delta);

//! Translate unlocked \a layers along Z depth by \a delta_z at \a time in one undo step.
//! When \a maintain_size is true, scales transformations proportionally so visual camera size stays constant.
bool nudge_z(etl::handle<CanvasInterface> ci, const LayerList& layers, const synfig::Time& time, synfig::Real delta_z, bool maintain_size = false);

//! Add \a delta_angle to the skew_angle of unlocked transformable \a layers at \a time in one undo step.
bool skew(etl::handle<CanvasInterface> ci, const LayerList& layers, const synfig::Time& time, const synfig::Angle& delta_angle);

//! Add \a delta_angle to the rotation angle of unlocked transformable \a layers at \a time in one undo step.
bool rotate(etl::handle<CanvasInterface> ci, const LayerList& layers, const synfig::Time& time, const synfig::Angle& delta_angle);

//! Multiply the scale of unlocked transformable \a layers by \a factor at \a time in one undo step.
bool scale(etl::handle<CanvasInterface> ci, const LayerList& layers, const synfig::Time& time, const synfig::Vector& factor);

//! Resolve \a layer to its controlling Peg (via Node Graph parent Peg or enclosing Group) for Peg Selection Mode.
synfig::Layer::Handle resolve_peg_target(const synfig::Layer::Handle& layer);

//! Translate, rotate, and/or scale artwork inside ALL drawings of Switch drawing layers (and optionally synced sibling layers) in one undo step.
int reposition_all_drawings(
	etl::handle<CanvasInterface> ci,
	const LayerList& layers,
	const synfig::Time& time,
	const synfig::Vector& delta,
	synfig::Real angle_deg = 0.0,
	const synfig::Vector& scale_xy = synfig::Vector(1.0, 1.0),
	bool include_synced = false );

//! Break down extra views from \a source_layers into existing Switch/Group \a target_layers (or matching existing Switch layers in canvas) in one undo step.
int breakdown_extra_views(
	etl::handle<CanvasInterface> ci,
	const LayerList& source_layers,
	const LayerList& target_layers,
	const synfig::Time& time );

//! Shift pasted \a layers according to Paste Behaviour (0=normal, 1=center if outside viewport, 2=always center).
bool apply_paste_behaviour(
	etl::handle<CanvasInterface> ci,
	const LayerList& layers,
	const synfig::Time& time,
	const synfig::Point& viewport_center,
	const synfig::Point& viewport_min,
	const synfig::Point& viewport_max,
	int behaviour );

}; // END of namespace LayerKeys

}; // END of namespace synfigapp

#endif
