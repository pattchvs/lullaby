/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/particlesystem.cpp
**	\brief T8.11 Harmony-style Node-Based Particle System implementation.
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "particlesystem.h"

#include <algorithm>
#include <cstdlib>
#include <cmath>
#include <synfig/angle.h>
#include <cstdio>

#include <synfigapp/action.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/localization.h>

#endif

using namespace synfig;
using namespace synfigapp;

namespace {

static const double kPi = 3.14159265358979323846;

static uint64_t splitmix64(uint64_t x)
{
	x += UINT64_C(0x9e3779b97f4a7c15);
	x = (x ^ (x >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
	x = (x ^ (x >> 27)) * UINT64_C(0x94d049bb133111eb);
	return x ^ (x >> 31);
}

static double rand01(uint64_t seed, uint64_t idx, uint64_t chan)
{
	uint64_t k = splitmix64(seed ^ UINT64_C(0x243f6a8885a308d3));
	k = splitmix64(k ^ idx);
	k = splitmix64(k ^ (chan * UINT64_C(0x9e3779b97f4a7c15)));
	return static_cast<double>(k >> 11) * (1.0 / 9007199254740992.0);
}

static double rand_gaussian(uint64_t seed, uint64_t idx, uint64_t chan)
{
	const double u1 = std::max(1e-9, rand01(seed, idx, chan));
	const double u2 = rand01(seed, idx, chan + 1);
	return std::sqrt(-2.0 * std::log(u1)) * std::cos(2.0 * kPi * u2);
}

static bool point_in_polygon(const Point& p, const std::vector<Point>& poly)
{
	if (poly.size() < 3) return false;
	bool inside = false;
	for (size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) {
		const double xi = poly[i][0], yi = poly[i][1];
		const double xj = poly[j][0], yj = poly[j][1];
		const bool intersect = ((yi > p[1]) != (yj > p[1]))
			&& (p[0] < (xj - xi) * (p[1] - yi) / ((yj - yi) + 1e-12) + xi);
		if (intersect) inside = !inside;
	}
	return inside;
}

static void blend_pixel(Color& dst, const Color& src, ParticleBlendMode mode, double intensity, bool fix_alpha)
{
	const float sa = static_cast<float>(std::max(0.0, std::min(1.0, double(src.get_a()) * intensity)));
	if (sa <= 1e-5f) return;

	if (mode == PBLEND_ADD) {
		dst.set_r(std::min(1.0f, dst.get_r() + src.get_r() * sa));
		dst.set_g(std::min(1.0f, dst.get_g() + src.get_g() * sa));
		dst.set_b(std::min(1.0f, dst.get_b() + src.get_b() * sa));
		dst.set_a(fix_alpha ? std::min(1.0f, dst.get_a() + sa) : (dst.get_a() + sa));
		return;
	}
	if (mode == PBLEND_MULTIPLY) {
		const float r = dst.get_r() * (1.0f - sa) + (dst.get_r() * src.get_r()) * sa;
		const float g = dst.get_g() * (1.0f - sa) + (dst.get_g() * src.get_g()) * sa;
		const float b = dst.get_b() * (1.0f - sa) + (dst.get_b() * src.get_b()) * sa;
		dst.set_r(r); dst.set_g(g); dst.set_b(b);
		dst.set_a(std::min(1.0f, std::max(dst.get_a(), sa)));
		return;
	}
	if (mode == PBLEND_SCREEN) {
		const float r = 1.0f - (1.0f - dst.get_r()) * (1.0f - src.get_r() * sa);
		const float g = 1.0f - (1.0f - dst.get_g()) * (1.0f - src.get_g() * sa);
		const float b = 1.0f - (1.0f - dst.get_b()) * (1.0f - src.get_b() * sa);
		dst.set_r(r); dst.set_g(g); dst.set_b(b);
		dst.set_a(std::min(1.0f, dst.get_a() + sa * (1.0f - dst.get_a())));
		return;
	}

	// Normal alpha-over
	const float da = dst.get_a();
	const float out_a = sa + da * (1.0f - sa);
	if (out_a <= 1e-6f) return;
	const float inv = 1.0f / out_a;
	dst.set_r((src.get_r() * sa + dst.get_r() * da * (1.0f - sa)) * inv);
	dst.set_g((src.get_g() * sa + dst.get_g() * da * (1.0f - sa)) * inv);
	dst.set_b((src.get_b() * sa + dst.get_b() * da * (1.0f - sa)) * inv);
	dst.set_a(fix_alpha ? std::min(1.0f, out_a) : out_a);
}

} // anonymous namespace

/* === PlanarRegionNode & RegionCompositeNode ============================== */

bool
PlanarRegionNode::contains(const Point& p) const
{
	switch (shape) {
	case REGION_RECTANGLE:
		return std::fabs(p[0] - center[0]) <= std::fabs(size[0]) * 0.5
			&& std::fabs(p[1] - center[1]) <= std::fabs(size[1]) * 0.5;
	case REGION_CIRCLE: {
		const double rx = std::max(1e-6, std::fabs(size[0]) * 0.5);
		const double ry = std::max(1e-6, (size[1] > 1e-6 ? std::fabs(size[1]) * 0.5 : rx));
		const double nx = (p[0] - center[0]) / rx;
		const double ny = (p[1] - center[1]) / ry;
		return nx * nx + ny * ny <= 1.0;
	}
	case REGION_LINE: {
		const Vector d = size;
		const double len2 = d.mag_squared();
		if (len2 < 1e-9) return (p - center).mag() < 0.05;
		const double t = std::max(0.0, std::min(1.0, ((p - center)[0] * d[0] + (p - center)[1] * d[1]) / len2));
		return (p - (center + d * t)).mag() < 0.05;
	}
	case REGION_POINT:
		return (p - center).mag() < 0.05;
	case REGION_POLYGON:
		return point_in_polygon(p, polygon);
	}
	return false;
}

Point
PlanarRegionNode::sample(double u1, double u2) const
{
	switch (shape) {
	case REGION_RECTANGLE:
		return Point(center[0] + (u1 - 0.5) * size[0], center[1] + (u2 - 0.5) * size[1]);
	case REGION_CIRCLE: {
		const double ang = 2.0 * kPi * u1;
		const double rad = std::sqrt(std::max(0.0, u2));
		const double rx = std::fabs(size[0]) * 0.5;
		const double ry = (size[1] > 1e-6) ? std::fabs(size[1]) * 0.5 : rx;
		return Point(center[0] + std::cos(ang) * rad * rx, center[1] + std::sin(ang) * rad * ry);
	}
	case REGION_LINE:
		return center + size * u1;
	case REGION_POINT:
		return center;
	case REGION_POLYGON:
		if (polygon.size() >= 3) {
			// Sample bounding box + fallback to centroid
			double minx = polygon[0][0], maxx = minx, miny = polygon[0][1], maxy = miny;
			for (size_t i = 1; i < polygon.size(); ++i) {
				minx = std::min(minx, double(polygon[i][0])); maxx = std::max(maxx, double(polygon[i][0]));
				miny = std::min(miny, double(polygon[i][1])); maxy = std::max(maxy, double(polygon[i][1]));
			}
			const Point cand(minx + u1 * (maxx - minx), miny + u2 * (maxy - miny));
			if (point_in_polygon(cand, polygon))
				return cand;
			return Point(0.5 * (minx + maxx), 0.5 * (miny + maxy));
		}
		return center;
	}
	return center;
}

bool
RegionCompositeNode::contains(const Point& p) const
{
	if (regions.empty()) return false;
	if (op == REGION_UNION) {
		for (size_t i = 0; i < regions.size(); ++i)
			if (regions[i].contains(p)) return true;
		return false;
	}
	if (op == REGION_INTERSECT) {
		for (size_t i = 0; i < regions.size(); ++i)
			if (!regions[i].contains(p)) return false;
		return true;
	}
	// REGION_SUBTRACT: inside regions[0] and NOT inside regions[1..n-1]
	if (!regions[0].contains(p)) return false;
	for (size_t i = 1; i < regions.size(); ++i)
		if (regions[i].contains(p)) return false;
	return true;
}

Point
RegionCompositeNode::sample(uint64_t seed, uint64_t idx) const
{
	if (regions.empty()) return Point(0, 0);
	if (regions.size() == 1 || op == REGION_UNION) {
		const size_t pick = static_cast<size_t>(rand01(seed, idx, 100) * regions.size()) % regions.size();
		return regions[pick].sample(rand01(seed, idx, 101), rand01(seed, idx, 102));
	}
	// Rejection sampling from regions[0] honoring INTERSECT / SUBTRACT
	for (int attempt = 0; attempt < 32; ++attempt) {
		const Point p = regions[0].sample(
			rand01(seed, idx * 37 + static_cast<uint64_t>(attempt), 103),
			rand01(seed, idx * 37 + static_cast<uint64_t>(attempt), 104));
		if (contains(p))
			return p;
	}
	return regions[0].center;
}

/* === SizeNode ============================================================ */

double
SizeNode::evaluate(double norm_age) const
{
	const double u = std::max(0.0, std::min(1.0, norm_age));
	if (u <= 0.5)
		return size_start + (size_mid - size_start) * (u * 2.0);
	return size_mid + (size_end - size_mid) * ((u - 0.5) * 2.0);
}

/* === ParticleSystemGraph ================================================= */

void
ParticleSystemGraph::step_one_frame(std::vector<SimulatedParticle>& particles, int frame, double dt)
{
	const uint64_t fkey = static_cast<uint64_t>(frame + 100000);

	// 1. Sprite Emitter: probability check & spawn particles from Region Composite
	const double emit_roll = rand01(baker.seed, fkey, 1);
	if (emit_roll <= emitter.probability_of_generating && emitter.number_of_particles > 0) {
		for (int i = 0; i < emitter.number_of_particles; ++i) {
			if (static_cast<int>(particles.size()) >= baker.max_particles)
				break;
			const uint64_t pid = next_particle_id_++;
			SimulatedParticle p;
			p.id = pid;
			p.type = emitter.particle_type;
			p.pos = region_composite.sample(baker.seed, pid);
			p.z = 0.0;
			p.age = emitter.age_at_birth;
			const double g_sigma = rand_gaussian(baker.seed, pid, 2) * emitter.lifespan_sigma;
			p.max_age = std::max(0.05, emitter.max_lifespan + g_sigma);
			p.mass = std::max(0.01, emitter.particle_mass);
			p.flip_x = emitter.flip_x;
			p.flip_y = emitter.flip_y;

			// Velocity node (Constant / Conical / Slice / Bilateral / Interpolated)
			const double base_ang = std::atan2(velocity.base_velocity[1], velocity.base_velocity[0]);
			const double base_spd = velocity.base_velocity.mag();
			const double spd_mul = velocity.speed_min + rand01(baker.seed, pid, 3) * (velocity.speed_max - velocity.speed_min);
			const double spread_rad = velocity.spread_deg * kPi / 180.0;
			double ang = base_ang;
			if (velocity.mode == VEL_CONICAL) {
				ang = base_ang + (rand01(baker.seed, pid, 4) * 2.0 - 1.0) * spread_rad;
			} else if (velocity.mode == VEL_SLICE) {
				const double frac = emitter.number_of_particles > 1
					? (double(i) / double(emitter.number_of_particles - 1) * 2.0 - 1.0) : 0.0;
				ang = base_ang + frac * spread_rad;
			} else if (velocity.mode == VEL_BILATERAL) {
				ang = (rand01(baker.seed, pid, 5) < 0.5) ? base_ang : (base_ang + kPi);
				ang += (rand01(baker.seed, pid, 6) * 2.0 - 1.0) * spread_rad * 0.25;
			} else if (velocity.mode == VEL_INTERPOLATED) {
				const double t_u = std::max(0.0, std::min(1.0, double(frame) / 24.0));
				ang = base_ang + (t_u - 0.5) * 2.0 * spread_rad;
			}
			const double spd = base_spd * spd_mul;
			p.vel = Vector(std::cos(ang) * spd, std::sin(ang) * spd);
			p.vz = velocity.z_velocity;

			// Initial rotation
			p.angle_z_deg = emitter.min_initial_rotation_deg
				+ rand01(baker.seed, pid, 7) * (emitter.max_initial_rotation_deg - emitter.min_initial_rotation_deg);
			if (emitter.align_initial_velocity)
				p.angle_z_deg = ang * 180.0 / kPi;

			// Rotation velocity
			if (rotation_velocity.enabled) {
				const double rj = 1.0 + (rand01(baker.seed, pid, 8) * 2.0 - 1.0) * rotation_velocity.axis_randomness;
				p.rot_vx_deg = rotation_velocity.rot_x_deg * rj;
				p.rot_vy_deg = rotation_velocity.rot_y_deg * rj;
				p.rot_vz_deg = rotation_velocity.rot_z_deg * rj;
			}

			// Random node birth jitter
			if (random_node.enabled) {
				p.pos[0] += (rand01(baker.seed, pid, 9) * 2.0 - 1.0) * random_node.pos_jitter;
				p.pos[1] += (rand01(baker.seed, pid, 10) * 2.0 - 1.0) * random_node.pos_jitter;
				p.vel[0] += (rand01(baker.seed, pid, 11) * 2.0 - 1.0) * random_node.vel_jitter;
				p.vel[1] += (rand01(baker.seed, pid, 12) * 2.0 - 1.0) * random_node.vel_jitter;
				p.angle_z_deg += (rand01(baker.seed, pid, 13) * 2.0 - 1.0) * random_node.rot_jitter_deg;
			}

			p.color = emitter.base_color;
			particles.push_back(p);
		}
	}

	// 2. System Composite Action Nodes: Gravity, Wind-Friction, Move-Particles, Size, Colouring, Kill
	for (size_t i = 0; i < particles.size(); ++i) {
		SimulatedParticle& p = particles[i];
		if (!p.alive) continue;

		if (gravity.enabled) {
			p.vel += gravity.accel_xy * (dt / p.mass);
			p.vz += gravity.accel_z * (dt / p.mass);
		}

		if (wind_friction.enabled) {
			p.vel += wind_friction.wind_xy * (dt / p.mass);
			const double damp = std::max(0.0, 1.0 - wind_friction.friction_drag * dt);
			p.vel *= damp;
			p.vz *= damp;
			const double sp = p.vel.mag();
			if (sp > 1e-6) {
				if (sp < wind_friction.min_speed)
					p.vel *= (wind_friction.min_speed / sp);
				else if (wind_friction.max_speed > 0.0 && sp > wind_friction.max_speed)
					p.vel *= (wind_friction.max_speed / sp);
			}
		}

		if (move_particles.enabled) {
			if (move_particles.follow_previous && i > 0) {
				const Vector to_prev = particles[i - 1].pos - p.pos;
				p.vel += to_prev * (move_particles.follow_strength * dt);
			}
			if (move_particles.orbit_enabled) {
				const Vector to_c = move_particles.orbit_center - p.pos;
				p.vel += to_c * (move_particles.orbit_strength * dt);
			}
		}

		// Baker integration toggles (Move Position, Move Angle, Age Particles)
		if (baker.move_position) {
			p.pos += p.vel * dt;
			p.z += p.vz * dt;
		}
		if (baker.move_angle) {
			p.angle_x_deg += p.rot_vx_deg * dt;
			p.angle_y_deg += p.rot_vy_deg * dt;
			p.angle_z_deg += p.rot_vz_deg * dt;
		}
		if (baker.age_particles) {
			p.age += dt;
			if (p.age >= p.max_age)
				p.alive = false;
		}

		// Kill node (younger, older, or inside kill region)
		if (kill.enabled && p.alive) {
			if (kill.kill_younger_than >= 0.0 && p.age < kill.kill_younger_than)
				p.alive = false;
			if (kill.kill_older_than >= 0.0 && p.age > kill.kill_older_than)
				p.alive = false;
			if (kill.use_kill_region && kill.kill_region.contains(p.pos))
				p.alive = false;
		}

		if (!p.alive) continue;

		// Size curve + Directional Scale + Keep Volume + Align with Direction
		const double norm_age = std::max(0.0, std::min(1.0, p.age / std::max(1e-4, p.max_age)));
		double base_s = size.enabled ? size.evaluate(norm_age) : 1.0;
		if (random_node.enabled)
			base_s *= std::max(0.1, 1.0 + (rand01(baker.seed, p.id, 14) * 2.0 - 1.0) * random_node.size_jitter);
		const double stretch = 1.0 + emitter.directional_scale * p.vel.mag();
		p.scale_x = base_s * stretch;
		p.scale_y = emitter.keep_volume ? (base_s / std::max(0.05, stretch)) : base_s;

		if (emitter.align_with_direction && p.vel.mag_squared() > 1e-8)
			p.angle_z_deg = std::atan2(p.vel[1], p.vel[0]) * 180.0 / kPi;

		// Colouring strategy (Drawing / By Age / By Frame)
		if (emitter.colouring_strategy == COLOUR_BY_AGE) {
			const float t = static_cast<float>(norm_age);
			p.color = Color(
				emitter.age_color_start.get_r() * (1.0f - t) + emitter.age_color_end.get_r() * t,
				emitter.age_color_start.get_g() * (1.0f - t) + emitter.age_color_end.get_g() * t,
				emitter.age_color_start.get_b() * (1.0f - t) + emitter.age_color_end.get_b() * t,
				emitter.age_color_start.get_a() * (1.0f - t) + emitter.age_color_end.get_a() * t);
		} else if (emitter.colouring_strategy == COLOUR_BY_FRAME) {
			const float h = static_cast<float>((std::abs(frame) % 12) / 12.0);
			p.color = Color(0.5f + 0.5f * std::cos(h * 6.283f),
			                0.5f + 0.5f * std::cos((h + 0.333f) * 6.283f),
			                0.5f + 0.5f * std::cos((h + 0.666f) * 6.283f),
			                emitter.base_color.get_a());
		} else {
			p.color = emitter.base_color;
		}
	}

	// Compact dead particles
	std::vector<SimulatedParticle> alive_list;
	alive_list.reserve(particles.size());
	for (size_t i = 0; i < particles.size(); ++i)
		if (particles[i].alive)
			alive_list.push_back(particles[i]);
	particles.swap(alive_list);
}

const std::vector<SimulatedParticle>&
ParticleSystemGraph::bake_to_frame(int frame, double fps)
{
	std::map<int, std::vector<SimulatedParticle> >::const_iterator cached = baked_cache_.find(frame);
	if (cached != baked_cache_.end())
		return cached->second;

	const double dt = 1.0 / std::max(1.0, fps);
	const int start_f = -std::max(0, baker.prewarm_frames);
	std::vector<SimulatedParticle> cur;
	int f_begin = start_f;

	// Resume from closest cached earlier frame if available
	for (std::map<int, std::vector<SimulatedParticle> >::reverse_iterator it = baked_cache_.rbegin();
	     it != baked_cache_.rend(); ++it)
	{
		if (it->first < frame) {
			cur = it->second;
			f_begin = it->first + 1;
			std::map<int, uint64_t>::const_iterator nid = baked_next_id_.find(it->first);
			if (nid != baked_next_id_.end())
				next_particle_id_ = nid->second;
			break;
		}
	}
	if (f_begin == start_f)
		next_particle_id_ = 1;

	for (int f = f_begin; f <= frame; ++f) {
		step_one_frame(cur, f, dt);
		if (f >= 0) {
			baked_cache_[f] = cur;
			baked_next_id_[f] = next_particle_id_;
		}
	}
	trim_bake_cache(frame);
	return baked_cache_[frame];
}

size_t
ParticleSystemGraph::bake_cache_bytes() const
{
	size_t bytes = 0;
	for (std::map<int, std::vector<SimulatedParticle> >::const_iterator it = baked_cache_.begin(); it != baked_cache_.end(); ++it)
		bytes += sizeof(*it) + it->second.capacity() * sizeof(SimulatedParticle);
	return bytes;
}

void
ParticleSystemGraph::trim_bake_cache(int keep_frame)
{
	// Drop frames until the cache fits its budget. Ordinary frames go first, then the
	// checkpoints kept every 24 frames, farthest from keep_frame first. keep_frame stays.
	size_t bytes = bake_cache_bytes();
	for (int pass = 0; pass < 2 && bytes > bake_cache_budget_bytes_; ++pass) {
		std::vector<int> order;
		for (std::map<int, std::vector<SimulatedParticle> >::const_iterator it = baked_cache_.begin(); it != baked_cache_.end(); ++it)
			if (it->first != keep_frame && (pass == 1 || it->first % 24 != 0))
				order.push_back(it->first);
		std::stable_sort(order.begin(), order.end(), [keep_frame](int a, int b) {
			return std::abs(a - keep_frame) > std::abs(b - keep_frame);
		});
		for (size_t i = 0; i < order.size() && bytes > bake_cache_budget_bytes_; ++i) {
			std::map<int, std::vector<SimulatedParticle> >::iterator it = baked_cache_.find(order[i]);
			bytes -= sizeof(*it) + it->second.capacity() * sizeof(SimulatedParticle);
			baked_cache_.erase(it);
			baked_next_id_.erase(order[i]);
		}
	}
}

std::vector<SimulatedParticle>
ParticleSystemGraph::sorted_particles(int frame, double fps)
{
	std::vector<SimulatedParticle> list = bake_to_frame(frame, fps);
	switch (visualizer.sort_order) {
	case PSORT_AGE_ASC:
		std::stable_sort(list.begin(), list.end(), [](const SimulatedParticle& a, const SimulatedParticle& b) {
			return a.age < b.age;
		});
		break;
	case PSORT_AGE_DESC:
		std::stable_sort(list.begin(), list.end(), [](const SimulatedParticle& a, const SimulatedParticle& b) {
			return a.age > b.age;
		});
		break;
	case PSORT_TYPE:
		std::stable_sort(list.begin(), list.end(), [](const SimulatedParticle& a, const SimulatedParticle& b) {
			return a.type < b.type;
		});
		break;
	case PSORT_DEPTH:
		std::stable_sort(list.begin(), list.end(), [](const SimulatedParticle& a, const SimulatedParticle& b) {
			return a.z > b.z; // back-to-front
		});
		break;
	case PSORT_NONE:
	default:
		break;
	}
	return list;
}

Surface
ParticleSystemGraph::render_frame(
	int frame,
	double fps,
	int width,
	int height,
	const Rect& world_bounds,
	double parent_peg_scale,
	const Surface* sprite_surface)
{
	Surface out(width, height);
	out.clear();
	if (width <= 0 || height <= 0)
		return out;

	const std::vector<SimulatedParticle> list = sorted_particles(frame, fps);
	const double wx = std::max(1e-6, double(world_bounds.maxx - world_bounds.minx));
	const double wy = std::max(1e-6, double(world_bounds.maxy - world_bounds.miny));
	const double peg_mul = visualizer.scale_using_parent_peg ? std::max(0.01, parent_peg_scale) : 1.0;
	const double global_s = std::max(0.01, visualizer.global_scaling_factor) * peg_mul;

	for (size_t i = 0; i < list.size(); ++i) {
		const SimulatedParticle& p = list[i];
		const double px = (p.pos[0] - world_bounds.minx) / wx * width;
		const double py = (p.pos[1] - world_bounds.miny) / wy * height;

		if (visualizer.dots_mode) {
			// Fast 3x3 crisp dot preview (Harmony Dots Mode)
			const int cx = static_cast<int>(std::round(px));
			const int cy = static_cast<int>(std::round(py));
			for (int dy = -1; dy <= 1; ++dy) {
				for (int dx = -1; dx <= 1; ++dx) {
					const int ix = cx + dx, iy = cy + dy;
					if (ix >= 0 && ix < width && iy >= 0 && iy < height)
						blend_pixel(out[iy][ix], p.color, emitter.blend_mode, emitter.blend_intensity, visualizer.fix_output_alpha);
				}
			}
			continue;
		}

		const double rx_px = std::max(1.5, (visualizer.dot_radius_world * p.scale_x * global_s) / wx * width);
		const double ry_px = std::max(1.5, (visualizer.dot_radius_world * p.scale_y * global_s) / wy * height);
		const double rad_px = std::max(rx_px, ry_px);
		const int x0 = std::max(0, static_cast<int>(std::floor(px - rad_px)));
		const int x1 = std::min(width - 1, static_cast<int>(std::ceil(px + rad_px)));
		const int y0 = std::max(0, static_cast<int>(std::floor(py - rad_px)));
		const int y1 = std::min(height - 1, static_cast<int>(std::ceil(py + rad_px)));
		const double rad = -p.angle_z_deg * kPi / 180.0;
		const double ca = std::cos(rad), sa = std::sin(rad);

		for (int y = y0; y <= y1; ++y) {
			for (int x = x0; x <= x1; ++x) {
				const double dx = x + 0.5 - px;
				const double dy = y + 0.5 - py;
				const double lx = (dx * ca - dy * sa) / rx_px;
				const double ly = (dx * sa + dy * ca) / ry_px;
				if (sprite_surface && sprite_surface->get_w() > 0 && sprite_surface->get_h() > 0) {
					if (std::fabs(lx) <= 1.0 && std::fabs(ly) <= 1.0) {
						double u = 0.5 * (lx + 1.0);
						double v = 0.5 * (ly + 1.0);
						if (p.flip_x) u = 1.0 - u;
						if (p.flip_y) v = 1.0 - v;
						const int sx = std::max(0, std::min(sprite_surface->get_w() - 1, static_cast<int>(u * sprite_surface->get_w())));
						const int sy = std::max(0, std::min(sprite_surface->get_h() - 1, static_cast<int>(v * sprite_surface->get_h())));
						Color c = (*sprite_surface)[sy][sx];
						if (emitter.colouring_strategy != COLOUR_DRAWING) {
							c.set_r(c.get_r() * p.color.get_r());
							c.set_g(c.get_g() * p.color.get_g());
							c.set_b(c.get_b() * p.color.get_b());
							c.set_a(c.get_a() * p.color.get_a());
						}
						blend_pixel(out[y][x], c, emitter.blend_mode, emitter.blend_intensity, visualizer.fix_output_alpha);
					}
				} else if (lx * lx + ly * ly <= 1.0) {
					blend_pixel(out[y][x], p.color, emitter.blend_mode, emitter.blend_intensity, visualizer.fix_output_alpha);
				}
			}
		}
	}
	return out;
}

/* === ParticleSystemManager =============================================== */

ParticleSystemManager&
ParticleSystemManager::instance()
{
	static ParticleSystemManager mgr;
	return mgr;
}

String
ParticleSystemManager::alloc_id()
{
	char buf[32];
	std::snprintf(buf, sizeof(buf), "psys_%d", next_sys_id_++);
	return String(buf);
}

String
ParticleSystemManager::create_preset(CanvasInterface& ci, const String& preset_name)
{
	Canvas::Handle canvas = ci.get_canvas();
	if (!canvas || !ci.get_instance())
		return String();

	Action::PassiveGrouper group(ci.get_instance().get(), _("Add Particle System"));

	ParticleSystemGraph sys;
	sys.id = alloc_id();
	sys.name = preset_name.empty() ? String("ParticleSystem") : preset_name;

	if (preset_name == "Rain") {
		sys.region_composite.regions[0].shape = REGION_LINE;
		sys.region_composite.regions[0].center = Point(-3.0, 2.5);
		sys.region_composite.regions[0].size = Vector(6.0, 0.0);
		sys.emitter.number_of_particles = 12;
		sys.emitter.directional_scale = 0.6;
		sys.emitter.align_with_direction = true;
		sys.emitter.keep_volume = true;
		sys.velocity.base_velocity = Vector(0.3, -4.0);
		sys.gravity.accel_xy = Vector(0.0, -4.0);
		sys.wind_friction.enabled = true;
		sys.wind_friction.wind_xy = Vector(0.6, 0.0);
	} else if (preset_name == "Snow") {
		sys.region_composite.regions[0].shape = REGION_RECTANGLE;
		sys.region_composite.regions[0].center = Point(0.0, 2.5);
		sys.region_composite.regions[0].size = Vector(6.0, 0.5);
		sys.emitter.number_of_particles = 8;
		sys.emitter.max_lifespan = 4.0;
		sys.velocity.base_velocity = Vector(0.0, -0.8);
		sys.gravity.accel_xy = Vector(0.0, -0.4);
		sys.wind_friction.enabled = true;
		sys.wind_friction.wind_xy = Vector(0.4, 0.0);
		sys.wind_friction.friction_drag = 0.3;
		sys.rotation_velocity.enabled = true;
	} else if (preset_name == "Swarm") {
		sys.region_composite.regions[0].shape = REGION_CIRCLE;
		sys.region_composite.regions[0].center = Point(0.0, 0.0);
		sys.region_composite.regions[0].size = Vector(1.5, 1.5);
		sys.emitter.number_of_particles = 4;
		sys.gravity.enabled = false;
		sys.move_particles.enabled = true;
		sys.move_particles.follow_previous = true;
		sys.move_particles.follow_strength = 3.0;
		sys.move_particles.orbit_enabled = true;
	} else if (preset_name == "Confetti") {
		sys.emitter.number_of_particles = 10;
		sys.emitter.colouring_strategy = COLOUR_BY_FRAME;
		sys.velocity.mode = VEL_CONICAL;
		sys.velocity.base_velocity = Vector(0.0, 3.0);
		sys.velocity.spread_deg = 45.0;
		sys.rotation_velocity.enabled = true;
		sys.rotation_velocity.rot_z_deg = 180.0;
	}

	// Create synced native lullaby_particles layer in the scene
	Layer::Handle layer = ci.layer_create("lullaby_particles", canvas);
	if (layer) {
		layer->set_description("ParticleSystem: " + sys.name);
		layer->set_param("rate", ValueBase(Real(sys.emitter.number_of_particles * 24.0)));
		layer->set_param("lifetime", ValueBase(Real(sys.emitter.max_lifespan)));
		layer->set_param("emitter_origin", ValueBase(sys.region_composite.regions[0].center));
		layer->set_param("emitter_size", ValueBase(sys.region_composite.regions[0].size));
		layer->set_param("velocity", ValueBase(sys.velocity.base_velocity));
		layer->set_param("gravity", ValueBase(sys.gravity.enabled ? sys.gravity.accel_xy : Vector(0, 0)));
		layer->set_param("wind", ValueBase(sys.wind_friction.enabled ? sys.wind_friction.wind_xy : Vector(0, 0)));
		layer->set_param("orient_to_velocity", ValueBase(sys.emitter.align_with_direction));
		layer->set_param("max_particles", ValueBase(sys.baker.max_particles));
		// Carry the rest of the preset onto the layer, which is what renders.
		const double speed = std::hypot(sys.velocity.base_velocity[0], sys.velocity.base_velocity[1]);
		Vector spread(0.35, 0.35);
		if (sys.velocity.mode == VEL_CONICAL)
			spread = Vector(speed * std::sin(sys.velocity.spread_deg * 3.14159265358979323846 / 180.0), 0.2 * speed);
		else if (sys.move_particles.enabled)
			spread = Vector(1.5, 1.5);
		layer->set_param("velocity_spread", ValueBase(spread));
		if (sys.rotation_velocity.enabled) {
			layer->set_param("rotation_speed", ValueBase(Angle::deg(sys.rotation_velocity.rot_z_deg)));
			layer->set_param("rotation_variation", ValueBase(Angle::deg(0.5 * sys.rotation_velocity.rot_z_deg + 45.0)));
		}
		if (preset_name == "Rain") {
			layer->set_param("default_color", ValueBase(Color(0.65f, 0.80f, 1.0f, 0.8f)));
			layer->set_param("default_radius", ValueBase(Real(0.03)));
		} else if (preset_name == "Snow") {
			layer->set_param("default_color", ValueBase(Color(1.0f, 1.0f, 1.0f, 0.95f)));
			layer->set_param("default_radius", ValueBase(Real(0.05)));
			layer->set_param("scale_variation", ValueBase(Real(0.5)));
		} else if (preset_name == "Confetti") {
			layer->set_param("default_color", ValueBase(Color(0.90f, 0.59f, 0.77f, 1.0f)));
			layer->set_param("default_radius", ValueBase(Real(0.05)));
			layer->set_param("lifetime_variation", ValueBase(Real(0.4)));
		} else if (preset_name == "Swarm") {
			layer->set_param("default_color", ValueBase(Color(0.12f, 0.23f, 0.26f, 1.0f)));
			layer->set_param("default_radius", ValueBase(Real(0.035)));
		}
		ci.layer_add_action(layer);
		sys.scene_layer = layer;
	}

	systems_.push_back(sys);
	return sys.id;
}

ParticleSystemGraph*
ParticleSystemManager::find_system(const String& id)
{
	for (size_t i = 0; i < systems_.size(); ++i)
		if (systems_[i].id == id)
			return &systems_[i];
	return nullptr;
}

ParticleSystemGraph*
ParticleSystemManager::active_system()
{
	return systems_.empty() ? nullptr : &systems_.back();
}

void
ParticleSystemManager::toggle_dots_mode_all()
{
	for (size_t i = 0; i < systems_.size(); ++i)
		systems_[i].visualizer.dots_mode = !systems_[i].visualizer.dots_mode;
}

void
ParticleSystemManager::clear_all_caches()
{
	for (size_t i = 0; i < systems_.size(); ++i)
		systems_[i].clear_cache();
}
