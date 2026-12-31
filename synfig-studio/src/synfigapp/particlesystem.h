/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/particlesystem.h
**	\brief T8.11 Harmony-style Node-Based Particle System (Region, Region
**	       Composite, Sprite Emitter, Velocity, Gravity, Wind-Friction, Kill,
**	       Move-Particles, Size, Rotation Velocity, Random, System Composite,
**	       Particle-Baker, Particle-Visualizer, Dots Mode & Presets).
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIGAPP_PARTICLESYSTEM_H
#define __SYNFIGAPP_PARTICLESYSTEM_H

#include <cstdint>
#include <map>
#include <vector>

#include <synfig/canvas.h>
#include <synfig/color.h>
#include <synfig/layer.h>
#include <synfig/rect.h>
#include <synfig/string.h>
#include <synfig/surface.h>
#include <synfig/vector.h>

namespace synfigapp {

class CanvasInterface;

enum RegionShape {
	REGION_RECTANGLE = 0,
	REGION_CIRCLE = 1,
	REGION_LINE = 2,
	REGION_POINT = 3,
	REGION_POLYGON = 4
};

enum RegionCompositeOp {
	REGION_UNION = 0,
	REGION_INTERSECT = 1,
	REGION_SUBTRACT = 2
};

enum VelocityMode {
	VEL_CONSTANT = 0,
	VEL_CONICAL = 1,
	VEL_SLICE = 2,
	VEL_BILATERAL = 3,
	VEL_INTERPOLATED = 4
};

enum ColouringStrategy {
	COLOUR_DRAWING = 0,
	COLOUR_BY_AGE = 1,
	COLOUR_BY_FRAME = 2
};

enum ParticleBlendMode {
	PBLEND_NORMAL = 0,
	PBLEND_ADD = 1,
	PBLEND_MULTIPLY = 2,
	PBLEND_SCREEN = 3
};

enum ParticleSortOrder {
	PSORT_NONE = 0,
	PSORT_AGE_ASC = 1,
	PSORT_AGE_DESC = 2,
	PSORT_TYPE = 3,
	PSORT_DEPTH = 4
};

struct PlanarRegionNode {
	RegionShape shape;
	synfig::Point center;
	synfig::Vector size;   //!< width, height (or radius in x, or endpoint offset for LINE)
	std::vector<synfig::Point> polygon;

	PlanarRegionNode(): shape(REGION_RECTANGLE), center(0, 0), size(2.0, 1.0) {}

	bool contains(const synfig::Point& p) const;
	synfig::Point sample(double u1, double u2) const;
};

struct RegionCompositeNode {
	RegionCompositeOp op;
	std::vector<PlanarRegionNode> regions;

	RegionCompositeNode(): op(REGION_UNION) {}

	bool contains(const synfig::Point& p) const;
	synfig::Point sample(uint64_t seed, uint64_t idx) const;
};

struct SpriteEmitterNode {
	int number_of_particles;        //!< particles emitted per frame
	double probability_of_generating; //!< 0..1 chance to emit on each frame
	double age_at_birth;            //!< initial age in seconds
	double max_lifespan;            //!< max lifespan in seconds
	double lifespan_sigma;          //!< Gaussian sigma on lifespan
	double min_initial_rotation_deg;
	double max_initial_rotation_deg;
	double particle_mass;
	bool align_initial_velocity;
	double directional_scale;       //!< stretch factor along velocity
	bool align_with_direction;
	bool flip_x;
	bool flip_y;
	bool keep_volume;               //!< maintain sx * sy == 1 when stretching
	ColouringStrategy colouring_strategy;
	synfig::Color base_color;
	synfig::Color age_color_start;
	synfig::Color age_color_end;
	ParticleBlendMode blend_mode;
	double blend_intensity;
	int particle_type;

	SpriteEmitterNode():
		number_of_particles(5),
		probability_of_generating(1.0),
		age_at_birth(0.0),
		max_lifespan(2.0),
		lifespan_sigma(0.2),
		min_initial_rotation_deg(0.0),
		max_initial_rotation_deg(0.0),
		particle_mass(1.0),
		align_initial_velocity(false),
		directional_scale(0.0),
		align_with_direction(false),
		flip_x(false),
		flip_y(false),
		keep_volume(false),
		colouring_strategy(COLOUR_DRAWING),
		base_color(0.8f, 0.9f, 1.0f, 1.0f),
		age_color_start(1.0f, 0.9f, 0.2f, 1.0f),
		age_color_end(1.0f, 0.2f, 0.1f, 0.0f),
		blend_mode(PBLEND_NORMAL),
		blend_intensity(1.0),
		particle_type(0) {}
};

struct VelocityNode {
	VelocityMode mode;
	synfig::Vector base_velocity;
	double z_velocity;
	double spread_deg;      //!< cone / slice half-angle in degrees
	double speed_min;
	double speed_max;

	VelocityNode():
		mode(VEL_CONICAL),
		base_velocity(0.0, 1.5),
		z_velocity(0.0),
		spread_deg(25.0),
		speed_min(0.8),
		speed_max(1.2) {}
};

struct GravityNode {
	bool enabled;
	synfig::Vector accel_xy;
	double accel_z;

	GravityNode(): enabled(true), accel_xy(0.0, -2.5), accel_z(0.0) {}
};

struct WindFrictionNode {
	bool enabled;
	synfig::Vector wind_xy;
	double friction_drag; //!< 0..1 velocity damping per second
	double min_speed;
	double max_speed;

	WindFrictionNode():
		enabled(false),
		wind_xy(0.5, 0.0),
		friction_drag(0.1),
		min_speed(0.0),
		max_speed(50.0) {}
};

struct KillNode {
	bool enabled;
	double kill_younger_than; //!< < 0 disabled
	double kill_older_than;   //!< < 0 disabled
	bool use_kill_region;
	PlanarRegionNode kill_region;

	KillNode():
		enabled(false),
		kill_younger_than(-1.0),
		kill_older_than(-1.0),
		use_kill_region(false) {}
};

struct MoveParticlesNode {
	bool enabled;
	bool follow_previous;    //!< particles steer toward the previous particle (swarm/trail)
	double follow_strength;
	bool orbit_enabled;
	synfig::Point orbit_center;
	double orbit_strength;

	MoveParticlesNode():
		enabled(false),
		follow_previous(false),
		follow_strength(2.0),
		orbit_enabled(false),
		orbit_center(0, 0),
		orbit_strength(1.0) {}
};

struct SizeNode {
	bool enabled;
	double size_start;
	double size_mid;
	double size_end;

	SizeNode(): enabled(true), size_start(1.0), size_mid(1.0), size_end(0.5) {}

	double evaluate(double norm_age) const;
};

struct RotationVelocityNode {
	bool enabled;
	double rot_x_deg;
	double rot_y_deg;
	double rot_z_deg;
	double axis_randomness;

	RotationVelocityNode():
		enabled(false), rot_x_deg(0.0), rot_y_deg(0.0), rot_z_deg(45.0), axis_randomness(0.0) {}
};

struct RandomNode {
	bool enabled;
	double pos_jitter;
	double vel_jitter;
	double size_jitter;
	double rot_jitter_deg;

	RandomNode():
		enabled(false), pos_jitter(0.05), vel_jitter(0.2), size_jitter(0.1), rot_jitter_deg(10.0) {}
};

struct ParticleBakerNode {
	bool age_particles;
	bool move_position;
	bool move_angle;
	int max_particles;
	int prewarm_frames;
	uint64_t seed;

	ParticleBakerNode():
		age_particles(true),
		move_position(true),
		move_angle(true),
		max_particles(1000),
		prewarm_frames(0),
		seed(1337u) {}
};

struct ParticleVisualizerNode {
	ParticleSortOrder sort_order;
	bool fix_output_alpha;
	bool scale_using_parent_peg;
	double global_scaling_factor;
	bool dots_mode;            //!< Harmony Particle Command Set: Dots Mode for fast viewport preview
	double dot_radius_world;

	ParticleVisualizerNode():
		sort_order(PSORT_NONE),
		fix_output_alpha(true),
		scale_using_parent_peg(true),
		global_scaling_factor(1.0),
		dots_mode(false),
		dot_radius_world(0.08) {}
};

struct SimulatedParticle {
	uint64_t id;
	int type;
	synfig::Point pos;
	double z;
	synfig::Vector vel;
	double vz;
	double age;
	double max_age;
	double mass;
	double scale_x;
	double scale_y;
	double angle_x_deg;
	double angle_y_deg;
	double angle_z_deg;
	double rot_vx_deg;
	double rot_vy_deg;
	double rot_vz_deg;
	synfig::Color color;
	bool flip_x;
	bool flip_y;
	bool alive;

	SimulatedParticle():
		id(0), type(0), pos(0, 0), z(0), vel(0, 0), vz(0),
		age(0), max_age(2), mass(1), scale_x(1), scale_y(1),
		angle_x_deg(0), angle_y_deg(0), angle_z_deg(0),
		rot_vx_deg(0), rot_vy_deg(0), rot_vz_deg(0),
		color(1, 1, 1, 1), flip_x(false), flip_y(false), alive(true) {}
};

//! Complete Harmony-style Particle System Graph (Region -> System Composite -> Baker -> Visualizer).
class ParticleSystemGraph {
	std::map<int, std::vector<SimulatedParticle> > baked_cache_;
	//! Particle id counter after each cached frame, so a resumed bake gives the same ids (and randoms).
	std::map<int, uint64_t> baked_next_id_;
	//! Byte budget of baked_cache_; older frames are dropped past it (low-memory machines).
	size_t bake_cache_budget_bytes_ = size_t(64) << 20;
	void trim_bake_cache(int keep_frame);
	uint64_t next_particle_id_;

	void step_one_frame(std::vector<SimulatedParticle>& particles, int frame, double dt);

public:
	synfig::String id;
	synfig::String name;
	RegionCompositeNode region_composite;
	SpriteEmitterNode emitter;
	VelocityNode velocity;
	GravityNode gravity;
	WindFrictionNode wind_friction;
	KillNode kill;
	MoveParticlesNode move_particles;
	SizeNode size;
	RotationVelocityNode rotation_velocity;
	RandomNode random_node;
	ParticleBakerNode baker;
	ParticleVisualizerNode visualizer;
	synfig::Layer::Handle scene_layer;

	ParticleSystemGraph(): next_particle_id_(1) {
		region_composite.regions.push_back(PlanarRegionNode());
	}

	//! Step-simulate deterministically up to `frame` (with prewarm & caching).
	const std::vector<SimulatedParticle>& bake_to_frame(int frame, double fps = 24.0);

	//! Return sorted particles for `frame` according to Visualizer `sort_order`.
	std::vector<SimulatedParticle> sorted_particles(int frame, double fps = 24.0);

	//! Render particle frame directly to a Surface (supports Dots Mode, Sprite/Disc, Blend Modes, Fix Output Alpha, Peg Scaling).
	synfig::Surface render_frame(
		int frame,
		double fps,
		int width,
		int height,
		const synfig::Rect& world_bounds,
		double parent_peg_scale = 1.0,
		const synfig::Surface* sprite_surface = nullptr);

	void clear_cache() { baked_cache_.clear(); baked_next_id_.clear(); next_particle_id_ = 1; }
	void set_bake_cache_budget_bytes(size_t bytes) { bake_cache_budget_bytes_ = bytes; }
	size_t bake_cache_bytes() const;
	size_t cached_frame_count() const { return baked_cache_.size(); }
};

class ParticleSystemManager {
	std::vector<ParticleSystemGraph> systems_;
	int next_sys_id_;

	synfig::String alloc_id();

public:
	ParticleSystemManager(): next_sys_id_(1) {}

	static ParticleSystemManager& instance();

	//! Create a node-based particle system preset ("Basic", "Rain", "Snow", "Swarm", "Confetti")
	//! and add a synced `lullaby_particles` layer to the scene (undoable).
	synfig::String create_preset(CanvasInterface& ci, const synfig::String& preset_name);

	ParticleSystemGraph* find_system(const synfig::String& id);
	ParticleSystemGraph* active_system();
	const std::vector<ParticleSystemGraph>& systems() const { return systems_; }

	void toggle_dots_mode_all();
	void clear_all_caches();
	void clear_registry() { systems_.clear(); next_sys_id_ = 1; }
};

} // namespace synfigapp

#endif // __SYNFIGAPP_PARTICLESYSTEM_H
