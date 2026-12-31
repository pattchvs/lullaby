/* === L U L L A B Y ======================================================= */
/*! \file test/app_particle_nodes_t811.cpp
**  \brief Integration tests for T8.11 Harmony-style Node-Based Particle System
**         (Region, Region Composite, Sprite Emitter, Velocity, Gravity,
**          Wind-Friction, Kill, Move-Particles, Size, Rotation Velocity,
**          Random, System Composite, Particle-Baker, Particle-Visualizer,
**          Dots Mode & Presets).
*/
/* ========================================================================= */

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>

#include <synfig/canvas.h>
#include <synfig/filesystem_path.h>
#include <synfig/general.h>
#include <synfig/layer.h>
#include <synfig/main.h>
#include <synfig/surface.h>

#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>
#include <synfigapp/particlesystem.h>

using namespace synfig;
using namespace synfigapp;

#define CHECK(cond) do { \
	if (!(cond)) { \
		std::cerr << "FAIL at line " << __LINE__ << ": " #cond << std::endl; \
		return 1; \
	} \
} while (0)

static int count_non_transparent(const Surface& surf, float alpha_thresh = 0.05f)
{
	int count = 0;
	for (int y = 0; y < surf.get_h(); ++y) {
		for (int x = 0; x < surf.get_w(); ++x) {
			if (surf[y][x].get_a() >= alpha_thresh)
				++count;
		}
	}
	return count;
}

static String root_path_from_argv0(const char* argv0)
{
	String s = argv0 ? String(argv0) : String();
#ifdef _WIN32
	return filesystem::Path::absolute_path(s + "/../../");
#else
	return filesystem::Path::absolute_path(s + "/../../../");
#endif
}

int main(int argc, char* argv[])
{
	synfigapp::Main synfig_app_main(root_path_from_argv0(argc > 0 ? argv[0] : ""));
	(void)synfig_app_main;

	// 1. PlanarRegionNode shapes & RegionCompositeNode (Union, Intersect, Subtract)
	{
		PlanarRegionNode rect;
		rect.shape = REGION_RECTANGLE;
		rect.center = Point(0.0, 0.0);
		rect.size = Vector(4.0, 2.0);
		CHECK(rect.contains(Point(0.0, 0.0)));
		CHECK(rect.contains(Point(1.9, 0.9)));
		CHECK(!rect.contains(Point(2.5, 0.0)));

		PlanarRegionNode circle;
		circle.shape = REGION_CIRCLE;
		circle.center = Point(2.0, 0.0);
		circle.size = Vector(3.0, 3.0); // diameter 3.0 => radius 1.5
		CHECK(circle.contains(Point(2.0, 0.0)));
		CHECK(circle.contains(Point(1.0, 0.0)));
		CHECK(!circle.contains(Point(4.0, 0.0)));

		PlanarRegionNode poly;
		poly.shape = REGION_POLYGON;
		poly.polygon.push_back(Point(0, 0));
		poly.polygon.push_back(Point(2, 0));
		poly.polygon.push_back(Point(1, 2));
		CHECK(poly.contains(Point(1.0, 0.5)));
		CHECK(!poly.contains(Point(1.0, 2.5)));

		PlanarRegionNode line;
		line.shape = REGION_LINE;
		line.center = Point(-2.0, 1.0);
		line.size = Vector(4.0, 0.0);
		const Point ls = line.sample(0.5, 0.5);
		CHECK(std::fabs(ls[0] - 0.0) < 1e-6);
		CHECK(std::fabs(ls[1] - 1.0) < 1e-6);

		PlanarRegionNode pt;
		pt.shape = REGION_POINT;
		pt.center = Point(3.0, -2.0);
		const Point ps = pt.sample(0.3, 0.7);
		CHECK(std::fabs(ps[0] - 3.0) < 1e-6 && std::fabs(ps[1] + 2.0) < 1e-6);

		RegionCompositeNode comp;
		comp.regions.push_back(rect);
		comp.regions.push_back(circle);

		comp.op = REGION_UNION;
		CHECK(comp.contains(Point(-1.5, 0.0)));
		CHECK(comp.contains(Point(3.0, 0.0)));
		CHECK(!comp.contains(Point(4.5, 0.0)));

		comp.op = REGION_INTERSECT;
		CHECK(comp.contains(Point(1.2, 0.0)));
		CHECK(!comp.contains(Point(-1.5, 0.0)));
		CHECK(!comp.contains(Point(3.0, 0.0)));

		comp.op = REGION_SUBTRACT;
		CHECK(comp.contains(Point(-1.5, 0.0)));
		CHECK(!comp.contains(Point(1.2, 0.0)));
	}

	// 2. Sprite Emitter: number, probability, age_at_birth, lifespan+sigma, rotation, mass, directional_scale+keep_volume, flip_x/y, colouring
	{
		ParticleSystemGraph sys;
		sys.region_composite.regions[0].shape = REGION_POINT;
		sys.region_composite.regions[0].center = Point(0.0, 0.0);
		sys.emitter.number_of_particles = 10;
		sys.emitter.probability_of_generating = 0.0; // zero probability => zero particles
		CHECK(sys.bake_to_frame(5, 24.0).empty());

		sys.clear_cache();
		sys.emitter.probability_of_generating = 1.0;
		sys.emitter.age_at_birth = 0.25;
		sys.emitter.max_lifespan = 2.0;
		sys.emitter.lifespan_sigma = 0.3;
		sys.emitter.min_initial_rotation_deg = 15.0;
		sys.emitter.max_initial_rotation_deg = 45.0;
		sys.emitter.particle_mass = 2.0;
		sys.emitter.directional_scale = 0.5;
		sys.emitter.align_with_direction = true;
		sys.emitter.keep_volume = true;
		sys.emitter.flip_x = true;
		sys.emitter.flip_y = true;
		sys.emitter.colouring_strategy = COLOUR_BY_AGE;
		sys.emitter.age_color_start = Color(1.0f, 0.0f, 0.0f, 1.0f);
		sys.emitter.age_color_end   = Color(0.0f, 0.0f, 1.0f, 1.0f);
		sys.velocity.mode = VEL_CONSTANT;
		sys.velocity.base_velocity = Vector(4.0, 0.0);
		sys.gravity.enabled = false;
		sys.size.enabled = false;

		const std::vector<SimulatedParticle>& p0 = sys.bake_to_frame(0, 24.0);
		CHECK(p0.size() == 10);
		for (size_t i = 0; i < p0.size(); ++i) {
			CHECK(p0[i].age >= 0.24);
			CHECK(std::fabs(p0[i].mass - 2.0) < 1e-6);
			CHECK(p0[i].flip_x && p0[i].flip_y);
			// keep_volume: scale_x * scale_y ~= 1.0 and scale_x > 1.0 due to speed=4
			CHECK(p0[i].scale_x > 1.2);
			CHECK(std::fabs(p0[i].scale_x * p0[i].scale_y - 1.0) < 0.05);
		}
		// Lifespan sigma produces variation across particles
		bool any_diff_lifespan = false;
		for (size_t i = 1; i < p0.size(); ++i)
			if (std::fabs(p0[i].max_age - p0[0].max_age) > 1e-3)
				any_diff_lifespan = true;
		CHECK(any_diff_lifespan);

		// Colouring by age shifts from red toward blue as frame advances
		const std::vector<SimulatedParticle>& p24 = sys.bake_to_frame(24, 24.0);
		CHECK(!p24.empty());
		CHECK(p24[0].color.get_b() > p0[0].color.get_b());
		CHECK(p24[0].color.get_r() < p0[0].color.get_r());
	}

	// 3. Velocity modes (Conical, Slice, Bilateral) & Gravity & Wind-Friction speed clamp
	{
		ParticleSystemGraph sys;
		sys.emitter.number_of_particles = 20;
		sys.velocity.mode = VEL_BILATERAL;
		sys.velocity.base_velocity = Vector(2.0, 0.0);
		sys.gravity.enabled = false;
		const std::vector<SimulatedParticle>& pv = sys.bake_to_frame(0, 24.0);
		int pos_x = 0, neg_x = 0;
		for (size_t i = 0; i < pv.size(); ++i) {
			if (pv[i].vel[0] > 0) ++pos_x;
			else if (pv[i].vel[0] < 0) ++neg_x;
		}
		CHECK(pos_x > 0 && neg_x > 0);

		// Gravity pulls Y downward; Wind-Friction drags and clamps max_speed
		ParticleSystemGraph gsys;
		gsys.emitter.number_of_particles = 1;
		gsys.velocity.mode = VEL_CONSTANT;
		gsys.velocity.base_velocity = Vector(0.0, 0.0);
		gsys.gravity.enabled = true;
		gsys.gravity.accel_xy = Vector(0.0, -10.0);
		gsys.wind_friction.enabled = true;
		gsys.wind_friction.wind_xy = Vector(5.0, 0.0);
		gsys.wind_friction.friction_drag = 0.2;
		gsys.wind_friction.max_speed = 3.0;
		const std::vector<SimulatedParticle>& gp = gsys.bake_to_frame(20, 24.0);
		CHECK(!gp.empty());
		CHECK(gp[0].pos[1] < -0.5);
		CHECK(gp[0].pos[0] > 0.1);
		const double spd = std::sqrt(gp[0].vel[0] * gp[0].vel[0] + gp[0].vel[1] * gp[0].vel[1]);
		CHECK(spd <= 3.05);
	}

	// 4. Kill node (older than, younger than, kill region)
	{
		ParticleSystemGraph sys;
		sys.emitter.number_of_particles = 5;
		sys.emitter.max_lifespan = 10.0;
		sys.emitter.lifespan_sigma = 0.0;
		sys.kill.enabled = true;
		sys.kill.kill_older_than = 0.25; // ~6 frames at 24fps
		const std::vector<SimulatedParticle>& p20 = sys.bake_to_frame(20, 24.0);
		CHECK(!p20.empty());
		for (size_t i = 0; i < p20.size(); ++i)
			CHECK(p20[i].age <= 0.26);

		// Kill region removes particles entering the kill box
		ParticleSystemGraph ksys;
		ksys.region_composite.regions[0].shape = REGION_POINT;
		ksys.region_composite.regions[0].center = Point(0.0, 0.0);
		ksys.emitter.number_of_particles = 5;
		ksys.velocity.mode = VEL_CONSTANT;
		ksys.velocity.base_velocity = Vector(0.0, 0.0);
		ksys.gravity.enabled = false;
		ksys.kill.enabled = true;
		ksys.kill.use_kill_region = true;
		ksys.kill.kill_region.shape = REGION_RECTANGLE;
		ksys.kill.kill_region.center = Point(0.0, 0.0);
		ksys.kill.kill_region.size = Vector(2.0, 2.0);
		// Kill region immediately removes particles inside the kill box
		const std::vector<SimulatedParticle>& kp1 = ksys.bake_to_frame(1, 24.0);
		CHECK(kp1.empty());

		// Moving emitter outside kill region lets particles survive
		ksys.clear_cache();
		ksys.region_composite.regions[0].center = Point(-5.0, 0.0);
		const std::vector<SimulatedParticle>& kp_out = ksys.bake_to_frame(1, 24.0);
		CHECK(kp_out.size() == 10);
	}

	// 5. Move-Particles (follow previous), Size curve, Rotation Velocity 3D, Random node
	{
		ParticleSystemGraph sys;
		sys.region_composite.regions[0].shape = REGION_POINT;
		sys.emitter.number_of_particles = 2;
		sys.emitter.max_lifespan = 2.0;
		sys.emitter.lifespan_sigma = 0.0;
		sys.velocity.mode = VEL_CONSTANT;
		sys.velocity.base_velocity = Vector(1.0, 0.0);
		sys.gravity.enabled = false;
		sys.move_particles.enabled = true;
		sys.move_particles.follow_previous = true;
		sys.move_particles.follow_strength = 4.0;
		sys.size.enabled = true;
		sys.size.size_start = 0.5;
		sys.size.size_mid = 2.0;
		sys.size.size_end = 0.2;
		sys.rotation_velocity.enabled = true;
		sys.rotation_velocity.rot_x_deg = 30.0;
		sys.rotation_velocity.rot_y_deg = 60.0;
		sys.rotation_velocity.rot_z_deg = 90.0;
		sys.random_node.enabled = true;
		sys.random_node.pos_jitter = 0.05;

		const std::vector<SimulatedParticle>& p24 = sys.bake_to_frame(24, 24.0);
		CHECK(!p24.empty());
		// Oldest particle (age ~1.0s => norm_age ~0.5 => size_mid ~2.0)
		CHECK(p24[0].scale_x > 1.2);
		// 3D rotation integrated
		CHECK(std::fabs(p24[0].angle_x_deg) > 10.0);
		CHECK(std::fabs(p24[0].angle_y_deg) > 20.0);
		CHECK(std::fabs(p24[0].angle_z_deg) > 30.0);
	}

	// 6. Baker independent switches: age_particles, move_position, move_angle, prewarm & cache
	{
		ParticleSystemGraph sys;
		sys.region_composite.regions[0].shape = REGION_POINT;
		sys.region_composite.regions[0].center = Point(0.0, 0.0);
		sys.emitter.number_of_particles = 2;
		sys.velocity.mode = VEL_CONSTANT;
		sys.velocity.base_velocity = Vector(5.0, 0.0);
		sys.gravity.enabled = false;
		sys.rotation_velocity.enabled = true;
		sys.rotation_velocity.rot_z_deg = 120.0;
		sys.baker.age_particles = false;
		sys.baker.move_position = false;
		sys.baker.move_angle = false;
		sys.baker.prewarm_frames = 5;

		const std::vector<SimulatedParticle>& p10 = sys.bake_to_frame(10, 24.0);
		CHECK(!p10.empty());
		CHECK(sys.cached_frame_count() >= 11);
		for (size_t i = 0; i < p10.size(); ++i) {
			CHECK(std::fabs(p10[i].age) < 1e-6);
			CHECK(std::fabs(p10[i].pos[0]) < 1e-6);
			CHECK(std::fabs(p10[i].angle_z_deg) < 1e-6);
		}
	}

	// 7. Visualizer: Sorting, Fix Output Alpha, Scale Using Parent Peg, Global Scaling Factor, Dots Mode vs Sprite Mode pixels
	{
		ParticleSystemGraph sys;
		sys.region_composite.regions[0].shape = REGION_POINT;
		sys.region_composite.regions[0].center = Point(0.0, 0.0);
		sys.emitter.number_of_particles = 2;
		sys.emitter.base_color = Color(0.2f, 0.9f, 0.3f, 1.0f);
		sys.emitter.blend_mode = PBLEND_ADD;
		sys.emitter.blend_intensity = 0.8;
		sys.velocity.mode = VEL_CONSTANT;
		sys.velocity.base_velocity = Vector(0.0, 0.0);
		sys.gravity.enabled = false;
		sys.size.enabled = false;
		sys.visualizer.dot_radius_world = 0.5;
		sys.visualizer.fix_output_alpha = true;
		sys.visualizer.global_scaling_factor = 1.0;

		sys.visualizer.sort_order = PSORT_AGE_DESC;
		const std::vector<SimulatedParticle> desc = sys.sorted_particles(10, 24.0);
		CHECK(desc.size() >= 4);
		CHECK(desc.front().age >= desc.back().age);

		sys.visualizer.sort_order = PSORT_AGE_ASC;
		const std::vector<SimulatedParticle> asc = sys.sorted_particles(10, 24.0);
		CHECK(asc.front().age <= asc.back().age);

		const Rect bounds(Point(-2.0, -2.0), Point(2.0, 2.0));

		// Dots Mode renders tiny 3x3 dots; Sprite Mode renders larger discs/sprites
		sys.visualizer.dots_mode = true;
		const Surface dots_img = sys.render_frame(5, 24.0, 128, 128, bounds, 1.0, nullptr);
		const int dots_px = count_non_transparent(dots_img);
		CHECK(dots_px > 0 && dots_px <= 16);

		sys.visualizer.dots_mode = false;
		sys.visualizer.scale_using_parent_peg = true;
		const Surface normal_img = sys.render_frame(5, 24.0, 128, 128, bounds, 1.0, nullptr);
		const Surface peg2x_img  = sys.render_frame(5, 24.0, 128, 128, bounds, 2.0, nullptr);
		const int normal_px = count_non_transparent(normal_img);
		const int peg2x_px  = count_non_transparent(peg2x_img);
		CHECK(normal_px > dots_px * 4);
		CHECK(peg2x_px > normal_px * 2);

		// Fix Output Alpha clamps alpha <= 1.0 even under additive blending
		for (int y = 0; y < normal_img.get_h(); ++y)
			for (int x = 0; x < normal_img.get_w(); ++x)
				CHECK(normal_img[y][x].get_a() <= 1.001f);

		// Disable scale_using_parent_peg => peg2x equals normal
		sys.visualizer.scale_using_parent_peg = false;
		const Surface nopeg_img = sys.render_frame(5, 24.0, 128, 128, bounds, 2.0, nullptr);
		CHECK(count_non_transparent(nopeg_img) == normal_px);
	}

	// 8. ParticleSystemManager presets + synced lullaby_particles layer + undo
	{
		Canvas::Handle canvas = Canvas::create();
		etl::handle<synfigapp::Instance> instance = synfigapp::Instance::create(canvas, nullptr);
		etl::handle<synfigapp::CanvasInterface> ci = instance->find_canvas_interface(canvas);
		CHECK(bool(ci));

		ParticleSystemManager::instance().clear_registry();
		const String id_rain = ParticleSystemManager::instance().create_preset(*ci, "Rain");
		const String id_swarm = ParticleSystemManager::instance().create_preset(*ci, "Swarm");
		const String id_conf = ParticleSystemManager::instance().create_preset(*ci, "Confetti");
		CHECK(!id_rain.empty() && !id_swarm.empty() && !id_conf.empty());
		CHECK(ParticleSystemManager::instance().systems().size() == 3);
		CHECK(canvas->size() == 3);

		ParticleSystemGraph* rain = ParticleSystemManager::instance().find_system(id_rain);
		CHECK(rain != nullptr);
		CHECK(rain->region_composite.regions[0].shape == REGION_LINE);
		CHECK(rain->emitter.align_with_direction && rain->emitter.keep_volume);
		CHECK(bool(rain->scene_layer));
		CHECK(rain->scene_layer->get_name() == "lullaby_particles");

		// Toggle Dots Mode across all systems
		ParticleSystemManager::instance().toggle_dots_mode_all();
		CHECK(rain->visualizer.dots_mode);

		// Undo removes last created preset layer
		CHECK(instance->undo());
		CHECK(canvas->size() == 2);
		CHECK(instance->redo());
		CHECK(canvas->size() == 3);

		ParticleSystemManager::instance().clear_all_caches();
		ParticleSystemManager::instance().clear_registry();
	}

	// Bake cache stays within its byte budget and stays deterministic when frames are dropped.
	{
		auto setup = [](ParticleSystemGraph& s) {
			s.region_composite.regions[0].shape = REGION_POINT;
			s.region_composite.regions[0].center = Point(0.0, 0.0);
			s.emitter.number_of_particles = 20;
			s.emitter.probability_of_generating = 1.0;
			s.emitter.max_lifespan = 3.0;
			s.velocity.mode = VEL_CONSTANT;
			s.velocity.base_velocity = Vector(1.0, 0.5);
		};
		ParticleSystemGraph ref, small;
		setup(ref);
		setup(small);
		small.set_bake_cache_budget_bytes(1024 * 1024);

		const std::vector<SimulatedParticle> want_150 = ref.bake_to_frame(150, 24.0);
		const std::vector<SimulatedParticle> want_70 = ref.bake_to_frame(70, 24.0);
		CHECK(small.bake_to_frame(150, 24.0).size() == want_150.size());
		CHECK(small.bake_cache_bytes() <= 1024 * 1024 + want_150.capacity() * sizeof(SimulatedParticle) + 64);
		CHECK(ref.bake_cache_bytes() > 4 * 1024 * 1024); // the scene really needs trimming
		const std::vector<SimulatedParticle> got_70 = small.bake_to_frame(70, 24.0);
		const std::vector<SimulatedParticle> got_150 = small.bake_to_frame(150, 24.0);
		CHECK(got_70.size() == want_70.size());
		CHECK(got_150.size() == want_150.size());
		for (size_t i = 0; i < got_70.size() && i < want_70.size(); ++i) {
			CHECK(got_70[i].id == want_70[i].id);
			CHECK(std::fabs(got_70[i].pos[0] - want_70[i].pos[0]) < 1e-12);
		}
		for (size_t i = 0; i < got_150.size() && i < want_150.size(); ++i) {
			CHECK(got_150[i].id == want_150[i].id);
			CHECK(std::fabs(got_150[i].pos[1] - want_150[i].pos[1]) < 1e-12);
		}
	}

	std::cout << "ALL T8.11 PARTICLE NODE TESTS PASSED" << std::endl;
	return 0;
}
