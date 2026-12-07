/* === S Y N F I G ========================================================= */
/*!	\file macos_pinch.mm
**	\brief Native macOS trackpad pinch-to-zoom bridge for GTK3 WorkArea
**
**	GTK 3.24's Quartz backend does not forward Cocoa's magnifyWithEvent:
**	trackpad pinch gestures to GDK_TOUCHPAD_PINCH. Installing a local
**	NSEvent monitor for NSEventMaskMagnify delivers smooth pinch zooming
**	directly to the hovered WorkArea drawing area.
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

#import <AppKit/AppKit.h>

#include "macos_pinch.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include <gdkmm/device.h>
#include <gdkmm/display.h>
#include <gdkmm/seat.h>
#include <gdkmm/window.h>
#include <gtkmm/widget.h>
#include <gtkmm/window.h>

namespace studio {
namespace {

struct PinchTarget {
	Gtk::Widget* widget;
	MacOSPinchCallback callback;
};

std::vector<PinchTarget>& targets() {
	static std::vector<PinchTarget> list;
	return list;
}

id g_pinch_monitor = nil;

void ensure_monitor() {
	if (g_pinch_monitor != nil)
		return;

	g_pinch_monitor = [NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskMagnify
	                                                        handler:^NSEvent*(NSEvent* event) {
		const double mag = [event magnification];
		if (!std::isfinite(mag) || std::fabs(mag) < 1e-6)
			return event;

		const double factor = std::max(0.5, std::min(2.0, 1.0 + mag));

		auto snapshot = targets();
		for (const auto& entry : snapshot) {
			Gtk::Widget* widget = entry.widget;
			if (!widget || !widget->get_mapped() || !widget->get_visible())
				continue;

			auto* toplevel = dynamic_cast<Gtk::Window*>(widget->get_toplevel());
			if (toplevel && !toplevel->is_active())
				continue;

			Glib::RefPtr<Gdk::Window> gdk_win = widget->get_window();
			if (!gdk_win)
				continue;

			auto display = gdk_win->get_display();
			if (!display)
				continue;
			auto seat = display->get_default_seat();
			if (!seat)
				continue;
			auto pointer = seat->get_pointer();
			if (!pointer)
				continue;

			double x = 0.0;
			double y = 0.0;
			Gdk::ModifierType state;
			gdk_win->get_device_position(pointer, x, y, state);

			const int w = widget->get_width();
			const int h = widget->get_height();
			if (x >= 0.0 && y >= 0.0 && x < w && y < h) {
				entry.callback(factor, x, y);
				return nil;
			}
		}
		return event;
	}];
}

void remove_monitor_if_unused() {
	if (targets().empty() && g_pinch_monitor != nil) {
		[NSEvent removeMonitor:g_pinch_monitor];
		g_pinch_monitor = nil;
	}
}

} // namespace

void register_macos_pinch_target(Gtk::Widget* widget, MacOSPinchCallback callback) {
	if (!widget)
		return;
	unregister_macos_pinch_target(widget);
	targets().push_back({widget, std::move(callback)});
	ensure_monitor();
}

void unregister_macos_pinch_target(Gtk::Widget* widget) {
	auto& list = targets();
	list.erase(
		std::remove_if(list.begin(), list.end(),
			[widget](const PinchTarget& t) { return t.widget == widget; }),
		list.end());
	remove_monitor_if_unused();
}

} // namespace studio
