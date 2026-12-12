/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/functions.h
**	\brief Functions: exported curves that several values can share (T8.2)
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

#ifndef __SYNFIG_APP_FUNCTIONS_H
#define __SYNFIG_APP_FUNCTIONS_H

#include <vector>

#include <synfig/canvas.h>
#include <synfig/time.h>
#include <synfig/valuenode.h>
#include <synfig/valuenodes/valuenode_lullaby_expression.h>

#include "value_desc.h"

namespace synfigapp {

class CanvasInterface;

//! Harmony's functions over Synfig: a function is an exported value, and the values connected to it share it.
namespace Functions {

enum Kind {
	PATH,       //!< animated position (3D Path)
	BEZIER,     //!< animated number, shaped by the handles of its keys
	EASE,       //!< animated number that slows down at its keys
	EXPRESSION, //!< a formula in text (lullaby_expression)
	CONVERTED,  //!< a value that another converter calculates
	OTHER       //!< constants, colours and the like
};

Kind kind(synfig::ValueNode::ConstHandle node);

//! Is something in the scene using this exported value?
bool is_connected(synfig::ValueNode::ConstHandle node);

//! The exported values of \a canvas that \a value_desc can be connected to, without the one it uses now.
std::vector<synfig::ValueNode::Handle> candidates(synfig::Canvas::Handle canvas, const ValueDesc& value_desc);

//! PATH, BEZIER and EASE, for a value of the right type that is a constant or has keys of its own.
bool can_create(const ValueDesc& value_desc, Kind kind);

//! Turn \a value_desc into a new function with a name of its own: the keys stay, a constant gets one at \a time.
synfig::ValueNode::Handle create(etl::handle<CanvasInterface> ci, const ValueDesc& value_desc, const synfig::Time& time, Kind kind);

//! Can the value be calculated by a formula, or is it already?
bool can_have_expression(const ValueDesc& value_desc);

//! The expression that gives this value, or null
etl::handle<synfig::ValueNode_LullabyExpression> get_expression(const ValueDesc& value_desc);

//! Calculate \a value_desc with \a text. A new expression is exported like create() does, and reads the value
//! it replaced, with its keys, as `base`. One undo step.
synfig::ValueNode::Handle set_expression(etl::handle<CanvasInterface> ci, const ValueDesc& value_desc, const synfig::String& text);

//! Make \a value_desc follow the exported value \a function.
bool connect(etl::handle<CanvasInterface> ci, const ValueDesc& value_desc, synfig::ValueNode::Handle function);

}; // END of namespace Functions

}; // END of namespace synfigapp

#endif
