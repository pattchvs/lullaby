/* === L U L L A B Y ======================================================= */
/*!	\file mod_lullaby_particles/layer_lullaby_particles.cpp
**	\brief Deterministic closed-form particle emitter layer (lullaby_particles).
**
**	Computes particle state directly as a pure closed-form function of
**	(seed, particle_index, time) with zero frame-to-frame stateful simulation,
**	so rendering frame 100 directly produces bit-identical output to rendering
**	frames 1..100 sequentially — ideal for timeline scrubbing and render farms.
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

#include "layer_lullaby_particles.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include <synfig/context.h>
#include <synfig/general.h>
#include <synfig/localization.h>
#include <synfig/paramdesc.h>
#include <synfig/rendering/common/task/taskblend.h>
#include <synfig/rendering/common/task/tasktransformation.h>
#include <synfig/rendering/software/task/tasksw.h>
#include <synfig/rendering/task.h>

#endif

using namespace synfig;

SYNFIG_LAYER_INIT(Layer_LullabyParticles);
SYNFIG_LAYER_SET_NAME(Layer_LullabyParticles, "lullaby_particles");
SYNFIG_LAYER_SET_LOCAL_NAME(Layer_LullabyParticles, N_("Particles (Lullaby)"));
SYNFIG_LAYER_SET_CATEGORY(Layer_LullabyParticles, N_("Other"));
SYNFIG_LAYER_SET_VERSION(Layer_LullabyParticles, "0.1");

namespace {

static uint64_t splitmix64(uint64_t x)
{
	x += UINT64_C(0x9e3779b97f4a7c15);
	x = (x ^ (x >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
	x = (x ^ (x >> 27)) * UINT64_C(0x94d049bb133111eb);
	return x ^ (x >> 31);
}

static double hash_unit(uint64_t seed, int64_t index, uint64_t channel)
{
	uint64_t key = splitmix64(seed ^ UINT64_C(0x243f6a8885a308d3));
	key = splitmix64(key ^ static_cast<uint64_t>(index));
	key = splitmix64(key ^ (channel * UINT64_C(0x9e3779b97f4a7c15)));
	// 53-bit uniform double in [0, 1)
	return static_cast<double>(key >> 11) * (1.0 / 9007199254740992.0);
}

static inline Color sample_sprite_bilinear(const Surface& surf, int w, int h, Real sx, Real sy)
{
	const int x0 = static_cast<int>(std::floor(sx));
	const int y0 = static_cast<int>(std::floor(sy));
	const float fx = static_cast<float>(sx - x0);
	const float fy = static_cast<float>(sy - y0);

	float pr = 0.0f, pg = 0.0f, pb = 0.0f, pa = 0.0f;

	for (int dy = 0; dy <= 1; ++dy) {
		const int iy = y0 + dy;
		if (iy < 0 || iy >= h)
			continue;
		const float wy = (dy == 0) ? (1.0f - fy) : fy;
		for (int dx = 0; dx <= 1; ++dx) {
			const int ix = x0 + dx;
			if (ix < 0 || ix >= w)
				continue;
			const float wxy = wy * ((dx == 0) ? (1.0f - fx) : fx);
			const Color& c = surf[iy][ix];
			const float ca = c.get_a() * wxy;
			pr += c.get_r() * ca;
			pg += c.get_g() * ca;
			pb += c.get_b() * ca;
			pa += ca;
		}
	}

	if (pa <= 1e-6f)
		return Color::alpha();

	const float inv_a = 1.0f / pa;
	return Color(pr * inv_a, pg * inv_a, pb * inv_a, pa);
}

static inline void blend_over_straight(Color& dst, const Color& src, float alpha_mul)
{
	const float sa = src.get_a() * alpha_mul;
	if (sa <= 1e-5f)
		return;
	const float da = dst.get_a();
	const float da_rem = da * (1.0f - sa);
	const float out_a = sa + da_rem;
	if (out_a <= 1e-6f)
		return;
	const float inv_a = 1.0f / out_a;
	dst.set_r((src.get_r() * sa + dst.get_r() * da_rem) * inv_a);
	dst.set_g((src.get_g() * sa + dst.get_g() * da_rem) * inv_a);
	dst.set_b((src.get_b() * sa + dst.get_b() * da_rem) * inv_a);
	dst.set_a(out_a);
}

class TaskLullabyParticles : public rendering::Task
{
public:
	typedef etl::handle<TaskLullabyParticles> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	std::vector<LullabyParticleInstance> particles;
	Rect sprite_bounds;
	bool has_sprite;
	Color default_color;
	Real default_radius;

	TaskLullabyParticles():
		sprite_bounds(Rect(-0.1, -0.1, 0.1, 0.1)),
		has_sprite(false),
		default_color(0.75f, 0.88f, 1.0f, 0.9f),
		default_radius(0.06)
	{ }

	void set_coords_sub_tasks() override
	{
		if (!has_sprite || !sub_task(0))
			return;
		if (!is_valid_coords() || !sprite_bounds.is_valid()) {
			sub_task(0)->trunc_to_zero();
			return;
		}

		Real max_scale = 1.0;
		for (size_t i = 0; i < particles.size(); ++i) {
			if (particles[i].scale > max_scale)
				max_scale = particles[i].scale;
		}

		const Vector ppu = get_pixels_per_unit();
		const Real px_w = sprite_bounds.get_width() * std::fabs(ppu[0]) * max_scale;
		const Real px_h = sprite_bounds.get_height() * std::fabs(ppu[1]) * max_scale;
		const int sw = std::max(8, std::min(512, static_cast<int>(std::ceil(px_w)) + 2));
		const int sh = std::max(8, std::min(512, static_cast<int>(std::ceil(px_h)) + 2));
		sub_task(0)->set_coords(sprite_bounds, VectorInt(sw, sh));
	}

	Rect calc_bounds() const override
	{
		if (particles.empty())
			return Rect::zero();

		Real half_diag = default_radius;
		if (has_sprite && sprite_bounds.is_valid()) {
			const Real rx = std::max(std::fabs(sprite_bounds.minx), std::fabs(sprite_bounds.maxx));
			const Real ry = std::max(std::fabs(sprite_bounds.miny), std::fabs(sprite_bounds.maxy));
			half_diag = std::sqrt(rx * rx + ry * ry);
		}
		if (half_diag < 1e-4)
			half_diag = 0.05;

		Rect bounds = Rect::zero();
		bool first = true;
		for (size_t i = 0; i < particles.size(); ++i) {
			const Real r = half_diag * particles[i].scale;
			const Rect pr(
				particles[i].pos[0] - r,
				particles[i].pos[1] - r,
				particles[i].pos[0] + r,
				particles[i].pos[1] + r );
			if (first) {
				bounds = pr;
				first = false;
			} else {
				bounds |= pr;
			}
		}
		return bounds;
	}
};

SYNFIG_EXPORT rendering::Task::Token TaskLullabyParticles::token(
	DescAbstract<TaskLullabyParticles>("LullabyParticles") );

class TaskLullabyParticlesSW : public TaskLullabyParticles, public rendering::TaskSW
{
public:
	typedef etl::handle<TaskLullabyParticlesSW> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	bool run(RunParams&) const override
	{
		if (!is_valid())
			return true;

		LockWrite la(this);
		if (!la)
			return false;

		Surface& dst = la->get_surface();
		const int tminx = std::max(0, target_rect.minx);
		const int tminy = std::max(0, target_rect.miny);
		const int tmaxx = std::min(dst.get_w(), target_rect.maxx);
		const int tmaxy = std::min(dst.get_h(), target_rect.maxy);

		// Always clear target rect first (pooled Cobra surfaces may contain prior data)
		for (int y = tminy; y < tmaxy; ++y)
			for (int x = tminx; x < tmaxx; ++x)
				dst[y][x] = Color::alpha();

		if (particles.empty())
			return true;

		const Vector ppu = get_pixels_per_unit();
		const Vector upp = get_units_per_pixel();
		if (std::fabs(ppu[0]) < 1e-9 || std::fabs(ppu[1]) < 1e-9)
			return true;

		const Real pixel_size = 0.5 * (std::fabs(upp[0]) + std::fabs(upp[1]));

		if (has_sprite && sub_task(0) && sub_task(0)->is_valid()) {
			LockRead lb(sub_task(0));
			if (lb) {
				const Surface& sprite = lb->get_surface();
				const int sw = sprite.get_w();
				const int sh = sprite.get_h();
				const Rect& ssr = sub_task(0)->source_rect;
				const RectInt& str = sub_task(0)->target_rect;
				const Vector sppu = sub_task(0)->get_pixels_per_unit();

				if (sw > 0 && sh > 0 && ssr.is_valid() && str.is_valid()) {
					const Point corners[4] = {
						Point(ssr.minx, ssr.miny),
						Point(ssr.maxx, ssr.miny),
						Point(ssr.maxx, ssr.maxy),
						Point(ssr.minx, ssr.maxy)
					};

					for (size_t i = 0; i < particles.size(); ++i) {
						const LullabyParticleInstance& p = particles[i];
						if (p.alpha <= 1e-4f || p.scale <= 1e-5)
							continue;

						const Real inv_scale = 1.0 / p.scale;

						// Project 4 sprite corners into target pixel coordinates
						Real px0 =  1e18, py0 =  1e18;
						Real px1 = -1e18, py1 = -1e18;
						for (int c = 0; c < 4; ++c) {
							const Real lx = corners[c][0] * p.scale;
							const Real ly = corners[c][1] * p.scale;
							const Real wx = p.pos[0] + lx * p.cos_a - ly * p.sin_a;
							const Real wy = p.pos[1] + lx * p.sin_a + ly * p.cos_a;
							const Real tx = target_rect.minx + (wx - source_rect.minx) * ppu[0];
							const Real ty = target_rect.miny + (wy - source_rect.miny) * ppu[1];
							if (tx < px0) px0 = tx;
							if (ty < py0) py0 = ty;
							if (tx > px1) px1 = tx;
							if (ty > py1) py1 = ty;
						}

						const int ix0 = std::max(tminx, static_cast<int>(std::floor(px0)));
						const int iy0 = std::max(tminy, static_cast<int>(std::floor(py0)));
						const int ix1 = std::min(tmaxx, static_cast<int>(std::ceil(px1)) + 1);
						const int iy1 = std::min(tmaxy, static_cast<int>(std::ceil(py1)) + 1);
						if (ix0 >= ix1 || iy0 >= iy1)
							continue;

						for (int iy = iy0; iy < iy1; ++iy) {
							const Real wy = source_rect.miny + (iy + 0.5 - target_rect.miny) * upp[1];
							const Real dy = wy - p.pos[1];
							for (int ix = ix0; ix < ix1; ++ix) {
								const Real wx = source_rect.minx + (ix + 0.5 - target_rect.minx) * upp[0];
								const Real dx = wx - p.pos[0];

								// Inverse transform world -> sprite local coords
								const Real lx = ( dx * p.cos_a + dy * p.sin_a) * inv_scale;
								const Real ly = (-dx * p.sin_a + dy * p.cos_a) * inv_scale;

								if (lx < ssr.minx || lx > ssr.maxx || ly < ssr.miny || ly > ssr.maxy)
									continue;

								const Real sx = str.minx + (lx - ssr.minx) * sppu[0] - 0.5;
								const Real sy = str.miny + (ly - ssr.miny) * sppu[1] - 0.5;
								const Color sample = sample_sprite_bilinear(sprite, sw, sh, sx, sy);
								if (sample.get_a() > 1e-5f)
									blend_over_straight(dst[iy][ix], sample, p.alpha);
							}
						}
					}
					return true;
				}
			}
		}

		// Built-in fallback antialiased soft disc sprite (when no child canvas layers exist)
		const Real base_r = std::max(Real(1e-4), default_radius);
		const Real aa = std::max(Real(1e-5), pixel_size);
		for (size_t i = 0; i < particles.size(); ++i) {
			const LullabyParticleInstance& p = particles[i];
			if (p.alpha <= 1e-4f || p.scale <= 1e-5)
				continue;

			const Real r = base_r * p.scale;
			const Real r_pad = r + aa;
			const Real tx0 = target_rect.minx + (p.pos[0] - r_pad - source_rect.minx) * ppu[0];
			const Real tx1 = target_rect.minx + (p.pos[0] + r_pad - source_rect.minx) * ppu[0];
			const Real ty0 = target_rect.miny + (p.pos[1] - r_pad - source_rect.miny) * ppu[1];
			const Real ty1 = target_rect.miny + (p.pos[1] + r_pad - source_rect.miny) * ppu[1];

			const int ix0 = std::max(tminx, static_cast<int>(std::floor(std::min(tx0, tx1))));
			const int ix1 = std::min(tmaxx, static_cast<int>(std::ceil(std::max(tx0, tx1))) + 1);
			const int iy0 = std::max(tminy, static_cast<int>(std::floor(std::min(ty0, ty1))));
			const int iy1 = std::min(tmaxy, static_cast<int>(std::ceil(std::max(ty0, ty1))) + 1);
			if (ix0 >= ix1 || iy0 >= iy1)
				continue;

			for (int iy = iy0; iy < iy1; ++iy) {
				const Real wy = source_rect.miny + (iy + 0.5 - target_rect.miny) * upp[1];
				const Real dy = wy - p.pos[1];
				for (int ix = ix0; ix < ix1; ++ix) {
					const Real wx = source_rect.minx + (ix + 0.5 - target_rect.minx) * upp[0];
					const Real dx = wx - p.pos[0];
					const Real d = std::sqrt(dx * dx + dy * dy);
					if (d >= r_pad)
						continue;
					float cov = 1.0f;
					if (d > r - aa)
						cov = static_cast<float>(std::max(0.0, std::min(1.0, (r_pad - d) / (2.0 * aa))));
					if (cov > 1e-5f)
						blend_over_straight(dst[iy][ix], default_color, p.alpha * cov);
				}
			}
		}

		return true;
	}
};

SYNFIG_EXPORT rendering::Task::Token TaskLullabyParticlesSW::token(
	DescReal<TaskLullabyParticlesSW, TaskLullabyParticles>("LullabyParticlesSW") );

} // anonymous namespace

Layer_LullabyParticles::Layer_LullabyParticles():
	Layer_PasteCanvas(1.0, Color::BLEND_COMPOSITE),
	param_rate(ValueBase(Real(40.0))),
	param_lifetime(ValueBase(Real(2.0))),
	param_lifetime_variation(ValueBase(Real(0.15))),
	param_seed(ValueBase(int(1337))),
	param_emitter_origin(ValueBase(Point(0.0, 2.0))),
	param_emitter_size(ValueBase(Vector(6.0, 0.25))),
	param_velocity(ValueBase(Vector(0.0, -2.5))),
	param_velocity_spread(ValueBase(Vector(0.35, 0.35))),
	param_gravity(ValueBase(Vector(0.0, -1.8))),
	param_wind(ValueBase(Vector(0.0, 0.0))),
	param_scale(ValueBase(Real(1.0))),
	param_scale_variation(ValueBase(Real(0.2))),
	param_rotation_speed(ValueBase(Angle::deg(0.0))),
	param_rotation_variation(ValueBase(Angle::deg(0.0))),
	param_orient_to_velocity(ValueBase(false)),
	param_fade_in(ValueBase(Real(0.05))),
	param_fade_out(ValueBase(Real(0.2))),
	param_prewarm(ValueBase(false)),
	param_max_particles(ValueBase(int(2000))),
	param_default_color(ValueBase(Color(0.75f, 0.88f, 1.0f, 0.9f))),
	param_default_radius(ValueBase(Real(0.06))),
	cur_time(0.0)
{
	SET_INTERPOLATION_DEFAULTS();
	SET_STATIC_DEFAULTS();
}

Layer_LullabyParticles::~Layer_LullabyParticles()
{
}

String
Layer_LullabyParticles::get_local_name() const
{
	return _("Particles (Lullaby)");
}

void
Layer_LullabyParticles::evaluate_particles(Time t, std::vector<LullabyParticleInstance>& out) const
{
	out.clear();

	const Real rate = param_rate.get(Real());
	if (rate <= 1e-6)
		return;

	const int max_p = std::max(0, std::min(10000, param_max_particles.get(int())));
	if (max_p == 0)
		return;

	const Real life_base = std::max(Real(0.01), param_lifetime.get(Real()));
	const Real life_var = std::max(Real(0.0), std::min(Real(0.95), param_lifetime_variation.get(Real())));
	const Real max_life = life_base * (1.0 + life_var);

	const double sim_t = static_cast<double>(t) * static_cast<double>(get_time_dilation())
	                   + static_cast<double>(get_time_offset());
	const bool prewarm = param_prewarm.get(bool());

	const int64_t k_max = static_cast<int64_t>(std::floor(sim_t * rate));
	int64_t k_min = static_cast<int64_t>(std::floor((sim_t - max_life) * rate));
	if (!prewarm && k_min < 0)
		k_min = 0;
	if (k_max < k_min)
		return;

	if ((k_max - k_min + 1) > static_cast<int64_t>(max_p))
		k_min = k_max - static_cast<int64_t>(max_p) + 1;

	const uint64_t seed = static_cast<uint64_t>(static_cast<int64_t>(param_seed.get(int())));
	const Point emitter_origin = param_emitter_origin.get(Point());
	const Vector emitter_size = param_emitter_size.get(Vector());
	const Vector velocity = param_velocity.get(Vector());
	const Vector vel_spread = param_velocity_spread.get(Vector());
	const Vector acc = param_gravity.get(Vector()) + param_wind.get(Vector());
	const Real base_scale = std::max(Real(0.001), param_scale.get(Real()));
	const Real scale_var = std::max(Real(0.0), std::min(Real(0.95), param_scale_variation.get(Real())));
	const Real rot_speed = Angle::rad(param_rotation_speed.get(Angle())).get();
	const Real rot_var = Angle::rad(param_rotation_variation.get(Angle())).get();
	const bool orient_vel = param_orient_to_velocity.get(bool());
	const Real fade_in = std::max(Real(0.0), param_fade_in.get(Real()));
	const Real fade_out = std::max(Real(0.0), param_fade_out.get(Real()));

	out.reserve(static_cast<size_t>(k_max - k_min + 1));

	for (int64_t k = k_min; k <= k_max; ++k) {
		const double t_born = static_cast<double>(k) / rate;
		const double dt = sim_t - t_born;
		if (dt < 0.0)
			continue;

		const double r0 = hash_unit(seed, k, 0);
		const double life = std::max(0.01, life_base * (1.0 + life_var * (2.0 * r0 - 1.0)));
		if (dt >= life)
			continue;

		float alpha = 1.0f;
		if (fade_in > 1e-6 && dt < fade_in)
			alpha *= static_cast<float>(dt / fade_in);
		if (fade_out > 1e-6 && (life - dt) < fade_out)
			alpha *= static_cast<float>((life - dt) / fade_out);
		if (alpha <= 1e-4f)
			continue;

		const double rx = hash_unit(seed, k, 1) - 0.5;
		const double ry = hash_unit(seed, k, 2) - 0.5;
		const double vx_r = (hash_unit(seed, k, 3) - 0.5) * 2.0;
		const double vy_r = (hash_unit(seed, k, 4) - 0.5) * 2.0;
		const double sc_r = (hash_unit(seed, k, 5) - 0.5) * 2.0;
		const double rot_r = (hash_unit(seed, k, 6) - 0.5) * 2.0;

		const Point p0(
			emitter_origin[0] + rx * emitter_size[0],
			emitter_origin[1] + ry * emitter_size[1] );
		const Vector v0(
			velocity[0] + vx_r * vel_spread[0],
			velocity[1] + vy_r * vel_spread[1] );

		const Real half_dt2 = 0.5 * dt * dt;
		LullabyParticleInstance inst;
		inst.pos = Point(
			p0[0] + v0[0] * dt + acc[0] * half_dt2,
			p0[1] + v0[1] * dt + acc[1] * half_dt2 );
		inst.scale = std::max(Real(0.005), base_scale * (1.0 + scale_var * sc_r));

		Real ang = rot_r * rot_var + rot_speed * dt;
		if (orient_vel) {
			const Vector v_now(v0[0] + acc[0] * dt, v0[1] + acc[1] * dt);
			if (v_now.mag_squared() > 1e-10)
				ang += std::atan2(v_now[1], v_now[0]);
		}
		inst.cos_a = std::cos(ang);
		inst.sin_a = std::sin(ang);
		inst.alpha = alpha;

		out.push_back(inst);
	}
}

void
Layer_LullabyParticles::set_time_vfunc(IndependentContext context, Time time) const
{
	cur_time = time;
	Layer_PasteCanvas::set_time_vfunc(context, time);
}

bool
Layer_LullabyParticles::set_param(const String& param, const ValueBase& value)
{
	IMPORT_VALUE(param_rate);
	IMPORT_VALUE(param_lifetime);
	IMPORT_VALUE(param_lifetime_variation);
	IMPORT_VALUE(param_seed);
	IMPORT_VALUE(param_emitter_origin);
	IMPORT_VALUE(param_emitter_size);
	IMPORT_VALUE(param_velocity);
	IMPORT_VALUE(param_velocity_spread);
	IMPORT_VALUE(param_gravity);
	IMPORT_VALUE(param_wind);
	IMPORT_VALUE(param_scale);
	IMPORT_VALUE(param_scale_variation);
	IMPORT_VALUE(param_rotation_speed);
	IMPORT_VALUE(param_rotation_variation);
	IMPORT_VALUE(param_orient_to_velocity);
	IMPORT_VALUE(param_fade_in);
	IMPORT_VALUE(param_fade_out);
	IMPORT_VALUE(param_prewarm);
	IMPORT_VALUE(param_max_particles);
	IMPORT_VALUE(param_default_color);
	IMPORT_VALUE(param_default_radius);

	return Layer_PasteCanvas::set_param(param, value);
}

ValueBase
Layer_LullabyParticles::get_param(const String& param) const
{
	EXPORT_VALUE(param_rate);
	EXPORT_VALUE(param_lifetime);
	EXPORT_VALUE(param_lifetime_variation);
	EXPORT_VALUE(param_seed);
	EXPORT_VALUE(param_emitter_origin);
	EXPORT_VALUE(param_emitter_size);
	EXPORT_VALUE(param_velocity);
	EXPORT_VALUE(param_velocity_spread);
	EXPORT_VALUE(param_gravity);
	EXPORT_VALUE(param_wind);
	EXPORT_VALUE(param_scale);
	EXPORT_VALUE(param_scale_variation);
	EXPORT_VALUE(param_rotation_speed);
	EXPORT_VALUE(param_rotation_variation);
	EXPORT_VALUE(param_orient_to_velocity);
	EXPORT_VALUE(param_fade_in);
	EXPORT_VALUE(param_fade_out);
	EXPORT_VALUE(param_prewarm);
	EXPORT_VALUE(param_max_particles);
	EXPORT_VALUE(param_default_color);
	EXPORT_VALUE(param_default_radius);

	EXPORT_NAME();
	EXPORT_VERSION();

	return Layer_PasteCanvas::get_param(param);
}

Layer::Vocab
Layer_LullabyParticles::get_param_vocab() const
{
	Layer::Vocab ret(Layer_PasteCanvas::get_param_vocab());

	ret.push_back(ParamDesc("rate")
		.set_local_name(_("Emission Rate"))
		.set_description(_("Particles emitted per second"))
	);
	ret.push_back(ParamDesc("lifetime")
		.set_local_name(_("Lifetime"))
		.set_description(_("Base lifetime of each particle in seconds"))
	);
	ret.push_back(ParamDesc("lifetime_variation")
		.set_local_name(_("Lifetime Variation"))
		.set_description(_("Random fractional variation in particle lifetime (0..0.95)"))
	);
	ret.push_back(ParamDesc("seed")
		.set_local_name(_("Random Seed"))
		.set_description(_("Deterministic seed for reproducible particle simulation"))
	);
	ret.push_back(ParamDesc("emitter_origin")
		.set_local_name(_("Emitter Origin"))
		.set_description(_("Center position of the particle emitter"))
		.set_is_distance()
	);
	ret.push_back(ParamDesc("emitter_size")
		.set_local_name(_("Emitter Size"))
		.set_description(_("Width and height of the rectangular emission region"))
		.set_is_distance()
	);
	ret.push_back(ParamDesc("velocity")
		.set_local_name(_("Initial Velocity"))
		.set_description(_("Base particle velocity in units per second"))
	);
	ret.push_back(ParamDesc("velocity_spread")
		.set_local_name(_("Velocity Spread"))
		.set_description(_("Random velocity variation around initial velocity"))
	);
	ret.push_back(ParamDesc("gravity")
		.set_local_name(_("Gravity"))
		.set_description(_("Constant gravitational acceleration"))
	);
	ret.push_back(ParamDesc("wind")
		.set_local_name(_("Wind"))
		.set_description(_("Constant wind acceleration"))
	);
	ret.push_back(ParamDesc("scale")
		.set_local_name(_("Particle Scale"))
		.set_description(_("Base scale multiplier for each particle sprite"))
	);
	ret.push_back(ParamDesc("scale_variation")
		.set_local_name(_("Scale Variation"))
		.set_description(_("Random fractional scale variation (0..0.95)"))
	);
	ret.push_back(ParamDesc("rotation_speed")
		.set_local_name(_("Rotation Speed"))
		.set_description(_("Angular rotation speed per second"))
	);
	ret.push_back(ParamDesc("rotation_variation")
		.set_local_name(_("Rotation Variation"))
		.set_description(_("Random initial rotation angle spread"))
	);
	ret.push_back(ParamDesc("orient_to_velocity")
		.set_local_name(_("Orient to Velocity"))
		.set_description(_("Align particle rotation along its instantaneous velocity vector"))
	);
	ret.push_back(ParamDesc("fade_in")
		.set_local_name(_("Fade In"))
		.set_description(_("Fade-in duration after particle birth in seconds"))
	);
	ret.push_back(ParamDesc("fade_out")
		.set_local_name(_("Fade Out"))
		.set_description(_("Fade-out duration before particle death in seconds"))
	);
	ret.push_back(ParamDesc("prewarm")
		.set_local_name(_("Prewarm"))
		.set_description(_("Emit particles before time zero so the stream is active on frame 0"))
	);
	ret.push_back(ParamDesc("max_particles")
		.set_local_name(_("Max Particles"))
		.set_description(_("Maximum simultaneous live particles"))
	);
	ret.push_back(ParamDesc("default_color")
		.set_local_name(_("Default Color"))
		.set_description(_("Fallback particle color when no child artwork layers are present"))
	);
	ret.push_back(ParamDesc("default_radius")
		.set_local_name(_("Default Radius"))
		.set_description(_("Fallback particle disc radius when no child artwork layers are present"))
		.set_is_distance()
	);

	return ret;
}

Rect
Layer_LullabyParticles::get_full_bounding_rect(Context context) const
{
	if (is_disabled())
		return context.get_full_bounding_rect();

	Rect under(context.get_full_bounding_rect());
	if (Color::is_onto(get_blend_method()))
		return under;

	return Rect::full_plane();
}

rendering::Task::Handle
Layer_LullabyParticles::build_rendering_task_vfunc(Context context) const
{
	TaskLullabyParticles::Handle task_particles(new TaskLullabyParticles());
	task_particles->default_color = param_default_color.get(Color());
	task_particles->default_radius = std::max(Real(1e-4), param_default_radius.get(Real()));
	evaluate_particles(cur_time, task_particles->particles);

	Canvas::Handle sc = get_sub_canvas();
	if (sc && !sc->empty()) {
		CanvasBase sub_queue;
		Context sub_context = build_context_queue(context, sub_queue);
		rendering::Task::Handle sprite_task = sub_context.build_rendering_task();
		if (sprite_task) {
			Rect sb = sprite_task->get_bounds();
			if (!sb.is_valid()
			 || !std::isfinite(sb.minx) || !std::isfinite(sb.maxx)
			 || !std::isfinite(sb.miny) || !std::isfinite(sb.maxy)
			 || sb.get_width() <= 1e-6 || sb.get_height() <= 1e-6
			 || sb.get_width() > 1e4 || sb.get_height() > 1e4)
			{
				sb = Rect(-0.5, -0.5, 0.5, 0.5);
			} else {
				const Real pad_x = sb.get_width() * 0.04 + 0.02;
				const Real pad_y = sb.get_height() * 0.04 + 0.02;
				sb.minx -= pad_x;
				sb.maxx += pad_x;
				sb.miny -= pad_y;
				sb.maxy += pad_y;
			}
			task_particles->has_sprite = true;
			task_particles->sprite_bounds = sb;
			task_particles->sub_task(0) = sprite_task;
		}
	}

	rendering::Task::Handle layer_task = task_particles;
	const Matrix xform = get_summary_transformation().get_matrix();
	if (!xform.is_identity()) {
		rendering::TaskTransformationAffine::Handle task_xform(new rendering::TaskTransformationAffine());
		task_xform->transformation->matrix = xform;
		task_xform->sub_task() = layer_task;
		layer_task = task_xform;
	}

	rendering::TaskBlend::Handle task_blend(new rendering::TaskBlend());
	task_blend->amount = get_amount() * Context::z_depth_visibility(context.get_params(), *this);
	task_blend->blend_method = get_blend_method();
	task_blend->sub_task_a() = context.build_rendering_task();
	task_blend->sub_task_b() = layer_task;
	return task_blend;
}
