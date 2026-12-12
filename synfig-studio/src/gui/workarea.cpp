/* === S Y N F I G ========================================================= */
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
/*!	\file workarea.cpp
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
**	\brief Work area
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
**
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
**	\legal
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
**	Copyright (c) 2002-2005 Robert B. Quattlebaum Jr., Adrian Bentley
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
**	Copyright (c) 2006 Yue Shi Lai
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
**	Copyright (c) 2007, 2008 Chris Moore
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
**	Copyright (c) 2011 Nikita Kitaev
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
**	Copyright (c) 2016 caryoscelus
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
**  ......... ... 2018 Ivan Mahonin
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
**
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
**	This file is part of Synfig.
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
**
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
**	Synfig is free software: you can redistribute it and/or modify
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
**	it under the terms of the GNU General Public License as published by
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
**	the Free Software Foundation, either version 2 of the License, or
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
**	(at your option) any later version.
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
**
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
**	Synfig is distributed in the hope that it will be useful,
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
**	GNU General Public License for more details.
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
**
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
**	You should have received a copy of the GNU General Public License
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
**	along with Synfig.  If not, see <https://www.gnu.org/licenses/>.
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
**	\endlegal
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
*/
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
/* ========================================================================= */
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
/* === H E A D E R S ======================================================= */
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#ifdef USING_PCH
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#	include "pch.h"
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#else
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#ifdef HAVE_CONFIG_H
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#	include <config.h>
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#endif
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#include <gui/workarea.h>
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#include <cmath>
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#include <gtkmm/scrollbar.h>
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#include <gui/app.h>
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#include <gui/canvasview.h>
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#include <gui/event_keyboard.h>
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#include <gui/event_layerclick.h>
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#include <gui/event_mouse.h>
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#include <gui/exception_guard.h>
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#include <gui/localization.h>
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#include <gui/macos_pinch.h>
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#include <gui/smoothscroll.h>
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#include <gui/workarearenderer/workarearenderer.h>
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#include <gui/workarearenderer/renderer_background.h>
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#include <gui/workarearenderer/renderer_bbox.h>
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#include <gui/workarearenderer/renderer_bonedeformarea.h>
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#include <gui/workarearenderer/renderer_bonesetup.h>
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#include <gui/workarearenderer/renderer_brush_overlay.h>
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#include <gui/workarearenderer/renderer_canvas.h>
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#include <gui/workarearenderer/renderer_dragbox.h>
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#include <gui/workarearenderer/renderer_ducks.h>
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#include <gui/workarearenderer/renderer_frameerror.h>
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#include <gui/workarearenderer/renderer_grid.h>
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#include <gui/workarearenderer/renderer_guides.h>
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#include <gui/workarearenderer/renderer_motionpath.h>
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#include <gui/workarearenderer/renderer_shifttrace.h>
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#include <gui/workarearenderer/renderer_timecode.h>
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#include <gui/workarearenderer/renderer_toolshape.h>
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#include <synfig/blinepoint.h>
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#include <synfig/valuenodes/valuenode_bone.h>
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#include <synfig/valuenodes/valuenode_composite.h>
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#endif
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
/* === U S I N G =========================================================== */
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
using namespace synfig;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
using namespace studio;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
/* === M A C R O S ========================================================= */
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#define THUMB_SIZE 128
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
/* === G L O B A L S ======================================================= */
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
constexpr Real zoom_factor = 1.25;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
/* === C L A S S E S ======================================================= */
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
/* === M E T H O D S ======================================================= */
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::PushState::PushState(WorkArea &workarea):
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	workarea(workarea),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	type_mask(workarea.get_type_mask()),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	allow_duck_clicks(workarea.get_allow_duck_clicks()),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	allow_bezier_clicks(workarea.get_allow_bezier_clicks()),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	allow_layer_clicks(workarea.get_allow_layer_clicks()) { }
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::PushState::~PushState()
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	workarea.set_type_mask(type_mask);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	workarea.get_canvas_view()->toggle_duck_mask(Duck::TYPE_NONE);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	workarea.set_allow_duck_clicks(allow_duck_clicks);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	workarea.set_allow_bezier_clicks(allow_bezier_clicks);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	workarea.set_allow_layer_clicks(allow_layer_clicks);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::DirtyTrap::DirtyTrap(WorkArea &work_area):
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	work_area(work_area) { ++work_area.dirty_trap_count; }
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::DirtyTrap::~DirtyTrap()
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	--work_area.dirty_trap_count;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (work_area.dirty_trap_queued)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		work_area.queue_render(work_area.queued_render_refresh);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::WorkArea(etl::loose_handle<synfigapp::CanvasInterface> canvas_interface):
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	Gtk::Grid(), /* 3 columns by 3 rows*/
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	Duckmatic(canvas_interface),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	guide_dialog(*App::main_window,canvas_interface->get_canvas(),this),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	canvas_interface(canvas_interface),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	canvas(canvas_interface->get_canvas()),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	drawing_area(0),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	drawing_frame(0),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	hruler(0),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	vruler(0),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	scrollx_adjustment(Gtk::Adjustment::create(0,-4,4,0.01,0.1)),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	scrolly_adjustment(Gtk::Adjustment::create(0,-4,4,0.01,0.1)),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	zoomdial(0),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	curr_input_device(0),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	w(1),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	h(1),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	thumb_w(1),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	thumb_h(1),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	canvaswidth(0.0),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	canvasheight(0.0),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	pw(0.001),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	ph(0.001),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	last_event_time(0),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	progresscallback(0),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	drag_mode(DRAG_NONE),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	active_bone_(0),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	highlight_active_bone(false),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	show_rulers(true),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	show_grid(false),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	show_guides(true),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	background_size(15,15),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	background_first_color(0.88, 0.88, 0.88),  /* light gray */
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	background_second_color(0.65, 0.65, 0.65),  /* dark gray */
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	jack_offset(0),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	low_resolution(false),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	meta_data_lock(false),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	last_focus_point(0,0),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	low_res_pixel_size(2),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	dirty_trap_count(0),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	dirty_trap_queued(0),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	queued_render_refresh(false),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	onion_skin(false),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	onion_skin_keyframes(true),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	shift_trace_edit_mode_(false),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	shift_trace_active_frame_(0),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	shift_trace_has_active_frame_(false),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	background_rendering(false),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	allow_duck_clicks(true),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	allow_bezier_clicks(true),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	allow_layer_clicks(true),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	solid_lines(true),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	timecode_width(0),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	timecode_height(0),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	bonesetup_width(0),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	bonesetup_height(0)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// default onion
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	onion_skins[0] = 1;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	onion_skins[1] = 0;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	show_motion_path = synfigapp::Main::settings().get_value("workarea.motion_path", false);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	renderer_canvas = new Renderer_Canvas();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	renderer_brush_overlay = new Renderer_BrushOverlay();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	renderer_tool_shape = new Renderer_ToolShape();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	insert_renderer(new Renderer_Background,   0);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	insert_renderer(renderer_canvas,          10);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	insert_renderer(new Renderer_Grid,       100);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	insert_renderer(new Renderer_Guides,     200);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	insert_renderer(renderer_brush_overlay,  250);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	insert_renderer(new Renderer_BoneDeformArea, 299);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	insert_renderer(new Renderer_Ducks,      300);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	insert_renderer(new Renderer_MotionPath, 350);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	insert_renderer(new Renderer_BBox,       399);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	insert_renderer(new Renderer_Dragbox,    400);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	insert_renderer(renderer_tool_shape,     420);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	insert_renderer(new Renderer_ShiftTrace, 450);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	insert_renderer(new Renderer_Timecode,   500);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	insert_renderer(new Renderer_BoneSetup,  501);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	insert_renderer(new Renderer_FrameError, 502);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	signal_duck_selection_changed().connect(sigc::mem_fun(*this,&studio::WorkArea::queue_draw));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	signal_duck_selection_single().connect(sigc::mem_fun(*this, &studio::WorkArea::on_duck_selection_single));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	signal_strokes_changed().connect(sigc::mem_fun(*this,&studio::WorkArea::queue_draw));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	signal_grid_changed().connect(sigc::mem_fun(*this,&studio::WorkArea::queue_draw));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	signal_grid_changed().connect(sigc::mem_fun(*this,&studio::WorkArea::save_meta_data));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	signal_sketch_saved().connect(sigc::mem_fun(*this,&studio::WorkArea::save_meta_data));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	canvas_interface->signal_active_bone_changed().connect(sigc::mem_fun(*this,&studio::WorkArea::set_active_bone_value_node));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	add_events(Gdk::KEY_PRESS_MASK);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// Create drawing frame
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
  	drawing_area=manage(new class Gtk::DrawingArea());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	drawing_area->add_events( Gdk::KEY_PRESS_MASK      | Gdk::KEY_RELEASE_MASK
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
							| Gdk::BUTTON_PRESS_MASK   | Gdk::BUTTON_RELEASE_MASK
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		                    | Gdk::BUTTON1_MOTION_MASK | Gdk::BUTTON2_MOTION_MASK | Gdk::BUTTON3_MOTION_MASK
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
							| Gdk::POINTER_MOTION_MASK | Gdk::SCROLL_MASK
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
							| Gdk::SMOOTH_SCROLL_MASK  | Gdk::TOUCHPAD_GESTURE_MASK | Gdk::TOUCH_MASK );
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	drawing_area->set_hexpand(true);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	drawing_area->set_vexpand(true);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	drawing_area->show();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	drawing_frame=manage(new Gtk::Frame);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	drawing_frame->add(*drawing_area);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	drawing_frame->show();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// Create the vertical and horizontal rulers
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	hruler = manage(new Widget_Ruler(false));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	hruler->signal_event().connect(sigc::mem_fun(*this, &WorkArea::on_hruler_event));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	hruler->add_events( Gdk::BUTTON_PRESS_MASK   | Gdk::BUTTON_RELEASE_MASK
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		              | Gdk::BUTTON1_MOTION_MASK | Gdk::BUTTON2_MOTION_MASK | Gdk::POINTER_MOTION_MASK );
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	hruler->show();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	hruler->set_hexpand(true);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	vruler = manage(new Widget_Ruler(true));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	vruler->signal_event().connect(sigc::mem_fun(*this, &WorkArea::on_vruler_event));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	vruler->add_events( Gdk::BUTTON_PRESS_MASK   | Gdk::BUTTON_RELEASE_MASK
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		              | Gdk::BUTTON1_MOTION_MASK | Gdk::BUTTON2_MOTION_MASK | Gdk::POINTER_MOTION_MASK );
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	vruler->show();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	vruler->set_vexpand(true);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// Create the menu button
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	menubutton_box = manage(new Gtk::Button());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	menubutton_box->set_image_from_icon_name("pan-end-symbolic");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	menubutton_box->set_relief(Gtk::RELIEF_NONE);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	menubutton_box->signal_clicked().connect(sigc::mem_fun(*this, &WorkArea::popup_menu));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	menubutton_box->show_all();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// Create scrollbars
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	Gtk::Scrollbar *vscrollbar1 = manage(new Gtk::Scrollbar(get_scrolly_adjustment()));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	vscrollbar1->set_orientation(Gtk::ORIENTATION_VERTICAL);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	vscrollbar1->show();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	vscrollbar1->set_vexpand(true);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	Gtk::Scrollbar *hscrollbar1 = manage(new Gtk::Scrollbar(get_scrollx_adjustment()));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	hscrollbar1->set_hexpand(true);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	hscrollbar1->show();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	Gtk::IconSize iconsize = Gtk::IconSize::from_name("synfig-small_icon");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	zoomdial = manage(new ZoomDial(iconsize));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	zoomdial->signal_zoom_in().connect(sigc::mem_fun(*this, &studio::WorkArea::zoom_in));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	zoomdial->signal_zoom_out().connect(sigc::mem_fun(*this, &studio::WorkArea::zoom_out));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	zoomdial->signal_zoom_fit().connect(sigc::mem_fun(*this, &studio::WorkArea::zoom_fit));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	zoomdial->signal_zoom_norm().connect(sigc::mem_fun(*this, &studio::WorkArea::zoom_norm));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	zoomdial->signal_zoom_edit().connect(sigc::mem_fun(*this, &studio::WorkArea::zoom_edit));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	zoomdial->show();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	Gtk::Box *hbox = manage(new Gtk::Box());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	hbox->set_orientation(Gtk::ORIENTATION_HORIZONTAL);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	hbox->pack_end(*hscrollbar1, Gtk::PACK_EXPAND_WIDGET,0);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	hbox->pack_start(*zoomdial, Gtk::PACK_SHRINK,0);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	hbox->show();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	hbox->set_hexpand(true);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// Layout
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	attach(*menubutton_box, 0, 0, 1, 1);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	attach_next_to(*hruler, *menubutton_box, Gtk::POS_RIGHT, 1, 1);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	attach_next_to(*vruler, *menubutton_box, Gtk::POS_BOTTOM, 1, 1);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	attach_next_to(*drawing_frame, *vruler, Gtk::POS_RIGHT, 1, 1);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	attach_next_to(*vscrollbar1, *drawing_frame, Gtk::POS_RIGHT, 1, 1);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	attach_next_to(*hbox, *vruler, Gtk::POS_BOTTOM, 2, 1);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// Attach signals
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	drawing_area->signal_draw().connect(sigc::mem_fun(*this, &WorkArea::refresh));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	drawing_area->signal_event().connect(sigc::mem_fun(*this, &WorkArea::on_drawing_area_event));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	drawing_area->signal_size_allocate().connect(sigc::hide(sigc::mem_fun(*this, &WorkArea::refresh_dimension_info)));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// Pinch-to-zoom (Wayland/X11 touchpads and touchscreens via Gtk::GestureZoom)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	zoom_gesture = Gtk::GestureZoom::create(*drawing_area);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	zoom_gesture->set_propagation_phase(Gtk::PHASE_BUBBLE);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	zoom_gesture->signal_begin().connect([this](GdkEventSequence*) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		pinch_start_zoom = zoom;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	});
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	zoom_gesture->signal_scale_changed().connect([this](double scale) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if (!std::isfinite(scale) || scale <= 0.0)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			return;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		double cx = 0.0, cy = 0.0;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		synfig::Point anchor = zoom_gesture->get_bounding_box_center(cx, cy)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			? screen_to_comp_coords(synfig::Point(cx, cy))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			: (window_tl + window_br) / 2.0;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		zoom_at(pinch_start_zoom * static_cast<float>(scale), anchor);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	});
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#ifdef __APPLE__
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// Native macOS trackpad pinch-to-zoom (GTK3 Quartz does not emit GDK_TOUCHPAD_PINCH)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	register_macos_pinch_target(drawing_area, [this](double factor, double x, double y) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		// The full factor is too fast to frame a drawing.
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		const double speed = 0.6;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		zoom_at(zoom * static_cast<float>(std::pow(factor, speed)), screen_to_comp_coords(synfig::Point(x, y)));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	});
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#endif
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	canvas_interface->signal_rend_desc_changed().connect(sigc::mem_fun(*this, &WorkArea::refresh_dimension_info));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	canvas_interface->signal_time_changed().connect(sigc::mem_fun(*this, &WorkArea::queue_draw));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// When either of the scrolling adjustments change, then redraw.
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	get_scrollx_adjustment()->signal_value_changed().connect(sigc::mem_fun(*this, &WorkArea::queue_scroll));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	get_scrolly_adjustment()->signal_value_changed().connect(sigc::mem_fun(*this, &WorkArea::queue_scroll));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	get_scrollx_adjustment()->signal_value_changed().connect(sigc::mem_fun(*this, &WorkArea::refresh_dimension_info));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	get_scrolly_adjustment()->signal_value_changed().connect(sigc::mem_fun(*this, &WorkArea::refresh_dimension_info));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	get_canvas()->signal_meta_data_changed("grid_size").connect(sigc::mem_fun(*this,&WorkArea::load_meta_data));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	get_canvas()->signal_meta_data_changed("grid_color").connect(sigc::mem_fun(*this,&WorkArea::load_meta_data));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	get_canvas()->signal_meta_data_changed("grid_snap").connect(sigc::mem_fun(*this,&WorkArea::load_meta_data));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	get_canvas()->signal_meta_data_changed("grid_show").connect(sigc::mem_fun(*this,&WorkArea::load_meta_data));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	get_canvas()->signal_meta_data_changed("status_ruler").connect(sigc::mem_fun(*this,&WorkArea::load_meta_data));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	get_canvas()->signal_meta_data_changed("guide_show").connect(sigc::mem_fun(*this,&WorkArea::load_meta_data));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	get_canvas()->signal_meta_data_changed("guide").connect(sigc::mem_fun(*this,&WorkArea::load_meta_data));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	get_canvas()->signal_meta_data_changed("background_rendering").connect(sigc::mem_fun(*this,&WorkArea::load_meta_data));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	get_canvas()->signal_meta_data_changed("onion_skin").connect(sigc::mem_fun(*this,&WorkArea::load_meta_data));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	get_canvas()->signal_meta_data_changed("onion_skin_past").connect(sigc::mem_fun(*this,&WorkArea::load_meta_data));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	get_canvas()->signal_meta_data_changed("onion_skin_future").connect(sigc::mem_fun(*this,&WorkArea::load_meta_data));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	get_canvas()->signal_meta_data_changed("onion_skin_keyframes").connect(sigc::mem_fun(*this,&WorkArea::load_meta_data));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	get_canvas()->signal_meta_data_changed("guide_snap").connect(sigc::mem_fun(*this,&WorkArea::load_meta_data));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	get_canvas()->signal_meta_data_changed("guide_color").connect(sigc::mem_fun(*this,&WorkArea::load_meta_data));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	get_canvas()->signal_meta_data_changed("sketch").connect(sigc::mem_fun(*this,&WorkArea::load_meta_data));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	get_canvas()->signal_meta_data_changed("solid_lines").connect(sigc::mem_fun(*this,&WorkArea::load_meta_data));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	get_canvas()->signal_meta_data_changed("background_size").connect(sigc::mem_fun(*this,&WorkArea::load_meta_data));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	get_canvas()->signal_meta_data_changed("background_first_color").connect(sigc::mem_fun(*this,&WorkArea::load_meta_data));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	get_canvas()->signal_meta_data_changed("background_second_color").connect(sigc::mem_fun(*this,&WorkArea::load_meta_data));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	set_focus_point(Point(0,0));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// If no meta data in canvas, assume it's new file and save default
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (!have_meta_data())
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		save_meta_data();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	load_meta_data();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// Load sketch
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		filesystem::Path data(canvas->get_meta_data("sketch"));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if (!data.empty())
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if (!load_sketch(data))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				load_sketch(filesystem::Path::dirname(canvas->get_file_name()) + ETL_DIRECTORY_SEPARATOR + data.filename());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	drawing_area->set_can_focus(true);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	refresh_dimension_info();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::~WorkArea()
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	queued_render_connection.disconnect();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	queued_enqueue_connection.disconnect();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#ifdef __APPLE__
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	unregister_macos_pinch_target(drawing_area);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#endif
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	set_drag_mode(DRAG_NONE);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	while(!renderer_set_.empty())
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		erase_renderer(*renderer_set_.begin());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	DEBUG_LOG("SYNFIG_DEBUG_DESTRUCTORS",
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		"WorkArea::~WorkArea(): Deleted");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::set_drag_mode(DragMode mode)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (drag_mode == mode) return;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	drag_mode = mode;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (lock_ducks && drag_mode == DRAG_NONE)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		lock_ducks.reset();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	else
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (!lock_ducks && drag_mode != DRAG_NONE)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		lock_ducks = new LockDucks(get_canvas_view());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::save_meta_data()
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
    ChangeLocale change_locale(LC_NUMERIC, "C");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
    if(meta_data_lock)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	meta_data_lock=true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	Vector s(get_grid_size());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	canvas_interface->set_meta_data("grid_size",strprintf("%f %f",s[0],s[1]));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	Color c(get_grid_color());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	canvas_interface->set_meta_data("grid_color",strprintf("%f %f %f",c.get_r(),c.get_g(),c.get_b()));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	c = get_guides_color();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	canvas_interface->set_meta_data("guide_color", strprintf("%f %f %f", c.get_r(), c.get_g(), c.get_b()));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	canvas_interface->set_meta_data("grid_snap", get_grid_snap() ? "1" : "0");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	canvas_interface->set_meta_data("guide_snap", get_guide_snap() ? "1" : "0");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	canvas_interface->set_meta_data("guide_show", get_show_guides() ? "1" : "0");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	canvas_interface->set_meta_data("grid_show", show_grid ? "1" : "0");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	canvas_interface->set_meta_data("status_ruler", show_rulers ? "1" : "0");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	canvas_interface->set_meta_data("jack_offset", strprintf("%f", (double)jack_offset));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	canvas_interface->set_meta_data("onion_skin", onion_skin ? "1" : "0");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	canvas_interface->set_meta_data("onion_skin_past", strprintf("%d", onion_skins[0]));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	canvas_interface->set_meta_data("onion_skin_future", strprintf("%d", onion_skins[1]));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	canvas_interface->set_meta_data("onion_skin_keyframes", get_onion_skin_keyframes() ? "1" : "0");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	canvas_interface->set_meta_data("background_rendering", background_rendering ? "1" : "0");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	s = get_background_size();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	canvas_interface->set_meta_data("background_size", strprintf("%f %f", s[0], s[1]));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	c = get_background_first_color();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	canvas_interface->set_meta_data("background_first_color", strprintf("%f %f %f", c.get_r(), c.get_g(), c.get_b()));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	c = get_background_second_color();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	canvas_interface->set_meta_data("background_second_color", strprintf("%f %f %f", c.get_r(), c.get_g(), c.get_b()));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		String data;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		GuideList::const_iterator iter;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		for (const auto& guide : get_guide_list()){
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			data+=strprintf("%f*%f*%f", guide.point[0], guide.point[1], guide.angle.get());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			data+=' ';
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if(!data.empty())
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			canvas_interface->set_meta_data("guide",data);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		else if (!canvas->get_meta_data("guide").empty())
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			canvas_interface->erase_meta_data("guide");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (!get_sketch_filename().empty()) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if (filesystem::Path::dirname(canvas->get_file_name()) == get_sketch_filename().parent_path())
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			canvas_interface->set_meta_data("sketch", get_sketch_filename().filename().u8string());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		else
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			canvas_interface->set_meta_data("sketch", get_sketch_filename().u8string());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	meta_data_lock=false;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
bool
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::have_meta_data()
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	String data_size, data_show;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	data_size=canvas->get_meta_data("grid_size");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	data_show=canvas->get_meta_data("grid_show");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(data_size.empty() && !data_show.size())
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return false;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	return true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void WorkArea::grab_focus()
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (drawing_area)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		drawing_area->grab_focus();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::load_meta_data()
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// we need to set locale careful, without calling functions and signals,
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// otherwise it can affect strings in GUI
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
    // ChangeLocale change_locale(LC_NUMERIC, "C");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
    if(meta_data_lock)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	meta_data_lock=true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	String data;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	data=canvas->get_meta_data("grid_size");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(!data.empty())
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		float gx(get_grid_size()[0]),gy(get_grid_size()[1]);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		String::iterator iter(find(data.begin(),data.end(),' '));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		String tmp(data.begin(),iter);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		    ChangeLocale change_locale(LC_NUMERIC, "C");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if(!tmp.empty())
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				gx=stratof(tmp);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			else
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				synfig::error("WorkArea::load_meta_data(): Unable to parse data for \"grid_size\", which was \"%s\"",data.c_str());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if(iter==data.end())
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				tmp.clear();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			else
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				tmp=String(iter+1,data.end());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if(!tmp.empty())
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				gy=stratof(tmp);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			else
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				synfig::error("WorkArea::load_meta_data(): Unable to parse data for \"grid_size\", which was \"%s\"",data.c_str());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		set_grid_size(Vector(gx,gy));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	data=canvas->get_meta_data("grid_color");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(!data.empty())
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		float gr(get_grid_color().get_r()),gg(get_grid_color().get_g()),gb(get_grid_color().get_b());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		String tmp;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		// Insert the string into a stream
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		std::stringstream ss(data);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		// Create vector to hold our colors
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		std::vector<String> tokens;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		int imaxcolor = 0;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		while (ss >> tmp && imaxcolor++ < 3)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			tokens.push_back(tmp);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if (tokens.size() != 3 || imaxcolor > 3)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			synfig::error("WorkArea::load_meta_data(): Unable to parse data for \"grid_color\", which was \"%s\". \"red green blue\" in [0,1] was expected",data.c_str());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			canvas_interface->get_ui_interface()->warning(_("Unable to set \"grid_color\""));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		else
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		    ChangeLocale change_locale(LC_NUMERIC, "C");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			gr=atof(tokens.at(0).data());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			gg=atof(tokens.at(1).data());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			gb=atof(tokens.at(2).data());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		set_grid_color(synfig::Color(gr,gg,gb));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	data=canvas->get_meta_data("guide_color");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(!data.empty())
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		float gr(get_guides_color().get_r()),gg(get_guides_color().get_g()),gb(get_guides_color().get_b());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		String tmp;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		// Insert the string into a stream
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		std::stringstream ss(data);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		// Create vector to hold our colors
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		std::vector<String> tokens;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		int imaxcolor = 0;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		while (ss >> tmp && imaxcolor++ < 3)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			tokens.push_back(tmp);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if (tokens.size() != 3 || imaxcolor > 3)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			synfig::error("WorkArea::load_meta_data(): Unable to parse data for \"guide_color\", which was \"%s\". \"red green blue\" in [0,1] was expected",data.c_str());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			canvas_interface->get_ui_interface()->warning(_("Unable to set \"guide_color\""));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		else
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		    ChangeLocale change_locale(LC_NUMERIC, "C");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			gr=atof(tokens.at(0).data());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			gg=atof(tokens.at(1).data());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			gb=atof(tokens.at(2).data());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		set_guides_color(synfig::Color(gr,gg,gb));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	data=canvas->get_meta_data("status_ruler");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(data.size() && (data=="1" || data[0]=='t' || data[0]=='T'))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		show_rulers=true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(data.size() && (data=="0" || data[0]=='f' || data[0]=='F'))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		show_rulers=false;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	data=canvas->get_meta_data("grid_show");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(data.size() && (data=="1" || data[0]=='t' || data[0]=='T'))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		show_grid=true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(data.size() && (data=="0" || data[0]=='f' || data[0]=='F'))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		show_grid=false;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	data=canvas->get_meta_data("solid_lines");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(data.size() && (data=="1" || data[0]=='t' || data[0]=='T'))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		solid_lines=true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(data.size() && (data=="0" || data[0]=='f' || data[0]=='F'))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		solid_lines=false;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	data=canvas->get_meta_data("guide_show");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(data.size() && (data=="1" || data[0]=='t' || data[0]=='T'))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		show_guides=true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(data.size() && (data=="0" || data[0]=='f' || data[0]=='F'))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		show_guides=false;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	data=canvas->get_meta_data("grid_snap");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(data.size() && (data=="1" || data[0]=='t' || data[0]=='T'))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		set_grid_snap(true);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(data.size() && (data=="0" || data[0]=='f' || data[0]=='F'))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		set_grid_snap(false);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	data=canvas->get_meta_data("guide_snap");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(data.size() && (data=="1" || data[0]=='t' || data[0]=='T'))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		set_guide_snap(true);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(data.size() && (data=="0" || data[0]=='f' || data[0]=='F'))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		set_guide_snap(false);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	data=canvas->get_meta_data("onion_skin");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(data.size() && (data=="1" || data[0]=='t' || data[0]=='T'))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		set_onion_skin(true);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(data.size() && (data=="0" || data[0]=='f' || data[0]=='F'))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		set_onion_skin(false);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	bool render_required = false;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	data=canvas->get_meta_data("onion_skin_past");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(data.size())
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		int past_kf = stratoi(data);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if (past_kf > ONION_SKIN_PAST) past_kf = ONION_SKIN_PAST;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		else if (past_kf < 0) past_kf =  0;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if (past_kf != onion_skins[0])
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			onion_skins[0] = past_kf;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			render_required = true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	data=canvas->get_meta_data("onion_skin_future");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(data.size())
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		int future_kf = stratoi(data);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if (future_kf > ONION_SKIN_FUTURE) future_kf = ONION_SKIN_FUTURE;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		else if (future_kf < 0) future_kf =  0;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if (future_kf != onion_skins[1])
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			onion_skins[1] = future_kf;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			render_required = true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	data=canvas->get_meta_data("onion_skin_keyframes");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(data.size() && (data=="1" || data[0]=='t' || data[0]=='T'))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		set_onion_skin_keyframes(true);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(data.size() && (data=="0" || data[0]=='f' || data[0]=='F'))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		set_onion_skin_keyframes(false);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// Update the canvas
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (onion_skin && render_required) queue_render();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	data=canvas->get_meta_data("background_rendering");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(data.size() && (data=="1" || data[0]=='t' || data[0]=='T'))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		set_background_rendering(true);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(data.size() && (data=="0" || data[0]=='f' || data[0]=='F'))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		set_background_rendering(false);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	//for the guide to be stored we have to store 2 floats x,y + 1 float angle in rad
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	data=canvas->get_meta_data("guide");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	get_guide_list().clear();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	while(!data.empty())
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		String::iterator iter(find(data.begin(),data.end(),' '));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		String guide(data.begin(),iter);//this now contains the three items
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		std::vector<String> guide_components(3);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		int i = 0;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		for (auto character: guide){
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if(character != '*')
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				guide_components.at(i).push_back(character);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			else
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				++i;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if(i == 2){
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			ChangeLocale change_locale(LC_NUMERIC, "C");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			Guide obj = { synfig::Point{stratof(guide_components.at(0)),stratof(guide_components.at(1))},
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
						  synfig::Angle::rad(stratof(guide_components.at(2)))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
						};
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			get_guide_list().push_back(obj);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		} else {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			synfig::warning("Error on trying to restore guide meta data: got %d components", i+1);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if(iter==data.end())
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			data.clear();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		else
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			data=String(iter+1,data.end());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	data = canvas->get_meta_data("jack_offset");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (!data.empty())
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		jack_offset = stratof(data);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	data=canvas->get_meta_data("background_size");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(!data.empty())
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		float gx(get_background_size()[0]),gy(get_background_size()[1]);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		String::iterator iter(find(data.begin(),data.end(),' '));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		String tmp(data.begin(),iter);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		    ChangeLocale change_locale(LC_NUMERIC, "C");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if(!tmp.empty())
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				gx=stratof(tmp);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			else
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				synfig::error("WorkArea::load_meta_data(): Unable to parse data for \"background_size\", which was \"%s\"",data.c_str());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if(iter==data.end())
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				tmp.clear();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			else
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				tmp=String(iter+1,data.end());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if(!tmp.empty())
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				gy=stratof(tmp);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			else
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				synfig::error("WorkArea::load_meta_data(): Unable to parse data for \"background_size\", which was \"%s\"",data.c_str());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		set_background_size(Vector(gx,gy));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	data=canvas->get_meta_data("background_first_color");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(!data.empty())
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		float gr(get_background_first_color().get_r()),gg(get_background_first_color().get_g()),gb(get_background_first_color().get_b());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		String tmp;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		// Insert the string into a stream
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		std::stringstream ss(data);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		// Create vector to hold our colors
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		std::vector<String> tokens;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		int imaxcolor = 0;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		while (ss >> tmp && imaxcolor++ < 3)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			tokens.push_back(tmp);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if (tokens.size() != 3 || imaxcolor > 3)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			synfig::error("WorkArea::load_meta_data(): Unable to parse data for \"background_first_color\", which was \"%s\". \"red green blue\" in [0,1] was expected",data.c_str());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			canvas_interface->get_ui_interface()->warning(_("Unable to set \"background_first_color\""));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		else
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		    ChangeLocale change_locale(LC_NUMERIC, "C");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			gr=atof(tokens.at(0).data());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			gg=atof(tokens.at(1).data());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			gb=atof(tokens.at(2).data());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		set_background_first_color(synfig::Color(gr,gg,gb));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	data=canvas->get_meta_data("background_second_color");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(!data.empty())
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		float gr(get_background_second_color().get_r()),gg(get_background_second_color().get_g()),gb(get_background_second_color().get_b());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		String tmp;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		// Insert the string into a stream
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		std::stringstream ss(data);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		// Create vector to hold our colors
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		std::vector<String> tokens;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		int imaxcolor = 0;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		while (ss >> tmp && imaxcolor++ < 3)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			tokens.push_back(tmp);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if (tokens.size() != 3 || imaxcolor > 3)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			synfig::error("WorkArea::load_meta_data(): Unable to parse data for \"background_second_color\", which was \"%s\". \"red green blue\" in [0,1] was expected",data.c_str());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			canvas_interface->get_ui_interface()->warning(_("Unable to set \"background_second_color\""));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		else
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		    ChangeLocale change_locale(LC_NUMERIC, "C");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			gr=atof(tokens.at(0).data());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			gg=atof(tokens.at(1).data());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			gb=atof(tokens.at(2).data());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		set_background_second_color(synfig::Color(gr,gg,gb));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	meta_data_lock=false;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	signal_meta_data_changed()();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::set_onion_skin(bool x)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (onion_skin == x)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	onion_skin = x;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	save_meta_data();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	signal_onion_skin_changed_();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::set_onion_skins(int *onions)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	onion_skins[0] = onions[0];
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	onion_skins[1] = onions[1];
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (onion_skin)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	save_meta_data();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	signal_onion_skin_changed_();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::set_onion_skin_keyframes(bool x)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (onion_skin_keyframes == x)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	onion_skin_keyframes = x;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (onion_skin)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	save_meta_data();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	signal_onion_skin_changed_();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::set_onion_skin_config(const synfigapp::OnionSkinConfig& cfg)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (onion_skin_config_ == cfg)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	onion_skin_config_ = cfg;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (onion_skin)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	signal_onion_skin_changed_();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::set_shift_trace_enabled(bool enabled)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (shift_trace_table_.is_enabled() == enabled)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	shift_trace_table_.set_enabled(enabled);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (onion_skin)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	signal_onion_skin_changed_();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::set_shift_trace_edit_mode(bool active)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (shift_trace_edit_mode_ == active)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	shift_trace_edit_mode_ = active;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	signal_onion_skin_changed_();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
bool
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::get_animate_range() const
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	return canvas_interface && canvas_interface->get_animate_range();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::set_show_motion_path(bool on)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	show_motion_path = on;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	synfigapp::Main::settings().set_value("workarea.motion_path", on);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::set_animate_range(bool on)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (!canvas_interface)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (!on) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		canvas_interface->set_animate_range(synfigapp::CanvasInterface::AnimateRange());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	canvas_interface->set_animate_range([this](const Time& time) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		std::pair<Time, Time> range(time, time);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		const int past = std::max(0, onion_skins[0]), future = std::max(0, onion_skins[1]);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if (onion_skin_keyframes) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			KeyframeList::iterator iter;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			for (int i = 0; i < past && canvas->keyframe_list().find_prev(range.first, iter); ++i)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				range.first = iter->get_time();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			for (int i = 0; i < future && canvas->keyframe_list().find_next(range.second, iter); ++i)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				range.second = iter->get_time();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		} else {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			const float fps = canvas->rend_desc().get_frame_rate();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			range.first -= Time(past) / fps;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			range.second += Time(future) / fps;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return range;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	});
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
std::vector<WorkArea::OnionReferenceFrame>
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::get_onion_reference_frames() const
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	std::vector<OnionReferenceFrame> result;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (!canvas || !onion_skin)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return result;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	const int past = std::max(0, onion_skins[0]);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	const int future = std::max(0, onion_skins[1]);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (past == 0 && future == 0)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return result;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	const RendDesc rend_desc = canvas->rend_desc();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	const float fps = rend_desc.get_frame_rate();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (!approximate_greater_lp(fps, 0.f))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return result;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	const Time frame_duration(1.0 / static_cast<double>(fps));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	Time base_time;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (CanvasView::Handle cv = get_canvas_view())
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		base_time = Time(cv->get_time());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	std::vector<Time> past_times;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	std::vector<Time> future_times;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (onion_skin_keyframes) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		Time kf_time = base_time;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		for (int i = 0; i < past; ++i) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			KeyframeList::iterator iter;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if (canvas->keyframe_list().find_prev(kf_time, iter)) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				const Time candidate = iter->get_time();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				if (candidate >= rend_desc.get_time_start() && candidate <= rend_desc.get_time_end()) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					kf_time = candidate;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					past_times.push_back(kf_time);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				} else {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			} else {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		kf_time = base_time;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		for (int i = 0; i < future; ++i) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			KeyframeList::iterator iter;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if (canvas->keyframe_list().find_next(kf_time, iter)) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				const Time candidate = iter->get_time();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				if (candidate >= rend_desc.get_time_start() && candidate <= rend_desc.get_time_end()) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					kf_time = candidate;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					future_times.push_back(kf_time);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				} else {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			} else {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	} else {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		for (int i = 1; i <= past; ++i) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			const Time frame_time = base_time - frame_duration * i;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if (frame_time >= rend_desc.get_time_start() && frame_time <= rend_desc.get_time_end())
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				past_times.push_back(frame_time);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		for (int i = 1; i <= future; ++i) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			const Time frame_time = base_time + frame_duration * i;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if (frame_time >= rend_desc.get_time_start() && frame_time <= rend_desc.get_time_end())
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				future_times.push_back(frame_time);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// Closest-first ordering for UI selection: -1, -2, ..., +1, +2, ...
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	for (size_t i = 0; i < past_times.size(); ++i) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		result.push_back(OnionReferenceFrame(
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			synfigapp::ShiftTraceTable::frame_key(past_times[i], fps),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			past_times[i],
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			-1,
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			static_cast<int>(i) + 1
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	for (size_t i = 0; i < future_times.size(); ++i) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		result.push_back(OnionReferenceFrame(
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			synfigapp::ShiftTraceTable::frame_key(future_times[i], fps),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			future_times[i],
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			+1,
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			static_cast<int>(i) + 1
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	return result;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
bool
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::get_shift_trace_target_frame(OnionReferenceFrame& out_frame) const
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	const std::vector<OnionReferenceFrame> refs = get_onion_reference_frames();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (refs.empty())
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return false;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (shift_trace_has_active_frame_) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		for (size_t i = 0; i < refs.size(); ++i) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if (refs[i].frame_key == shift_trace_active_frame_) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				out_frame = refs[i];
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				return true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// Default to closest past frame, or closest future frame if no past frames
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	out_frame = refs.front();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	return true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::set_shift_trace_target_frame(int frame_key)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	shift_trace_active_frame_ = frame_key;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	shift_trace_has_active_frame_ = true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	signal_onion_skin_changed_();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::reset_shift_trace_frame(int frame_key)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	shift_trace_table_.reset_frame(frame_key);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	signal_onion_skin_changed_();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::reset_shift_trace_all()
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	shift_trace_table_.reset_all();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	signal_onion_skin_changed_();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::set_background_rendering(bool x)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (background_rendering == x)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	background_rendering = x;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	save_meta_data();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::set_show_rulers(bool visible)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	show_rulers = visible;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	hruler->set_visible(visible);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	vruler->set_visible(visible);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	menubutton_box->set_visible(visible);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	save_meta_data();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::enable_grid()
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	show_grid=true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	save_meta_data();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::disable_grid()
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	show_grid=false;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	save_meta_data();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::toggle_grid()
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	show_grid=!show_grid;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	save_meta_data();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::toggle_grid_snap()
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	Duckmatic::toggle_grid_snap();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	save_meta_data();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::set_show_guides(bool x)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	show_guides=x;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	save_meta_data();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::toggle_guide_snap()
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	Duckmatic::toggle_guide_snap();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	save_meta_data();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::set_guides_color(const synfig::Color &c)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	Duckmatic::set_guides_color(c);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	save_meta_data();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::set_jack_offset(const synfig::Time &x) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (jack_offset == x) return;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	jack_offset = x;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	save_meta_data();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::set_low_resolution_flag(bool x)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(x != low_resolution) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		low_resolution=x;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		queue_render();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::toggle_low_resolution_flag()
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	set_low_resolution_flag(!get_low_resolution_flag());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::popup_menu()
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	signal_popup_menu()();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::set_grid_size(const synfig::Vector &s)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	Duckmatic::set_grid_size(s);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	save_meta_data();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::set_grid_color(const synfig::Color &c)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	Duckmatic::set_grid_color(c);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	save_meta_data();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::set_background_size(const synfig::Vector &s)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (background_size == s) return;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	background_size = s;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	background_pattern = Cairo::RefPtr<Cairo::SurfacePattern>();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	save_meta_data();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::set_background_first_color(const synfig::Color &c)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (background_first_color == c) return;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	background_first_color = c;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	background_pattern = Cairo::RefPtr<Cairo::SurfacePattern>();;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	save_meta_data();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::set_background_second_color(const synfig::Color &c)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (background_second_color == c) return;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	background_second_color = c;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	background_pattern = Cairo::RefPtr<Cairo::SurfacePattern>();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	save_meta_data();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
const Cairo::RefPtr<Cairo::SurfacePattern>&
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::get_background_pattern() const
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (!background_pattern) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		int w = synfig::clamp(round_to_int(background_size[0]), 1, 1000);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		int h = synfig::clamp(round_to_int(background_size[1]), 1, 1000);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	    Cairo::RefPtr<Cairo::ImageSurface> surface = Cairo::ImageSurface::create(Cairo::FORMAT_RGB24, w*2, h*2);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	    Cairo::RefPtr<Cairo::Context> context = Cairo::Context::create(surface);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	    context->set_source_rgb(background_first_color.get_r(), background_first_color.get_g(), background_first_color.get_b());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	    context->paint();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	    context->set_source_rgb(background_second_color.get_r(), background_second_color.get_g(), background_second_color.get_b());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	    context->rectangle(w, 0, w, h);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	    context->rectangle(0, h, w, h);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	    context->fill();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	    surface->flush();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	    background_pattern = Cairo::SurfacePattern::create(surface);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	    background_pattern->set_filter(Cairo::FILTER_NEAREST);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	    background_pattern->set_extend(Cairo::EXTEND_REPEAT);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	return background_pattern;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::set_focus_point(const synfig::Point &point)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	const synfig::Point& adjusted(point);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	synfig::RendDesc &rend_desc(get_canvas()->rend_desc());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	Real x_factor=(rend_desc.get_br()[0]-rend_desc.get_tl()[0]>0)?-1:1;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	Real y_factor=(rend_desc.get_br()[1]-rend_desc.get_tl()[1]>0)?-1:1;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	get_scrollx_adjustment()->set_value(adjusted[0]*x_factor);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	get_scrolly_adjustment()->set_value(adjusted[1]*y_factor);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
synfig::Point
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::get_focus_point()const
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	synfig::RendDesc &rend_desc(get_canvas()->rend_desc());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	Real x_factor=(rend_desc.get_br()[0]-rend_desc.get_tl()[0]>0)?-1:1;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	Real y_factor=(rend_desc.get_br()[1]-rend_desc.get_tl()[1]>0)?-1:1;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	return synfig::Point(get_scrollx_adjustment()->get_value()*x_factor, get_scrolly_adjustment()->get_value()*y_factor);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
bool
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::on_key_press_event(GdkEventKey* event)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	SYNFIG_EXCEPTION_GUARD_BEGIN()
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (guide_highlighted && (event->keyval == GDK_KEY_Control_L || event->keyval == GDK_KEY_Control_R))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		rotate_guide=true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	auto event_result = canvas_view->get_smach().process_event(
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		EventKeyboard(EVENT_WORKAREA_KEY_DOWN, event->keyval, Gdk::ModifierType(event->state)));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (event_result != Smach::RESULT_OK)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// Other possible actions if current state doesn't accept the event but not forbids it
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// - Nudge selected ducks
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(get_selected_ducks().empty())
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return false;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	Real multiplier(1.0);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(Gdk::ModifierType(event->state)&GDK_SHIFT_MASK)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		multiplier=10.0;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	Vector nudge;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	switch(event->keyval)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		case GDK_KEY_Left:
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			nudge=Vector(-pw,0);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		case GDK_KEY_Right:
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			nudge=Vector(pw,0);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		case GDK_KEY_Up:
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			nudge=Vector(0,-ph);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		case GDK_KEY_Down:
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			nudge=Vector(0,ph);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		default:
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			return false;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	synfigapp::Action::PassiveGrouper grouper(instance.get(),_("Nudge"));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// Grid snap does not apply to nudging
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	bool grid_snap_holder(get_grid_snap());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	bool guide_snap_holder(get_guide_snap());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	set_grid_snap(false);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		LockDucks lock(get_canvas_view());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		start_duck_drag(get_selected_duck()->get_trans_point());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		translate_selected_ducks(get_selected_duck()->get_trans_point()+nudge*multiplier);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		end_duck_drag();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	set_grid_snap(grid_snap_holder);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	set_guide_snap(guide_snap_holder);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	return true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	SYNFIG_EXCEPTION_GUARD_END_BOOL(true)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
bool
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::on_key_release_event(GdkEventKey* event)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	SYNFIG_EXCEPTION_GUARD_BEGIN()
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	rotate_guide = false;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	auto event_result = canvas_view->get_smach().process_event(
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		EventKeyboard(EVENT_WORKAREA_KEY_UP, event->keyval, Gdk::ModifierType(event->state)) );
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (event_result != Smach::RESULT_OK)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// Other possible actions if current state doesn't accept the event but not forbids it
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// - currently none
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	SYNFIG_EXCEPTION_GUARD_END_BOOL(true)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
bool
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::on_drawing_area_event(GdkEvent *event)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	SYNFIG_EXCEPTION_GUARD_BEGIN()
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	synfig::Point mouse_pos;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
    float bezier_click_pos(0);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	const float radius((std::fabs(pw)+std::fabs(ph))*4);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	int button_pressed(0);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	float pressure(0);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	Gdk::ModifierType modifier(Gdk::ModifierType(0));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// Handle input stuff
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (event->any.type==GDK_MOTION_NOTIFY)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		GdkDevice *device = gdk_event_get_source_device(event);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		modifier = Gdk::ModifierType(event->motion.state);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		double x = event->motion.x;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		double y = event->motion.y;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		double p = 0.0;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		// Make sure we recognize the device
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if(curr_input_device)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if(curr_input_device!=device)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				assert(device);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				curr_input_device=device;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				//synfig::error("device changed: %s", gdk_device_get_name(device));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				signal_input_device_changed()(curr_input_device);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		else
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if(device)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			curr_input_device=device;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			//synfig::error("device set: %s", gdk_device_get_name(device));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			signal_input_device_changed()(curr_input_device);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		assert(curr_input_device);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if (!gdk_device_get_axis(device, event->motion.axes, GDK_AXIS_PRESSURE, &p)) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			p = 1.0;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if(std::isnan(x) || std::isnan(y) || std::isnan(p))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			return false;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		mouse_pos=synfig::Point(screen_to_comp_coords(synfig::Point(x, y)));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		pressure = (float)p;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	else
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(	event->any.type==GDK_BUTTON_PRESS  ||
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		event->any.type==GDK_2BUTTON_PRESS ||
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		event->any.type==GDK_3BUTTON_PRESS ||
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		event->any.type==GDK_BUTTON_RELEASE )
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		GdkDevice *device = gdk_event_get_source_device(event);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		modifier = Gdk::ModifierType(event->button.state);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		drawing_area->grab_focus();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		double x = event->button.x;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		double y = event->button.y;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		double p = 0.0;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if (!gdk_device_get_axis(device, event->button.axes, GDK_AXIS_PRESSURE, &p)) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			p = 1.0;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		// Make sure we recognize the device
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if(curr_input_device)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if(curr_input_device!=device)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				assert(device);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				curr_input_device=device;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				signal_input_device_changed()(curr_input_device);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		else
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if(device)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			curr_input_device=device;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			signal_input_device_changed()(curr_input_device);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		assert(curr_input_device);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if(std::isnan(x) || std::isnan(y) || std::isnan(p))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			return false;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		mouse_pos=synfig::Point(screen_to_comp_coords(synfig::Point(x, y)));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		pressure = (float)p;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		button_pressed=event->button.button;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if(button_pressed==1 && pressure<=0.f && (event->any.type!=GDK_BUTTON_RELEASE && event->any.type!=GDK_BUTTON_PRESS))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			button_pressed=0;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	else
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// GDK mouse scrolling events
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(event->any.type==GDK_SCROLL)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		// GDK information needed to properly interpret mouse
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		// scrolling events are: scroll.state, scroll.x/scroll.y, and
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		// scroll.direction. The value of scroll.direction will be
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		// obtained later.
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		modifier=Gdk::ModifierType(event->scroll.state);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		mouse_pos=synfig::Point(screen_to_comp_coords(synfig::Point(event->scroll.x,event->scroll.y)));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// Handle the renderables
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		for (const auto& workarea_renderer : renderer_set_) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if (workarea_renderer->get_enabled()) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				if (workarea_renderer->event_vfunc(event)) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					// Event handled. Return true.
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					return true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// Event hasn't been handled, pass it down
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	switch(event->type) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	case GDK_2BUTTON_PRESS: {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if (event->button.button == 1) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			auto event_result = canvas_view->get_smach().process_event(EventMouse(EVENT_WORKAREA_MOUSE_2BUTTON_DOWN,BUTTON_LEFT,mouse_pos,pressure,modifier));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if (event_result == Smach::RESULT_ACCEPT) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				return true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			} else if (event_result == Smach::RESULT_OK) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				set_drag_mode(DRAG_NONE);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				if (Bezier::Handle bezier = find_bezier(mouse_pos, radius, &bezier_click_pos)) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					if (selected_bezier == bezier) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
						bezier->signal_user_doubleclick(1)(bezier_click_pos);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
						return true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if(guide_highlighted){
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				guide_dialog.show();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				guide_dialog.set_current_guide(curr_guide);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				return true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	case GDK_BUTTON_PRESS: {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		switch(button_pressed) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		case 1:	{ // Attempt to click on a duck
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			Duck::Handle duck;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			set_drag_mode(DRAG_NONE);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if(allow_duck_clicks) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				duck=find_duck(mouse_pos,radius);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				//!TODO Remove HARDCODE Ui Specification, make it config ready
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				// Single click duck selection on WorkArea [Part I] (Part II lower in code)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				if (duck) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					// make a note of whether the duck we click on was selected or not
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					if(duck_is_selected(duck)) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
						clicked_duck=duck;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					} else {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
						clicked_duck=0;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
						// if CTRL or SHIFT isn't pressed, clicking an unselected duck will unselect all other ducks
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
						if(!(modifier&(GDK_CONTROL_MASK|GDK_SHIFT_MASK)))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
							clear_selected_ducks();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
						select_duck(duck);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			//else
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			//	clear_selected_ducks();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if(allow_bezier_clicks)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				selected_bezier=find_bezier(mouse_pos,radius,&bezier_click_pos);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			else
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				selected_bezier=0;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if (duck) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				if (!duck->get_editable(get_alternative_mode()))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					return true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				//get_selected_duck()->signal_user_click(0)();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				//if(clicked_duck)clicked_duck->signal_user_click(0)();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				// if the user is holding shift while clicking on a tangent duck, consider splitting the tangent
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				if ((event->button.state&GDK_SHIFT_MASK) && duck->get_type() == Duck::TYPE_TANGENT) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					synfigapp::ValueDesc value_desc = duck->get_value_desc();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					// we have the tangent, but need the vertex - that's the parent
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					if (value_desc.is_value_node()) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
						if (ValueNode_Composite::Handle value_node = ValueNode_Composite::Handle::cast_dynamic(value_desc.get_value_node())) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
							BLinePoint bp((*value_node)(get_time()).get(BLinePoint()));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
							// if the tangent isn't split, then split it
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
							if (!bp.get_split_tangent_both()) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
								if (get_canvas_view()->canvas_interface()->change_value(synfigapp::ValueDesc(
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
										value_node,
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
										value_node->get_link_index_from_name("split_radius")),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
										true)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
								 && get_canvas_view()->canvas_interface()->change_value(synfigapp::ValueDesc(
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
										value_node,
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
										value_node->get_link_index_from_name("split_angle")),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
										true ) )
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
								{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
									// rebuild the ducks from scratch, so the tangents ducks aren't connected
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
									get_canvas_view()->rebuild_ducks();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
									// reprocess the mouse click
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
									return on_drawing_area_event(event);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
								}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
								return true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
							}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
						} else synfig::info("parent isn't composite value node?");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					} else {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
						// I don't know how to access the vertex from the tangent duck when originally drawing the bline in the bline tool
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
						// synfig::ValueNode::Handle vn = value_desc.get_value_node();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
						synfig::info("parent isn't value node?  shift-drag-tangent doesn't work in bline tool yet...");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				set_drag_mode(DRAG_DUCK);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				drag_point=mouse_pos;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				//drawing_area->queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				start_duck_drag(mouse_pos);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				get_canvas_view()->reset_cancel_status();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				return true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			} else
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if (canvas_view->get_smach().process_event(EventMouse(EVENT_WORKAREA_MOUSE_BUTTON_DOWN,BUTTON_LEFT,mouse_pos,pressure,modifier))==Smach::RESULT_OK) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				if (selected_bezier) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					synfig::Point distance_1 = selected_bezier->p1->get_trans_point() - mouse_pos;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					synfig::Point distance_2 = selected_bezier->p2->get_trans_point() - mouse_pos;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					if ( distance_1.mag() > radius*2
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					  && distance_2.mag() > radius*2 )
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
						// If we click a selected bezier
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
						// not too close to the endpoints
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
						// We give the states first priority to process the
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
						// event so as not to interfere with the bline tool
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
						set_drag_mode(DRAG_BEZIER);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
						drag_point=mouse_pos;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
						start_bezier_drag(mouse_pos, bezier_click_pos);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
						return true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				// I commented out this section because
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				// it was causing issues when rotoscoping.
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				// At the moment, we don't need it, so
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				// this was the easiest way to fix the problem.
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				//else
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				//if(selected_bezier)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				//{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				//	selected_duck=0;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				//	selected_bezier->signal_user_click(0)(bezier_click_pos);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				//}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				// Check for a guide click
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				if (show_guides) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					GuideList::iterator iter = find_guide(mouse_pos,radius);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					if (iter != get_guide_list().end()) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
						set_drag_mode(DRAG_GUIDE);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
						curr_guide = iter;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
						return true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				// All else fails, try making a selection box
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				set_drag_mode(DRAG_BOX);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				curr_point = drag_point = mouse_pos;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				return true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			selected_bezier=0;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		case 2:	{ // Attempt to drag and move the window
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			cancel_drag_on_mBtn_press();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if (Duck::Handle duck = find_duck(mouse_pos, radius))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				duck->signal_user_click(1)();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			else
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if(Bezier::Handle bezier = find_bezier(mouse_pos, radius, &bezier_click_pos))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				bezier->signal_user_click(1)(bezier_click_pos);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if (canvas_view->get_smach().process_event(EventMouse(EVENT_WORKAREA_MOUSE_BUTTON_DOWN,BUTTON_MIDDLE,mouse_pos,pressure,modifier))==Smach::RESULT_OK) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				set_drag_mode(
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					(modifier & GDK_CONTROL_MASK) ? DRAG_ZOOM_WINDOW
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				  : (modifier & GDK_SHIFT_MASK)   ? DRAG_ROTATE_WINDOW
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				  : DRAG_WINDOW );
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				drag_point = (modifier & GDK_CONTROL_MASK) ? synfig::Point(event->motion.x, event->motion.y) :
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
							mouse_pos;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				signal_user_click(1)(mouse_pos);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		case 3:	{ // Attempt to either get info on a duck, or open the menu
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			cancel_drag_on_mBtn_press();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if (Duck::Handle duck = find_duck(mouse_pos, radius)) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				if (get_selected_ducks().size() <= 1)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					duck->signal_user_click(2)();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				else
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					canvas_view->get_smach().process_event(EventMouse(EVENT_WORKAREA_MULTIPLE_DUCKS_CLICKED,BUTTON_RIGHT,mouse_pos,pressure,modifier,duck));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				return true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if (Bezier::Handle bezier = find_bezier(mouse_pos, radius, &bezier_click_pos)) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				bezier->signal_user_click(2)(bezier_click_pos);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				return true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if(guide_highlighted){
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				Gtk::Menu* guide_menu(manage(new Gtk::Menu()));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				guide_menu->signal_hide().connect(sigc::bind(sigc::ptr_fun(&delete_widget), guide_menu));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				Gtk::MenuItem *item = manage(new Gtk::MenuItem(_("_Edit Guide")));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				item->set_use_underline(true);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				item->show();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				item->signal_activate().connect(
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
						sigc::mem_fun(guide_dialog,&Gtk::Widget::show));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				guide_menu->append(*item);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				item = manage(new Gtk::MenuItem(_("_Delete")));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				item->set_use_underline(true);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				item->show();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				item->signal_activate().connect(sigc::track_obj([this](){
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					get_guide_list().erase(this->curr_guide);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				}, *this));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				guide_menu->append(*item);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				guide_menu->popup(3, gtk_get_current_event_time());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				guide_dialog.set_current_guide(curr_guide);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				return true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if (Layer::Handle layer = get_canvas()->find_layer(get_canvas_view()->get_context_params(), mouse_pos)) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				if (canvas_view->get_smach().process_event(EventLayerClick(layer, BUTTON_RIGHT, mouse_pos)) == Smach::RESULT_OK)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					return false;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				return true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			canvas_view->get_smach().process_event(EventMouse(
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				EVENT_WORKAREA_MOUSE_BUTTON_DOWN, BUTTON_RIGHT, mouse_pos, pressure, modifier ));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			//if(canvas_view->get_smach().process_event(EventMouse(EVENT_WORKAREA_MOUSE_BUTTON_DOWN,BUTTON_RIGHT,mouse_pos,pressure,modifier))==Smach::RESULT_OK) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			//	//popup_menu();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			//	return true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			//}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		case 4:
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			signal_user_click(3)(mouse_pos);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		case 5:
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			signal_user_click(4)(mouse_pos);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		default:
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	case GDK_MOTION_NOTIFY: {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if (event->motion.time - last_event_time < 25)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			return true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		last_event_time = event->motion.time;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		curr_point = mouse_pos;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		signal_cursor_moved_();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		// Guide/Duck highlights on hover
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		switch(get_drag_mode()) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		case DRAG_NONE: {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			GuideList::iterator iter = find_guide(mouse_pos,radius);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if (iter != curr_guide) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				curr_guide = iter;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				drawing_area->queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			guide_highlighted = iter != get_guide_list().end();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
            Duck::Handle duck = find_duck(mouse_pos, radius);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
            if (duck != hover_duck) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
                hover_duck = duck;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
                drawing_area->queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
            }
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
    		break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		case DRAG_DUCK: {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if (canvas_view->get_cancel_status()) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				set_drag_mode(DRAG_NONE);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				canvas_view->queue_rebuild_ducks();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				return true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			//Point point((mouse_pos-selected_duck->get_origin())/selected_duck->get_scalar());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			//if(get_grid_snap()) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			//	point[0]=floor(point[0]/grid_size[0]+0.5)*grid_size[0];
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			//	point[1]=floor(point[1]/grid_size[1]+0.5)*grid_size[1];
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			//}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			//selected_duck->set_point(point);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			set_axis_lock(event->motion.state & GDK_SHIFT_MASK);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			translate_selected_ducks(mouse_pos);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			drawing_area->queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		case DRAG_BEZIER: {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if (canvas_view->get_cancel_status()) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				set_drag_mode(DRAG_NONE);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				canvas_view->queue_rebuild_ducks();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				return true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			translate_selected_bezier(mouse_pos);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			drawing_area->queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	        break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		case DRAG_BOX: {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			curr_point=mouse_pos;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			drawing_area->queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	        break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		case DRAG_GUIDE: {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if (!rotate_guide){
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				curr_guide->point[0] = mouse_pos[0];
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				curr_guide->point[1] = mouse_pos[1];
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			} else if(rotate_guide && !from_ruler_event) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					float slope = (mouse_pos[1] - curr_guide->point[1])/(mouse_pos[0] - curr_guide->point[0]);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					//just change the angle of the ruler
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					curr_guide->angle = synfig::Angle::rad(atan(slope));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			drawing_area->queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	        break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		default: break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		} // end switch dragging
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if (get_drag_mode() != DRAG_WINDOW) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			// Update those triangle things on the rulers
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			const synfig::Point point(mouse_pos);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			hruler->set_position( Distance(point[0], Distance::SYSTEM_UNITS).get(App::distance_system, get_canvas()->rend_desc()) );
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			vruler->set_position( Distance(point[1], Distance::SYSTEM_UNITS).get(App::distance_system, get_canvas()->rend_desc()) );
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if (get_drag_mode() == DRAG_WINDOW) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			set_focus_point(get_focus_point() + mouse_pos-drag_point);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		} else
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if (get_drag_mode() == DRAG_ZOOM_WINDOW) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			set_zoom(get_zoom() * (1.0 + (drag_point[1] - event->motion.y) / 100.0));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			drag_point = synfig::Point(event->motion.x, event->motion.y);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		} else {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			MouseButton button = event->motion.state & GDK_BUTTON1_MASK ? BUTTON_LEFT
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					           : event->motion.state & GDK_BUTTON2_MASK ? BUTTON_MIDDLE
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					           : event->motion.state & GDK_BUTTON3_MASK ? BUTTON_RIGHT
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					           : BUTTON_NONE;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			EventKey event = button == BUTTON_NONE ? EVENT_WORKAREA_MOUSE_MOTION : EVENT_WORKAREA_MOUSE_BUTTON_DRAG;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			Smach::event_result er = canvas_view->get_smach().process_event(
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				EventMouse(event, button, mouse_pos, pressure, modifier) );
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if (er == Smach::RESULT_ACCEPT)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				return true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	case GDK_BUTTON_RELEASE: {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		bool ret = false;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		switch (get_drag_mode()) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		case DRAG_GUIDE: {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			double y(event->button.y), x(event->button.x);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			// Erase the guides if dragged into the rulers
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if((!std::isnan(x) && x<0.0) || (!std::isnan(y) && y<0.0))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				get_guide_list().erase(curr_guide);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			drawing_area->queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			set_drag_mode(DRAG_NONE);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			save_meta_data();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			return true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		case DRAG_DUCK: {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			synfigapp::Action::PassiveGrouper grouper(instance.get(),_("Move"));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			LockDucks lock(get_canvas_view()); // don't rebuild ducks until end_duck_drag will called
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			set_drag_mode(DRAG_NONE);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			//translate_selected_ducks(mouse_pos);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			set_axis_lock(false);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if (!end_duck_drag()) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				//!TODO Remove HARDCODED UI SPECIFICATION, make it config ready
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				// Single click duck selection on WorkArea [Part II]
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				// if we originally clicked on a selected duck ...
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				if (clicked_duck) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					// ... and CTRL is pressed, then just toggle the clicked duck
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					//     or not SHIFT is pressed, make the clicked duck the
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					//     only selected duck. (Nota : SHIFT just add to the selection)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					if (modifier & GDK_CONTROL_MASK) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
						unselect_duck(clicked_duck);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					} else
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					if (!(modifier & GDK_SHIFT_MASK)) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
						clear_selected_ducks();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
						select_duck(clicked_duck);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					clicked_duck->signal_user_click(0)();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			//queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			clicked_duck=0;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			ret = true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		case DRAG_BEZIER: {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			synfigapp::Action::PassiveGrouper grouper(instance.get(),_("Move"));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			LockDucks lock(get_canvas_view()); // don't rebuild ducks until end_duck_drag will called
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			set_drag_mode(DRAG_NONE);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			//translate_selected_ducks(mouse_pos);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			set_axis_lock(false);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if (!end_bezier_drag()) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				// We didn't move the bezier, just clicked on it
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				canvas_view->get_smach().process_event(EventMouse(
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					EVENT_WORKAREA_MOUSE_BUTTON_DOWN, BUTTON_LEFT, mouse_pos, pressure, modifier ));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				canvas_view->get_smach().process_event(EventMouse(
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					EVENT_WORKAREA_MOUSE_BUTTON_UP, BUTTON_LEFT, mouse_pos, pressure, modifier ));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			//queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			clicked_duck = 0;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			ret = true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		case DRAG_BOX: {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			set_drag_mode(DRAG_NONE);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if((drag_point-mouse_pos).mag()>radius/2.0f)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				if(canvas_view->get_smach().process_event(EventBox(drag_point,mouse_pos,MouseButton(event->button.button),modifier))==Smach::RESULT_ACCEPT)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					return true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
                /*
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
                 * Commented out because now the work is
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
                 * done in Renderer_Dragbox::event_vfunc
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
                 *
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				// when dragging a box around some ducks:
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				// SHIFT selects; CTRL toggles; SHIFT+CTRL unselects; <none> clears all then selects
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				if(modifier&GDK_SHIFT_MASK)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					select_ducks_in_box(drag_point,mouse_pos);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				if(modifier&GDK_CONTROL_MASK)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					toggle_select_ducks_in_box(drag_point,mouse_pos);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				else if(!(modifier&GDK_SHIFT_MASK))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					clear_selected_ducks();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					select_ducks_in_box(drag_point,mouse_pos);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				*
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				*/
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				ret=true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			else
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				if(allow_layer_clicks)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					Layer::Handle layer(get_canvas()->find_layer(get_canvas_view()->get_context_params(),drag_point));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					//if(layer)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
						if(canvas_view->get_smach().process_event(EventLayerClick(layer,BUTTON_LEFT,mouse_pos,modifier))==Smach::RESULT_OK)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
							signal_layer_selected_(layer);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
						ret=true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				else
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					signal_user_click(0)(mouse_pos);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			drawing_area->queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		default: break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		} //end switch dragging
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		set_drag_mode(DRAG_NONE);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		Smach::event_result er = canvas_view->get_smach().process_event(
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			EventMouse(
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				EVENT_WORKAREA_MOUSE_BUTTON_UP,
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				MouseButton(event->button.button),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				mouse_pos,
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				pressure,
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				modifier ));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if (er == Smach::RESULT_ACCEPT)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			ret = true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return ret;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	case GDK_SCROLL: {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		// Scroll up/down (or 2-finger trackpad): pan canvas
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		// Shift + scroll up/down: pan horizontally
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		// Ctrl + scroll (or Cmd + scroll on macOS): zoom around pointer
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#ifdef __APPLE__
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		const bool zoom_mod = (modifier & (GDK_CONTROL_MASK | GDK_META_MASK | GDK_MOD2_MASK)) != 0;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#else
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		const bool zoom_mod = (modifier & GDK_CONTROL_MASK) != 0;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
#endif
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if (zoom_mod) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			switch (event->scroll.direction) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			case GDK_SCROLL_UP:
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			case GDK_SCROLL_RIGHT:
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				zoom_at(zoom * zoom_factor, mouse_pos);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			case GDK_SCROLL_DOWN:
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			case GDK_SCROLL_LEFT:
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				zoom_at(zoom / zoom_factor, mouse_pos);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			case GDK_SCROLL_SMOOTH: {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				double delta = event->scroll.delta_y;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				if (std::fabs(delta) < 1e-6)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					delta = -event->scroll.delta_x;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				if (std::fabs(delta) >= 1e-6) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					const double clamped = std::max(-4.0, std::min(4.0, smooth_scroll_steps(delta)));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					zoom_at(zoom * static_cast<float>(std::pow(zoom_factor, -clamped)), mouse_pos);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			default:
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		} else
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if (modifier & GDK_SHIFT_MASK) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			const double scroll_pixel = 20.0;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			switch (event->scroll.direction) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			case GDK_SCROLL_UP:
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				get_scrollx_adjustment()->set_value(get_scrollx_adjustment()->get_value() - scroll_pixel * pw);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			case GDK_SCROLL_DOWN:
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				get_scrollx_adjustment()->set_value(get_scrollx_adjustment()->get_value() + scroll_pixel * pw);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			case GDK_SCROLL_LEFT:
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				get_scrolly_adjustment()->set_value(get_scrolly_adjustment()->get_value() + scroll_pixel * ph);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			case GDK_SCROLL_RIGHT:
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				get_scrolly_adjustment()->set_value(get_scrolly_adjustment()->get_value() - scroll_pixel * ph);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			case GDK_SCROLL_SMOOTH:
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				if (std::fabs(event->scroll.delta_y) >= 1e-6)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					get_scrollx_adjustment()->set_value(get_scrollx_adjustment()->get_value() + smooth_scroll_pixels(event->scroll.delta_y, scroll_pixel) * pw);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				if (std::fabs(event->scroll.delta_x) >= 1e-6)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					get_scrolly_adjustment()->set_value(get_scrolly_adjustment()->get_value() - smooth_scroll_pixels(event->scroll.delta_x, scroll_pixel) * ph);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			default:
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		} else {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			const double scroll_pixel = 20.0;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			switch (event->scroll.direction) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			case GDK_SCROLL_UP:
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				get_scrolly_adjustment()->set_value(get_scrolly_adjustment()->get_value() + scroll_pixel * ph);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			case GDK_SCROLL_DOWN:
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				get_scrolly_adjustment()->set_value(get_scrolly_adjustment()->get_value() - scroll_pixel * ph);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			case GDK_SCROLL_LEFT:
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				get_scrollx_adjustment()->set_value(get_scrollx_adjustment()->get_value() - scroll_pixel * pw);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			case GDK_SCROLL_RIGHT:
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				get_scrollx_adjustment()->set_value(get_scrollx_adjustment()->get_value() + scroll_pixel * pw);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			case GDK_SCROLL_SMOOTH:
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				if (std::fabs(event->scroll.delta_x) >= 1e-6)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					get_scrollx_adjustment()->set_value(get_scrollx_adjustment()->get_value() + smooth_scroll_pixels(event->scroll.delta_x, scroll_pixel) * pw);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				if (std::fabs(event->scroll.delta_y) >= 1e-6)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					get_scrolly_adjustment()->set_value(get_scrolly_adjustment()->get_value() - smooth_scroll_pixels(event->scroll.delta_y, scroll_pixel) * ph);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			default:
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	default: break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	return false;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	SYNFIG_EXCEPTION_GUARD_END_BOOL(true)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
bool
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::on_hruler_event(GdkEvent *event)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	SYNFIG_EXCEPTION_GUARD_BEGIN()
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	switch(event->type) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	case GDK_BUTTON_PRESS:
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		from_ruler_event = true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if (get_drag_mode() == DRAG_NONE && show_guides) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			set_drag_mode(DRAG_GUIDE);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			curr_guide = get_guide_list().insert(get_guide_list().begin(),{synfig::Point(((1.0/2.0)*(drawing_area->get_window()->get_width())*get_pw())+ get_window_tl()[0], 0),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
																			   synfig::Angle::rad(0)});
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	case GDK_MOTION_NOTIFY:
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		// Guide movement
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if (get_drag_mode() == DRAG_GUIDE) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			// Event is in the hruler, which has a slightly different
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			// coordinate system from the canvas.
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			event->motion.y -= hruler->get_height()+2;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			// call the on drawing area event to refresh everything.
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			return on_drawing_area_event(event);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	case GDK_BUTTON_RELEASE:
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		from_ruler_event = false;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if (get_drag_mode() == DRAG_GUIDE) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			set_drag_mode(DRAG_NONE);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			save_meta_data();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	default:
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	return false;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	SYNFIG_EXCEPTION_GUARD_END_BOOL(true)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
bool
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::on_vruler_event(GdkEvent *event)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	SYNFIG_EXCEPTION_GUARD_BEGIN()
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	switch(event->type) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	case GDK_BUTTON_PRESS:
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		from_ruler_event = true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if (get_drag_mode() == DRAG_NONE && show_guides) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			set_drag_mode(DRAG_GUIDE);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			curr_guide = get_guide_list().insert(get_guide_list().begin(),{synfig::Point(0 ,((1.0/2.0)*(drawing_area->get_window()->get_height())*get_ph())+ get_window_tl()[1]),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
																			   synfig::Angle::deg(90)});
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	case GDK_MOTION_NOTIFY:
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		// Guide movement
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if (get_drag_mode() == DRAG_GUIDE) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			// Event is in the vruler, which has a slightly different
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			// coordinate system from the canvas.
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			event->motion.x -= vruler->get_width()+2;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			// call the on drawing area event to refresh everything.
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			return on_drawing_area_event(event);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	case GDK_BUTTON_RELEASE:
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		from_ruler_event = false;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if (get_drag_mode() == DRAG_GUIDE) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			set_drag_mode(DRAG_NONE);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			save_meta_data();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	default:
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		break;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	return false;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	SYNFIG_EXCEPTION_GUARD_END_BOOL(true)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::on_duck_selection_single(const Duck::Handle& duck)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (get_drag_mode() == DRAG_NONE) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		studio::LayerTree* tree_layer(dynamic_cast<studio::LayerTree*>(canvas_view->get_ext_widget("layers_cmp")));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		tree_layer->select_param(duck->get_value_desc());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::refresh_dimension_info()
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	const RendDesc &desc = get_canvas()->rend_desc();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	w = (int)(desc.get_w()*zoom);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	h = (int)(desc.get_h()*zoom);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (drawing_area->get_width()<=0 || drawing_area->get_height()<=0 || w<=0 || h<=0)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	thumb_w = THUMB_SIZE;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	thumb_h = (thumb_w*desc.get_h() + desc.get_w()/2)/desc.get_w(); // add desc.get_w()/2 for valid rounding
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	synfig::RendDesc &rend_desc(get_canvas()->rend_desc());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	canvaswidth=rend_desc.get_br()[0]-rend_desc.get_tl()[0];
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	canvasheight=rend_desc.get_br()[1]-rend_desc.get_tl()[1];
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	pw=canvaswidth/w;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	ph=canvasheight/h;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	ConfigureAdjustment(scrollx_adjustment)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		.set_lower(-fabs(canvaswidth))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		.set_upper(fabs(canvaswidth))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		.set_step_increment(fabs(pw))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		.set_page_increment(fabs(get_grid_size()[0]))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		.finish();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	ConfigureAdjustment(scrolly_adjustment)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		.set_lower(-fabs(canvasheight))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		.set_upper(fabs(canvasheight))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		.set_step_increment(fabs(ph))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		.set_page_increment(fabs(get_grid_size()[1]))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		.finish();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	const synfig::Point focus_point(get_focus_point());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	const synfig::Real x(focus_point[0]/pw+drawing_area->get_width()/2-w/2);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	const synfig::Real y(focus_point[1]/ph+drawing_area->get_height()/2-h/2);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	window_tl[0]=rend_desc.get_tl()[0]-pw*x;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	window_br[0]=rend_desc.get_br()[0]+pw*(drawing_area->get_width()-x-w);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	window_tl[1]=rend_desc.get_tl()[1]-ph*y;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	window_br[1]=rend_desc.get_br()[1]+ph*(drawing_area->get_height()-y-h);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	hruler->set_min( Distance(window_tl[0],Distance::SYSTEM_UNITS).get(App::distance_system,rend_desc) );
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	hruler->set_max( Distance(window_br[0],Distance::SYSTEM_UNITS).get(App::distance_system,rend_desc) );
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	vruler->set_min( Distance(window_tl[1],Distance::SYSTEM_UNITS).get(App::distance_system,rend_desc) );
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	vruler->set_max( Distance(window_br[1],Distance::SYSTEM_UNITS).get(App::distance_system,rend_desc) );
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	view_window_changed();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
synfig::Point
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::screen_to_comp_coords(synfig::Point pos)const
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	synfig::RendDesc &rend_desc(get_canvas()->rend_desc());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	//synfig::Vector::value_type canvaswidth=rend_desc.get_br()[0]-rend_desc.get_tl()[0];
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	//synfig::Vector::value_type canvasheight=rend_desc.get_br()[1]-rend_desc.get_tl()[1];
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	//synfig::Vector::value_type pw=canvaswidth/w;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	//synfig::Vector::value_type ph=canvasheight/h;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	Vector focus_point=get_focus_point();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	synfig::Vector::value_type x=focus_point[0]/pw+drawing_area->get_width()/2-w/2;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	synfig::Vector::value_type y=focus_point[1]/ph+drawing_area->get_height()/2-h/2;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	return rend_desc.get_tl()-synfig::Point(pw*x,ph*y)+synfig::Point(pw*pos[0],ph*pos[1]);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
synfig::Point
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::comp_to_screen_coords(synfig::Point pos)const
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	synfig::RendDesc &rend_desc(get_canvas()->rend_desc());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	Vector focus_point=get_focus_point();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	synfig::Vector::value_type x=focus_point[0]/pw+drawing_area->get_width()/2-w/2;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	synfig::Vector::value_type y=focus_point[1]/ph+drawing_area->get_height()/2-h/2;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	return -rend_desc.get_tl().multiply_coords(Point(1./pw,1./ph))+synfig::Point(x,y)+synfig::Point(pos[0]/pw,pos[1]/ph);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
synfig::VectorInt
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::get_windows_offset() const
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	const synfig::Vector focus_point(get_focus_point());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// Calculate the window coordinates of the top-left
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// corner of the canvas.
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	const synfig::Vector::value_type
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		x(focus_point[0]/pw+drawing_area->get_width()/2-w/2),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		y(focus_point[1]/ph+drawing_area->get_height()/2-h/2);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	return VectorInt(int(x), int(y));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
synfig::RectInt
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::get_window_rect() const
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	VectorInt offset = get_windows_offset();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	RectInt rect(
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		-offset[0],
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		-offset[1],
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		-offset[0] + drawing_area->get_width(),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		-offset[1] + drawing_area->get_height() );
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	rect_set_intersect(rect, rect, RectInt(0, 0, w, h));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	return rect;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
bool
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::refresh(const Cairo::RefPtr<Cairo::Context> &/*cr*/)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	SYNFIG_EXCEPTION_GUARD_BEGIN()
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	assert(get_canvas());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// Check if the window we want draw is ready
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	Glib::RefPtr<Gdk::Window> draw_area_window = drawing_area->get_window();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (!draw_area_window) return false;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	const Vector focus_point(get_focus_point());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// Update the old focus point
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	last_focus_point=focus_point;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// Draw out the renderables
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		for (const auto& workarea_renderer : renderer_set_) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if (workarea_renderer->get_enabled()) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				workarea_renderer->render_vfunc(
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					draw_area_window,
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					Gdk::Rectangle(0, 0, draw_area_window->get_width(), draw_area_window->get_height())
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// If we are in animate mode, draw a red border around the screen
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(canvas_interface->get_mode()&synfigapp::MODE_ANIMATE)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		// So let's do it in a more primitive fashion.
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		Cairo::RefPtr<Cairo::Context> cr = draw_area_window->create_cairo_context();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		cr->save();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		cr->set_source_rgb(1,0,0);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		cr->set_line_cap(Cairo::LINE_CAP_BUTT);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		cr->set_line_join(Cairo::LINE_JOIN_MITER);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		cr->set_antialias(Cairo::ANTIALIAS_NONE);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		cr->set_line_width(10);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		cr->rectangle(0, 0, drawing_area->get_width(),drawing_area->get_height());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		cr->stroke();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		cr->restore();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	return true;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	SYNFIG_EXCEPTION_GUARD_END_BOOL(true)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
String
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::get_renderer() const
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (get_low_resolution_flag())
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		String renderer = synfig::strprintf("software-low%d", get_low_res_pixel_size());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if (synfig::rendering::Renderer::get_renderers().count(renderer))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			return renderer;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	return App::workarea_renderer;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::set_low_res_pixel_size(int x)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(x==low_res_pixel_size)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	low_res_pixel_size=x;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	queue_render();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::queue_scroll()
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	//!Check if the window we want draw is ready
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	Glib::RefPtr<Gdk::Window> draw_area_window = drawing_area->get_window();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(!draw_area_window) return;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
//	const synfig::RendDesc &rend_desc(get_canvas()->rend_desc());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	const synfig::Point focus_point(get_focus_point());
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	const synfig::Real
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		new_x(focus_point[0]/pw+drawing_area->get_width()/2-w/2),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		new_y(focus_point[1]/ph+drawing_area->get_height()/2-h/2);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	const synfig::Real
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		old_x(last_focus_point[0]/pw+drawing_area->get_width()/2-w/2),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		old_y(last_focus_point[1]/ph+drawing_area->get_height()/2-h/2);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// If the coordinates didn't change, we shouldn't queue a draw
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(old_x==new_x && old_y==new_y)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	const int
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		dx(round_to_int(old_x)-round_to_int(new_x)),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		dy(round_to_int(old_y)-round_to_int(new_y));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	draw_area_window->scroll(-dx,-dy);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (timecode_width && timecode_height)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		drawing_area->queue_draw_area(timecode_x,    timecode_y,    timecode_x+timecode_width,    timecode_y+timecode_height);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		drawing_area->queue_draw_area(timecode_x-dx, timecode_y-dy, timecode_x-dx+timecode_width, timecode_y-dy+timecode_height);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (bonesetup_width && bonesetup_height)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		drawing_area->queue_draw_area(bonesetup_x,    bonesetup_y,    bonesetup_x+bonesetup_width,    bonesetup_y+bonesetup_height);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		drawing_area->queue_draw_area(bonesetup_x-dx, bonesetup_y-dy, bonesetup_x-dx+bonesetup_width, bonesetup_y-dy+bonesetup_height);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(canvas_interface->get_mode()&synfigapp::MODE_ANIMATE)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		int maxx = drawing_area->get_width()-1;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		int maxy = drawing_area->get_height()-1;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if (dx > 0)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			drawing_area->queue_draw_area(      0, 0,       1, maxy);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			drawing_area->queue_draw_area(maxx-dx, 0, maxx-dx, maxy);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		else if (dx < 0)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			drawing_area->queue_draw_area(   maxx, 0,    maxx, maxy);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			drawing_area->queue_draw_area(    -dx, 0,     -dx, maxy);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if (dy > 0)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			drawing_area->queue_draw_area(0,       0, maxx,       1);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			drawing_area->queue_draw_area(0, maxy-dy, maxx, maxy-dy);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		else if (dy < 0)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			drawing_area->queue_draw_area(0,    maxy, maxx,    maxy);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			drawing_area->queue_draw_area(0,     -dy, maxx,     -dy);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	last_focus_point=focus_point;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
studio::WorkArea::zoom_at(float new_zoom, const synfig::Point& cursor_comp)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	const float old_zoom = zoom;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	new_zoom = synfig::clamp(new_zoom, 1.0f / 128.0f, 128.0f);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (new_zoom == old_zoom)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	const float ratio = new_zoom / old_zoom;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	const synfig::Point realcenter = (window_tl + window_br) / 2.0;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	const synfig::Vector offset = cursor_comp - realcenter;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	set_focus_point(get_focus_point() - offset * (1.0 - 1.0 / ratio));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	set_zoom(new_zoom);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
studio::WorkArea::zoom_in()
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	set_zoom(zoom*zoom_factor);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
studio::WorkArea::zoom_out()
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	set_zoom(zoom/zoom_factor);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
studio::WorkArea::zoom_fit()
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	float new_zoom(std::min(drawing_area->get_width() * zoom / w,
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					   drawing_area->get_height() * zoom / h) * 0.995);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (zoom / new_zoom > 0.995 && new_zoom / zoom > 0.995)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		set_zoom(prev_zoom);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return set_focus_point(previous_focus);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	previous_focus = get_focus_point();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	prev_zoom = zoom;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	set_zoom(new_zoom);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	set_focus_point(Point(0,0));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
studio::WorkArea::zoom_norm()
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (zoom == 1.0) return set_zoom(prev_zoom);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	prev_zoom = zoom;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	set_zoom(1.0f);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
studio::WorkArea::zoom_edit()
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	set_zoom(zoomdial->get_zoom(zoom));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::sync_render(bool refresh)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	dirty_trap_queued = 0;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	queued_render_connection.disconnect();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	queued_enqueue_connection.disconnect();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	const bool do_refresh = refresh || queued_render_refresh;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	queued_render_refresh = false;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (do_refresh) renderer_canvas->clear_render();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	renderer_canvas->enqueue_render();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	renderer_canvas->wait_render();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// Check for frame rendering error while playing the animation, report it and stops the playback at problematic frame
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (!canvas_view || !canvas_view->time_model())
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	std::set<std::string> error_msg_set;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	renderer_canvas->get_rendering_error_messages_for_time(canvas_view->time_model()->get_time(), error_msg_set);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (!error_msg_set.empty()) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		std::string error_msg;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		for (auto& msg : error_msg_set)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			error_msg.append(msg + "\n");
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		App::get_ui_interface()->error(error_msg);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		canvas_view->stop_async();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
studio::WorkArea::queue_render(bool refresh)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	assert(dirty_trap_count >= 0);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (dirty_trap_count > 0)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		dirty_trap_queued++;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		queued_render_refresh |= refresh;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	dirty_trap_queued = 0;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	queued_render_refresh |= refresh;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (queued_render_connection.connected())
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// Coalesce burst redraw requests into one pass per idle tick (also avoids github#1071 deadlock)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	queued_render_connection = Glib::signal_idle().connect(sigc::track_obj([this] () -> bool {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		const bool do_refresh = queued_render_refresh;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		queued_render_refresh = false;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if (do_refresh) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			renderer_canvas->clear_render();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			if (!queued_enqueue_connection.connected()) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
				queued_enqueue_connection = Glib::signal_idle().connect(
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					sigc::track_obj([this] () -> bool {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
						renderer_canvas->enqueue_render();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
						return false;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					}, *this),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
					Glib::PRIORITY_DEFAULT);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		} else if (!queued_enqueue_connection.connected()) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			renderer_canvas->enqueue_render();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return false;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}, *this));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
studio::WorkArea::set_cursor(const Glib::RefPtr<Gdk::Cursor> &x)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	//!Check if the window we want draw is ready
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	Glib::RefPtr<Gdk::Window> draw_area_window = drawing_area->get_window();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (!draw_area_window) return;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	draw_area_window->set_cursor(x);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
studio::WorkArea::set_cursor(Gdk::CursorType x)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	//!Check if the window we want draw is ready
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	Glib::RefPtr<Gdk::Window> draw_area_window = drawing_area->get_window();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(!draw_area_window) return;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	draw_area_window->set_cursor(Gdk::Cursor::create(x));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
studio::WorkArea::refresh_cursor()
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
//	set_cursor(IconController::get_tool_cursor(canvas_view->get_smach().get_state_name(),drawing_area->get_window()));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
studio::WorkArea::reset_cursor()
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	//!Check if the window we want draw is ready
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	Glib::RefPtr<Gdk::Window> draw_area_window = drawing_area->get_window();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(!draw_area_window) return;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	draw_area_window->set_cursor(Gdk::Cursor::create(Gdk::TOP_LEFT_ARROW));
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
//	set_cursor(Gdk::TOP_LEFT_ARROW);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
studio::WorkArea::set_zoom(float z)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	z=synfig::clamp(z,1.0f/128.0f,128.0f);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	zoomdial->set_zoom(z);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(z==zoom)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	zoom = z;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	refresh_dimension_info();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// TODO: FIXME: QuickHack
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (canvas_view->get_smach().get_state_name() != std::string("polygon")
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	 && canvas_view->get_smach().get_state_name() != std::string("bline"))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			canvas_view->queue_rebuild_ducks();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::set_selected_value_node(synfig::ValueNode::LooseHandle x)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(x!=selected_value_node_)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		selected_value_node_=x;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::cancel_drag_on_mBtn_press()
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (get_drag_mode() == DRAG_DUCK || get_drag_mode() == DRAG_BEZIER) {
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		set_drag_mode(DRAG_NONE);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		canvas_view->queue_rebuild_ducks();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::set_active_bone_value_node(synfig::ValueNode::LooseHandle x)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if(x!=active_bone_)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		if (x && !synfig::ValueNode_Bone::Handle::cast_dynamic(x))
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
			return;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		active_bone_=x;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::insert_renderer(const etl::handle<WorkAreaRenderer> &x)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	renderer_set_.insert(x);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	x->set_work_area(this);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::insert_renderer(const etl::handle<WorkAreaRenderer> &x, int priority)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	x->set_priority(priority);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	insert_renderer(x);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::erase_renderer(const etl::handle<WorkAreaRenderer> &x)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	x->set_work_area(0);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	renderer_set_.erase(x);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// because erase_renderer is called only form destructor, we do not need to
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	// queue draw widget update (GTK error is produced)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::resort_render_set()
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	std::set<etl::handle<WorkAreaRenderer> > tmp(
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		renderer_set_.begin(),
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		renderer_set_.end()
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	renderer_set_.swap(tmp);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	queue_draw();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
bool 
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::get_keyframe_lock_past() const
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (!canvas_view)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return false;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	return (canvas_view->get_mode() & synfigapp::MODE_ANIMATE_PAST);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
bool 
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::get_keyframe_lock_future() const
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (!canvas_view)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return false;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	return (canvas_view->get_mode() & synfigapp::MODE_ANIMATE_FUTURE);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void 
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::set_keyframe_lock_past(bool enabled)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (!canvas_view)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	auto mode = canvas_view->get_mode();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (enabled)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		mode = synfigapp::set_flag(mode, synfigapp::MODE_ANIMATE_PAST);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	else
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		mode = synfigapp::clear_flag(mode, synfigapp::MODE_ANIMATE_PAST);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	canvas_view->set_mode(mode);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
void 
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
WorkArea::set_keyframe_lock_future(bool enabled)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
{
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (!canvas_view)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		return;
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	auto mode = canvas_view->get_mode();
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	if (enabled)
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		mode = synfigapp::set_flag(mode, synfigapp::MODE_ANIMATE_FUTURE);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	else
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
		mode = synfigapp::clear_flag(mode, synfigapp::MODE_ANIMATE_FUTURE);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	canvas_view->set_mode(mode);
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
	
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
}
#include <synfigapp/main.h>
#include <synfigapp/settings.h>
