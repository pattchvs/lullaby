/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/brushmanager.cpp
**	\brief Harmony-parity Brush, Pencil, Eraser, Stabilizer, Pressure Feel,
**	       Tip/Texture Library, and Pencil Retouch/Batch Edit engine (T8.6).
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

#include <synfigapp/brushmanager.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <locale>
#include <sstream>

#ifdef _WIN32
#	include <direct.h>
#else
#	include <sys/stat.h>
#endif

#include <brushlib.h>

#include <synfig/angle.h>
#include <synfig/general.h>
#include <synfig/localization.h>
#include <synfig/valuenodes/valuenode_bline.h>

#include <synfigapp/action.h>
#include <synfigapp/action_system.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>
#include <synfigapp/settings.h>

#endif

using namespace synfig;
using namespace synfigapp;

namespace {

static void ensure_dir_exists(const String& dir)
{
	if (dir.empty())
		return;
#ifdef _WIN32
	_mkdir(dir.c_str());
#else
	mkdir(dir.c_str(), 0755);
#endif
}

static String to_lower_ascii(const String& s)
{
	String out(s);
	for (size_t i = 0; i < out.size(); ++i)
		out[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(out[i])));
	return out;
}

static String basename_of(const String& path)
{
	size_t slash = path.find_last_of("/\\");
	if (slash == String::npos)
		return path;
	return path.substr(slash + 1);
}

static String sanitize_filename(const String& s)
{
	String out;
	out.reserve(s.size());
	for (size_t i = 0; i < s.size(); ++i) {
		unsigned char c = static_cast<unsigned char>(s[i]);
		if (std::isalnum(c) || c == '_' || c == '-' || c == '.')
			out.push_back(static_cast<char>(c));
		else if (c == ' ')
			out.push_back('_');
	}
	return out.empty() ? String("preset") : out;
}

static bool copy_binary_file(const String& src, const String& dst)
{
	std::ifstream in(src.c_str(), std::ios::binary);
	if (!in.is_open())
		return false;
	std::ofstream out(dst.c_str(), std::ios::binary | std::ios::trunc);
	if (!out.is_open())
		return false;
	out << in.rdbuf();
	return out.good();
}

static double clamp01(double v)
{
	return std::max(0.0, std::min(1.0, v));
}

static String escape_kv(const String& s)
{
	String out;
	for (size_t i = 0; i < s.size(); ++i) {
		char c = s[i];
		if (c == '\n' || c == '\r')
			out.push_back(' ');
		else if (c == '|')
			out += "%7C";
		else
			out.push_back(c);
	}
	return out;
}

static String unescape_kv(const String& s)
{
	String out;
	for (size_t i = 0; i < s.size(); ++i) {
		if (s[i] == '%' && i + 2 < s.size() && s[i + 1] == '7' && (s[i + 2] == 'C' || s[i + 2] == 'c')) {
			out.push_back('|');
			i += 2;
		} else {
			out.push_back(s[i]);
		}
	}
	return out;
}

static std::vector<String> split_pipe(const String& line)
{
	std::vector<String> parts;
	size_t start = 0;
	while (start <= line.size()) {
		size_t pos = line.find('|', start);
		if (pos == String::npos) {
			parts.push_back(unescape_kv(line.substr(start)));
			break;
		}
		parts.push_back(unescape_kv(line.substr(start, pos - start)));
		start = pos + 1;
	}
	return parts;
}

static double parse_double_c(const String& s, double def)
{
	if (s.empty())
		return def;
	std::istringstream iss(s);
	iss.imbue(std::locale::classic());
	double v = def;
	iss >> v;
	return iss.fail() ? def : v;
}

static int parse_int_c(const String& s, int def)
{
	if (s.empty())
		return def;
	std::istringstream iss(s);
	iss.imbue(std::locale::classic());
	int v = def;
	iss >> v;
	return iss.fail() ? def : v;
}

// Solve 8x8 linear system (Gaussian elimination with partial pivoting) for 2D homography
static bool solve_homography(const Point src[4], const Point dst[4], double H[9])
{
	double A[8][9];
	for (int i = 0; i < 4; ++i) {
		const double x = src[i][0], y = src[i][1];
		const double u = dst[i][0], v = dst[i][1];
		A[2 * i][0] = x; A[2 * i][1] = y; A[2 * i][2] = 1.0;
		A[2 * i][3] = 0.0; A[2 * i][4] = 0.0; A[2 * i][5] = 0.0;
		A[2 * i][6] = -u * x; A[2 * i][7] = -u * y; A[2 * i][8] = u;

		A[2 * i + 1][0] = 0.0; A[2 * i + 1][1] = 0.0; A[2 * i + 1][2] = 0.0;
		A[2 * i + 1][3] = x; A[2 * i + 1][4] = y; A[2 * i + 1][5] = 1.0;
		A[2 * i + 1][6] = -v * x; A[2 * i + 1][7] = -v * y; A[2 * i + 1][8] = v;
	}

	for (int col = 0; col < 8; ++col) {
		int pivot = col;
		double best = std::fabs(A[col][col]);
		for (int row = col + 1; row < 8; ++row) {
			double v = std::fabs(A[row][col]);
			if (v > best) {
				best = v;
				pivot = row;
			}
		}
		if (best < 1e-12)
			return false;
		if (pivot != col) {
			for (int k = col; k < 9; ++k)
				std::swap(A[col][k], A[pivot][k]);
		}
		const double diag = A[col][col];
		for (int k = col; k < 9; ++k)
			A[col][k] /= diag;
		for (int row = 0; row < 8; ++row) {
			if (row == col)
				continue;
			const double f = A[row][col];
			for (int k = col; k < 9; ++k)
				A[row][k] -= f * A[col][k];
		}
	}

	for (int i = 0; i < 8; ++i)
		H[i] = A[i][8];
	H[8] = 1.0;
	return true;
}

static Point map_quad_point(const Point& p, const Point src[4], const Point dst[4], bool perspective, const double H[9], bool has_H)
{
	if (perspective && has_H) {
		const double w = H[6] * p[0] + H[7] * p[1] + H[8];
		if (std::fabs(w) > 1e-9) {
			return Point(
				(H[0] * p[0] + H[1] * p[1] + H[2]) / w,
				(H[3] * p[0] + H[4] * p[1] + H[5]) / w );
		}
	}
	// Bilinear envelope mapping using src bounding box
	double minx = src[0][0], maxx = src[0][0], miny = src[0][1], maxy = src[0][1];
	for (int i = 1; i < 4; ++i) {
		minx = std::min(minx, double(src[i][0]));
		maxx = std::max(maxx, double(src[i][0]));
		miny = std::min(miny, double(src[i][1]));
		maxy = std::max(maxy, double(src[i][1]));
	}
	const double u = (maxx > minx + 1e-9) ? ((p[0] - minx) / (maxx - minx)) : 0.0;
	const double v = (maxy > miny + 1e-9) ? ((p[1] - miny) / (maxy - miny)) : 0.0;
	// Quad order: 0=TL, 1=TR, 2=BR, 3=BL
	const Point top = dst[0] * (1.0 - u) + dst[1] * u;
	const Point bot = dst[3] * (1.0 - u) + dst[2] * u;
	return top * (1.0 - v) + bot * v;
}

} // anonymous namespace

/* === PenStabilizer ======================================================= */

PenStabilizer::PenStabilizer():
	mode(STABILIZER_OFF),
	distance(0.0),
	has_prev_(false)
{
}

void
PenStabilizer::reset()
{
	window_.clear();
	has_prev_ = false;
}

StrokeSample
PenStabilizer::filter(const StrokeSample& raw)
{
	const double dist = std::max(0.0, std::min(100.0, distance));
	if (mode == STABILIZER_OFF || dist <= 0.5) {
		prev_ = raw;
		has_prev_ = true;
		return raw;
	}

	if (!has_prev_) {
		window_.clear();
		window_.push_back(raw);
		prev_ = raw;
		has_prev_ = true;
		return raw;
	}

	if (mode == STABILIZER_AVERAGE) {
		const size_t max_win = static_cast<size_t>(std::max(2, std::min(32, static_cast<int>(std::floor(dist * 0.28)) + 2)));
		window_.push_back(raw);
		while (window_.size() > max_win)
			window_.pop_front();

		Point sum_pos(0, 0);
		double sum_p = 0.0, sum_tx = 0.0, sum_ty = 0.0, sum_rot = 0.0;
		for (size_t i = 0; i < window_.size(); ++i) {
			sum_pos += window_[i].pos;
			sum_p += window_[i].pressure;
			sum_tx += window_[i].tilt_x;
			sum_ty += window_[i].tilt_y;
			sum_rot += window_[i].rotation;
		}
		const double inv = 1.0 / static_cast<double>(window_.size());
		StrokeSample out(
			sum_pos * inv,
			static_cast<float>(sum_p * inv),
			static_cast<float>(sum_tx * inv),
			static_cast<float>(sum_ty * inv),
			static_cast<float>(sum_rot * inv) );
		prev_ = out;
		return out;
	}

	if (mode == STABILIZER_PULLED_STRING) {
		// The string is up to 0.8 units long (about 48 pixels at 100% zoom)
		const double length = dist / 100.0 * 0.8;
		StrokeSample out = raw;
		const Vector pull = raw.pos - prev_.pos;
		const double tight = pull.mag();
		out.pos = tight > length ? prev_.pos + pull * ((tight - length) / tight) : prev_.pos;
		prev_ = out;
		return out;
	}

	// STABILIZER_WEIGHTED: distance-weighted exponential smoothing (higher distance -> heavier lag/smoothing)
	const double alpha = std::max(0.06, 1.0 - (dist / 100.0) * 0.90);
	StrokeSample out;
	out.pos = prev_.pos * (1.0 - alpha) + raw.pos * alpha;
	out.pressure = static_cast<float>(prev_.pressure * (1.0 - alpha) + raw.pressure * alpha);
	out.tilt_x = static_cast<float>(prev_.tilt_x * (1.0 - alpha) + raw.tilt_x * alpha);
	out.tilt_y = static_cast<float>(prev_.tilt_y * (1.0 - alpha) + raw.tilt_y * alpha);
	out.rotation = static_cast<float>(prev_.rotation * (1.0 - alpha) + raw.rotation * alpha);
	prev_ = out;
	return out;
}

std::vector<StrokeSample>
PenStabilizer::stabilize_stroke(const std::vector<StrokeSample>& raw) const
{
	PenStabilizer copy;
	copy.mode = mode;
	copy.distance = distance;
	std::vector<StrokeSample> out;
	out.reserve(raw.size());
	for (size_t i = 0; i < raw.size(); ++i)
		out.push_back(copy.filter(raw[i]));
	return out;
}

/* === PressureCurve ======================================================= */

PressureCurve::PressureCurve():
	preset(PRESSURE_CURVE_LINEAR),
	cp1_x(0.25), cp1_y(0.25),
	cp2_x(0.75), cp2_y(0.75),
	min_output(0.0),
	max_output(1.0),
	tilt_sensitivity(0.0)
{
}

void
PressureCurve::apply_preset(PressureCurvePreset p)
{
	preset = p;
	if (p == PRESSURE_CURVE_LINEAR) {
		cp1_x = 0.25; cp1_y = 0.25;
		cp2_x = 0.75; cp2_y = 0.75;
	} else if (p == PRESSURE_CURVE_SOFT) {
		cp1_x = 0.15; cp1_y = 0.55;
		cp2_x = 0.55; cp2_y = 0.92;
	} else if (p == PRESSURE_CURVE_HARD) {
		cp1_x = 0.45; cp1_y = 0.08;
		cp2_x = 0.85; cp2_y = 0.45;
	}
}

float
PressureCurve::evaluate(float raw_pressure) const
{
	const double x = clamp01(static_cast<double>(raw_pressure));
	// Solve cubic Bezier X(t) = x on P0=(0,0), P1=(cp1_x,cp1_y), P2=(cp2_x,cp2_y), P3=(1,1)
	const double x1 = clamp01(cp1_x);
	const double y1 = clamp01(cp1_y);
	const double x2 = clamp01(cp2_x);
	const double y2 = clamp01(cp2_y);

	double lo = 0.0, hi = 1.0, t = x;
	for (int iter = 0; iter < 14; ++iter) {
		t = 0.5 * (lo + hi);
		const double mt = 1.0 - t;
		const double bx = 3.0 * mt * mt * t * x1 + 3.0 * mt * t * t * x2 + t * t * t;
		if (bx < x)
			lo = t;
		else
			hi = t;
	}
	const double mt = 1.0 - t;
	const double by = 3.0 * mt * mt * t * y1 + 3.0 * mt * t * t * y2 + t * t * t;
	const double mn = clamp01(min_output);
	const double mx = std::max(mn, clamp01(max_output));
	return static_cast<float>(mn + (mx - mn) * clamp01(by));
}

/* === StrokeSmoother ====================================================== */

void
StrokeSmoother::smooth_centerline(std::list<Point>& points, double strength)
{
	const double s = std::max(0.0, std::min(100.0, strength));
	if (s <= 0.1 || points.size() < 3)
		return;

	std::vector<Point> pts(points.begin(), points.end());
	const int passes = std::max(1, std::min(12, static_cast<int>(std::ceil(s / 12.0))));
	const double weight = 0.15 + 0.35 * (s / 100.0);

	std::vector<Point> tmp(pts.size());
	for (int pass = 0; pass < passes; ++pass) {
		tmp[0] = pts[0];
		tmp[pts.size() - 1] = pts[pts.size() - 1];
		for (size_t i = 1; i + 1 < pts.size(); ++i) {
			const Point avg = (pts[i - 1] + pts[i + 1]) * 0.5;
			tmp[i] = pts[i] * (1.0 - weight) + avg * weight;
		}
		pts.swap(tmp);
	}

	points.assign(pts.begin(), pts.end());
}

void
StrokeSmoother::smooth_contour(std::list<Real>& widths, double strength)
{
	const double s = std::max(0.0, std::min(100.0, strength));
	if (s <= 0.1 || widths.size() < 3)
		return;

	std::vector<Real> ws(widths.begin(), widths.end());
	const int passes = std::max(1, std::min(10, static_cast<int>(std::ceil(s / 14.0))));
	const double weight = 0.2 + 0.4 * (s / 100.0);

	std::vector<Real> tmp(ws.size());
	for (int pass = 0; pass < passes; ++pass) {
		tmp[0] = ws[0];
		tmp[ws.size() - 1] = ws[ws.size() - 1];
		for (size_t i = 1; i + 1 < ws.size(); ++i) {
			const Real avg = (ws[i - 1] + ws[i + 1]) * 0.5;
			tmp[i] = ws[i] * (1.0 - weight) + avg * weight;
		}
		ws.swap(tmp);
	}

	widths.assign(ws.begin(), ws.end());
}

void
StrokeSmoother::apply_pencil_stencil(std::vector<BLinePoint>& bline, PencilStencilType stencil, double min_w, double max_w)
{
	if (bline.empty())
		return;
	const double lo = std::max(0.02, std::min(max_w, min_w));
	const double hi = std::max(lo, max_w);
	const size_t n = bline.size();
	for (size_t i = 0; i < n; ++i) {
		const double t = (n > 1) ? (static_cast<double>(i) / static_cast<double>(n - 1)) : 0.5;
		double factor = 1.0;
		switch (stencil) {
		case STENCIL_UNIFORM:
			factor = 1.0;
			break;
		case STENCIL_TAPER_BOTH:
			factor = std::sin(t * 3.14159265358979323846);
			break;
		case STENCIL_TAPER_START:
			factor = std::min(1.0, t * 2.5);
			break;
		case STENCIL_TAPER_END:
			factor = std::min(1.0, (1.0 - t) * 2.5);
			break;
		case STENCIL_CALLIGRAPHY:
			factor = 0.25 + 0.75 * std::fabs(std::cos(t * 3.14159265358979323846 * 1.5));
			break;
		case STENCIL_SWELL_MIDDLE: {
			const double d = 1.0 - std::fabs(2.0 * t - 1.0);
			factor = d * d;
			break;
		}
		default:
			factor = 1.0;
			break;
		}
		bline[i].set_width(static_cast<float>(lo + (hi - lo) * clamp01(factor)));
	}
}

/* === BrushPreset ========================================================= */

BrushPreset::BrushPreset():
	category(PRESET_PENCIL),
	builtin(false),
	textured_tip(true),
	procedural_tip_preset(0),
	min_size(0.15),
	max_size(1.0),
	base_width(0.16),
	hardness(0.65),
	spacing(0.18),
	roundness(1.0),
	angle_deg(0.0),
	angle_function(1),
	pen_tilt_sensitivity(0.0),
	pen_rotation_sensitivity(0.0),
	line_shape(PENCIL_SHAPE_ROUND),
	stencil(STENCIL_UNIFORM),
	size_jitter(0.08),
	angle_jitter_deg(15.0),
	spacing_jitter(0.0),
	count_per_stamp(1),
	count_jitter(0.0),
	scatter(0.06),
	offset_x(0.0),
	offset_y(0.0),
	antialiasing(true),
	flow(1.0),
	min_opacity(0.0),
	max_opacity(1.0),
	opacity_by_pressure(false),
	grain(0.55),
	dual_tip_enabled(false),
	dual_tip_scale(1.0),
	paper_scale(1.0),
	paper_additive(false),
	paper_aligned(true),
	centerline_smoothing(0.0),
	contour_smoothing(0.0),
	animate_texture(false),
	texture_offset_type(0),
	texture_seed(101)
{
}

/* === BrushManager ======================================================== */

BrushManager&
BrushManager::instance()
{
	static BrushManager* inst = new BrushManager();
	return *inst;
}

BrushManager::BrushManager():
	draw_option_(DRAW_NORMAL),
	display_mode_(DISPLAY_SMALL_THUMBNAIL),
	default_texture_pixel_density_(1.0),
	auto_save_pencil_styles_(true),
	default_pencil_opacity_(1.0),
	default_bitmap_canvas_percent_(100.0),
	next_uid_(1)
{
	reset_defaults();
}

void
BrushManager::reset_defaults()
{
	tips_.clear();
	presets_.clear();
	active_preset_ids_.clear();

	// Built-in tips & pencil line textures
	struct BuiltinTip { const char* id; const char* name; int proc; bool pencil_tex; };
	const BuiltinTip kBuiltinTips[] = {
		{ "tip_pencil",     "Graphite Pencil", 0, true  },
		{ "tip_chalk",      "Rough Chalk",     1, true  },
		{ "tip_dry_brush",  "Dry Brush",       2, true  },
		{ "tip_charcoal",   "Heavy Charcoal",  3, true  },
		{ "tip_soft_round", "Soft Round",      4, false }
	};
	for (size_t i = 0; i < sizeof(kBuiltinTips) / sizeof(kBuiltinTips[0]); ++i) {
		BrushTipEntry e;
		e.id = kBuiltinTips[i].id;
		e.name = kBuiltinTips[i].name;
		e.procedural_preset = kBuiltinTips[i].proc;
		e.is_pencil_texture = kBuiltinTips[i].pencil_tex;
		e.builtin = true;
		tips_.push_back(e);
	}
	selected_pencil_texture_id_ = "tip_pencil";

	// Built-in Vector Brush, Pencil, Bitmap Brush, and Eraser presets
	{
		BrushPreset p;
		p.id = "preset_pencil_clean";
		p.name = "Clean Pencil";
		p.category = PRESET_PENCIL;
		p.builtin = true;
		p.textured_tip = false;
		p.tip_id = "tip_pencil";
		p.procedural_tip_preset = 0;
		p.base_width = 0.12;
		p.min_size = 0.25;
		p.max_size = 1.0;
		p.centerline_smoothing = 20.0;
		p.contour_smoothing = 15.0;
		presets_.push_back(p);
		active_preset_ids_[PRESET_PENCIL] = p.id;
	}
	{
		BrushPreset p;
		p.id = "preset_pencil_graphite";
		p.name = "Textured Graphite Pencil";
		p.category = PRESET_PENCIL;
		p.builtin = true;
		p.textured_tip = true;
		p.tip_id = "tip_pencil";
		p.procedural_tip_preset = 0;
		p.base_width = 0.16;
		p.grain = 0.65;
		p.paper_texture_filename = "paper:rough";
		p.paper_scale = 2.0;
		presets_.push_back(p);
	}
	{
		BrushPreset p;
		p.id = "preset_vbrush_ink";
		p.name = "Textured Ink Brush";
		p.category = PRESET_VECTOR_BRUSH;
		p.builtin = true;
		p.textured_tip = true;
		p.tip_id = "tip_dry_brush";
		p.procedural_tip_preset = 2;
		p.base_width = 0.22;
		p.roundness = 0.65;
		p.angle_function = 1; // Heading
		p.pen_tilt_sensitivity = 0.4;
		presets_.push_back(p);
		active_preset_ids_[PRESET_VECTOR_BRUSH] = p.id;
	}
	{
		BrushPreset p;
		p.id = "preset_bbrush_soft";
		p.name = "Soft Bitmap Brush";
		p.category = PRESET_BITMAP_BRUSH;
		p.builtin = true;
		p.textured_tip = true;
		p.tip_id = "tip_soft_round";
		p.procedural_tip_preset = 4;
		p.myb_settings[BRUSH_RADIUS_LOGARITHMIC] = 2.0f;
		p.myb_settings[BRUSH_OPAQUE] = 1.0f;
		p.myb_settings[BRUSH_HARDNESS] = 0.7f;
		p.myb_settings[BRUSH_ERASER] = 0.0f;
		presets_.push_back(p);
		active_preset_ids_[PRESET_BITMAP_BRUSH] = p.id;
	}
	{
		BrushPreset p;
		p.id = "preset_eraser_hard";
		p.name = "Hard Eraser";
		p.category = PRESET_ERASER;
		p.builtin = true;
		p.textured_tip = false;
		p.roundness = 1.0;
		p.angle_deg = 0.0;
		p.pen_tilt_sensitivity = 0.3;
		p.pen_rotation_sensitivity = 0.5;
		p.myb_settings[BRUSH_RADIUS_LOGARITHMIC] = 2.6f;
		p.myb_settings[BRUSH_OPAQUE] = 1.0f;
		p.myb_settings[BRUSH_HARDNESS] = 0.95f;
		p.myb_settings[BRUSH_ERASER] = 1.0f;
		p.myb_settings[BRUSH_ELLIPTICAL_DAB_RATIO] = 1.0f;
		p.myb_settings[BRUSH_ELLIPTICAL_DAB_ANGLE] = 0.0f;
		presets_.push_back(p);
		active_preset_ids_[PRESET_ERASER] = p.id;
	}
	{
		BrushPreset p;
		p.id = "preset_eraser_soft";
		p.name = "Soft Eraser";
		p.category = PRESET_ERASER;
		p.builtin = true;
		p.textured_tip = false;
		p.roundness = 0.85;
		p.myb_settings[BRUSH_RADIUS_LOGARITHMIC] = 3.0f;
		p.myb_settings[BRUSH_OPAQUE] = 0.65f;
		p.myb_settings[BRUSH_HARDNESS] = 0.25f;
		p.myb_settings[BRUSH_ERASER] = 1.0f;
		p.myb_settings[BRUSH_ELLIPTICAL_DAB_RATIO] = 1.18f;
		presets_.push_back(p);
	}
}

void
BrushManager::set_default_texture_pixel_density(double d)
{
	default_texture_pixel_density_ = std::max(0.25, std::min(8.0, d));
}

void
BrushManager::set_default_pencil_opacity(double v)
{
	default_pencil_opacity_ = clamp01(v);
}

void
BrushManager::set_default_bitmap_canvas_percent(double pct)
{
	default_bitmap_canvas_percent_ = std::max(25.0, std::min(400.0, pct));
}

bool
BrushManager::is_supported_texture_extension(const String& path)
{
	size_t dot = path.find_last_of('.');
	if (dot == String::npos)
		return false;
	const String ext = to_lower_ascii(path.substr(dot));
	return ext == ".png" || ext == ".tga" || ext == ".tif" || ext == ".tiff" || ext == ".psd" || ext == ".sgi";
}

std::vector<BrushTipEntry>
BrushManager::list_tips() const
{
	return tips_;
}

std::vector<BrushTipEntry>
BrushManager::list_pencil_textures() const
{
	std::vector<BrushTipEntry> out;
	for (size_t i = 0; i < tips_.size(); ++i) {
		if (tips_[i].is_pencil_texture)
			out.push_back(tips_[i]);
	}
	return out;
}

const BrushTipEntry*
BrushManager::find_tip(const String& id) const
{
	for (size_t i = 0; i < tips_.size(); ++i) {
		if (tips_[i].id == id)
			return &tips_[i];
	}
	return nullptr;
}

String
BrushManager::add_tip(const String& name, const String& filename, bool is_pencil_texture)
{
	BrushTipEntry e;
	std::ostringstream oss;
	oss << "tip_user_" << (next_uid_++);
	e.id = oss.str();
	e.name = name.empty() ? basename_of(filename) : name;
	e.filename = filename;
	e.procedural_preset = 5; // BRUSH_CUSTOM_TIP
	e.is_pencil_texture = is_pencil_texture;
	e.builtin = false;
	tips_.push_back(e);
	return e.id;
}

String
BrushManager::import_texture_file(const String& src_path, const String& library_dir, const String& display_name, bool is_pencil_texture)
{
	if (!is_supported_texture_extension(src_path))
		return String();
	ensure_dir_exists(library_dir);
	const String fname = basename_of(src_path);
	const String dst_path = library_dir + "/" + fname;
	if (!copy_binary_file(src_path, dst_path))
		return String();
	return add_tip(display_name.empty() ? fname : display_name, dst_path, is_pencil_texture);
}

bool
BrushManager::rename_tip(const String& id, const String& new_name)
{
	if (new_name.empty())
		return false;
	for (size_t i = 0; i < tips_.size(); ++i) {
		if (tips_[i].id == id) {
			tips_[i].name = new_name;
			return true;
		}
	}
	return false;
}

bool
BrushManager::delete_tip(const String& id)
{
	for (size_t i = 0; i < tips_.size(); ++i) {
		if (tips_[i].id == id) {
			if (tips_[i].builtin)
				return false;
			tips_.erase(tips_.begin() + static_cast<ptrdiff_t>(i));
			if (selected_pencil_texture_id_ == id)
				selected_pencil_texture_id_ = "tip_pencil";
			return true;
		}
	}
	return false;
}

bool
BrushManager::export_tip(const String& id, const String& dest_path) const
{
	const BrushTipEntry* tip = find_tip(id);
	if (!tip || dest_path.empty())
		return false;
	if (!tip->filename.empty())
		return copy_binary_file(tip->filename, dest_path);
	// Export procedural tip metadata marker so built-in tips can also be exported cleanly
	std::ofstream out(dest_path.c_str(), std::ios::trunc);
	if (!out.is_open())
		return false;
	out << "LULLABY_TIP_V1\n"
	    << "id=" << tip->id << "\n"
	    << "name=" << tip->name << "\n"
	    << "procedural_preset=" << tip->procedural_preset << "\n"
	    << "is_pencil_texture=" << (tip->is_pencil_texture ? 1 : 0) << "\n";
	return out.good();
}

void
BrushManager::set_selected_pencil_texture_id(const String& id)
{
	if (find_tip(id))
		selected_pencil_texture_id_ = id;
}

std::vector<BrushPreset>
BrushManager::list_presets(BrushPresetCategory category) const
{
	std::vector<BrushPreset> out;
	for (size_t i = 0; i < presets_.size(); ++i) {
		if (presets_[i].category == category)
			out.push_back(presets_[i]);
	}
	return out;
}

const BrushPreset*
BrushManager::find_preset(const String& id) const
{
	for (size_t i = 0; i < presets_.size(); ++i) {
		if (presets_[i].id == id)
			return &presets_[i];
	}
	return nullptr;
}

String
BrushManager::create_preset(const BrushPreset& preset)
{
	BrushPreset copy = preset;
	if (copy.id.empty() || find_preset(copy.id) != nullptr) {
		std::ostringstream oss;
		oss << "preset_user_" << (next_uid_++);
		copy.id = oss.str();
	}
	copy.builtin = false;
	if (copy.name.empty())
		copy.name = copy.id;
	presets_.push_back(copy);
	active_preset_ids_[copy.category] = copy.id;
	return copy.id;
}

bool
BrushManager::update_preset(const String& id, const BrushPreset& updated)
{
	for (size_t i = 0; i < presets_.size(); ++i) {
		if (presets_[i].id == id) {
			const bool was_builtin = presets_[i].builtin;
			presets_[i] = updated;
			presets_[i].id = id;
			presets_[i].builtin = was_builtin;
			return true;
		}
	}
	return false;
}

bool
BrushManager::rename_preset(const String& id, const String& new_name)
{
	if (new_name.empty())
		return false;
	for (size_t i = 0; i < presets_.size(); ++i) {
		if (presets_[i].id == id) {
			presets_[i].name = new_name;
			return true;
		}
	}
	return false;
}

bool
BrushManager::delete_preset(const String& id)
{
	for (size_t i = 0; i < presets_.size(); ++i) {
		if (presets_[i].id == id) {
			if (presets_[i].builtin)
				return false;
			BrushPresetCategory cat = presets_[i].category;
			presets_.erase(presets_.begin() + static_cast<ptrdiff_t>(i));
			if (active_preset_ids_[cat] == id) {
				std::vector<BrushPreset> rem = list_presets(cat);
				active_preset_ids_[cat] = rem.empty() ? String() : rem.front().id;
			}
			return true;
		}
	}
	return false;
}

String
BrushManager::get_active_preset_id(BrushPresetCategory cat) const
{
	std::map<BrushPresetCategory, String>::const_iterator it = active_preset_ids_.find(cat);
	if (it != active_preset_ids_.end() && find_preset(it->second))
		return it->second;
	std::vector<BrushPreset> list = list_presets(cat);
	return list.empty() ? String() : list.front().id;
}

void
BrushManager::set_active_preset_id(BrushPresetCategory cat, const String& id)
{
	if (find_preset(id))
		active_preset_ids_[cat] = id;
}

BrushPreset
BrushManager::get_active_preset(BrushPresetCategory cat) const
{
	const BrushPreset* p = find_preset(get_active_preset_id(cat));
	if (p)
		return *p;
	return BrushPreset();
}

void
BrushManager::apply_preset_to_layer(
	const BrushPreset& preset,
	const Layer::Handle& layer,
	float tilt_x,
	float tilt_y,
	float pen_rotation) const
{
	if (!layer)
		return;

	const String lname = layer->get_name();
	if (lname != "lullaby_textured_outline") {
		layer->set_param("amount", Real(preset.max_opacity * default_pencil_opacity_));
		layer->set_param("width", Real(preset.base_width));
		return;
	}

	int tip_proc = preset.procedural_tip_preset;
	String tip_file = preset.tip_filename;
	if (!preset.tip_id.empty()) {
		if (const BrushTipEntry* tip = find_tip(preset.tip_id)) {
			tip_proc = tip->procedural_preset;
			if (!tip->filename.empty()) {
				tip_proc = 5; // BRUSH_CUSTOM_TIP
				tip_file = tip->filename;
			}
		}
	}

	layer->set_param("brush_preset", int(tip_proc));
	layer->set_param("tip_filename", tip_file);
	layer->set_param("width", Real(preset.base_width));
	layer->set_param("spacing", Real(preset.spacing));
	layer->set_param("scatter", Real(preset.scatter));
	layer->set_param("size_jitter", Real(preset.size_jitter));
	layer->set_param("angle_jitter", Angle::deg(preset.angle_jitter_deg));
	layer->set_param("opacity_jitter", Real(std::max(0.0, preset.max_opacity - preset.min_opacity) * (preset.opacity_by_pressure ? 0.0 : 0.2)));
	layer->set_param("grain", Real(preset.grain));
	layer->set_param("hardness", Real(preset.hardness));
	layer->set_param("follow_tangent", bool(preset.angle_function == 1));
	layer->set_param("seed", int(preset.texture_seed));
	layer->set_param("roundness", Real(preset.roundness));
	layer->set_param("angle", Angle::deg(preset.angle_deg));
	layer->set_param("angle_function", int(preset.angle_function));
	layer->set_param("pen_tilt_sensitivity", Real(preset.pen_tilt_sensitivity));
	layer->set_param("pen_tilt_x", Real(tilt_x));
	layer->set_param("pen_tilt_y", Real(tilt_y));
	layer->set_param("pen_rotation", Real(pen_rotation));
	layer->set_param("paper_texture_filename", preset.paper_texture_filename);
	layer->set_param("paper_scale", Real(preset.paper_scale));
	layer->set_param("paper_additive", bool(preset.paper_additive));
	layer->set_param("paper_aligned", bool(preset.paper_aligned));
	layer->set_param("antialiasing", bool(preset.antialiasing));
	layer->set_param("flow", Real(preset.flow));
	layer->set_param("min_opacity", Real(preset.opacity_by_pressure ? preset.min_opacity : preset.max_opacity));
	layer->set_param("max_opacity", Real(preset.max_opacity));
	layer->set_param("min_size", Real(preset.min_size));
	layer->set_param("max_size", Real(preset.max_size));
	layer->set_param("spacing_jitter", Real(preset.spacing_jitter));
	layer->set_param("count_per_stamp", int(preset.count_per_stamp));
	layer->set_param("count_jitter", Real(preset.count_jitter));
	layer->set_param("offset_x", Real(preset.offset_x));
	layer->set_param("offset_y", Real(preset.offset_y));
	layer->set_param("dual_tip_enabled", bool(preset.dual_tip_enabled));
	layer->set_param("dual_tip_filename", preset.dual_tip_filename);
	layer->set_param("dual_tip_scale", Real(preset.dual_tip_scale));
	layer->set_param("animate_texture", bool(preset.animate_texture));
	layer->set_param("texture_offset_type", int(preset.texture_offset_type));
	layer->set_param("texture_pixel_density", Real(default_texture_pixel_density_));
}

bool
BrushManager::write_myb_v3_file(const String& path, const std::map<int, float>& settings_map, bool is_eraser)
{
	if (path.empty())
		return false;
	std::ofstream out(path.c_str(), std::ios::trunc);
	if (!out.is_open())
		return false;
	out.imbue(std::locale::classic());
	out << "{\n"
	    << "  \"version\": 3,\n"
	    << "  \"comment\": \"Lullaby Brush Preset\",\n"
	    << "  \"settings\": {\n";

	std::map<int, float> merged = settings_map;
	if (is_eraser)
		merged[BRUSH_ERASER] = 1.0f;
	else if (merged.find(BRUSH_ERASER) == merged.end())
		merged[BRUSH_ERASER] = 0.0f;

	bool first = true;
	for (std::map<int, float>::const_iterator it = merged.begin(); it != merged.end(); ++it) {
		if (it->first < 0 || it->first >= BRUSH_SETTINGS_COUNT)
			continue;
		const MyPaintBrushSettingInfo* info = mypaint_brush_setting_info(MyPaintBrushSetting(it->first));
		if (!info || !info->cname)
			continue;
		if (!first)
			out << ",\n";
		first = false;
		out << "    \"" << info->cname << "\": {\"base_value\": "
		    << std::fixed << std::setprecision(4) << it->second << ", \"inputs\": {}}";
	}
	out << "\n  }\n}\n";
	return out.good();
}

bool
BrushManager::save_library_to_dir(const String& dir) const
{
	if (dir.empty())
		return false;
	ensure_dir_exists(dir);
	const String manifest = dir + "/lullaby_brushes.cfg";
	std::ofstream out(manifest.c_str(), std::ios::trunc);
	if (!out.is_open())
		return false;
	out.imbue(std::locale::classic());

	out << "VERSION|1\n";
	out << "PREFS|"
	    << static_cast<int>(stabilizer_.mode) << "|" << stabilizer_.distance << "|"
	    << static_cast<int>(pressure_curve_.preset) << "|"
	    << pressure_curve_.cp1_x << "|" << pressure_curve_.cp1_y << "|"
	    << pressure_curve_.cp2_x << "|" << pressure_curve_.cp2_y << "|"
	    << pressure_curve_.min_output << "|" << pressure_curve_.max_output << "|"
	    << static_cast<int>(draw_option_) << "|" << static_cast<int>(display_mode_) << "|"
	    << default_texture_pixel_density_ << "|" << (auto_save_pencil_styles_ ? 1 : 0) << "|"
	    << default_pencil_opacity_ << "|" << default_bitmap_canvas_percent_ << "|"
	    << escape_kv(selected_pencil_texture_id_) << "\n";

	for (size_t i = 0; i < tips_.size(); ++i) {
		const BrushTipEntry& t = tips_[i];
		if (t.builtin)
			continue;
		out << "TIP|" << escape_kv(t.id) << "|" << escape_kv(t.name) << "|"
		    << escape_kv(t.filename) << "|" << t.procedural_preset << "|"
		    << (t.is_pencil_texture ? 1 : 0) << "\n";
	}

	for (size_t i = 0; i < presets_.size(); ++i) {
		const BrushPreset& p = presets_[i];
		if (p.builtin)
			continue;
		out << "PRESET|" << escape_kv(p.id) << "|" << escape_kv(p.name) << "|"
		    << static_cast<int>(p.category) << "|" << (p.textured_tip ? 1 : 0) << "|"
		    << escape_kv(p.tip_id) << "|" << escape_kv(p.tip_filename) << "|"
		    << p.procedural_tip_preset << "|" << p.min_size << "|" << p.max_size << "|"
		    << p.base_width << "|" << p.hardness << "|" << p.spacing << "|"
		    << p.roundness << "|" << p.angle_deg << "|" << p.angle_function << "|"
		    << p.pen_tilt_sensitivity << "|" << p.pen_rotation_sensitivity << "|"
		    << static_cast<int>(p.line_shape) << "|" << static_cast<int>(p.stencil) << "|"
		    << p.size_jitter << "|" << p.angle_jitter_deg << "|" << p.spacing_jitter << "|"
		    << p.count_per_stamp << "|" << p.count_jitter << "|" << p.scatter << "|"
		    << p.offset_x << "|" << p.offset_y << "|" << (p.antialiasing ? 1 : 0) << "|"
		    << p.flow << "|" << p.min_opacity << "|" << p.max_opacity << "|"
		    << (p.opacity_by_pressure ? 1 : 0) << "|" << p.grain << "|"
		    << (p.dual_tip_enabled ? 1 : 0) << "|" << escape_kv(p.dual_tip_filename) << "|"
		    << p.dual_tip_scale << "|" << escape_kv(p.paper_texture_filename) << "|"
		    << p.paper_scale << "|" << (p.paper_additive ? 1 : 0) << "|"
		    << (p.paper_aligned ? 1 : 0) << "|" << p.centerline_smoothing << "|"
		    << p.contour_smoothing << "|" << (p.animate_texture ? 1 : 0) << "|"
		    << p.texture_offset_type << "|" << p.texture_seed << "|"
		    << escape_kv(p.myb_path) << "\n";

		if ((p.category == PRESET_BITMAP_BRUSH || p.category == PRESET_ERASER) && !p.myb_settings.empty()) {
			const String myb_out = p.myb_path.empty()
				? (dir + "/" + sanitize_filename(p.id) + ".myb")
				: p.myb_path;
			write_myb_v3_file(myb_out, p.myb_settings, p.category == PRESET_ERASER);
		}
	}

	return out.good();
}

bool
BrushManager::load_library_from_dir(const String& dir)
{
	if (dir.empty())
		return false;
	const String manifest = dir + "/lullaby_brushes.cfg";
	std::ifstream in(manifest.c_str());
	if (!in.is_open())
		return false;

	reset_defaults();
	String line;
	while (std::getline(in, line)) {
		if (!line.empty() && line[line.size() - 1] == '\r')
			line.erase(line.size() - 1);
		std::vector<String> f = split_pipe(line);
		if (f.empty())
			continue;
		if (f[0] == "PREFS" && f.size() >= 17) {
			stabilizer_.mode = static_cast<StabilizerMode>(parse_int_c(f[1], 0));
			stabilizer_.distance = parse_double_c(f[2], 0.0);
			pressure_curve_.preset = static_cast<PressureCurvePreset>(parse_int_c(f[3], 0));
			pressure_curve_.cp1_x = parse_double_c(f[4], 0.25);
			pressure_curve_.cp1_y = parse_double_c(f[5], 0.25);
			pressure_curve_.cp2_x = parse_double_c(f[6], 0.75);
			pressure_curve_.cp2_y = parse_double_c(f[7], 0.75);
			pressure_curve_.min_output = parse_double_c(f[8], 0.0);
			pressure_curve_.max_output = parse_double_c(f[9], 1.0);
			draw_option_ = static_cast<DrawOptionMode>(parse_int_c(f[10], 0));
			display_mode_ = static_cast<BrushDisplayMode>(parse_int_c(f[11], 0));
			set_default_texture_pixel_density(parse_double_c(f[12], 1.0));
			auto_save_pencil_styles_ = (parse_int_c(f[13], 1) != 0);
			set_default_pencil_opacity(parse_double_c(f[14], 1.0));
			set_default_bitmap_canvas_percent(parse_double_c(f[15], 100.0));
			if (!f[16].empty())
				selected_pencil_texture_id_ = f[16];
		} else if (f[0] == "TIP" && f.size() >= 6) {
			BrushTipEntry t;
			t.id = f[1];
			t.name = f[2];
			t.filename = f[3];
			t.procedural_preset = parse_int_c(f[4], 5);
			t.is_pencil_texture = (parse_int_c(f[5], 0) != 0);
			t.builtin = false;
			tips_.push_back(t);
		} else if (f[0] == "PRESET" && f.size() >= 47) {
			BrushPreset p;
			p.id = f[1];
			p.name = f[2];
			p.category = static_cast<BrushPresetCategory>(parse_int_c(f[3], 1));
			p.textured_tip = (parse_int_c(f[4], 1) != 0);
			p.tip_id = f[5];
			p.tip_filename = f[6];
			p.procedural_tip_preset = parse_int_c(f[7], 0);
			p.min_size = parse_double_c(f[8], 0.15);
			p.max_size = parse_double_c(f[9], 1.0);
			p.base_width = parse_double_c(f[10], 0.16);
			p.hardness = parse_double_c(f[11], 0.65);
			p.spacing = parse_double_c(f[12], 0.18);
			p.roundness = parse_double_c(f[13], 1.0);
			p.angle_deg = parse_double_c(f[14], 0.0);
			p.angle_function = parse_int_c(f[15], 1);
			p.pen_tilt_sensitivity = parse_double_c(f[16], 0.0);
			p.pen_rotation_sensitivity = parse_double_c(f[17], 0.0);
			p.line_shape = static_cast<PencilLineShape>(parse_int_c(f[18], 0));
			p.stencil = static_cast<PencilStencilType>(parse_int_c(f[19], 0));
			p.size_jitter = parse_double_c(f[20], 0.08);
			p.angle_jitter_deg = parse_double_c(f[21], 15.0);
			p.spacing_jitter = parse_double_c(f[22], 0.0);
			p.count_per_stamp = parse_int_c(f[23], 1);
			p.count_jitter = parse_double_c(f[24], 0.0);
			p.scatter = parse_double_c(f[25], 0.06);
			p.offset_x = parse_double_c(f[26], 0.0);
			p.offset_y = parse_double_c(f[27], 0.0);
			p.antialiasing = (parse_int_c(f[28], 1) != 0);
			p.flow = parse_double_c(f[29], 1.0);
			p.min_opacity = parse_double_c(f[30], 0.0);
			p.max_opacity = parse_double_c(f[31], 1.0);
			p.opacity_by_pressure = (parse_int_c(f[32], 0) != 0);
			p.grain = parse_double_c(f[33], 0.55);
			p.dual_tip_enabled = (parse_int_c(f[34], 0) != 0);
			p.dual_tip_filename = f[35];
			p.dual_tip_scale = parse_double_c(f[36], 1.0);
			p.paper_texture_filename = f[37];
			p.paper_scale = parse_double_c(f[38], 1.0);
			p.paper_additive = (parse_int_c(f[39], 0) != 0);
			p.paper_aligned = (parse_int_c(f[40], 1) != 0);
			p.centerline_smoothing = parse_double_c(f[41], 0.0);
			p.contour_smoothing = parse_double_c(f[42], 0.0);
			p.animate_texture = (parse_int_c(f[43], 0) != 0);
			p.texture_offset_type = parse_int_c(f[44], 0);
			p.texture_seed = parse_int_c(f[45], 101);
			p.myb_path = f[46];
			p.builtin = false;
			presets_.push_back(p);
		}
	}
	return true;
}

void
BrushManager::load_from_settings()
{
	Settings& s = synfigapp::Main::settings();
	stabilizer_.mode = static_cast<StabilizerMode>(s.get_value("lullaby.stabilizer.mode", 0));
	stabilizer_.distance = s.get_value("lullaby.stabilizer.distance", 0.0);
	pressure_curve_.preset = static_cast<PressureCurvePreset>(s.get_value("lullaby.pressure.preset", 0));
	pressure_curve_.cp1_x = s.get_value("lullaby.pressure.cp1_x", 0.25);
	pressure_curve_.cp1_y = s.get_value("lullaby.pressure.cp1_y", 0.25);
	pressure_curve_.cp2_x = s.get_value("lullaby.pressure.cp2_x", 0.75);
	pressure_curve_.cp2_y = s.get_value("lullaby.pressure.cp2_y", 0.75);
	pressure_curve_.min_output = s.get_value("lullaby.pressure.min_out", 0.0);
	pressure_curve_.max_output = s.get_value("lullaby.pressure.max_out", 1.0);
	draw_option_ = static_cast<DrawOptionMode>(s.get_value("lullaby.draw.option_mode", 0));
	display_mode_ = static_cast<BrushDisplayMode>(s.get_value("lullaby.brush.display_mode", 0));
	set_default_texture_pixel_density(s.get_value("lullaby.pencil.texture_pixel_density", 1.0));
	auto_save_pencil_styles_ = s.get_value("lullaby.pencil.auto_save_styles", true);
	set_default_pencil_opacity(s.get_value("lullaby.pencil.default_opacity", 1.0));
	set_default_bitmap_canvas_percent(s.get_value("lullaby.bitmap.default_canvas_percent", 100.0));
}

void
BrushManager::save_to_settings() const
{
	Settings& s = synfigapp::Main::settings();
	s.set_value("lullaby.stabilizer.mode", static_cast<int>(stabilizer_.mode));
	s.set_value("lullaby.stabilizer.distance", stabilizer_.distance);
	s.set_value("lullaby.pressure.preset", static_cast<int>(pressure_curve_.preset));
	s.set_value("lullaby.pressure.cp1_x", pressure_curve_.cp1_x);
	s.set_value("lullaby.pressure.cp1_y", pressure_curve_.cp1_y);
	s.set_value("lullaby.pressure.cp2_x", pressure_curve_.cp2_x);
	s.set_value("lullaby.pressure.cp2_y", pressure_curve_.cp2_y);
	s.set_value("lullaby.pressure.min_out", pressure_curve_.min_output);
	s.set_value("lullaby.pressure.max_out", pressure_curve_.max_output);
	s.set_value("lullaby.draw.option_mode", static_cast<int>(draw_option_));
	s.set_value("lullaby.brush.display_mode", static_cast<int>(display_mode_));
	s.set_value("lullaby.pencil.texture_pixel_density", default_texture_pixel_density_);
	s.set_value("lullaby.pencil.auto_save_styles", auto_save_pencil_styles_);
	s.set_value("lullaby.pencil.default_opacity", default_pencil_opacity_);
	s.set_value("lullaby.bitmap.default_canvas_percent", default_bitmap_canvas_percent_);
}

/* === PencilEditEngine ==================================================== */

static bool read_bline_from_layer(const Layer::Handle& layer, const Time& t, std::vector<BLinePoint>& out_pts, bool& out_loop)
{
	if (!layer)
		return false;
	const Layer::DynamicParamList& dyn = layer->dynamic_param_list();
	Layer::DynamicParamList::const_iterator it = dyn.find("bline");
	ValueBase vb;
	if (it != dyn.end() && it->second)
		vb = (*it->second)(t);
	else
		vb = layer->get_param("bline");

	if (vb.get_type() != type_list)
		return false;
	out_pts = vb.get_list_of(BLinePoint());
	out_loop = vb.get_loop();
	return !out_pts.empty();
}

static bool write_bline_to_layer(
	const etl::handle<CanvasInterface>& ci,
	const Layer::Handle& layer,
	const std::vector<BLinePoint>& pts,
	bool loop)
{
	if (!layer)
		return false;

	ValueBase vb;
	vb.set_list_of(pts);
	vb.set_loop(loop);

	if (ci && ci->get_instance()) {
		ValueNode_BLine::Handle bline_vn = ValueNode_BLine::create(vb);
		Action::Handle act = Action::create("LayerParamConnect");
		if (act) {
			act->set_param("canvas", layer->get_canvas());
			act->set_param("canvas_interface", ci);
			act->set_param("layer", layer);
			act->set_param("param", String("bline"));
			act->set_param("value_node", ValueNode::Handle(bline_vn));
			if (act->is_ready() && ci->get_instance()->perform_action(act))
				return true;
		}
	}

	layer->disconnect_dynamic_param("bline");
	const bool ok = layer->set_param("bline", vb);
	if (ci && ok)
		ci->signal_layer_param_changed()(layer, "bline");
	return ok;
}

int
PencilEditEngine::batch_edit_pencil_lines(
	const etl::handle<CanvasInterface>& ci,
	const std::vector<Layer::Handle>& layers,
	const EditPencilLinesParams& params)
{
	if (layers.empty())
		return 0;

	std::unique_ptr<Action::PassiveGrouper> group;
	if (ci && ci->get_instance())
		group.reset(new Action::PassiveGrouper(ci->get_instance().get(), _("Edit Pencil Lines")));

	const Time t = ci ? ci->get_time() : Time(0);
	int edited = 0;

	for (size_t i = 0; i < layers.size(); ++i) {
		const Layer::Handle& layer = layers[i];
		if (!layer)
			continue;
		const String lname = layer->get_name();
		const bool is_textured = (lname == "lullaby_textured_outline");
		const bool is_outline = is_textured || (lname == "outline") || (lname == "advanced_outline");
		if (!is_outline)
			continue;

		auto set_p = [&](const String& name, const ValueBase& val) {
			if (ci)
				ci->change_value(ValueDesc(layer, name), val);
			else
				layer->set_param(name, val);
		};

		if (params.set_width)
			set_p("width", ValueBase(Real(std::max(1e-4, params.width))));
		if (params.set_opacity)
			set_p("amount", ValueBase(Real(clamp01(params.opacity))));
		if (is_textured && params.set_min_max_size) {
			set_p("min_size", ValueBase(Real(std::max(0.0, params.min_size))));
			set_p("max_size", ValueBase(Real(std::max(params.min_size, params.max_size))));
		}
		if (is_textured && params.set_tip && !params.tip_id.empty()) {
			if (const BrushTipEntry* tip = BrushManager::instance().find_tip(params.tip_id)) {
				if (!tip->filename.empty()) {
					set_p("brush_preset", ValueBase(int(5)));
					set_p("tip_filename", ValueBase(tip->filename));
				} else {
					set_p("brush_preset", ValueBase(int(tip->procedural_preset)));
					set_p("tip_filename", ValueBase(String()));
				}
			}
		}
		if (params.set_stencil) {
			std::vector<BLinePoint> pts;
			bool loop = false;
			if (read_bline_from_layer(layer, t, pts, loop)) {
				const double mn = params.set_min_max_size ? params.min_size : 0.1;
				const double mx = params.set_min_max_size ? params.max_size : 1.0;
				StrokeSmoother::apply_pencil_stencil(pts, params.stencil, mn, mx);
				write_bline_to_layer(ci, layer, pts, loop);
			}
		}
		if (is_textured && params.set_paper_texture) {
			set_p("paper_texture_filename", ValueBase(params.paper_texture));
			set_p("paper_scale", ValueBase(Real(std::max(0.1, params.paper_scale))));
		}
		if (is_textured && params.set_animate_texture) {
			set_p("animate_texture", ValueBase(bool(params.animate_texture)));
			set_p("texture_offset_type", ValueBase(int(params.texture_offset_type)));
			set_p("seed", ValueBase(int(params.texture_seed)));
		}
		++edited;
	}
	return edited;
}

bool
PencilEditEngine::retouch_bline_layer(
	const etl::handle<CanvasInterface>& ci,
	const Layer::Handle& layer,
	const Point& center,
	double retouch_radius,
	PencilRetouchMode mode,
	double strength,
	double target_width,
	double control_points_smoothing,
	double pen_pressure)
{
	if (!layer || retouch_radius <= 1e-6)
		return false;

	const Time t = ci ? ci->get_time() : Time(0);
	std::vector<BLinePoint> pts;
	bool loop = false;
	if (!read_bline_from_layer(layer, t, pts, loop))
		return false;

	const Point origin = layer->get_param("origin").get(Point());
	const double r2 = retouch_radius * retouch_radius;
	const double eff_strength = std::max(0.01, strength) * clamp01(pen_pressure);
	const double cp_smooth = clamp01(control_points_smoothing);

	std::vector<BLinePoint> out = pts;
	bool modified = false;

	for (size_t i = 0; i < pts.size(); ++i) {
		const Point world_v = pts[i].get_vertex() + origin;
		const double d2 = (world_v - center).mag_squared();
		if (d2 >= r2)
			continue;
		const double falloff = (r2 - d2) / r2;
		double w = static_cast<double>(pts[i].get_width());

		if (mode == RETOUCH_INCREASE) {
			w += eff_strength * falloff;
		} else if (mode == RETOUCH_DECREASE) {
			w = std::max(0.02, w - eff_strength * falloff);
		} else if (mode == RETOUCH_REPLACE) {
			const double tw = std::max(0.02, target_width);
			const double blend = clamp01(eff_strength * falloff);
			w = w * (1.0 - blend) + tw * blend;
		} else if (mode == RETOUCH_SMOOTH) {
			double sum = w;
			int cnt = 1;
			if (i > 0) { sum += pts[i - 1].get_width(); ++cnt; }
			if (i + 1 < pts.size()) { sum += pts[i + 1].get_width(); ++cnt; }
			const double avg = sum / static_cast<double>(cnt);
			const double blend = clamp01(eff_strength * falloff);
			w = w * (1.0 - blend) + avg * blend;
		}
		out[i].set_width(static_cast<float>(std::max(0.02, w)));
		modified = true;

		if (cp_smooth > 1e-4 && i > 0 && i + 1 < pts.size()) {
			const Point avg_pos = (pts[i - 1].get_vertex() + pts[i + 1].get_vertex()) * 0.5;
			const double pb = clamp01(cp_smooth * falloff * 0.5);
			out[i].set_vertex(pts[i].get_vertex() * (1.0 - pb) + avg_pos * pb);
		}
	}

	if (!modified)
		return false;

	std::unique_ptr<Action::PassiveGrouper> group;
	if (ci && ci->get_instance())
		group.reset(new Action::PassiveGrouper(ci->get_instance().get(), _("Pencil Retouch")));
	return write_bline_to_layer(ci, layer, out, loop);
}

bool
PencilEditEngine::pump_deflate_pencil_pressure(
	const etl::handle<CanvasInterface>& ci,
	const Layer::Handle& layer,
	double factor,
	const Point& center,
	double radius)
{
	if (!layer || factor <= 0.0)
		return false;
	const Time t = ci ? ci->get_time() : Time(0);
	std::vector<BLinePoint> pts;
	bool loop = false;
	if (!read_bline_from_layer(layer, t, pts, loop))
		return false;

	const Point origin = layer->get_param("origin").get(Point());
	const bool localized = (radius > 1e-6);
	const double r2 = radius * radius;
	bool modified = false;

	for (size_t i = 0; i < pts.size(); ++i) {
		double weight = 1.0;
		if (localized) {
			const double d2 = ((pts[i].get_vertex() + origin) - center).mag_squared();
			if (d2 >= r2)
				continue;
			weight = (r2 - d2) / r2;
		}
		const double w = static_cast<double>(pts[i].get_width());
		const double target = std::max(0.02, w * factor);
		pts[i].set_width(static_cast<float>(w + (target - w) * weight));
		modified = true;
	}

	if (!modified)
		return false;

	std::unique_ptr<Action::PassiveGrouper> group;
	if (ci && ci->get_instance()) {
		group.reset(new Action::PassiveGrouper(
			ci->get_instance().get(),
			factor >= 1.0 ? _("Pump Pencil Pressure") : _("Deflate Pencil Pressure") ));
	}
	return write_bline_to_layer(ci, layer, pts, loop);
}

bool
PencilEditEngine::distort_stroke_quad(
	const etl::handle<CanvasInterface>& ci,
	const Layer::Handle& layer,
	const Point src_quad[4],
	const Point dst_quad[4],
	bool perspective)
{
	if (!layer)
		return false;
	const Time t = ci ? ci->get_time() : Time(0);
	std::vector<BLinePoint> pts;
	bool loop = false;
	if (!read_bline_from_layer(layer, t, pts, loop))
		return false;

	double H[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
	const bool has_H = perspective ? solve_homography(src_quad, dst_quad, H) : false;
	const Point origin = layer->get_param("origin").get(Point());

	for (size_t i = 0; i < pts.size(); ++i) {
		const Point v_world = pts[i].get_vertex() + origin;
		const Point v_new = map_quad_point(v_world, src_quad, dst_quad, perspective, H, has_H);

		// Transform tangents via finite difference around vertex
		const Vector t1 = pts[i].get_tangent1();
		const Vector t2 = pts[i].get_tangent2();
		const Point p1_new = map_quad_point(v_world + t1 * 0.25, src_quad, dst_quad, perspective, H, has_H);
		const Point p2_new = map_quad_point(v_world + t2 * 0.25, src_quad, dst_quad, perspective, H, has_H);

		pts[i].set_vertex(v_new - origin);
		pts[i].set_tangent1((p1_new - v_new) * 4.0);
		pts[i].set_tangent2((p2_new - v_new) * 4.0);
	}

	std::unique_ptr<Action::PassiveGrouper> group;
	if (ci && ci->get_instance())
		group.reset(new Action::PassiveGrouper(ci->get_instance().get(), _("Distort Textured Stroke")));
	return write_bline_to_layer(ci, layer, pts, loop);
}
