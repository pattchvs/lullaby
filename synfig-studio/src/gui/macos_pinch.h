/* === S Y N F I G ========================================================= */
/*!	\file macos_pinch.h
**	\brief Native macOS trackpad pinch-to-zoom bridge for GTK3 WorkArea
**
**	\legal
**	Copyright (c) 2026 Lullaby contributors
**
**	This file is part of Lullaby, based on Synfig.
**
**	Synfig is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 2 of the License, or
**	(at your option) any later version.
**
**	Synfig is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with Synfig.  If not, see <https://www.gnu.org/licenses/>.
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIG_STUDIO_MACOS_PINCH_H
#define __SYNFIG_STUDIO_MACOS_PINCH_H

#ifdef __APPLE__

#include <functional>

namespace Gtk { class Widget; }

namespace studio {

using MacOSPinchCallback = std::function<void(double scale_factor, double widget_x, double widget_y)>;

void register_macos_pinch_target(Gtk::Widget* widget, MacOSPinchCallback callback);
void unregister_macos_pinch_target(Gtk::Widget* widget);

} // namespace studio

#endif // __APPLE__

#endif // __SYNFIG_STUDIO_MACOS_PINCH_H
