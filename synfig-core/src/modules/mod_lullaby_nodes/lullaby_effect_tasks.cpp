/* === L U L L A B Y ======================================================= */
/*!	\file mod_lullaby_nodes/lullaby_effect_tasks.cpp
**	\brief Deterministic Cobra software tasks for T6.6 Effects Library.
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

#include "lullaby_effect_tasks.h"

#include <synfig/rendering/software/task/tasksw.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>

#endif

using namespace synfig;

namespace {

static inline float clampf(float v, float lo, float hi)
{
	return v < lo ? lo : (v > hi ? hi : v);
}

static inline float clamp01(float v)
{
	return clampf(v, 0.0f, 1.0f);
}

static inline uint32_t hash3(int x, int y, int z, int seed)
{
	uint32_t h = static_cast<uint32_t>(x) * 374761393u
	           + static_cast<uint32_t>(y) * 668265263u
	           + static_cast<uint32_t>(z) * 2147483647u
	           + static_cast<uint32_t>(seed) * 1597334677u;
	h = (h ^ (h >> 13)) * 1274126177u;
	return h ^ (h >> 16);
}

static inline float hash_unit(int x, int y, int z, int seed)
{
	return static_cast<float>(hash3(x, y, z, seed) & 0x00ffffffu) * (1.0f / 16777216.0f);
}

static inline float fade5(float t)
{
	return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

static inline float lerpf(float a, float b, float t)
{
	return a + (b - a) * t;
}

static inline float grad3(uint32_t h, float x, float y, float z)
{
	switch (h & 15u) {
	case 0:  return  x + y;
	case 1:  return -x + y;
	case 2:  return  x - y;
	case 3:  return -x - y;
	case 4:  return  x + z;
	case 5:  return -x + z;
	case 6:  return  x - z;
	case 7:  return -x - z;
	case 8:  return  y + z;
	case 9:  return -y + z;
	case 10: return  y - z;
	case 11: return -y - z;
	case 12: return  x + y;
	case 13: return -x + y;
	case 14: return -y + z;
	default: return -y - z;
	}
}

static float perlin3(float x, float y, float z, int seed)
{
	const int X = static_cast<int>(std::floor(x));
	const int Y = static_cast<int>(std::floor(y));
	const int Z = static_cast<int>(std::floor(z));
	const float fx = x - static_cast<float>(X);
	const float fy = y - static_cast<float>(Y);
	const float fz = z - static_cast<float>(Z);
	const float u = fade5(fx);
	const float v = fade5(fy);
	const float w = fade5(fz);

	const float n000 = grad3(hash3(X,     Y,     Z,     seed), fx,     fy,     fz);
	const float n100 = grad3(hash3(X + 1, Y,     Z,     seed), fx - 1, fy,     fz);
	const float n010 = grad3(hash3(X,     Y + 1, Z,     seed), fx,     fy - 1, fz);
	const float n110 = grad3(hash3(X + 1, Y + 1, Z,     seed), fx - 1, fy - 1, fz);
	const float n001 = grad3(hash3(X,     Y,     Z + 1, seed), fx,     fy,     fz - 1);
	const float n101 = grad3(hash3(X + 1, Y,     Z + 1, seed), fx - 1, fy,     fz - 1);
	const float n011 = grad3(hash3(X,     Y + 1, Z + 1, seed), fx,     fy - 1, fz - 1);
	const float n111 = grad3(hash3(X + 1, Y + 1, Z + 1, seed), fx - 1, fy - 1, fz - 1);

	const float x00 = lerpf(n000, n100, u);
	const float x10 = lerpf(n010, n110, u);
	const float x01 = lerpf(n001, n101, u);
	const float x11 = lerpf(n011, n111, u);
	return clampf(lerpf(lerpf(x00, x10, v), lerpf(x01, x11, v), w), -1.0f, 1.0f);
}

static float simplex3(float xin, float yin, float zin, int seed)
{
	// Classic 3D Simplex noise (Gustavson)
	const float F3 = 1.0f / 3.0f;
	const float G3 = 1.0f / 6.0f;
	const float s = (xin + yin + zin) * F3;
	const int i = static_cast<int>(std::floor(xin + s));
	const int j = static_cast<int>(std::floor(yin + s));
	const int k = static_cast<int>(std::floor(zin + s));
	const float t = (i + j + k) * G3;
	const float x0 = xin - (i - t);
	const float y0 = yin - (j - t);
	const float z0 = zin - (k - t);

	int i1, j1, k1, i2, j2, k2;
	if (x0 >= y0) {
		if (y0 >= z0)      { i1=1; j1=0; k1=0; i2=1; j2=1; k2=0; }
		else if (x0 >= z0) { i1=1; j1=0; k1=0; i2=1; j2=0; k2=1; }
		else               { i1=0; j1=0; k1=1; i2=1; j2=0; k2=1; }
	} else {
		if (y0 < z0)       { i1=0; j1=0; k1=1; i2=0; j2=1; k2=1; }
		else if (x0 < z0)  { i1=0; j1=1; k1=0; i2=0; j2=1; k2=1; }
		else               { i1=0; j1=1; k1=0; i2=1; j2=1; k2=0; }
	}

	const float x1 = x0 - i1 + G3,       y1 = y0 - j1 + G3,       z1 = z0 - k1 + G3;
	const float x2 = x0 - i2 + 2.0f*G3,  y2 = y0 - j2 + 2.0f*G3,  z2 = z0 - k2 + 2.0f*G3;
	const float x3 = x0 - 1.0f + 3.0f*G3, y3 = y0 - 1.0f + 3.0f*G3, z3 = z0 - 1.0f + 3.0f*G3;

	float n = 0.0f;
	float t0 = 0.6f - x0*x0 - y0*y0 - z0*z0;
	if (t0 > 0.0f) { t0 *= t0; n += t0 * t0 * grad3(hash3(i, j, k, seed), x0, y0, z0); }
	float t1 = 0.6f - x1*x1 - y1*y1 - z1*z1;
	if (t1 > 0.0f) { t1 *= t1; n += t1 * t1 * grad3(hash3(i+i1, j+j1, k+k1, seed), x1, y1, z1); }
	float t2 = 0.6f - x2*x2 - y2*y2 - z2*z2;
	if (t2 > 0.0f) { t2 *= t2; n += t2 * t2 * grad3(hash3(i+i2, j+j2, k+k2, seed), x2, y2, z2); }
	float t3 = 0.6f - x3*x3 - y3*y3 - z3*z3;
	if (t3 > 0.0f) { t3 *= t3; n += t3 * t3 * grad3(hash3(i+1, j+1, k+1, seed), x3, y3, z3); }

	return clampf(32.0f * n, -1.0f, 1.0f);
}

static float sinusoidal_noise(float x, float y, float z, int seed)
{
	const float ph = static_cast<float>(seed & 255) * 0.37f;
	const float a = std::sin(x * 3.14159265f + z * 2.1f + ph)
	              * std::cos(y * 3.14159265f - z * 1.7f + ph * 0.5f);
	const float b = std::sin((x + y) * 2.22144f + z * 1.3f - ph * 0.7f);
	return clampf(0.65f * a + 0.35f * b, -1.0f, 1.0f);
}

static float worley_bumps(float x, float y, float z, int seed)
{
	const int ix = static_cast<int>(std::floor(x));
	const int iy = static_cast<int>(std::floor(y));
	const int iz = static_cast<int>(std::floor(z));
	float min_d2 = 9.0f;
	for (int dz = -1; dz <= 1; ++dz) {
		for (int dy = -1; dy <= 1; ++dy) {
			for (int dx = -1; dx <= 1; ++dx) {
				const int cx = ix + dx;
				const int cy = iy + dy;
				const int cz = iz + dz;
				const float px = static_cast<float>(cx) + hash_unit(cx, cy, cz, seed + 11);
				const float py = static_cast<float>(cy) + hash_unit(cx, cy, cz, seed + 29);
				const float pz = static_cast<float>(cz) + hash_unit(cx, cy, cz, seed + 47);
				const float rx = px - x;
				const float ry = py - y;
				const float rz = pz - z;
				const float d2 = rx*rx + ry*ry + rz*rz;
				if (d2 < min_d2)
					min_d2 = d2;
			}
		}
	}
	const float d = std::sqrt(min_d2);
	return clampf(1.0f - 2.0f * clamp01(d), -1.0f, 1.0f);
}

static Color sample_surface_bilinear(const Surface& surf, float fx, float fy, bool mirror)
{
	const int w = surf.get_w();
	const int h = surf.get_h();
	if (w <= 0 || h <= 0)
		return Color::alpha();

	auto map_coord = [](int idx, int len, bool mir) -> int {
		if (idx >= 0 && idx < len)
			return idx;
		if (!mir)
			return -1;
		if (len <= 1)
			return 0;
		const int period = 2 * (len - 1);
		int m = idx % period;
		if (m < 0) m += period;
		return m < len ? m : period - m;
	};

	const int x0 = static_cast<int>(std::floor(fx));
	const int y0 = static_cast<int>(std::floor(fy));
	const float tx = fx - static_cast<float>(x0);
	const float ty = fy - static_cast<float>(y0);

	auto fetch = [&](int xi, int yi) -> Color {
		const int mx = map_coord(xi, w, mirror);
		const int my = map_coord(yi, h, mirror);
		if (mx < 0 || my < 0)
			return Color::alpha();
		return surf[my][mx];
	};

	const Color c00 = fetch(x0,     y0);
	const Color c10 = fetch(x0 + 1, y0);
	const Color c01 = fetch(x0,     y0 + 1);
	const Color c11 = fetch(x0 + 1, y0 + 1);

	const float w00 = (1.0f - tx) * (1.0f - ty);
	const float w10 = tx * (1.0f - ty);
	const float w01 = (1.0f - tx) * ty;
	const float w11 = tx * ty;

	// Premultiplied interpolation prevents dark fringes on transparent edges
	const float a = c00.get_a()*w00 + c10.get_a()*w10 + c01.get_a()*w01 + c11.get_a()*w11;
	if (a <= 1e-6f)
		return Color::alpha();
	const float r = (c00.get_r()*c00.get_a()*w00 + c10.get_r()*c10.get_a()*w10
	               + c01.get_r()*c01.get_a()*w01 + c11.get_r()*c11.get_a()*w11) / a;
	const float g = (c00.get_g()*c00.get_a()*w00 + c10.get_g()*c10.get_a()*w10
	               + c01.get_g()*c01.get_a()*w01 + c11.get_g()*c11.get_a()*w11) / a;
	const float b = (c00.get_b()*c00.get_a()*w00 + c10.get_b()*c10.get_a()*w10
	               + c01.get_b()*c01.get_a()*w01 + c11.get_b()*c11.get_a()*w11) / a;
	return Color(r, g, b, clamp01(a));
}

static void rgb_to_hsl_local(float r, float g, float b, float& h, float& s, float& l)
{
	const float mx = std::max(r, std::max(g, b));
	const float mn = std::min(r, std::min(g, b));
	l = 0.5f * (mx + mn);
	const float d = mx - mn;
	if (d < 1e-6f) {
		h = 0.0f;
		s = 0.0f;
		return;
	}
	s = (l > 0.5f) ? (d / (2.0f - mx - mn)) : (d / (mx + mn));
	if (mx == r)
		h = (g - b) / d + (g < b ? 6.0f : 0.0f);
	else if (mx == g)
		h = (b - r) / d + 2.0f;
	else
		h = (r - g) / d + 4.0f;
	h /= 6.0f;
}

static float hue2rgb_local(float p, float q, float t)
{
	if (t < 0.0f) t += 1.0f;
	if (t > 1.0f) t -= 1.0f;
	if (t < 1.0f / 6.0f) return p + (q - p) * 6.0f * t;
	if (t < 0.5f)        return q;
	if (t < 2.0f / 3.0f) return p + (q - p) * (2.0f / 3.0f - t) * 6.0f;
	return p;
}

static void hsl_to_rgb_local(float h, float s, float l, float& r, float& g, float& b)
{
	if (s <= 1e-6f) {
		r = g = b = l;
		return;
	}
	const float q = (l < 0.5f) ? (l * (1.0f + s)) : (l + s - l * s);
	const float p = 2.0f * l - q;
	r = hue2rgb_local(p, q, h + 1.0f / 3.0f);
	g = hue2rgb_local(p, q, h);
	b = hue2rgb_local(p, q, h - 1.0f / 3.0f);
}

static Color sample_task_at_world(const rendering::Task::Handle& sub, const Surface& surf, Real wx, Real wy, bool mirror)
{
	if (!sub || !sub->target_rect.valid() || !sub->source_rect.valid())
		return Color::alpha();
	const Vector upp = sub->get_units_per_pixel();
	if (std::fabs(upp[0]) <= 1e-12 || std::fabs(upp[1]) <= 1e-12)
		return Color::alpha();
	const float fx = static_cast<float>(sub->target_rect.minx + (wx - sub->source_rect.minx) / upp[0]) - 0.5f;
	const float fy = static_cast<float>(sub->target_rect.miny + (wy - sub->source_rect.miny) / upp[1]) - 0.5f;
	if (!mirror && (fx < sub->target_rect.minx - 1.0f || fx > sub->target_rect.maxx
	             || fy < sub->target_rect.miny - 1.0f || fy > sub->target_rect.maxy))
		return Color::alpha();
	return sample_surface_bilinear(surf, fx, fy, mirror);
}

static void assign_child_coords(const rendering::Task* parent, const rendering::Task::Handle& child, Real pad_x, Real pad_y)
{
	if (!child || child->target_surface)
		return;
	Rect sr = parent->source_rect;
	if (pad_x > 0.0) sr.expand_x(pad_x);
	if (pad_y > 0.0) sr.expand_y(pad_y);
	const Vector upp = parent->get_units_per_pixel();
	if (std::fabs(upp[0]) <= 1e-12 || std::fabs(upp[1]) <= 1e-12) {
		child->trunc_to_zero();
		return;
	}
	const int w = std::max(1, static_cast<int>(std::ceil(std::fabs((sr.maxx - sr.minx) / upp[0]))));
	const int h = std::max(1, static_cast<int>(std::ceil(std::fabs((sr.maxy - sr.miny) / upp[1]))));
	child->set_coords(sr, VectorInt(w, h));
}

} // anonymous namespace

namespace synfig {

float lullaby_eval_noise(
	float x, float y, float evolution,
	int noise_type, int seed, int complexity,
	float gain, float sub_scaling, bool normalized)
{
	const int octaves = std::max(1, std::min(8, complexity));
	const float lacunarity = std::max(1.05f, std::min(6.0f, sub_scaling > 0.05f ? sub_scaling : 2.0f));
	const float persistence = clampf(gain, 0.05f, 0.95f);

	float sum = 0.0f;
	float amp = 1.0f;
	float norm = 0.0f;
	float freq = 1.0f;

	for (int oct = 0; oct < octaves; ++oct) {
		float v = 0.0f;
		const float sx = x * freq;
		const float sy = y * freq;
		const float sz = evolution * (1.0f + 0.15f * oct);
		const int oseed = seed + oct * 97;

		switch (noise_type) {
		case LULLABY_NOISE_SIMPLEX:
			v = simplex3(sx, sy, sz, oseed);
			break;
		case LULLABY_NOISE_SINUSOIDAL:
			v = sinusoidal_noise(sx, sy, sz, oseed);
			break;
		case LULLABY_NOISE_SUB_SCALING: {
			// Domain-warped sub-scaling fractal noise
			const float wx = perlin3(sx * 0.5f, sy * 0.5f, sz, oseed + 3);
			const float wy = perlin3(sx * 0.5f + 7.1f, sy * 0.5f + 13.3f, sz, oseed + 19);
			v = perlin3(sx + wx * 0.75f, sy + wy * 0.75f, sz, oseed);
			break;
		}
		case LULLABY_NOISE_ROCKY: {
			// Ridged multifractal
			const float n = perlin3(sx, sy, sz, oseed);
			const float r = 1.0f - std::fabs(n);
			v = 2.0f * (r * r) - 1.0f;
			break;
		}
		case LULLABY_NOISE_SMALL_BUMPS:
			v = worley_bumps(sx * 1.4f, sy * 1.4f, sz, oseed);
			break;
		case LULLABY_NOISE_PERLIN:
		default:
			v = perlin3(sx, sy, sz, oseed);
			break;
		}

		sum += v * amp;
		norm += amp;
		amp *= persistence;
		freq *= lacunarity;
	}

	const float out = norm > 1e-6f ? clampf(sum / norm, -1.0f, 1.0f) : 0.0f;
	return normalized ? (0.5f * out + 0.5f) : out;
}

// =========================================================================
// 1. TaskNodeTurbulence
// =========================================================================
Rect TaskNodeTurbulence::calc_bounds() const
{
	if (!sub_task(0))
		return Rect::zero();
	Rect b = sub_task(0)->get_bounds();
	if (b.is_nan_or_inf() || !b.valid())
		return b;
	const Real pad = std::fabs(amount);
	b.expand_x(pad);
	b.expand_y(pad);
	return b;
}

void TaskNodeTurbulence::set_coords_sub_tasks()
{
	if (!is_valid_coords()) {
		trunc_to_zero();
		return;
	}
	assign_child_coords(this, sub_task(0), std::fabs(amount), std::fabs(amount));
}

SYNFIG_EXPORT rendering::Task::Token TaskNodeTurbulence::token(
	DescAbstract<TaskNodeTurbulence>("LullabyNodeTurbulence") );

class TaskNodeTurbulenceSW : public TaskNodeTurbulence, public rendering::TaskSW
{
public:
	typedef etl::handle<TaskNodeTurbulenceSW> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	bool run(RunParams&) const override
	{
		if (!target_rect.valid() || !sub_task(0))
			return true;
		LockWrite ldst(this);
		if (!ldst) return false;
		LockRead lsrc(sub_task(0));
		if (!lsrc) return false;

		Surface& dst = ldst->get_surface();
		const Surface& src = lsrc->get_surface();
		const Vector upp = get_units_per_pixel();
		const float freq = static_cast<float>(std::max(Real(1e-4), frequency));
		const float evo = static_cast<float>(evolution);
		const float g = static_cast<float>(gain);
		const float ss = static_cast<float>(sub_scaling);

		for (int y = target_rect.miny; y < target_rect.maxy; ++y) {
			const Real wy = source_rect.miny + (y - target_rect.miny + 0.5) * upp[1];
			Color* d = &dst[y][target_rect.minx];
			for (int x = target_rect.minx; x < target_rect.maxx; ++x, ++d) {
				const Real wx = source_rect.minx + (x - target_rect.minx + 0.5) * upp[0];
				const float nx = static_cast<float>(wx + offset[0]) * freq;
				const float ny = static_cast<float>(wy + offset[1]) * freq;
				const float dx = lullaby_eval_noise(nx, ny, evo, noise_type, seed, complexity, g, ss, false);
				const float dy = lullaby_eval_noise(nx + 19.37f, ny + 47.11f, evo, noise_type, seed + 131, complexity, g, ss, false);
				*d = sample_task_at_world(sub_task(0), src, wx + dx * amount, wy + dy * amount, false);
			}
		}
		return true;
	}
};

SYNFIG_EXPORT rendering::Task::Token TaskNodeTurbulenceSW::token(
	DescReal<TaskNodeTurbulenceSW, TaskNodeTurbulence>("LullabyNodeTurbulenceSW") );

// =========================================================================
// 2. TaskNodeTurbulentNoise
// =========================================================================
SYNFIG_EXPORT rendering::Task::Token TaskNodeTurbulentNoise::token(
	DescAbstract<TaskNodeTurbulentNoise>("LullabyNodeTurbulentNoise") );

class TaskNodeTurbulentNoiseSW : public TaskNodeTurbulentNoise, public rendering::TaskSW
{
public:
	typedef etl::handle<TaskNodeTurbulentNoiseSW> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	bool run(RunParams&) const override
	{
		if (!target_rect.valid())
			return true;
		LockWrite ldst(this);
		if (!ldst) return false;
		Surface& dst = ldst->get_surface();
		const Vector upp = get_units_per_pixel();
		const float freq = static_cast<float>(std::max(Real(1e-4), frequency));
		const float evo = static_cast<float>(evolution);
		const float g = static_cast<float>(gain);
		const float ss = static_cast<float>(sub_scaling);
		const float op = clamp01(static_cast<float>(opacity));

		for (int y = target_rect.miny; y < target_rect.maxy; ++y) {
			const Real wy = source_rect.miny + (y - target_rect.miny + 0.5) * upp[1];
			Color* d = &dst[y][target_rect.minx];
			for (int x = target_rect.minx; x < target_rect.maxx; ++x, ++d) {
				const Real wx = source_rect.minx + (x - target_rect.minx + 0.5) * upp[0];
				const float nx = static_cast<float>(wx + offset[0]) * freq;
				const float ny = static_cast<float>(wy + offset[1]) * freq;
				const float t = lullaby_eval_noise(nx, ny, evo, noise_type, seed, complexity, g, ss, true);
				*d = Color(
					lerpf(color_a.get_r(), color_b.get_r(), t),
					lerpf(color_a.get_g(), color_b.get_g(), t),
					lerpf(color_a.get_b(), color_b.get_b(), t),
					lerpf(color_a.get_a(), color_b.get_a(), t) * op
				);
			}
		}
		return true;
	}
};

SYNFIG_EXPORT rendering::Task::Token TaskNodeTurbulentNoiseSW::token(
	DescReal<TaskNodeTurbulentNoiseSW, TaskNodeTurbulentNoise>("LullabyNodeTurbulentNoiseSW") );

// =========================================================================
// 3. TaskNodeDirectionalBlur
// =========================================================================
Rect TaskNodeDirectionalBlur::calc_bounds() const
{
	if (!sub_task(0))
		return Rect::zero();
	Rect b = sub_task(0)->get_bounds();
	if (b.is_nan_or_inf() || !b.valid())
		return b;
	const Real r = std::max(Real(0.0), radius);
	const Real rad = angle_deg * (3.14159265358979323846 / 180.0);
	b.expand_x(std::fabs(std::cos(rad)) * r);
	b.expand_y(std::fabs(std::sin(rad)) * r);
	return b;
}

void TaskNodeDirectionalBlur::set_coords_sub_tasks()
{
	if (!is_valid_coords()) {
		trunc_to_zero();
		return;
	}
	const Real r = std::max(Real(0.0), radius);
	const Real rad = angle_deg * (3.14159265358979323846 / 180.0);
	assign_child_coords(this, sub_task(0), std::fabs(std::cos(rad)) * r, std::fabs(std::sin(rad)) * r);
}

SYNFIG_EXPORT rendering::Task::Token TaskNodeDirectionalBlur::token(
	DescAbstract<TaskNodeDirectionalBlur>("LullabyNodeDirectionalBlur") );

class TaskNodeDirectionalBlurSW : public TaskNodeDirectionalBlur, public rendering::TaskSW
{
public:
	typedef etl::handle<TaskNodeDirectionalBlurSW> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	bool run(RunParams&) const override
	{
		if (!target_rect.valid() || !sub_task(0))
			return true;
		LockWrite ldst(this);
		if (!ldst) return false;
		LockRead lsrc(sub_task(0));
		if (!lsrc) return false;

		Surface& dst = ldst->get_surface();
		const Surface& src = lsrc->get_surface();
		const Vector upp = get_units_per_pixel();
		const Real r = std::max(Real(0.0), radius);
		const Real rad = angle_deg * (3.14159265358979323846 / 180.0);
		const Real dx = std::cos(rad) * r;
		const Real dy = std::sin(rad) * r;
		const float fo = clamp01(static_cast<float>(falloff));
		const int HALF = 8; // 17 samples

		for (int y = target_rect.miny; y < target_rect.maxy; ++y) {
			const Real wy = source_rect.miny + (y - target_rect.miny + 0.5) * upp[1];
			Color* d = &dst[y][target_rect.minx];
			for (int x = target_rect.minx; x < target_rect.maxx; ++x, ++d) {
				const Real wx = source_rect.minx + (x - target_rect.minx + 0.5) * upp[0];
				float acc_r = 0.0f, acc_g = 0.0f, acc_b = 0.0f, acc_a = 0.0f, wsum = 0.0f;
				for (int i = -HALF; i <= HALF; ++i) {
					const float u = static_cast<float>(i) / static_cast<float>(HALF);
					const float w = 1.0f - fo * std::fabs(u);
					const Color c = sample_task_at_world(sub_task(0), src, wx + dx * u, wy + dy * u, false);
					acc_r += c.get_r() * c.get_a() * w;
					acc_g += c.get_g() * c.get_a() * w;
					acc_b += c.get_b() * c.get_a() * w;
					acc_a += c.get_a() * w;
					wsum += w;
				}
				const float a = wsum > 1e-6f ? acc_a / wsum : 0.0f;
				if (a <= 1e-6f)
					*d = Color::alpha();
				else
					*d = Color(acc_r / acc_a, acc_g / acc_a, acc_b / acc_a, clamp01(a));
			}
		}
		return true;
	}
};

SYNFIG_EXPORT rendering::Task::Token TaskNodeDirectionalBlurSW::token(
	DescReal<TaskNodeDirectionalBlurSW, TaskNodeDirectionalBlur>("LullabyNodeDirectionalBlurSW") );

// =========================================================================
// 4. TaskNodeBloomExtract
// =========================================================================
SYNFIG_EXPORT rendering::Task::Token TaskNodeBloomExtract::token(
	DescAbstract<TaskNodeBloomExtract>("LullabyNodeBloomExtract") );

class TaskNodeBloomExtractSW : public TaskNodeBloomExtract, public rendering::TaskSW
{
public:
	typedef etl::handle<TaskNodeBloomExtractSW> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	bool run(RunParams&) const override
	{
		RectInt r = target_rect;
		if (!r.valid() || !sub_task()) return true;
		const VectorInt offset = get_offset();
		RectInt ra = sub_task()->target_rect + r.get_min() + offset;
		rect_set_intersect(ra, ra, r);
		if (!ra.valid()) return true;

		LockWrite ldst(this);
		if (!ldst) return false;
		LockRead lsrc(sub_task());
		if (!lsrc) return false;

		const Surface& src = lsrc->get_surface();
		Surface& dst = ldst->get_surface();
		const float th = clamp01(threshold);
		const float inv_span = (1.0f - th) > 1e-4f ? (1.0f / (1.0f - th)) : 1.0f;
		const float inv_g = gamma > 1e-4f ? (1.0f / gamma) : 1.0f;

		for (int y = ra.miny; y < ra.maxy; ++y) {
			const Color* s = &src[y - r.miny + offset[1]][ra.minx - r.minx + offset[0]];
			Color* d = &dst[y][ra.minx];
			for (int x = ra.minx; x < ra.maxx; ++x, ++s, ++d) {
				const float a = s->get_a();
				if (a <= 1e-5f) {
					*d = Color::alpha();
					continue;
				}
				const float lum = 0.2126f * s->get_r() + 0.7152f * s->get_g() + 0.0722f * s->get_b();
				if (lum <= th) {
					*d = Color::alpha();
				} else {
					const float k = std::pow(clamp01((lum - th) * inv_span), inv_g);
					if (greyscale_output)
						*d = Color(k, k, k, clamp01(a * k));
					else
						*d = Color(clamp01(s->get_r() * k), clamp01(s->get_g() * k), clamp01(s->get_b() * k), clamp01(a * k));
				}
			}
		}
		return true;
	}
};

SYNFIG_EXPORT rendering::Task::Token TaskNodeBloomExtractSW::token(
	DescReal<TaskNodeBloomExtractSW, TaskNodeBloomExtract>("LullabyNodeBloomExtractSW") );

// =========================================================================
// 5. TaskNodeColourScale
// =========================================================================
SYNFIG_EXPORT rendering::Task::Token TaskNodeColourScale::token(
	DescAbstract<TaskNodeColourScale>("LullabyNodeColourScale") );

class TaskNodeColourScaleSW : public TaskNodeColourScale, public rendering::TaskSW
{
public:
	typedef etl::handle<TaskNodeColourScaleSW> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	bool run(RunParams&) const override
	{
		RectInt r = target_rect;
		if (!r.valid() || !sub_task()) return true;
		const VectorInt offset = get_offset();
		RectInt ra = sub_task()->target_rect + r.get_min() + offset;
		rect_set_intersect(ra, ra, r);
		if (!ra.valid()) return true;

		LockWrite ldst(this);
		if (!ldst) return false;
		LockRead lsrc(sub_task());
		if (!lsrc) return false;
		const Surface& src = lsrc->get_surface();
		Surface& dst = ldst->get_surface();

		for (int y = ra.miny; y < ra.maxy; ++y) {
			const Color* s = &src[y - r.miny + offset[1]][ra.minx - r.minx + offset[0]];
			Color* d = &dst[y][ra.minx];
			for (int x = ra.minx; x < ra.maxx; ++x, ++s, ++d) {
				if (s->get_a() <= 1e-6f && offset_a <= 1e-6f) {
					*d = Color::alpha();
					continue;
				}
				*d = Color(
					clamp01(s->get_r() * scale_r + offset_r),
					clamp01(s->get_g() * scale_g + offset_g),
					clamp01(s->get_b() * scale_b + offset_b),
					clamp01(s->get_a() * scale_a + offset_a)
				);
			}
		}
		return true;
	}
};

SYNFIG_EXPORT rendering::Task::Token TaskNodeColourScaleSW::token(
	DescReal<TaskNodeColourScaleSW, TaskNodeColourScale>("LullabyNodeColourScaleSW") );

// =========================================================================
// 6. TaskNodeBrightnessContrast
// =========================================================================
SYNFIG_EXPORT rendering::Task::Token TaskNodeBrightnessContrast::token(
	DescAbstract<TaskNodeBrightnessContrast>("LullabyNodeBrightnessContrast") );

class TaskNodeBrightnessContrastSW : public TaskNodeBrightnessContrast, public rendering::TaskSW
{
public:
	typedef etl::handle<TaskNodeBrightnessContrastSW> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	bool run(RunParams&) const override
	{
		RectInt r = target_rect;
		if (!r.valid() || !sub_task()) return true;
		const VectorInt offset = get_offset();
		RectInt ra = sub_task()->target_rect + r.get_min() + offset;
		rect_set_intersect(ra, ra, r);
		if (!ra.valid()) return true;

		LockWrite ldst(this);
		if (!ldst) return false;
		LockRead lsrc(sub_task());
		if (!lsrc) return false;
		const Surface& src = lsrc->get_surface();
		Surface& dst = ldst->get_surface();

		// Harmony/Photoshop-style smooth contrast factor from [-1, 1]
		const float c = clampf(contrast, -0.99f, 5.0f);
		const float factor = (c >= 0.0f) ? (1.0f + c * 2.0f) : (1.0f + c);

		for (int y = ra.miny; y < ra.maxy; ++y) {
			const Color* s = &src[y - r.miny + offset[1]][ra.minx - r.minx + offset[0]];
			Color* d = &dst[y][ra.minx];
			for (int x = ra.minx; x < ra.maxx; ++x, ++s, ++d) {
				if (s->get_a() <= 1e-6f) {
					*d = Color::alpha();
					continue;
				}
				const float rr = clamp01((s->get_r() - mid_point) * factor + mid_point + brightness);
				const float gg = clamp01((s->get_g() - mid_point) * factor + mid_point + brightness);
				const float bb = clamp01((s->get_b() - mid_point) * factor + mid_point + brightness);
				*d = Color(rr, gg, bb, s->get_a());
			}
		}
		return true;
	}
};

SYNFIG_EXPORT rendering::Task::Token TaskNodeBrightnessContrastSW::token(
	DescReal<TaskNodeBrightnessContrastSW, TaskNodeBrightnessContrast>("LullabyNodeBrightnessContrastSW") );

// =========================================================================
// 7. TaskNodeGamma
// =========================================================================
SYNFIG_EXPORT rendering::Task::Token TaskNodeGamma::token(
	DescAbstract<TaskNodeGamma>("LullabyNodeGamma") );

class TaskNodeGammaSW : public TaskNodeGamma, public rendering::TaskSW
{
public:
	typedef etl::handle<TaskNodeGammaSW> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	bool run(RunParams&) const override
	{
		RectInt r = target_rect;
		if (!r.valid() || !sub_task()) return true;
		const VectorInt offset = get_offset();
		RectInt ra = sub_task()->target_rect + r.get_min() + offset;
		rect_set_intersect(ra, ra, r);
		if (!ra.valid()) return true;

		LockWrite ldst(this);
		if (!ldst) return false;
		LockRead lsrc(sub_task());
		if (!lsrc) return false;
		const Surface& src = lsrc->get_surface();
		Surface& dst = ldst->get_surface();

		const float er = 1.0f / std::max(0.01f, gamma_rgb * gamma_r);
		const float eg = 1.0f / std::max(0.01f, gamma_rgb * gamma_g);
		const float eb = 1.0f / std::max(0.01f, gamma_rgb * gamma_b);
		const float ea = 1.0f / std::max(0.01f, gamma_a);

		for (int y = ra.miny; y < ra.maxy; ++y) {
			const Color* s = &src[y - r.miny + offset[1]][ra.minx - r.minx + offset[0]];
			Color* d = &dst[y][ra.minx];
			for (int x = ra.minx; x < ra.maxx; ++x, ++s, ++d) {
				if (s->get_a() <= 1e-6f) {
					*d = Color::alpha();
					continue;
				}
				*d = Color(
					std::pow(clamp01(s->get_r()), er),
					std::pow(clamp01(s->get_g()), eg),
					std::pow(clamp01(s->get_b()), eb),
					std::pow(clamp01(s->get_a()), ea)
				);
			}
		}
		return true;
	}
};

SYNFIG_EXPORT rendering::Task::Token TaskNodeGammaSW::token(
	DescReal<TaskNodeGammaSW, TaskNodeGamma>("LullabyNodeGammaSW") );

// =========================================================================
// 8. TaskNodeGreyscale
// =========================================================================
SYNFIG_EXPORT rendering::Task::Token TaskNodeGreyscale::token(
	DescAbstract<TaskNodeGreyscale>("LullabyNodeGreyscale") );

class TaskNodeGreyscaleSW : public TaskNodeGreyscale, public rendering::TaskSW
{
public:
	typedef etl::handle<TaskNodeGreyscaleSW> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	bool run(RunParams&) const override
	{
		RectInt r = target_rect;
		if (!r.valid() || !sub_task()) return true;
		const VectorInt offset = get_offset();
		RectInt ra = sub_task()->target_rect + r.get_min() + offset;
		rect_set_intersect(ra, ra, r);
		if (!ra.valid()) return true;

		LockWrite ldst(this);
		if (!ldst) return false;
		LockRead lsrc(sub_task());
		if (!lsrc) return false;
		const Surface& src = lsrc->get_surface();
		Surface& dst = ldst->get_surface();
		const float amt = clamp01(amount);

		for (int y = ra.miny; y < ra.maxy; ++y) {
			const Color* s = &src[y - r.miny + offset[1]][ra.minx - r.minx + offset[0]];
			Color* d = &dst[y][ra.minx];
			for (int x = ra.minx; x < ra.maxx; ++x, ++s, ++d) {
				const float lum = 0.2126f * s->get_r() + 0.7152f * s->get_g() + 0.0722f * s->get_b();
				*d = Color(
					lerpf(s->get_r(), lum, amt),
					lerpf(s->get_g(), lum, amt),
					lerpf(s->get_b(), lum, amt),
					s->get_a()
				);
			}
		}
		return true;
	}
};

SYNFIG_EXPORT rendering::Task::Token TaskNodeGreyscaleSW::token(
	DescReal<TaskNodeGreyscaleSW, TaskNodeGreyscale>("LullabyNodeGreyscaleSW") );

// =========================================================================
// 9. TaskNodeHueSaturation
// =========================================================================
SYNFIG_EXPORT rendering::Task::Token TaskNodeHueSaturation::token(
	DescAbstract<TaskNodeHueSaturation>("LullabyNodeHueSaturation") );

class TaskNodeHueSaturationSW : public TaskNodeHueSaturation, public rendering::TaskSW
{
public:
	typedef etl::handle<TaskNodeHueSaturationSW> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	bool run(RunParams&) const override
	{
		RectInt r = target_rect;
		if (!r.valid() || !sub_task()) return true;
		const VectorInt offset = get_offset();
		RectInt ra = sub_task()->target_rect + r.get_min() + offset;
		rect_set_intersect(ra, ra, r);
		if (!ra.valid()) return true;

		LockWrite ldst(this);
		if (!ldst) return false;
		LockRead lsrc(sub_task());
		if (!lsrc) return false;
		const Surface& src = lsrc->get_surface();
		Surface& dst = ldst->get_surface();
		const float dh = hue_deg / 360.0f;

		for (int y = ra.miny; y < ra.maxy; ++y) {
			const Color* s = &src[y - r.miny + offset[1]][ra.minx - r.minx + offset[0]];
			Color* d = &dst[y][ra.minx];
			for (int x = ra.minx; x < ra.maxx; ++x, ++s, ++d) {
				if (s->get_a() <= 1e-6f) {
					*d = Color::alpha();
					continue;
				}
				float h, sat, l;
				rgb_to_hsl_local(clamp01(s->get_r()), clamp01(s->get_g()), clamp01(s->get_b()), h, sat, l);
				if (colorize) {
					h = dh - std::floor(dh);
					sat = clamp01(0.5f + saturation * 0.5f);
				} else {
					h = h + dh;
					h -= std::floor(h);
					sat = clamp01(sat + saturation);
				}
				l = clamp01(l + lightness);
				float rr, gg, bb;
				hsl_to_rgb_local(h, sat, l, rr, gg, bb);
				*d = Color(rr, gg, bb, s->get_a());
			}
		}
		return true;
	}
};

SYNFIG_EXPORT rendering::Task::Token TaskNodeHueSaturationSW::token(
	DescReal<TaskNodeHueSaturationSW, TaskNodeHueSaturation>("LullabyNodeHueSaturationSW") );

// =========================================================================
// 10. TaskNodeColourCurves
// =========================================================================
SYNFIG_EXPORT rendering::Task::Token TaskNodeColourCurves::token(
	DescAbstract<TaskNodeColourCurves>("LullabyNodeColourCurves") );

class TaskNodeColourCurvesSW : public TaskNodeColourCurves, public rendering::TaskSW
{
public:
	typedef etl::handle<TaskNodeColourCurvesSW> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	bool run(RunParams&) const override
	{
		RectInt r = target_rect;
		if (!r.valid() || !sub_task()) return true;
		const VectorInt offset = get_offset();
		RectInt ra = sub_task()->target_rect + r.get_min() + offset;
		rect_set_intersect(ra, ra, r);
		if (!ra.valid()) return true;

		LockWrite ldst(this);
		if (!ldst) return false;
		LockRead lsrc(sub_task());
		if (!lsrc) return false;
		const Surface& src = lsrc->get_surface();
		Surface& dst = ldst->get_surface();

		const float inv_span = (in_white - in_black) > 1e-4f ? (1.0f / (in_white - in_black)) : 1.0f;
		// midtone in (0.05..0.95) bends 0.5 -> midtone via gamma
		const float mid_clamped = clampf(midtone, 0.05f, 0.95f);
		const float mid_exp = std::log(mid_clamped) / std::log(0.5f);
		const float er = mid_exp / std::max(0.05f, gamma_r);
		const float eg = mid_exp / std::max(0.05f, gamma_g);
		const float eb = mid_exp / std::max(0.05f, gamma_b);

		auto curve = [&](float v, float e) -> float {
			const float n = clamp01((v - in_black) * inv_span);
			const float g = std::pow(n, e);
			return clamp01(out_black + g * (out_white - out_black));
		};

		for (int y = ra.miny; y < ra.maxy; ++y) {
			const Color* s = &src[y - r.miny + offset[1]][ra.minx - r.minx + offset[0]];
			Color* d = &dst[y][ra.minx];
			for (int x = ra.minx; x < ra.maxx; ++x, ++s, ++d) {
				if (s->get_a() <= 1e-6f) {
					*d = Color::alpha();
					continue;
				}
				*d = Color(curve(s->get_r(), er), curve(s->get_g(), eg), curve(s->get_b(), eb), s->get_a());
			}
		}
		return true;
	}
};

SYNFIG_EXPORT rendering::Task::Token TaskNodeColourCurvesSW::token(
	DescReal<TaskNodeColourCurvesSW, TaskNodeColourCurves>("LullabyNodeColourCurvesSW") );

// =========================================================================
// 11. TaskNodeGrain
// =========================================================================
SYNFIG_EXPORT rendering::Task::Token TaskNodeGrain::token(
	DescAbstract<TaskNodeGrain>("LullabyNodeGrain") );

class TaskNodeGrainSW : public TaskNodeGrain, public rendering::TaskSW
{
public:
	typedef etl::handle<TaskNodeGrainSW> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	bool run(RunParams&) const override
	{
		RectInt r = target_rect;
		if (!r.valid() || !sub_task()) return true;
		const VectorInt offset = get_offset();
		RectInt ra = sub_task()->target_rect + r.get_min() + offset;
		rect_set_intersect(ra, ra, r);
		if (!ra.valid()) return true;

		LockWrite ldst(this);
		if (!ldst) return false;
		LockRead lsrc(sub_task());
		if (!lsrc) return false;
		const Surface& src = lsrc->get_surface();
		Surface& dst = ldst->get_surface();
		const int eff_seed = seed + frame_salt * 7919;
		const float sm = clamp01(smooth);

		auto grain_at = [&](int gx, int gy) -> float {
			const float g0 = hash_unit(gx, gy, 0, eff_seed) * 2.0f - 1.0f;
			if (sm <= 1e-4f)
				return g0;
			const float avg = (
				(hash_unit(gx-1, gy, 0, eff_seed) + hash_unit(gx+1, gy, 0, eff_seed) +
				 hash_unit(gx, gy-1, 0, eff_seed) + hash_unit(gx, gy+1, 0, eff_seed)) * 0.5f - 1.0f
			);
			return lerpf(g0, 0.5f * (g0 + avg), sm);
		};

		for (int y = ra.miny; y < ra.maxy; ++y) {
			const Color* s = &src[y - r.miny + offset[1]][ra.minx - r.minx + offset[0]];
			Color* d = &dst[y][ra.minx];
			for (int x = ra.minx; x < ra.maxx; ++x, ++s, ++d) {
				if (s->get_a() <= 1e-5f) {
					*d = Color::alpha();
					continue;
				}
				const float delta = grain_at(x, y) * noise_amount;
				*d = Color(
					clamp01(s->get_r() + delta),
					clamp01(s->get_g() + delta),
					clamp01(s->get_b() + delta),
					s->get_a()
				);
			}
		}
		return true;
	}
};

SYNFIG_EXPORT rendering::Task::Token TaskNodeGrainSW::token(
	DescReal<TaskNodeGrainSW, TaskNodeGrain>("LullabyNodeGrainSW") );

// =========================================================================
// 12. TaskNodeGradient
// =========================================================================
SYNFIG_EXPORT rendering::Task::Token TaskNodeGradient::token(
	DescAbstract<TaskNodeGradient>("LullabyNodeGradient") );

class TaskNodeGradientSW : public TaskNodeGradient, public rendering::TaskSW
{
public:
	typedef etl::handle<TaskNodeGradientSW> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	bool run(RunParams&) const override
	{
		if (!target_rect.valid()) return true;
		LockWrite ldst(this);
		if (!ldst) return false;
		Surface& dst = ldst->get_surface();
		const Vector upp = get_units_per_pixel();
		const Vector diff = point_b - point_a;
		const Real len2 = diff.mag_squared();
		const Real len = std::sqrt(len2);
		const float op = clamp01(static_cast<float>(opacity));

		for (int y = target_rect.miny; y < target_rect.maxy; ++y) {
			const Real wy = source_rect.miny + (y - target_rect.miny + 0.5) * upp[1];
			Color* d = &dst[y][target_rect.minx];
			for (int x = target_rect.minx; x < target_rect.maxx; ++x, ++d) {
				const Real wx = source_rect.minx + (x - target_rect.minx + 0.5) * upp[0];
				float t = 0.0f;
				if (gradient_type == 1) {
					// Radial
					const Real dist = (Point(wx, wy) - point_a).mag();
					t = len > 1e-6 ? clamp01(static_cast<float>(dist / len)) : 0.0f;
				} else {
					// Linear
					const Vector p = Point(wx, wy) - point_a;
					t = len2 > 1e-12 ? clamp01(static_cast<float>((p * diff) / len2)) : 0.0f;
				}
				*d = Color(
					lerpf(color_a.get_r(), color_b.get_r(), t),
					lerpf(color_a.get_g(), color_b.get_g(), t),
					lerpf(color_a.get_b(), color_b.get_b(), t),
					lerpf(color_a.get_a(), color_b.get_a(), t) * op
				);
			}
		}
		return true;
	}
};

SYNFIG_EXPORT rendering::Task::Token TaskNodeGradientSW::token(
	DescReal<TaskNodeGradientSW, TaskNodeGradient>("LullabyNodeGradientSW") );

// =========================================================================
// 13. TaskNodeGrid
// =========================================================================
SYNFIG_EXPORT rendering::Task::Token TaskNodeGrid::token(
	DescAbstract<TaskNodeGrid>("LullabyNodeGrid") );

class TaskNodeGridSW : public TaskNodeGrid, public rendering::TaskSW
{
public:
	typedef etl::handle<TaskNodeGridSW> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	bool run(RunParams&) const override
	{
		if (!target_rect.valid()) return true;
		LockWrite ldst(this);
		if (!ldst) return false;
		Surface& dst = ldst->get_surface();
		const Vector upp = get_units_per_pixel();
		const Real step = std::max(Real(1e-3), grid_size / std::max(1, subdivisions));
		const Real half_lw = std::max(Real(0.5) * std::min(std::fabs(upp[0]), std::fabs(upp[1])), line_width * 0.5);
		const float op = clamp01(static_cast<float>(opacity));

		for (int y = target_rect.miny; y < target_rect.maxy; ++y) {
			const Real wy = source_rect.miny + (y - target_rect.miny + 0.5) * upp[1];
			Real my = std::fmod(std::fabs(wy), step);
			const Real dy = std::min(my, step - my);
			Color* d = &dst[y][target_rect.minx];
			for (int x = target_rect.minx; x < target_rect.maxx; ++x, ++d) {
				const Real wx = source_rect.minx + (x - target_rect.minx + 0.5) * upp[0];
				Real mx = std::fmod(std::fabs(wx), step);
				const Real dx = std::min(mx, step - mx);
				if (dx <= half_lw || dy <= half_lw) {
					*d = Color(line_color.get_r(), line_color.get_g(), line_color.get_b(), line_color.get_a() * op);
				} else {
					*d = Color(bg_color.get_r(), bg_color.get_g(), bg_color.get_b(), bg_color.get_a() * op);
				}
			}
		}
		return true;
	}
};

SYNFIG_EXPORT rendering::Task::Token TaskNodeGridSW::token(
	DescReal<TaskNodeGridSW, TaskNodeGrid>("LullabyNodeGridSW") );

// =========================================================================
// 14. TaskNodeMotionTrail
// =========================================================================
Rect TaskNodeMotionTrail::calc_bounds() const
{
	Rect b = Rect::zero();
	bool first = true;
	for (size_t i = 0; i < sub_tasks.size(); ++i) {
		if (!sub_tasks[i]) continue;
		Rect sb = sub_tasks[i]->get_bounds();
		if (sb.is_nan_or_inf()) return Rect::infinite();
		if (!sb.valid()) continue;
		if (first) { b = sb; first = false; }
		else rect_set_union(b, b, sb);
	}
	return b;
}

void TaskNodeMotionTrail::set_coords_sub_tasks()
{
	if (!is_valid_coords()) {
		trunc_to_zero();
		return;
	}
	for (size_t i = 0; i < sub_tasks.size(); ++i)
		assign_child_coords(this, sub_tasks[i], 0.0, 0.0);
}

SYNFIG_EXPORT rendering::Task::Token TaskNodeMotionTrail::token(
	DescAbstract<TaskNodeMotionTrail>("LullabyNodeMotionTrail") );

class TaskNodeMotionTrailSW : public TaskNodeMotionTrail, public rendering::TaskSW
{
public:
	typedef etl::handle<TaskNodeMotionTrailSW> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	bool run(RunParams&) const override
	{
		if (!target_rect.valid()) return true;
		LockWrite ldst(this);
		if (!ldst) return false;
		Surface& dst = ldst->get_surface();
		const Vector upp = get_units_per_pixel();

		std::vector<std::unique_ptr<LockRead>> locks;
		locks.reserve(sub_tasks.size());
		for (size_t i = 0; i < sub_tasks.size(); ++i)
			locks.push_back(std::unique_ptr<LockRead>(new LockRead(sub_tasks[i])));

		float total_w = 0.0f;
		for (size_t i = 0; i < sub_tasks.size(); ++i) {
			if (sub_tasks[i] && *locks[i])
				total_w += (i < weights.size() ? weights[i] : 1.0f);
		}
		if (total_w <= 1e-6f)
			return true;

		for (int y = target_rect.miny; y < target_rect.maxy; ++y) {
			const Real wy = source_rect.miny + (y - target_rect.miny + 0.5) * upp[1];
			Color* d = &dst[y][target_rect.minx];
			for (int x = target_rect.minx; x < target_rect.maxx; ++x, ++d) {
				const Real wx = source_rect.minx + (x - target_rect.minx + 0.5) * upp[0];
				float acc_r = 0.0f, acc_g = 0.0f, acc_b = 0.0f, acc_a = 0.0f;
				for (size_t i = 0; i < sub_tasks.size(); ++i) {
					if (!sub_tasks[i] || !(*locks[i])) continue;
					const float w = (i < weights.size() ? weights[i] : 1.0f);
					const Color c = sample_task_at_world(sub_tasks[i], (*locks[i])->get_surface(), wx, wy, mirror_edges);
					acc_r += c.get_r() * c.get_a() * w;
					acc_g += c.get_g() * c.get_a() * w;
					acc_b += c.get_b() * c.get_a() * w;
					acc_a += c.get_a() * w;
				}
				const float a = acc_a / total_w;
				if (a <= 1e-6f)
					*d = Color::alpha();
				else
					*d = Color(acc_r / acc_a, acc_g / acc_a, acc_b / acc_a, clamp01(a));
			}
		}
		return true;
	}
};

SYNFIG_EXPORT rendering::Task::Token TaskNodeMotionTrailSW::token(
	DescReal<TaskNodeMotionTrailSW, TaskNodeMotionTrail>("LullabyNodeMotionTrailSW") );

// =========================================================================
// 15. TaskNodeCrossDissolve
// =========================================================================
Rect TaskNodeCrossDissolve::calc_bounds() const
{
	if (fade_mode == 3) // Dip to color fills frame when mixing to dip_color
		return Rect::infinite();
	Rect b = Rect::zero();
	bool first = true;
	for (int i = 0; i < 2; ++i) {
		if (!sub_task(i)) continue;
		Rect sb = sub_task(i)->get_bounds();
		if (sb.is_nan_or_inf()) return Rect::infinite();
		if (!sb.valid()) continue;
		if (first) { b = sb; first = false; }
		else rect_set_union(b, b, sb);
	}
	return b;
}

void TaskNodeCrossDissolve::set_coords_sub_tasks()
{
	if (!is_valid_coords()) {
		trunc_to_zero();
		return;
	}
	assign_child_coords(this, sub_task(0), 0.0, 0.0);
	assign_child_coords(this, sub_task(1), 0.0, 0.0);
}

SYNFIG_EXPORT rendering::Task::Token TaskNodeCrossDissolve::token(
	DescAbstract<TaskNodeCrossDissolve>("LullabyNodeCrossDissolve") );

class TaskNodeCrossDissolveSW : public TaskNodeCrossDissolve, public rendering::TaskSW
{
public:
	typedef etl::handle<TaskNodeCrossDissolveSW> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	bool run(RunParams&) const override
	{
		if (!target_rect.valid()) return true;
		LockWrite ldst(this);
		if (!ldst) return false;
		Surface& dst = ldst->get_surface();
		const Vector upp = get_units_per_pixel();
		LockRead la(sub_task(0));
		LockRead lb(sub_task(1));
		const float t = clamp01(mix);

		for (int y = target_rect.miny; y < target_rect.maxy; ++y) {
			const Real wy = source_rect.miny + (y - target_rect.miny + 0.5) * upp[1];
			Color* d = &dst[y][target_rect.minx];
			for (int x = target_rect.minx; x < target_rect.maxx; ++x, ++d) {
				const Real wx = source_rect.minx + (x - target_rect.minx + 0.5) * upp[0];
				const Color ca = (sub_task(0) && la) ? sample_task_at_world(sub_task(0), la->get_surface(), wx, wy, false) : Color::alpha();
				const Color cb = (sub_task(1) && lb) ? sample_task_at_world(sub_task(1), lb->get_surface(), wx, wy, false) : Color::alpha();

				if (fade_mode == 1) {
					// Fade In: 0 -> transparent, 1 -> A
					*d = Color(ca.get_r(), ca.get_g(), ca.get_b(), ca.get_a() * t);
				} else if (fade_mode == 2) {
					// Fade Out: 0 -> A, 1 -> transparent
					*d = Color(ca.get_r(), ca.get_g(), ca.get_b(), ca.get_a() * (1.0f - t));
				} else if (fade_mode == 3) {
					// Dip to Color: 0..0.5 fades A -> dip_color, 0.5..1 fades dip_color -> B
					const bool first_half = t < 0.5f;
					const Color& src = first_half ? ca : cb;
					const float k = first_half ? (t * 2.0f) : ((1.0f - t) * 2.0f);
					const float pa = src.get_a() * (1.0f - k) + dip_color.get_a() * k;
					if (pa <= 1e-6f)
						*d = Color::alpha();
					else
						*d = Color(
							(src.get_r()*src.get_a()*(1.0f-k) + dip_color.get_r()*dip_color.get_a()*k) / pa,
							(src.get_g()*src.get_a()*(1.0f-k) + dip_color.get_g()*dip_color.get_a()*k) / pa,
							(src.get_b()*src.get_a()*(1.0f-k) + dip_color.get_b()*dip_color.get_a()*k) / pa,
							clamp01(pa)
						);
				} else {
					// Cross Dissolve: premultiplied lerp(A, B, t)
					const float pa = ca.get_a() * (1.0f - t) + cb.get_a() * t;
					if (pa <= 1e-6f)
						*d = Color::alpha();
					else
						*d = Color(
							(ca.get_r()*ca.get_a()*(1.0f-t) + cb.get_r()*cb.get_a()*t) / pa,
							(ca.get_g()*ca.get_a()*(1.0f-t) + cb.get_g()*cb.get_a()*t) / pa,
							(ca.get_b()*ca.get_a()*(1.0f-t) + cb.get_b()*cb.get_a()*t) / pa,
							clamp01(pa)
						);
				}
			}
		}
		return true;
	}
};

SYNFIG_EXPORT rendering::Task::Token TaskNodeCrossDissolveSW::token(
	DescReal<TaskNodeCrossDissolveSW, TaskNodeCrossDissolve>("LullabyNodeCrossDissolveSW") );

// =========================================================================
// 16. TaskNodeAnimatedMatte (inner/outer contour gradient)
// =========================================================================
Rect TaskNodeAnimatedMatte::calc_bounds() const
{
	if (inverted)
		return Rect::infinite();
	if (vertices.size() < 3)
		return Rect::zero();
	Real minx = vertices[0].x, maxx = vertices[0].x;
	Real miny = vertices[0].y, maxy = vertices[0].y;
	Real max_f = std::max(Real(0.0), feather_outer);
	for (size_t i = 0; i < vertices.size(); ++i) {
		minx = std::min(minx, vertices[i].x);
		maxx = std::max(maxx, vertices[i].x);
		miny = std::min(miny, vertices[i].y);
		maxy = std::max(maxy, vertices[i].y);
		if (vertices[i].feather > max_f)
			max_f = vertices[i].feather;
	}
	Rect b(minx, miny, maxx, maxy);
	b.expand_x(max_f + Real(0.05));
	b.expand_y(max_f + Real(0.05));
	return b;
}

SYNFIG_EXPORT rendering::Task::Token TaskNodeAnimatedMatte::token(
	DescAbstract<TaskNodeAnimatedMatte>("LullabyNodeAnimatedMatte") );

class TaskNodeAnimatedMatteSW : public TaskNodeAnimatedMatte, public rendering::TaskSW
{
public:
	typedef etl::handle<TaskNodeAnimatedMatteSW> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	bool run(RunParams&) const override
	{
		if (!target_rect.valid()) return true;
		LockWrite ldst(this);
		if (!ldst) return false;
		Surface& dst = ldst->get_surface();
		const Vector upp = get_units_per_pixel();
		const size_t n = vertices.size();
		const float op = clamp01(static_cast<float>(opacity));
		const Real f_in = std::max(Real(0.0), feather_inner);
		const Real f_out_base = std::max(Real(0.0), feather_outer);

		for (int y = target_rect.miny; y < target_rect.maxy; ++y) {
			const Real wy = source_rect.miny + (y - target_rect.miny + 0.5) * upp[1];
			Color* d = &dst[y][target_rect.minx];
			for (int x = target_rect.minx; x < target_rect.maxx; ++x, ++d) {
				const Real wx = source_rect.minx + (x - target_rect.minx + 0.5) * upp[0];
				float cov = 0.0f;
				if (n >= 3) {
					bool inside = false;
					Real best_d2 = 1e18;
					Real best_outer = f_out_base;
					for (size_t i = 0, j = n - 1; i < n; j = i++) {
						const Real xi = vertices[i].x, yi = vertices[i].y;
						const Real xj = vertices[j].x, yj = vertices[j].y;
						if (((yi > wy) != (yj > wy)) && (wx < (xj - xi) * (wy - yi) / (yj - yi + 1e-18) + xi))
							inside = !inside;
						const Real ex = xi - xj;
						const Real ey = yi - yj;
						const Real el2 = ex*ex + ey*ey;
						Real proj = el2 > 1e-12 ? ((wx - xj)*ex + (wy - yj)*ey) / el2 : 0.0;
						proj = proj < 0.0 ? 0.0 : (proj > 1.0 ? 1.0 : proj);
						const Real px = xj + ex * proj;
						const Real py = yj + ey * proj;
						const Real d2 = (wx - px)*(wx - px) + (wy - py)*(wy - py);
						if (d2 < best_d2) {
							best_d2 = d2;
							const Real vf = vertices[j].feather * (1.0 - proj) + vertices[i].feather * proj;
							best_outer = vf > 1e-6 ? vf : f_out_base;
						}
					}
					const Real dist = std::sqrt(best_d2);
					// Signed distance: negative inside, positive outside
					const Real sdist = inside ? -dist : dist;
					const Real inner_edge = -f_in;
					const Real outer_edge = best_outer;
					const Real span = outer_edge - inner_edge;
					if (sdist <= inner_edge) {
						cov = 1.0f;
					} else if (sdist >= outer_edge) {
						cov = 0.0f;
					} else if (span > 1e-6) {
						const float t = static_cast<float>((sdist - inner_edge) / span);
						// Smooth inner->outer gradient
						cov = 1.0f - (t * t * (3.0f - 2.0f * t));
					} else {
						cov = inside ? 1.0f : 0.0f;
					}
				}
				if (inverted)
					cov = 1.0f - cov;
				*d = Color(color.get_r(), color.get_g(), color.get_b(), clamp01(cov * color.get_a() * op));
			}
		}
		return true;
	}
};

SYNFIG_EXPORT rendering::Task::Token TaskNodeAnimatedMatteSW::token(
	DescReal<TaskNodeAnimatedMatteSW, TaskNodeAnimatedMatte>("LullabyNodeAnimatedMatteSW") );

// =========================================================================
// 17. TaskNodeLightShading (2D Volume Light Shading)
// =========================================================================
Rect TaskNodeLightShading::calc_bounds() const
{
	return sub_task(0) ? sub_task(0)->get_bounds() : Rect::zero();
}

void TaskNodeLightShading::set_coords_sub_tasks()
{
	if (!is_valid_coords()) {
		trunc_to_zero();
		return;
	}
	const Real pad = std::max(Real(0.02), std::fabs(radius));
	assign_child_coords(this, sub_task(0), pad, pad);
}

SYNFIG_EXPORT rendering::Task::Token TaskNodeLightShading::token(
	DescAbstract<TaskNodeLightShading>("LullabyNodeLightShading") );

class TaskNodeLightShadingSW : public TaskNodeLightShading, public rendering::TaskSW
{
public:
	typedef etl::handle<TaskNodeLightShadingSW> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	bool run(RunParams&) const override
	{
		if (!target_rect.valid() || !sub_task(0)) return true;
		LockWrite ldst(this);
		if (!ldst) return false;
		LockRead lsrc(sub_task(0));
		if (!lsrc) return false;

		Surface& dst = ldst->get_surface();
		const Surface& src = lsrc->get_surface();
		const Vector upp = get_units_per_pixel();
		const Real step = std::max(std::min(std::fabs(upp[0]), std::fabs(upp[1])) * 2.0, radius * 0.5);
		const float intens = clampf(static_cast<float>(intensity), 0.0f, 3.0f);
		const float op = clamp01(static_cast<float>(opacity));
		const float lz = static_cast<float>(std::max(Real(0.05), elevation));

		for (int y = target_rect.miny; y < target_rect.maxy; ++y) {
			const Real wy = source_rect.miny + (y - target_rect.miny + 0.5) * upp[1];
			Color* d = &dst[y][target_rect.minx];
			for (int x = target_rect.minx; x < target_rect.maxx; ++x, ++d) {
				const Real wx = source_rect.minx + (x - target_rect.minx + 0.5) * upp[0];
				const Color c = sample_task_at_world(sub_task(0), src, wx, wy, false);
				if (c.get_a() <= 1e-4f) {
					*d = Color::alpha();
					continue;
				}
				// Heightfield gradient from alpha neighborhood (2D bevel volume normal)
				const float ax_p = sample_task_at_world(sub_task(0), src, wx + step, wy, false).get_a();
				const float ax_m = sample_task_at_world(sub_task(0), src, wx - step, wy, false).get_a();
				const float ay_p = sample_task_at_world(sub_task(0), src, wx, wy + step, false).get_a();
				const float ay_m = sample_task_at_world(sub_task(0), src, wx, wy - step, false).get_a();

				float nx = (ax_m - ax_p) * 2.0f;
				float ny = (ay_m - ay_p) * 2.0f;
				float nz = 1.0f;
				const float nlen = std::sqrt(nx*nx + ny*ny + nz*nz);
				nx /= nlen; ny /= nlen; nz /= nlen;

				float lx = static_cast<float>(light_pos[0] - wx);
				float ly = static_cast<float>(light_pos[1] - wy);
				const float llen = std::sqrt(lx*lx + ly*ly + lz*lz);
				if (llen > 1e-6f) { lx /= llen; ly /= llen; }
				const float lz_n = llen > 1e-6f ? (lz / llen) : 1.0f;

				const float ndotl = std::max(0.0f, nx*lx + ny*ly + nz*lz_n);
				const float lit = clampf(0.35f + ndotl * intens, 0.0f, 2.0f);
				const Color shaded(
					clamp01(c.get_r() * lerpf(1.0f, light_color.get_r() * lit, 0.85f)),
					clamp01(c.get_g() * lerpf(1.0f, light_color.get_g() * lit, 0.85f)),
					clamp01(c.get_b() * lerpf(1.0f, light_color.get_b() * lit, 0.85f)),
					c.get_a()
				);
				*d = Color(
					lerpf(c.get_r(), shaded.get_r(), op),
					lerpf(c.get_g(), shaded.get_g(), op),
					lerpf(c.get_b(), shaded.get_b(), op),
					c.get_a()
				);
			}
		}
		return true;
	}
};

SYNFIG_EXPORT rendering::Task::Token TaskNodeLightShadingSW::token(
	DescReal<TaskNodeLightShadingSW, TaskNodeLightShading>("LullabyNodeLightShadingSW") );

// =========================================================================
// 18. TaskNodeDrawingAA (Antialiasing Quality & Exponent)
// =========================================================================
SYNFIG_EXPORT rendering::Task::Token TaskNodeDrawingAA::token(
	DescAbstract<TaskNodeDrawingAA>("LullabyNodeDrawingAA") );

class TaskNodeDrawingAASW : public TaskNodeDrawingAA, public rendering::TaskSW
{
public:
	typedef etl::handle<TaskNodeDrawingAASW> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	bool run(RunParams&) const override
	{
		RectInt r = target_rect;
		if (!r.valid() || !sub_task()) return true;
		const VectorInt offset = get_offset();
		RectInt ra = sub_task()->target_rect + r.get_min() + offset;
		rect_set_intersect(ra, ra, r);
		if (!ra.valid()) return true;

		LockWrite ldst(this);
		if (!ldst) return false;
		LockRead lsrc(sub_task());
		if (!lsrc) return false;
		const Surface& src = lsrc->get_surface();
		Surface& dst = ldst->get_surface();
		const float exp_val = clampf(aa_exponent, 0.05f, 10.0f);

		for (int y = ra.miny; y < ra.maxy; ++y) {
			const Color* s = &src[y - r.miny + offset[1]][ra.minx - r.minx + offset[0]];
			Color* d = &dst[y][ra.minx];
			for (int x = ra.minx; x < ra.maxx; ++x, ++s, ++d) {
				float a = clamp01(s->get_a());
				if (aa_quality == 0) {
					// Low = binary/aliased crisp edge
					a = (a >= 0.5f) ? 1.0f : 0.0f;
				} else if (std::fabs(exp_val - 1.0f) > 1e-4f && a > 0.0f && a < 1.0f) {
					a = std::pow(a, exp_val);
				}
				*d = Color(s->get_r(), s->get_g(), s->get_b(), a);
			}
		}
		return true;
	}
};

SYNFIG_EXPORT rendering::Task::Token TaskNodeDrawingAASW::token(
	DescReal<TaskNodeDrawingAASW, TaskNodeDrawingAA>("LullabyNodeDrawingAASW") );

// =========================================================================
// 19. TaskNodeMatteTint (Tone / Highlight › Use Matte Colour)
// =========================================================================
Rect TaskNodeMatteTint::calc_bounds() const
{
	return sub_task(0) ? sub_task(0)->get_bounds() : Rect::zero();
}

void TaskNodeMatteTint::set_coords_sub_tasks()
{
	if (!is_valid_coords()) {
		trunc_to_zero();
		return;
	}
	assign_child_coords(this, sub_task(0), 0.0, 0.0);
	assign_child_coords(this, sub_task(1), 0.0, 0.0);
}

SYNFIG_EXPORT rendering::Task::Token TaskNodeMatteTint::token(
	DescAbstract<TaskNodeMatteTint>("LullabyNodeMatteTint") );

class TaskNodeMatteTintSW : public TaskNodeMatteTint, public rendering::TaskSW
{
public:
	typedef etl::handle<TaskNodeMatteTintSW> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	bool run(RunParams&) const override
	{
		if (!target_rect.valid() || !sub_task(0)) return true;
		LockWrite ldst(this);
		if (!ldst) return false;
		LockRead lsil(sub_task(0));
		if (!lsil) return false;
		LockRead lmat(sub_task(1));
		Surface& dst = ldst->get_surface();
		const Surface& sil = lsil->get_surface();
		const Vector upp = get_units_per_pixel();

		for (int y = target_rect.miny; y < target_rect.maxy; ++y) {
			const Real wy = source_rect.miny + (y - target_rect.miny + 0.5) * upp[1];
			Color* d = &dst[y][target_rect.minx];
			for (int x = target_rect.minx; x < target_rect.maxx; ++x, ++d) {
				const Real wx = source_rect.minx + (x - target_rect.minx + 0.5) * upp[0];
				const Color s = sample_task_at_world(sub_task(0), sil, wx, wy, false);
				if (s.get_a() <= 1e-5f) {
					*d = Color::alpha();
					continue;
				}
				const Color m = (sub_task(1) && lmat) ? sample_task_at_world(sub_task(1), lmat->get_surface(), wx, wy, false) : Color::alpha();
				const float ma = inverted ? (1.0f - clamp01(m.get_a())) : clamp01(m.get_a());
				const float out_a = s.get_a() * ma;
				if (out_a <= 1e-5f) {
					*d = Color::alpha();
				} else if (!inverted && m.get_a() > 1e-4f) {
					*d = Color(m.get_r(), m.get_g(), m.get_b(), out_a);
				} else {
					*d = Color(s.get_r(), s.get_g(), s.get_b(), out_a);
				}
			}
		}
		return true;
	}
};

SYNFIG_EXPORT rendering::Task::Token TaskNodeMatteTintSW::token(
	DescReal<TaskNodeMatteTintSW, TaskNodeMatteTint>("LullabyNodeMatteTintSW") );

// =========================================================================
// 20. TaskNodeQuadmap (4-corner projective homography warp, T6.7)
// =========================================================================
namespace {

static bool solve_homography_8x8(
	const Point src[4], const Point dst[4], double h[9] )
{
	// Solve H mapping src[i] -> dst[i] with h[8] = 1 via Gaussian elimination with partial pivoting.
	double a[8][9];
	for (int i = 0; i < 4; ++i) {
		const double x = src[i][0], y = src[i][1];
		const double u = dst[i][0], v = dst[i][1];
		const int r0 = i * 2;
		const int r1 = r0 + 1;
		a[r0][0] = x; a[r0][1] = y; a[r0][2] = 1.0;
		a[r0][3] = 0.0; a[r0][4] = 0.0; a[r0][5] = 0.0;
		a[r0][6] = -u * x; a[r0][7] = -u * y; a[r0][8] = u;

		a[r1][0] = 0.0; a[r1][1] = 0.0; a[r1][2] = 0.0;
		a[r1][3] = x; a[r1][4] = y; a[r1][5] = 1.0;
		a[r1][6] = -v * x; a[r1][7] = -v * y; a[r1][8] = v;
	}

	for (int col = 0; col < 8; ++col) {
		int piv = col;
		double best = std::fabs(a[col][col]);
		for (int row = col + 1; row < 8; ++row) {
			if (std::fabs(a[row][col]) > best) {
				best = std::fabs(a[row][col]);
				piv = row;
			}
		}
		if (best < 1e-12)
			return false;
		if (piv != col) {
			for (int k = col; k < 9; ++k)
				std::swap(a[col][k], a[piv][k]);
		}
		const double diag = a[col][col];
		for (int k = col; k < 9; ++k)
			a[col][k] /= diag;
		for (int row = 0; row < 8; ++row) {
			if (row == col) continue;
			const double f = a[row][col];
			for (int k = col; k < 9; ++k)
				a[row][k] -= f * a[col][k];
		}
	}
	for (int i = 0; i < 8; ++i)
		h[i] = a[i][8];
	h[8] = 1.0;
	return true;
}

static void resolve_quadmap_src(const TaskNodeQuadmap& q, Point out_src[4])
{
	if (q.use_src_bounds && q.sub_task(0)) {
		const Rect b = q.sub_task(0)->get_bounds();
		if (b.is_valid() && !b.is_nan_or_inf() && b.get_width() > 1e-5 && b.get_height() > 1e-5) {
			out_src[0] = Point(b.minx, b.maxy); // TL
			out_src[1] = Point(b.maxx, b.maxy); // TR
			out_src[2] = Point(b.minx, b.miny); // BL
			out_src[3] = Point(b.maxx, b.miny); // BR
			return;
		}
	}
	out_src[0] = q.src_tl;
	out_src[1] = q.src_tr;
	out_src[2] = q.src_bl;
	out_src[3] = q.src_br;
}

} // anonymous namespace

Rect TaskNodeQuadmap::calc_bounds() const
{
	if (!sub_task(0))
		return Rect::zero();
	Real minx = std::min(std::min(dst_tl[0], dst_tr[0]), std::min(dst_bl[0], dst_br[0]));
	Real maxx = std::max(std::max(dst_tl[0], dst_tr[0]), std::max(dst_bl[0], dst_br[0]));
	Real miny = std::min(std::min(dst_tl[1], dst_tr[1]), std::min(dst_bl[1], dst_br[1]));
	Real maxy = std::max(std::max(dst_tl[1], dst_tr[1]), std::max(dst_bl[1], dst_br[1]));
	return Rect(minx, miny, maxx, maxy);
}

void TaskNodeQuadmap::set_coords_sub_tasks()
{
	if (!is_valid_coords() || !sub_task(0) || sub_task(0)->target_surface)
		return;
	Point sp[4];
	resolve_quadmap_src(*this, sp);
	Real minx = std::min(std::min(sp[0][0], sp[1][0]), std::min(sp[2][0], sp[3][0]));
	Real maxx = std::max(std::max(sp[0][0], sp[1][0]), std::max(sp[2][0], sp[3][0]));
	Real miny = std::min(std::min(sp[0][1], sp[1][1]), std::min(sp[2][1], sp[3][1]));
	Real maxy = std::max(std::max(sp[0][1], sp[1][1]), std::max(sp[2][1], sp[3][1]));
	Rect sr(minx, miny, maxx, maxy);
	const Vector upp = get_units_per_pixel();
	if (std::fabs(upp[0]) <= 1e-12 || std::fabs(upp[1]) <= 1e-12) {
		sub_task(0)->trunc_to_zero();
		return;
	}
	const int w = std::max(2, std::min(4096, static_cast<int>(std::ceil(std::fabs((sr.maxx - sr.minx) / upp[0])))));
	const int h = std::max(2, std::min(4096, static_cast<int>(std::ceil(std::fabs((sr.maxy - sr.miny) / upp[1])))));
	sub_task(0)->set_coords(sr, VectorInt(w, h));
}

SYNFIG_EXPORT rendering::Task::Token TaskNodeQuadmap::token(
	DescAbstract<TaskNodeQuadmap>("LullabyNodeQuadmap") );

class TaskNodeQuadmapSW : public TaskNodeQuadmap, public rendering::TaskSW
{
public:
	typedef etl::handle<TaskNodeQuadmapSW> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	bool run(RunParams&) const override
	{
		if (!target_rect.valid() || !sub_task(0)) return true;
		LockWrite ldst(this);
		if (!ldst) return false;
		LockRead lsrc(sub_task(0));
		if (!lsrc) return false;

		Point sp[4];
		resolve_quadmap_src(*this, sp);
		const Point dp[4] = { dst_tl, dst_tr, dst_bl, dst_br };

		// Compute inverse homography: maps destination world point (wx, wy) -> source world point (sx, sy)
		double hinv[9];
		if (!solve_homography_8x8(dp, sp, hinv))
			return true;

		Surface& dst = ldst->get_surface();
		const Surface& src = lsrc->get_surface();
		const Vector upp = get_units_per_pixel();

		for (int y = target_rect.miny; y < target_rect.maxy; ++y) {
			const Real wy = source_rect.miny + (y - target_rect.miny + 0.5) * upp[1];
			Color* d = &dst[y][target_rect.minx];
			for (int x = target_rect.minx; x < target_rect.maxx; ++x, ++d) {
				const Real wx = source_rect.minx + (x - target_rect.minx + 0.5) * upp[0];
				const double denom = hinv[6] * wx + hinv[7] * wy + hinv[8];
				if (std::fabs(denom) < 1e-9) {
					*d = Color::alpha();
					continue;
				}
				const Real sx = (hinv[0] * wx + hinv[1] * wy + hinv[2]) / denom;
				const Real sy = (hinv[3] * wx + hinv[4] * wy + hinv[5]) / denom;
				*d = sample_task_at_world(sub_task(0), src, sx, sy, false);
			}
		}
		return true;
	}
};

SYNFIG_EXPORT rendering::Task::Token TaskNodeQuadmapSW::token(
	DescReal<TaskNodeQuadmapSW, TaskNodeQuadmap>("LullabyNodeQuadmapSW") );

} // namespace synfig
