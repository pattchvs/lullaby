/* === L U L L A B Y ======================================================= */
/*!	\file mod_lullaby_nodes/lullaby_effect_tasks.h
**	\brief Deterministic Cobra software tasks for T6.6 Effects Library.
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifndef __LULLABY_EFFECT_TASKS_H
#define __LULLABY_EFFECT_TASKS_H

#include <synfig/color.h>
#include <synfig/vector.h>
#include <synfig/rendering/task.h>
#include <synfig/rendering/common/task/taskpixelprocessor.h>

#include <vector>

namespace synfig {

enum LullabyNoiseType {
	LULLABY_NOISE_PERLIN      = 0,
	LULLABY_NOISE_SIMPLEX     = 1,
	LULLABY_NOISE_SINUSOIDAL  = 2,
	LULLABY_NOISE_SUB_SCALING = 3,
	LULLABY_NOISE_ROCKY       = 4,
	LULLABY_NOISE_SMALL_BUMPS = 5
};

enum LullabyColourOverrideMode {
	LULLABY_COV_RGBA            = 0,
	LULLABY_COV_RGB_ONLY        = 1,
	LULLABY_COV_ALPHA_ONLY      = 2,
	LULLABY_COV_RENDER_SELECTED = 3,
	LULLABY_COV_NOT_VISIBLE     = 4
};

//! Deterministic procedural fBm noise helper shared by Turbulence and Turbulent Noise.
//! Returns value in [-1, 1] (or [0, 1] when normalized=true).
float lullaby_eval_noise(
	float x, float y, float evolution,
	int noise_type, int seed, int complexity,
	float gain, float sub_scaling, bool normalized = false);

// 1. Turbulence (image distortion via 6 procedural noise types)
class TaskNodeTurbulence : public rendering::Task
{
public:
	typedef etl::handle<TaskNodeTurbulence> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	int noise_type;
	Real amount;
	Real frequency;
	Vector offset;
	int seed;
	Real evolution;
	int complexity;
	Real gain;
	Real sub_scaling;

	TaskNodeTurbulence():
		noise_type(LULLABY_NOISE_PERLIN), amount(0.12), frequency(2.0),
		offset(0.0, 0.0), seed(1), evolution(0.0), complexity(3),
		gain(0.5), sub_scaling(2.0) {}

	Rect calc_bounds() const override;
	void set_coords_sub_tasks() override;
};

// 2. Turbulent Noise (procedural 2D texture generator)
class TaskNodeTurbulentNoise : public rendering::Task
{
public:
	typedef etl::handle<TaskNodeTurbulentNoise> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	int noise_type;
	Real frequency;
	Vector offset;
	int seed;
	Real evolution;
	int complexity;
	Real gain;
	Real sub_scaling;
	Color color_a;
	Color color_b;
	Real opacity;

	TaskNodeTurbulentNoise():
		noise_type(LULLABY_NOISE_PERLIN), frequency(2.5), offset(0.0, 0.0),
		seed(1), evolution(0.0), complexity(4), gain(0.5), sub_scaling(2.0),
		color_a(Color::black()), color_b(Color::white()), opacity(1.0) {}

	Rect calc_bounds() const override { return Rect::infinite(); }
};

// 3. Directional Blur (also powers Tone/Highlight Directional Blur & Falloff)
class TaskNodeDirectionalBlur : public rendering::Task
{
public:
	typedef etl::handle<TaskNodeDirectionalBlur> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	Real radius;
	Real angle_deg;
	Real falloff;

	TaskNodeDirectionalBlur(): radius(0.15), angle_deg(0.0), falloff(0.5) {}

	Rect calc_bounds() const override;
	void set_coords_sub_tasks() override;
};

// 4. Bloom luminance threshold + gamma extraction
class TaskNodeBloomExtract : public rendering::TaskPixelProcessor
{
public:
	typedef etl::handle<TaskNodeBloomExtract> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	float threshold;
	float gamma;
	bool greyscale_output;

	TaskNodeBloomExtract(): threshold(0.6f), gamma(1.0f), greyscale_output(false) {}
};

// 5. Colour-Scale (RGBA channel multipliers & offsets)
class TaskNodeColourScale : public rendering::TaskPixelProcessor
{
public:
	typedef etl::handle<TaskNodeColourScale> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	float scale_r, scale_g, scale_b, scale_a;
	float offset_r, offset_g, offset_b, offset_a;

	TaskNodeColourScale():
		scale_r(1.0f), scale_g(1.0f), scale_b(1.0f), scale_a(1.0f),
		offset_r(0.0f), offset_g(0.0f), offset_b(0.0f), offset_a(0.0f) {}
};

// 6. Brightness-Contrast / Contrast
class TaskNodeBrightnessContrast : public rendering::TaskPixelProcessor
{
public:
	typedef etl::handle<TaskNodeBrightnessContrast> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	float brightness;
	float contrast;
	float mid_point;

	TaskNodeBrightnessContrast(): brightness(0.0f), contrast(0.0f), mid_point(0.5f) {}
};

// 7. Gamma (RGB + per-channel R, G, B, A)
class TaskNodeGamma : public rendering::TaskPixelProcessor
{
public:
	typedef etl::handle<TaskNodeGamma> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	float gamma_rgb;
	float gamma_r;
	float gamma_g;
	float gamma_b;
	float gamma_a;

	TaskNodeGamma(): gamma_rgb(1.0f), gamma_r(1.0f), gamma_g(1.0f), gamma_b(1.0f), gamma_a(1.0f) {}
};

// 8. Greyscale
class TaskNodeGreyscale : public rendering::TaskPixelProcessor
{
public:
	typedef etl::handle<TaskNodeGreyscale> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	float amount;

	TaskNodeGreyscale(): amount(1.0f) {}
};

// 9. Hue-Saturation
class TaskNodeHueSaturation : public rendering::TaskPixelProcessor
{
public:
	typedef etl::handle<TaskNodeHueSaturation> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	float hue_deg;
	float saturation;
	float lightness;
	bool colorize;

	TaskNodeHueSaturation(): hue_deg(0.0f), saturation(0.0f), lightness(0.0f), colorize(false) {}
};

// 10. Colour-Curves & Colour-Levels
class TaskNodeColourCurves : public rendering::TaskPixelProcessor
{
public:
	typedef etl::handle<TaskNodeColourCurves> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	float in_black;
	float in_white;
	float midtone;
	float out_black;
	float out_white;
	float gamma_r;
	float gamma_g;
	float gamma_b;

	TaskNodeColourCurves():
		in_black(0.0f), in_white(1.0f), midtone(0.5f),
		out_black(0.0f), out_white(1.0f),
		gamma_r(1.0f), gamma_g(1.0f), gamma_b(1.0f) {}
};

// 11. Grain (film grain with Noise, Smooth, Seed, Random at Each Frame)
class TaskNodeGrain : public rendering::TaskPixelProcessor
{
public:
	typedef etl::handle<TaskNodeGrain> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	float noise_amount;
	float smooth;
	int seed;
	int frame_salt;

	TaskNodeGrain(): noise_amount(0.15f), smooth(0.0f), seed(1), frame_salt(0) {}
};

// 12. Gradient generator (Linear & Radial)
class TaskNodeGradient : public rendering::Task
{
public:
	typedef etl::handle<TaskNodeGradient> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	int gradient_type; // 0 = Linear, 1 = Radial
	Point point_a;
	Point point_b;
	Color color_a;
	Color color_b;
	Real opacity;

	TaskNodeGradient():
		gradient_type(0), point_a(-2.0, 0.0), point_b(2.0, 0.0),
		color_a(Color::black()), color_b(Color::white()), opacity(1.0) {}

	Rect calc_bounds() const override { return Rect::infinite(); }
};

// 13. Grid generator (renderable procedural grid)
class TaskNodeGrid : public rendering::Task
{
public:
	typedef etl::handle<TaskNodeGrid> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	Real grid_size;
	Real line_width;
	int subdivisions;
	Color line_color;
	Color bg_color;
	Real opacity;

	TaskNodeGrid():
		grid_size(0.5), line_width(0.02), subdivisions(1),
		line_color(Color(0.2f, 0.2f, 0.2f, 1.0f)),
		bg_color(Color(0.0f, 0.0f, 0.0f, 0.0f)),
		opacity(1.0) {}

	Rect calc_bounds() const override { return Rect::infinite(); }
};

// 14. Motion Trail compositor (Motion Blur & Motion-Blur-Legacy)
class TaskNodeMotionTrail : public rendering::Task
{
public:
	typedef etl::handle<TaskNodeMotionTrail> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	std::vector<float> weights;
	bool mirror_edges;

	TaskNodeMotionTrail(): mirror_edges(false) {}

	Rect calc_bounds() const override;
	void set_coords_sub_tasks() override;
};

// 15. Cross Dissolve & Fade
class TaskNodeCrossDissolve : public rendering::Task
{
public:
	typedef etl::handle<TaskNodeCrossDissolve> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	float mix;      // 0 = 100% A, 1 = 100% B (or faded out)
	int fade_mode;  // 0 = Cross Dissolve, 1 = Fade In, 2 = Fade Out, 3 = Dip to Color
	Color dip_color;

	TaskNodeCrossDissolve(): mix(0.5f), fade_mode(0), dip_color(Color::black()) {}

	Rect calc_bounds() const override;
	void set_coords_sub_tasks() override;
};

// 16. Animated Matte Generator with inner/outer contour feather gradient
struct AnimatedMatteVertex {
	Real x;
	Real y;
	Real feather;
};

class TaskNodeAnimatedMatte : public rendering::Task
{
public:
	typedef etl::handle<TaskNodeAnimatedMatte> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	std::vector<AnimatedMatteVertex> vertices;
	Real feather_inner;
	Real feather_outer;
	Real opacity;
	bool inverted;
	Color color;

	TaskNodeAnimatedMatte():
		feather_inner(0.0), feather_outer(0.15), opacity(1.0),
		inverted(false), color(Color::white()) {}

	Rect calc_bounds() const override;
};

// 17. 2D Volume Light Shading (bevel normal from alpha heightfield)
class TaskNodeLightShading : public rendering::Task
{
public:
	typedef etl::handle<TaskNodeLightShading> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	Point light_pos;
	Real elevation;
	Real radius;
	Real intensity;
	Real opacity;
	Color light_color;

	TaskNodeLightShading():
		light_pos(1.5, 1.5), elevation(0.5), radius(0.15),
		intensity(0.75), opacity(1.0), light_color(Color(1.0f, 0.96f, 0.88f, 1.0f)) {}

	Rect calc_bounds() const override;
	void set_coords_sub_tasks() override;
};

// 18. Drawing Antialiasing Quality & Exponent
class TaskNodeDrawingAA : public rendering::TaskPixelProcessor
{
public:
	typedef etl::handle<TaskNodeDrawingAA> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	int aa_quality;    // 0 = Low (hard), 1 = Medium Low, 2 = Medium, 3 = High
	float aa_exponent; // 1.0 = neutral

	TaskNodeDrawingAA(): aa_quality(2), aa_exponent(1.0f) {}
};

// 19. Tone / Highlight Use Matte Colour modulator (tints silhouette with matte RGB)
class TaskNodeMatteTint : public rendering::Task
{
public:
	typedef etl::handle<TaskNodeMatteTint> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	bool inverted;

	TaskNodeMatteTint(): inverted(false) {}

	Rect calc_bounds() const override;
	void set_coords_sub_tasks() override;
};

// 20. Quadmap (4-corner projective homography perspective warp, T6.7)
class TaskNodeQuadmap : public rendering::Task
{
public:
	typedef etl::handle<TaskNodeQuadmap> Handle;
	SYNFIG_EXPORT static Token token;
	Token::Handle get_token() const override { return token.handle(); }

	Point src_tl, src_tr, src_bl, src_br;
	Point dst_tl, dst_tr, dst_bl, dst_br;
	bool use_src_bounds;

	TaskNodeQuadmap():
		src_tl(-2.0, 2.0), src_tr(2.0, 2.0), src_bl(-2.0, -2.0), src_br(2.0, -2.0),
		dst_tl(-2.0, 2.0), dst_tr(2.0, 2.0), dst_bl(-2.0, -2.0), dst_br(2.0, -2.0),
		use_src_bounds(true) {}

	Rect calc_bounds() const override;
	void set_coords_sub_tasks() override;
};

} // namespace synfig

#endif // __LULLABY_EFFECT_TASKS_H
