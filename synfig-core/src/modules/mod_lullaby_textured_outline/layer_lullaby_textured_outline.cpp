/* === L U L L A B Y ======================================================= */
/*!	\file mod_lullaby_textured_outline/layer_lullaby_textured_outline.cpp
**	\brief Deterministic textured vector outline layer (lullaby_textured_outline).
**
**	Stamps a procedural or custom brush tip deterministically along a BLine
**	using arc-length spacing, BLinePoint width modulation, tangent alignment,
**	and fixed-seed per-stamp jitter (strictly independent of frame time so
**	static strokes never flicker across frames).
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

#include "layer_lullaby_textured_outline.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include <synfig/bezier.h>
#include <synfig/canvas.h>
#include <synfig/canvasfilenaming.h>
#include <synfig/context.h>
#include <synfig/filesystemnative.h>
#include <synfig/general.h>
#include <synfig/importer.h>
#include <synfig/localization.h>
#include <synfig/paramdesc.h>
#include <synfig/rendering/software/task/tasksw.h>
#include <synfig/rendering/task.h>

#endif

using namespace synfig;

SYNFIG_LAYER_INIT(Layer_LullabyTexturedOutline);
SYNFIG_LAYER_SET_NAME(Layer_LullabyTexturedOutline, "lullaby_textured_outline");
SYNFIG_LAYER_SET_LOCAL_NAME(Layer_LullabyTexturedOutline, N_("Textured Outline (Lullaby)"));
SYNFIG_LAYER_SET_CATEGORY(Layer_LullabyTexturedOutline, N_("Geometry"));
SYNFIG_LAYER_SET_VERSION(Layer_LullabyTexturedOutline, "0.1");

namespace {

static const int kTipSize = 64;
static const int kSamplesPerSegment = 48;
static const int kMaxStamps = 8000;

static uint64_t splitmix64(uint64_t x)
{
	x += UINT64_C(0x9e3779b97f4a7c15);
	x = (x ^ (x >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
	x = (x ^ (x >> 27)) * UINT64_C(0x94d049bb133111eb);
	return x ^ (x >> 31);
}

static double hash_unit(uint64_t seed, int64_t index, uint64_t channel)
{
	uint64_t key = splitmix64(seed ^ UINT64_C(0x517cc1b727220a95));
	key = splitmix64(key ^ static_cast<uint64_t>(index));
	key = splitmix64(key ^ (channel * UINT64_C(0x9e3779b97f4a7c15)));
	return static_cast<double>(key >> 11) * (1.0 / 9007199254740992.0);
}

static float hash_2d(uint64_t seed, int ix, int iy)
{
	uint64_t h = splitmix64(seed ^ (static_cast<uint64_t>(ix) * UINT64_C(0x9e3779b185ebca87)));
	h = splitmix64(h ^ (static_cast<uint64_t>(iy) * UINT64_C(0xc2b2ae3d27d4eb4f)));
	return static_cast<float>((h >> 40) & 0xFFFFFFu) * (1.0f / 16777216.0f);
}

static float value_noise_2d(uint64_t seed, float x, float y)
{
	const int ix = static_cast<int>(std::floor(x));
	const int iy = static_cast<int>(std::floor(y));
	const float fx = x - ix;
	const float fy = y - iy;
	const float sx = fx * fx * (3.0f - 2.0f * fx);
	const float sy = fy * fy * (3.0f - 2.0f * fy);

	const float v00 = hash_2d(seed, ix, iy);
	const float v10 = hash_2d(seed, ix + 1, iy);
	const float v01 = hash_2d(seed, ix, iy + 1);
	const float v11 = hash_2d(seed, ix + 1, iy + 1);

	const float vx0 = v00 + (v10 - v00) * sx;
	const float vx1 = v01 + (v11 - v01) * sx;
	return vx0 + (vx1 - vx0) * sy;
}

static float fbm_2d(uint64_t seed, float x, float y)
{
	float sum = 0.0f;
	float amp = 0.55f;
	float freq = 1.0f;
	for (int oct = 0; oct < 3; ++oct) {
		sum += amp * value_noise_2d(seed + static_cast<uint64_t>(oct) * 97u, x * freq, y * freq);
		freq *= 2.07f;
		amp *= 0.48f;
	}
	return std::max(0.0f, std::min(1.0f, sum));
}

static Vector safe_unit(const Vector& v, const Vector& fallback)
{
	const Real len = v.mag();
	if (len > 1e-8)
		return v / len;
	return fallback;
}

static std::vector<BLinePoint> make_default_bline()
{
	std::vector<BLinePoint> pts(2);
	pts[0].set_vertex(Point(-1.5, 0.0));
	pts[0].set_tangent(Vector(1.0, 0.4));
	pts[0].set_width(1.0f);
	pts[1].set_vertex(Point(1.5, 0.0));
	pts[1].set_tangent(Vector(1.0, -0.4));
	pts[1].set_width(1.0f);
	return pts;
}

static std::shared_ptr<LullabyBrushTipMask> build_procedural_tip(
	int preset,
	Real hardness_in,
	Real grain_in,
	int seed_in )
{
	std::shared_ptr<LullabyBrushTipMask> mask = std::make_shared<LullabyBrushTipMask>();
	mask->size = kTipSize;
	mask->alpha.assign(static_cast<size_t>(kTipSize * kTipSize), 0.0f);

	const float hardness = static_cast<float>(std::max(0.05, std::min(1.0, hardness_in)));
	const float grain = static_cast<float>(std::max(0.0, std::min(1.0, grain_in)));
	const uint64_t seed = static_cast<uint64_t>(static_cast<int64_t>(seed_in));

	for (int y = 0; y < kTipSize; ++y) {
		const float ny = (static_cast<float>(y) + 0.5f) / static_cast<float>(kTipSize) * 2.0f - 1.0f;
		for (int x = 0; x < kTipSize; ++x) {
			const float nx = (static_cast<float>(x) + 0.5f) / static_cast<float>(kTipSize) * 2.0f - 1.0f;
			float a = 0.0f;

			if (preset == Layer_LullabyTexturedOutline::BRUSH_SOFT_ROUND) {
				const float r = std::sqrt(nx * nx + ny * ny);
				if (r < 1.0f) {
					const float inner = hardness * 0.92f;
					if (r <= inner)
						a = 1.0f;
					else {
						const float t = (1.0f - r) / std::max(0.02f, 1.0f - inner);
						a = t * t * (3.0f - 2.0f * t);
					}
					const float n = fbm_2d(seed, (nx + 1.0f) * 6.0f, (ny + 1.0f) * 6.0f);
					a *= (1.0f - grain * 0.25f) + grain * 0.25f * n;
				}
			} else if (preset == Layer_LullabyTexturedOutline::BRUSH_DRY_BRUSH) {
				// Elongated bristle streaks aligned along local X (tangent)
				const float rx = nx * 0.92f;
				const float ry = ny * 1.15f;
				const float r = std::sqrt(rx * rx + ry * ry);
				if (r < 1.0f) {
					const float env = std::pow(std::max(0.0f, 1.0f - r * r), 1.0f - 0.6f * hardness);
					const float bristle = value_noise_2d(seed + 17u, (nx + 1.0f) * 2.5f, (ny + 1.0f) * 16.0f);
					const float micro = hash_2d(seed + 53u, x / 2, y);
					const float threshold = 0.22f + grain * 0.42f;
					const float streak = std::max(0.0f, std::min(1.0f, (bristle * 0.78f + micro * 0.22f - threshold) / std::max(0.08f, 1.0f - threshold)));
					a = env * ((1.0f - grain) + grain * streak);
				}
			} else if (preset == Layer_LullabyTexturedOutline::BRUSH_CHALK) {
				// Porous broad chalk nib with grainy dusty edges
				const float rx = nx * 0.88f;
				const float ry = ny * 1.08f;
				const float r = std::sqrt(rx * rx + ry * ry);
				const float edge_noise = fbm_2d(seed + 31u, (nx + 1.0f) * 5.0f, (ny + 1.0f) * 5.0f);
				const float re = r + (edge_noise - 0.5f) * (0.28f * (0.3f + grain));
				if (re < 1.0f) {
					const float env = std::max(0.0f, std::min(1.0f, (1.0f - re) / std::max(0.08f, 1.0f - hardness * 0.7f)));
					const float pores = fbm_2d(seed + 71u, (nx + 1.0f) * 11.0f, (ny + 1.0f) * 11.0f);
					const float grit = hash_2d(seed + 97u, x, y);
					const float tooth = std::max(0.0f, std::min(1.0f, (pores * 0.65f + grit * 0.35f) * 1.35f - 0.15f));
					a = env * ((1.0f - grain * 0.85f) + grain * 0.85f * tooth);
				}
			} else if (preset == Layer_LullabyTexturedOutline::BRUSH_CHARCOAL) {
				// Heavy rough charcoal chunk with high-contrast tooth
				const float r = std::sqrt(nx * nx + ny * ny);
				const float coarse = fbm_2d(seed + 113u, (nx + 1.0f) * 4.5f, (ny + 1.0f) * 4.5f);
				const float re = r + (coarse - 0.5f) * 0.35f;
				if (re < 1.0f) {
					const float env = std::pow(std::max(0.0f, 1.0f - re), 1.35f - 0.75f * hardness);
					const float fine = fbm_2d(seed + 131u, (nx + 1.0f) * 14.0f, (ny + 1.0f) * 14.0f);
					const float speck = hash_2d(seed + 149u, x, y);
					const float raw = fine * 0.6f + speck * 0.4f;
					const float tooth = (raw > (0.25f + 0.3f * grain)) ? std::min(1.0f, (raw - 0.2f) * 1.6f) : (raw * 0.25f);
					a = env * ((1.0f - grain * 0.9f) + grain * 0.9f * tooth);
				}
			} else {
				// Default: BRUSH_PENCIL — fine graphite tooth with crisp elliptical nib
				const float rx = nx * 1.05f;
				const float ry = ny * 0.95f;
				const float r = std::sqrt(rx * rx + ry * ry);
				const float n_edge = value_noise_2d(seed + 7u, (nx + 1.0f) * 8.0f, (ny + 1.0f) * 8.0f);
				const float re = r + (n_edge - 0.5f) * (0.16f * (0.3f + grain));
				if (re < 1.0f) {
					const float inner = hardness * 0.78f;
					const float env = (re <= inner)
						? 1.0f
						: std::max(0.0f, std::min(1.0f, (1.0f - re) / std::max(0.05f, 1.0f - inner)));
					const float fine = fbm_2d(seed + 19u, (nx + 1.0f) * 13.0f, (ny + 1.0f) * 13.0f);
					const float grit = hash_2d(seed + 41u, x, y);
					const float tooth = std::max(0.0f, std::min(1.0f, fine * 0.7f + grit * 0.3f));
					a = env * ((1.0f - grain * 0.75f) + grain * 0.75f * tooth);
				}
			}

			mask->alpha[static_cast<size_t>(y * kTipSize + x)] = std::max(0.0f, std::min(1.0f, a));
		}
	}

	return mask;
}

static inline float sample_tip_bilinear(const LullabyBrushTipMask& mask, Real u, Real v)
{
	// u, v in [0, 1]
	const int s = mask.size;
	const Real fx_full = u * s - 0.5;
	const Real fy_full = v * s - 0.5;
	const int x0 = static_cast<int>(std::floor(fx_full));
	const int y0 = static_cast<int>(std::floor(fy_full));
	const float fx = static_cast<float>(fx_full - x0);
	const float fy = static_cast<float>(fy_full - y0);

	float acc = 0.0f;
	for (int dy = 0; dy <= 1; ++dy) {
		const int iy = y0 + dy;
		if (iy < 0 || iy >= s)
			continue;
		const float wy = (dy == 0) ? (1.0f - fy) : fy;
		const size_t row = static_cast<size_t>(iy) * static_cast<size_t>(s);
		for (int dx = 0; dx <= 1; ++dx) {
			const int ix = x0 + dx;
			if (ix < 0 || ix >= s)
				continue;
			const float wxy = wy * ((dx == 0) ? (1.0f - fx) : fx);
			acc += mask.alpha[row + static_cast<size_t>(ix)] * wxy;
		}
	}
	return acc;
}

static inline void blend_color_over(Color& dst, const Color& stroke_color, float coverage)
{
	const float sa = stroke_color.get_a() * coverage;
	if (sa <= 1e-5f)
		return;
	const float da = dst.get_a();
	const float da_rem = da * (1.0f - sa);
	const float out_a = sa + da_rem;
	if (out_a <= 1e-6f)
		return;
	const float inv_a = 1.0f / out_a;
	dst.set_r((stroke_color.get_r() * sa + dst.get_r() * da_rem) * inv_a);
	dst.set_g((stroke_color.get_g() * sa + dst.get_g() * da_rem) * inv_a);
	dst.set_b((stroke_color.get_b() * sa + dst.get_b() * da_rem) * inv_a);
	dst.set_a(out_a);
}

struct ArcSample {
	Real s;
	Point pos;
	Vector tangent;
	Real width;
};

class TaskLullabyTexturedOutline : public rendering::Task
{
public:
	typedef etl::handle<TaskLullabyTexturedOutline> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	Color stroke_color;
	std::vector<LullabyBrushStamp> stamps;
	std::shared_ptr<LullabyBrushTipMask> tip_mask;
	Rect bounds;

	TaskLullabyTexturedOutline():
		stroke_color(Color::black()),
		bounds(Rect::zero())
	{ }

	Rect calc_bounds() const override
	{
		return bounds;
	}
};

SYNFIG_EXPORT rendering::Task::Token TaskLullabyTexturedOutline::token(
	DescAbstract<TaskLullabyTexturedOutline>("LullabyTexturedOutline") );

class TaskLullabyTexturedOutlineSW : public TaskLullabyTexturedOutline, public rendering::TaskSW
{
public:
	typedef etl::handle<TaskLullabyTexturedOutlineSW> Handle;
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

		for (int y = tminy; y < tmaxy; ++y)
			for (int x = tminx; x < tmaxx; ++x)
				dst[y][x] = Color::alpha();

		if (stamps.empty() || !tip_mask || tip_mask->size <= 0)
			return true;

		const Vector ppu = get_pixels_per_unit();
		const Vector upp = get_units_per_pixel();
		if (std::fabs(ppu[0]) < 1e-9 || std::fabs(ppu[1]) < 1e-9)
			return true;

		const LullabyBrushTipMask& mask = *tip_mask;

		for (size_t i = 0; i < stamps.size(); ++i) {
			const LullabyBrushStamp& st = stamps[i];
			if (st.alpha <= 1e-4f || st.radius <= 1e-6)
				continue;

			const Real r = st.radius;
			const Real tx0 = target_rect.minx + (st.pos[0] - r - source_rect.minx) * ppu[0];
			const Real tx1 = target_rect.minx + (st.pos[0] + r - source_rect.minx) * ppu[0];
			const Real ty0 = target_rect.miny + (st.pos[1] - r - source_rect.miny) * ppu[1];
			const Real ty1 = target_rect.miny + (st.pos[1] + r - source_rect.miny) * ppu[1];

			const int ix0 = std::max(tminx, static_cast<int>(std::floor(std::min(tx0, tx1))));
			const int ix1 = std::min(tmaxx, static_cast<int>(std::ceil(std::max(tx0, tx1))) + 1);
			const int iy0 = std::max(tminy, static_cast<int>(std::floor(std::min(ty0, ty1))));
			const int iy1 = std::min(tmaxy, static_cast<int>(std::ceil(std::max(ty0, ty1))) + 1);
			if (ix0 >= ix1 || iy0 >= iy1)
				continue;

			const Real inv_diam = 0.5 / r;
			for (int iy = iy0; iy < iy1; ++iy) {
				const Real wy = source_rect.miny + (iy + 0.5 - target_rect.miny) * upp[1];
				const Real dy = wy - st.pos[1];
				for (int ix = ix0; ix < ix1; ++ix) {
					const Real wx = source_rect.minx + (ix + 0.5 - target_rect.minx) * upp[0];
					const Real dx = wx - st.pos[0];

					const Real lx =  dx * st.cos_a + dy * st.sin_a;
					const Real ly = -dx * st.sin_a + dy * st.cos_a;
					const Real u = lx * inv_diam + 0.5;
					const Real v = ly * inv_diam + 0.5;
					if (u < 0.0 || u > 1.0 || v < 0.0 || v > 1.0)
						continue;

					const float tip_a = sample_tip_bilinear(mask, u, v);
					if (tip_a > 1e-4f)
						blend_color_over(dst[iy][ix], stroke_color, tip_a * st.alpha);
				}
			}
		}

		return true;
	}
};

SYNFIG_EXPORT rendering::Task::Token TaskLullabyTexturedOutlineSW::token(
	DescReal<TaskLullabyTexturedOutlineSW, TaskLullabyTexturedOutline>("LullabyTexturedOutlineSW") );

} // anonymous namespace

Layer_LullabyTexturedOutline::Layer_LullabyTexturedOutline():
	Layer_Composite(1.0, Color::BLEND_COMPOSITE),
	param_color(ValueBase(Color::black())),
	param_origin(ValueBase(Point(0.0, 0.0))),
	param_width(ValueBase(Real(0.16))),
	param_brush_preset(ValueBase(int(BRUSH_PENCIL))),
	param_tip_filename(ValueBase(String())),
	param_spacing(ValueBase(Real(0.18))),
	param_scatter(ValueBase(Real(0.06))),
	param_size_jitter(ValueBase(Real(0.08))),
	param_angle_jitter(ValueBase(Angle::deg(15.0))),
	param_opacity_jitter(ValueBase(Real(0.12))),
	param_grain(ValueBase(Real(0.55))),
	param_hardness(ValueBase(Real(0.65))),
	param_follow_tangent(ValueBase(true)),
	param_seed(ValueBase(int(101))),
	cached_tip_preset_(-1),
	cached_tip_hardness_(-1.0),
	cached_tip_grain_(-1.0),
	cached_tip_seed_(-1)
{
	param_bline.set_list_of(make_default_bline());

	SET_INTERPOLATION_DEFAULTS();
	SET_STATIC_DEFAULTS();
}

Layer_LullabyTexturedOutline::~Layer_LullabyTexturedOutline()
{
}

String
Layer_LullabyTexturedOutline::get_local_name() const
{
	return _("Textured Outline (Lullaby)");
}

std::shared_ptr<LullabyBrushTipMask>
Layer_LullabyTexturedOutline::get_or_build_tip_mask() const
{
	const int preset = param_brush_preset.get(int());
	const Real hardness = param_hardness.get(Real());
	const Real grain = param_grain.get(Real());
	const int seed = param_seed.get(int());
	const String filename = param_tip_filename.get(String());

	if (cached_tip_
	 && cached_tip_preset_ == preset
	 && cached_tip_hardness_ == hardness
	 && cached_tip_grain_ == grain
	 && cached_tip_seed_ == seed
	 && cached_tip_filename_ == filename)
	{
		return cached_tip_;
	}

	std::shared_ptr<LullabyBrushTipMask> mask;
	if (preset == BRUSH_CUSTOM_TIP && !filename.empty()) {
		FileSystem::Identifier id;
		if (get_canvas()) {
			String full = CanvasFileNaming::make_full_filename(get_canvas()->get_file_name(), filename);
			id = FileSystem::Identifier(get_canvas()->get_file_system(), full);
		} else {
			id = FileSystem::Identifier(FileSystemNative::instance(), filename);
		}
		Importer::Handle imp = Importer::open(id);
		if (imp) {
			Surface img;
			if (imp->get_frame(img, RendDesc(), Time(0.0)) && img.get_w() > 0 && img.get_h() > 0) {
				mask = std::make_shared<LullabyBrushTipMask>();
				mask->size = kTipSize;
				mask->alpha.assign(static_cast<size_t>(kTipSize * kTipSize), 0.0f);
				const int iw = img.get_w();
				const int ih = img.get_h();
				for (int y = 0; y < kTipSize; ++y) {
					const int sy = std::min(ih - 1, (y * ih) / kTipSize);
					for (int x = 0; x < kTipSize; ++x) {
						const int sx = std::min(iw - 1, (x * iw) / kTipSize);
						const Color& c = img[sy][sx];
						// Use alpha modulated by luminance so both RGBA and grayscale PNG tips work
						const float luma = c.get_y();
						const float val = (c.get_a() < 0.99f) ? c.get_a() : (1.0f - luma);
						mask->alpha[static_cast<size_t>(y * kTipSize + x)] = std::max(0.0f, std::min(1.0f, val));
					}
				}
			}
		}
	}

	if (!mask)
		mask = build_procedural_tip(preset, hardness, grain, seed);

	cached_tip_ = mask;
	cached_tip_preset_ = preset;
	cached_tip_hardness_ = hardness;
	cached_tip_grain_ = grain;
	cached_tip_seed_ = seed;
	cached_tip_filename_ = filename;
	return mask;
}

void
Layer_LullabyTexturedOutline::build_stamps(
	std::vector<LullabyBrushStamp>& out_stamps,
	Rect& out_bounds ) const
{
	out_stamps.clear();
	out_bounds = Rect::zero();

	const std::vector<BLinePoint> bline = param_bline.get_list_of(BLinePoint());
	if (bline.size() < 2)
		return;

	const bool loop = param_bline.get_loop();
	const Vector origin = param_origin.get(Point());
	const Real base_width = std::max(Real(1e-4), std::fabs(param_width.get(Real())));
	const Real spacing = std::max(Real(0.04), std::min(Real(2.0), param_spacing.get(Real())));
	const Real scatter = std::max(Real(0.0), std::min(Real(2.0), param_scatter.get(Real())));
	const Real size_jitter = std::max(Real(0.0), std::min(Real(0.8), param_size_jitter.get(Real())));
	const Real angle_jitter = Angle::rad(param_angle_jitter.get(Angle())).get();
	const Real opacity_jitter = std::max(Real(0.0), std::min(Real(0.9), param_opacity_jitter.get(Real())));
	const bool follow_tangent = param_follow_tangent.get(bool());
	const uint64_t seed = static_cast<uint64_t>(static_cast<int64_t>(param_seed.get(int())));

	// 1. Sample BLine into dense arc-length table (supports both open and looped splines)
	const size_t segs = loop ? bline.size() : (bline.size() - 1);
	std::vector<ArcSample> samples;
	samples.reserve(segs * kSamplesPerSegment + 1);

	Real total_len = 0.0;
	Vector last_tan(1.0, 0.0);

	for (size_t seg = 0; seg < segs; ++seg) {
		const BLinePoint& p0 = bline[seg];
		const BLinePoint& p1 = bline[(seg + 1) % bline.size()];
		hermite<Vector> curve(
			p0.get_vertex() + origin,
			p1.get_vertex() + origin,
			p0.get_tangent2(),
			p1.get_tangent1() );

		const Real w0 = std::max(Real(0.0), static_cast<Real>(p0.get_width()));
		const Real w1 = std::max(Real(0.0), static_cast<Real>(p1.get_width()));
		const int start_k = (seg == 0) ? 0 : 1;

		for (int k = start_k; k <= kSamplesPerSegment; ++k) {
			const float t = static_cast<float>(k) / static_cast<float>(kSamplesPerSegment);
			const Point pos = curve(t);
			Vector tan = curve.derivative(t);
			if (tan.mag_squared() < 1e-10) {
				const float ta = std::max(0.0f, t - 1e-3f);
				const float tb = std::min(1.0f, t + 1e-3f);
				tan = curve(tb) - curve(ta);
			}
			tan = safe_unit(tan, last_tan);
			last_tan = tan;

			if (!samples.empty())
				total_len += (pos - samples.back().pos).mag();

			ArcSample smp;
			smp.s = total_len;
			smp.pos = pos;
			smp.tangent = tan;
			smp.width = w0 + (w1 - w0) * static_cast<Real>(t);
			samples.push_back(smp);
		}
	}

	if (samples.size() < 2 || total_len <= 1e-7)
		return;

	// 2. Walk along arc length placing deterministic stamps (fixed-seed indexed by stamp k)
	const Real min_step = std::max(Real(1e-4), total_len / static_cast<Real>(kMaxStamps));
	Real cur_s = 0.0;
	size_t idx = 0;
	int64_t stamp_idx = 0;
	bool first_bound = true;

	while (cur_s <= total_len + 1e-7 && stamp_idx < kMaxStamps) {
		while (idx + 2 < samples.size() && samples[idx + 1].s < cur_s)
			++idx;

		const ArcSample& a = samples[idx];
		const ArcSample& b = samples[idx + 1];
		const Real ds = b.s - a.s;
		const Real frac = (ds > 1e-10) ? std::max(Real(0.0), std::min(Real(1.0), (cur_s - a.s) / ds)) : Real(0.0);

		const Point pos = a.pos + (b.pos - a.pos) * frac;
		const Vector tan = safe_unit(a.tangent * (1.0 - frac) + b.tangent * frac, a.tangent);
		const Vector norm(-tan[1], tan[0]);
		const Real local_w = base_width * (a.width + (b.width - a.width) * frac);

		if (local_w > 1e-5) {
			const double r_scat = (hash_unit(seed, stamp_idx, 0) - 0.5) * 2.0;
			const double r_size = (hash_unit(seed, stamp_idx, 1) - 0.5) * 2.0;
			const double r_ang  = (hash_unit(seed, stamp_idx, 2) - 0.5) * 2.0;
			const double r_opa  = hash_unit(seed, stamp_idx, 3);

			const Real radius = std::max(Real(1e-4), 0.5 * local_w * (1.0 + size_jitter * r_size));
			const Point center = pos + norm * (r_scat * scatter * local_w);
			const Real base_ang = follow_tangent ? std::atan2(tan[1], tan[0]) : 0.0;
			const Real ang = base_ang + r_ang * angle_jitter;
			const float alpha = static_cast<float>(std::max(0.05, 1.0 - opacity_jitter * r_opa));

			LullabyBrushStamp st;
			st.pos = center;
			st.radius = radius;
			st.cos_a = std::cos(ang);
			st.sin_a = std::sin(ang);
			st.alpha = alpha;
			out_stamps.push_back(st);

			const Rect sr(center[0] - radius, center[1] - radius, center[0] + radius, center[1] + radius);
			if (first_bound) {
				out_bounds = sr;
				first_bound = false;
			} else {
				out_bounds |= sr;
			}
		}

		const Real step = std::max(min_step, std::max(local_w, base_width * 0.15) * spacing);
		cur_s += step;
		++stamp_idx;
	}
}

bool
Layer_LullabyTexturedOutline::set_param(const String& param, const ValueBase& value)
{
	IMPORT_VALUE(param_color);
	IMPORT_VALUE(param_origin);
	IMPORT_VALUE(param_bline);
	IMPORT_VALUE(param_width);
	IMPORT_VALUE(param_brush_preset);
	IMPORT_VALUE(param_tip_filename);
	IMPORT_VALUE(param_spacing);
	IMPORT_VALUE(param_scatter);
	IMPORT_VALUE(param_size_jitter);
	IMPORT_VALUE(param_angle_jitter);
	IMPORT_VALUE(param_opacity_jitter);
	IMPORT_VALUE(param_grain);
	IMPORT_VALUE(param_hardness);
	IMPORT_VALUE(param_follow_tangent);
	IMPORT_VALUE(param_seed);

	return Layer_Composite::set_param(param, value);
}

ValueBase
Layer_LullabyTexturedOutline::get_param(const String& param) const
{
	EXPORT_VALUE(param_color);
	EXPORT_VALUE(param_origin);
	EXPORT_VALUE(param_bline);
	EXPORT_VALUE(param_width);
	EXPORT_VALUE(param_brush_preset);
	EXPORT_VALUE(param_tip_filename);
	EXPORT_VALUE(param_spacing);
	EXPORT_VALUE(param_scatter);
	EXPORT_VALUE(param_size_jitter);
	EXPORT_VALUE(param_angle_jitter);
	EXPORT_VALUE(param_opacity_jitter);
	EXPORT_VALUE(param_grain);
	EXPORT_VALUE(param_hardness);
	EXPORT_VALUE(param_follow_tangent);
	EXPORT_VALUE(param_seed);

	EXPORT_NAME();
	EXPORT_VERSION();

	return Layer_Composite::get_param(param);
}

Layer::Vocab
Layer_LullabyTexturedOutline::get_param_vocab() const
{
	Layer::Vocab ret(Layer_Composite::get_param_vocab());

	ret.push_back(ParamDesc("color")
		.set_local_name(_("Color"))
		.set_description(_("Stroke color"))
	);
	ret.push_back(ParamDesc("origin")
		.set_local_name(_("Origin"))
		.set_description(_("Origin offset of the spline"))
		.set_is_distance()
	);
	ret.push_back(ParamDesc("bline")
		.set_local_name(_("Vertices"))
		.set_origin("origin")
		.set_hint("width")
		.set_description(_("Spline path of the textured outline"))
	);
	ret.push_back(ParamDesc("width")
		.set_local_name(_("Outline Width"))
		.set_description(_("Base stroke width in canvas units"))
		.set_is_distance()
	);
	ret.push_back(ParamDesc("brush_preset")
		.set_local_name(_("Brush Preset"))
		.set_description(_("Built-in textured brush tip style or custom tip image"))
		.set_hint("enum")
		.add_enum_value(BRUSH_PENCIL, "pencil", _("Pencil"))
		.add_enum_value(BRUSH_CHALK, "chalk", _("Chalk"))
		.add_enum_value(BRUSH_DRY_BRUSH, "dry_brush", _("Dry Brush"))
		.add_enum_value(BRUSH_CHARCOAL, "charcoal", _("Charcoal"))
		.add_enum_value(BRUSH_SOFT_ROUND, "soft_round", _("Soft Round"))
		.add_enum_value(BRUSH_CUSTOM_TIP, "custom_tip", _("Custom Tip Image"))
	);
	ret.push_back(ParamDesc("tip_filename")
		.set_local_name(_("Custom Tip Image"))
		.set_description(_("Optional PNG/grayscale brush tip image used when Brush Preset is Custom Tip Image"))
		.set_hint("filename")
	);
	ret.push_back(ParamDesc("spacing")
		.set_local_name(_("Stamp Spacing"))
		.set_description(_("Distance between consecutive brush stamps as a fraction of local width"))
	);
	ret.push_back(ParamDesc("scatter")
		.set_local_name(_("Scatter"))
		.set_description(_("Random perpendicular offset of each stamp as a fraction of width"))
	);
	ret.push_back(ParamDesc("size_jitter")
		.set_local_name(_("Size Jitter"))
		.set_description(_("Random per-stamp size variation (0..0.8)"))
	);
	ret.push_back(ParamDesc("angle_jitter")
		.set_local_name(_("Angle Jitter"))
		.set_description(_("Random per-stamp angular variation"))
	);
	ret.push_back(ParamDesc("opacity_jitter")
		.set_local_name(_("Opacity Jitter"))
		.set_description(_("Random per-stamp opacity variation (0..0.9)"))
	);
	ret.push_back(ParamDesc("grain")
		.set_local_name(_("Texture Grain"))
		.set_description(_("Strength of paper/bristle texture grain (0..1)"))
	);
	ret.push_back(ParamDesc("hardness")
		.set_local_name(_("Tip Hardness"))
		.set_description(_("Edge hardness of the procedural brush tip (0.05..1)"))
	);
	ret.push_back(ParamDesc("follow_tangent")
		.set_local_name(_("Follow Tangent"))
		.set_description(_("Align brush tip rotation along the curve direction"))
	);
	ret.push_back(ParamDesc("seed")
		.set_local_name(_("Texture Seed"))
		.set_description(_("Fixed deterministic seed so stroke texture never flickers across frames"))
	);

	return ret;
}

Rect
Layer_LullabyTexturedOutline::get_bounding_rect() const
{
	std::vector<LullabyBrushStamp> stamps;
	Rect bounds;
	build_stamps(stamps, bounds);
	return bounds;
}

Rect
Layer_LullabyTexturedOutline::get_full_bounding_rect(Context context) const
{
	if (is_disabled())
		return context.get_full_bounding_rect();

	Rect under(context.get_full_bounding_rect());
	if (Color::is_onto(get_blend_method()))
		return under;

	return under | get_bounding_rect();
}

rendering::Task::Handle
Layer_LullabyTexturedOutline::build_composite_task_vfunc(ContextParams /* context_params */) const
{
	TaskLullabyTexturedOutline::Handle task(new TaskLullabyTexturedOutline());
	task->stroke_color = param_color.get(Color());
	task->tip_mask = get_or_build_tip_mask();
	build_stamps(task->stamps, task->bounds);
	return task;
}
