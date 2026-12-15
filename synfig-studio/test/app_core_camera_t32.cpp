/* === L U L L A B Y ======================================================= */
/*!	\file test/app_core_camera_t32.cpp
**	\brief Tests for T3.2 Native Core Camera (Perspective multiplane Z parallax,
**	       Orthographic, Truck Z, Pan/Rotate/Zoom, Parent Peg, Animatable FOV,
**	       Maintain Size pixel-invariance, Top/Side multiplane, Multi-Camera render).
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#include <cmath>
#include <iostream>
#include <vector>

#include <synfig/angle.h>
#include <synfig/canvas.h>
#include <synfig/color.h>
#include <synfig/context.h>
#include <synfig/filesystem_path.h>
#include <synfig/surface.h>

#include <synfigapp/cameramanager.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>

using namespace synfig;
using namespace synfigapp;

static int failures = 0;

#define CHECK(cond, msg) do { \
	if (!(cond)) { \
		std::cerr << "FAIL [" << __LINE__ << "]: " << (msg) << "\n"; \
		++failures; \
	} \
} while (0)

static String exe_root_path(const char* argv0)
{
	String s = argv0 ? String(argv0) : String();
#ifdef _WIN32
	return filesystem::Path::absolute_path(s + "/../../");
#else
	return filesystem::Path::absolute_path(s + "/../../../");
#endif
}

static int count_color_pixels(const Surface& s, float r_min, float g_min, float b_min, float r_max, float g_max, float b_max)
{
	int count = 0;
	for (int y = 0; y < s.get_h(); ++y) {
		for (int x = 0; x < s.get_w(); ++x) {
			const Color& c = s[y][x];
			if (c.get_a() > 0.8f
			 && c.get_r() >= r_min && c.get_r() <= r_max
			 && c.get_g() >= g_min && c.get_g() <= g_max
			 && c.get_b() >= b_min && c.get_b() <= b_max)
				++count;
		}
	}
	return count;
}

static void test_perspective_multiplane_ortho_and_maintain_size()
{
	Canvas::Handle canvas = Canvas::create();
	canvas->rend_desc().set_tl(Point(-4.0, 4.0));
	canvas->rend_desc().set_br(Point(4.0, -4.0));
	canvas->rend_desc().set_frame_rate(24.0f);
	etl::handle<Instance> instance = Instance::create(canvas, FileSystem::Handle());
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);

	// Foreground red circle at z = 0, centered at (-1.5, 0), radius 0.6
	Layer::Handle fg = ci->layer_create("circle", canvas);
	fg->set_description("Foreground");
	fg->set_param("origin", ValueBase(Point(-1.5, 0.0)));
	fg->set_param("radius", ValueBase(Real(0.6)));
	fg->set_param("color", ValueBase(Color(1, 0, 0, 1)));
	fg->set_param("z_depth", ValueBase(Real(0.0)));
	ci->layer_add_action(fg);

	// Background blue circle at z = +12 (far behind in Synfig z_depth!), centered at (+1.5, 0), radius 0.6
	Layer::Handle bg = ci->layer_create("circle", canvas);
	bg->set_description("Background");
	bg->set_param("origin", ValueBase(Point(1.5, 0.0)));
	bg->set_param("radius", ValueBase(Real(0.6)));
	bg->set_param("color", ValueBase(Color(0, 0, 1, 1)));
	bg->set_param("z_depth", ValueBase(Real(12.0)));
	ci->layer_add_action(bg);

	// 1. Add native Perspective Camera with Parent Peg
	Layer::Handle cam = CameraManager::add_camera(*ci, "MainCam", true, false, true);
	CHECK(bool(cam) && cam->get_name() == "lullaby_camera", "added native lullaby_camera layer");
	CHECK(CameraManager::list_cameras(canvas).size() == 1, "list_cameras returned 1 camera");
	CHECK(CameraManager::get_active_camera(canvas) == cam, "MainCam is active camera");

	// Render in Perspective at z_pos = 0: FG (z=0 -> scale 1.0) MUST be ~4x area (2x radius) of BG (z=+12 -> scale 0.5)!
	const Surface s_persp = CameraManager::render_from_camera(canvas, cam, 160, 160, Time(0.0));
	const int red_p0 = count_color_pixels(s_persp, 0.8f, 0.0f, 0.0f, 1.1f, 0.2f, 0.2f);
	const int blue_p0 = count_color_pixels(s_persp, 0.0f, 0.0f, 0.8f, 0.2f, 0.2f, 1.1f);
	CHECK(red_p0 > 200 && blue_p0 > 40, "both FG and BG rendered through native camera");
	CHECK(red_p0 > blue_p0 * 3, "Perspective multiplane: FG (z=0) renders ~4x pixel area of distant BG (z=+12)");

	// 2. Truck In (cam z_pos = +4 toward scene): FG scales up by 12/(12-4) = 1.5x -> area grows ~2.25x!
	CHECK(CameraManager::truck_camera(*ci, cam, Real(4.0)), "truck_camera(+4.0)");
	const Surface s_truck = CameraManager::render_from_camera(canvas, cam, 160, 160, Time(0.0));
	const int red_truck = count_color_pixels(s_truck, 0.8f, 0.0f, 0.0f, 1.1f, 0.2f, 0.2f);
	CHECK(red_truck > int(red_p0 * 1.8), "Truck In enlarges foreground significantly in Perspective");
	CameraManager::truck_camera(*ci, cam, Real(-4.0)); // back to z=0

	// 3. Switch to Orthographic camera: FG (z=0) and BG (z=+12) MUST have identical rendered pixel area!
	CHECK(CameraManager::set_camera_orthographic(*ci, cam, true), "switched camera to Orthographic");
	const Surface s_ortho = CameraManager::render_from_camera(canvas, cam, 160, 160, Time(0.0));
	const int red_ortho = count_color_pixels(s_ortho, 0.8f, 0.0f, 0.0f, 1.1f, 0.2f, 0.2f);
	const int blue_ortho = count_color_pixels(s_ortho, 0.0f, 0.0f, 0.8f, 0.2f, 0.2f, 1.1f);
	CHECK(std::abs(red_ortho - blue_ortho) <= std::max(20, red_ortho / 10),
		"Orthographic camera removes Z parallax (FG and BG have equal pixel area)");
	CameraManager::set_camera_orthographic(*ci, cam, false);

	// 4. Maintain Size tool: push FG from z=0 to z=+6 while preserving apparent pixel size!
	const Real factor = CameraManager::apply_maintain_size(*ci, fg, Real(6.0), cam);
	CHECK(std::fabs(factor - 1.5) < 1e-4, "Maintain Size factor for z=0 -> z=+6 at base_d=12 is 1.5");
	const Surface s_maint = CameraManager::render_from_camera(canvas, cam, 160, 160, Time(0.0));
	const int red_maint = count_color_pixels(s_maint, 0.8f, 0.0f, 0.0f, 1.1f, 0.2f, 0.2f);
	CHECK(std::abs(red_maint - red_p0) <= std::max(30, red_p0 / 8),
		"Maintain Size kept FG apparent rendered pixel area invariant across Z move");
}

static void test_peg_fov_animation_multiplane_views_and_multicam()
{
	Canvas::Handle canvas = Canvas::create();
	canvas->rend_desc().set_tl(Point(-4.0, 4.0));
	canvas->rend_desc().set_br(Point(4.0, -4.0));
	canvas->rend_desc().set_frame_rate(24.0f);
	etl::handle<Instance> instance = Instance::create(canvas, FileSystem::Handle());
	etl::handle<CanvasInterface> ci = instance->find_canvas_interface(canvas);

	Layer::Handle dot = ci->layer_create("circle", canvas);
	dot->set_description("Subject");
	dot->set_param("origin", ValueBase(Point(0.0, 0.0)));
	dot->set_param("radius", ValueBase(Real(0.5)));
	dot->set_param("color", ValueBase(Color(0, 1, 0, 1)));
	dot->set_param("z_depth", ValueBase(Real(4.0)));
	ci->layer_add_action(dot);

	// Two cameras in the same scene: WideCam (zoom=1.0) and CloseCam (zoom=2.5)
	Layer::Handle cam_wide = CameraManager::add_camera(*ci, "WideCam", true, false, true);
	Layer::Handle cam_close = CameraManager::add_camera(*ci, "CloseCam", false, false, false);
	CameraManager::set_camera_pose(*ci, cam_close, Vector(0, 0), 0.0, Angle::zero(), 2.5);
	CHECK(CameraManager::list_cameras(canvas).size() == 2, "scene has 2 native cameras");

	// Render from chosen camera (WideCam vs CloseCam) without altering active camera!
	const Surface sw = CameraManager::render_from_camera(canvas, cam_wide, 120, 120, Time(0.0));
	const Surface sc = CameraManager::render_from_camera(canvas, cam_close, 120, 120, Time(0.0));
	const int gw = count_color_pixels(sw, 0.0f, 0.8f, 0.0f, 0.2f, 1.1f, 0.2f);
	const int gc = count_color_pixels(sc, 0.0f, 0.8f, 0.0f, 0.2f, 1.1f, 0.2f);
	CHECK(gc > gw * 4, "render_from_camera(CloseCam) renders >4x area of WideCam");
	CHECK(CameraManager::get_active_camera(canvas) == cam_wide, "render_from_camera restored active camera cleanly");

	// Parent Peg transform & Line Thickness Preview
	CHECK(CameraManager::set_camera_peg_pose(*ci, cam_wide, Vector(0.0, 0.0), -2.0, Angle::deg(15.0), 0.5),
		"Parent Peg transform applied to camera");
	CHECK(CameraManager::set_line_thickness_preview(*ci, cam_wide, true)
	   && cam_wide->get_param("line_thickness_preview").get(bool()),
		"Camera Line Thickness Preview enabled");

	// Animate Camera including Override Scene FOV & animatable FOV (20 deg -> 80 deg)
	CameraManager::set_camera_peg_pose(*ci, cam_wide, Vector(0, 0), 0.0, Angle::zero(), 1.0);
	CHECK(CameraManager::animate_camera_key(*ci, cam_wide, Time(0.0), Vector(0, 0), 0.0, Angle::zero(), 1.0, 20.0),
		"animated camera keyframe at t=0 (FOV=20)");
	CHECK(CameraManager::animate_camera_key(*ci, cam_wide, Time(1.0), Vector(0, 0), 0.0, Angle::zero(), 1.0, 80.0),
		"animated camera keyframe at t=1 (FOV=80)");
	const Surface s_narrow = CameraManager::render_from_camera(canvas, cam_wide, 120, 120, Time(0.0));
	const Surface s_wide   = CameraManager::render_from_camera(canvas, cam_wide, 120, 120, Time(1.0));
	const int g_narrow = count_color_pixels(s_narrow, 0.0f, 0.8f, 0.0f, 0.2f, 1.1f, 0.2f);
	const int g_wide   = count_color_pixels(s_wide,   0.0f, 0.8f, 0.0f, 0.2f, 1.1f, 0.2f);
	// Narrow FOV (20 deg) has larger base_dist so object at z=-4 shrinks LESS than wide FOV (80 deg)!
	CHECK(g_narrow > g_wide, "Animatable FOV changes perspective depth scale between t=0 (20deg) and t=1 (80deg)");

	// Top View and Side View Multiplane layouts
	const MultiplaneLayout top = CameraManager::compute_multiplane_layout(canvas, cam_wide, true);
	const MultiplaneLayout side = CameraManager::compute_multiplane_layout(canvas, cam_wide, false);
	CHECK(top.is_top_view && top.items.size() == 1 && std::fabs(top.items[0].z_depth - 4.0) < 1e-6,
		"Top View multiplane layout projects subject Z depth");
	CHECK(!side.is_top_view && side.items.size() == 1 && side.frustum.far_right[0] > side.frustum.far_left[0],
		"Side View multiplane layout computes camera frustum");
}

int main(int argc, char* argv[])
{
	const String root = exe_root_path(argc > 0 ? argv[0] : nullptr);
	synfigapp::Main main_app(root);

	test_perspective_multiplane_ortho_and_maintain_size();
	test_peg_fov_animation_multiplane_views_and_multicam();

	if (failures > 0) {
		std::cerr << "T3.2 Core Camera tests FAILED with " << failures << " failure(s).\n";
		return 1;
	}
	std::cout << "All T3.2 Native Core Camera tests PASSED.\n";
	return 0;
}
