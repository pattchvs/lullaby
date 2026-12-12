/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/retime.h
**	\brief Change the timing of whole layers with one curve (T8.2)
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

#ifndef __SYNFIG_APP_RETIME_H
#define __SYNFIG_APP_RETIME_H

#include <vector>

#include <synfig/handle.h>
#include <synfig/layer.h>

namespace synfigapp {

class CanvasInterface;

/*!	Retiming, like Harmony's Retime node. Outside of a Node Graph, a group plays its contents at the
**	time given by a curve. It is a plain group with Speed 0 and an animated
**	Time Offset, so Synfig plays it too. Its keys change the timing of
**	everything inside, with no change to the waypoints of the contents.
**	A node of a graph with keys of its own gets a Retime node after it, which Synfig does not know.
*/
namespace Retime {

typedef std::vector<synfig::Layer::Handle> LayerList;

//! Is \a layer a group, or the parameters of a Retime node, that a timing curve drives?
bool is_retimed(const synfig::Layer::Handle& layer);

//! Name of the parameter with the timing curve of \a layer
synfig::String get_curve_param(const synfig::Layer::Handle& layer);

/*!	Play the frames \a source_from to \a source_to of \a layers between the scene frames \a from and \a to.
**	Layers that cannot hold the curve go into a new group. One undo step.
**	\return the group or node parameters with the curve in get_curve_param(), or null when nothing changed */
synfig::Layer::Handle apply(etl::handle<CanvasInterface> ci, const LayerList& layers, int from, int to, int source_from, int source_to);

}; // END of namespace Retime

}; // END of namespace synfigapp

#endif
