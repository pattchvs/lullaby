/* === L U L L A B Y ======================================================= */
/*!	\file gui/python_ui.h
**	\brief Native GTK `lullaby.ui` submodule (Dialog, Panel/Cairo, message helpers) for T2.4.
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

#ifndef __SYNFIG_STUDIO_PYTHON_UI_H
#define __SYNFIG_STUDIO_PYTHON_UI_H

struct _object;
typedef struct _object PyObject;

namespace studio {

//! Attaches the native GTK `lullaby.ui` submodule onto the `lullaby` Python module.
void register_python_ui_module(PyObject* lullaby_module);

} // namespace studio

#endif
