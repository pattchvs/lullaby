/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/paintbucket.cpp
**	\brief Paint areas closed by the lines of a Node View drawing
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

#include "paintbucket.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include <synfig/canvas.h>
#include <synfig/context.h>
#include <synfig/layers/layer_pastecanvas.h>
#include <synfig/localization.h>
#include <synfig/rendering/common/task/tasktransformation.h>
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/surface.h>
#include <synfig/valuenodes/valuenode_bline.h>

#include "action.h"
#include "artlayers.h"
#include "canvasinterface.h"
#include "instance.h"
#include "value_desc.h"

#endif

using namespace synfig;
using namespace synfigapp;

namespace {

typedef std::vector<unsigned char> Mask;
typedef PaintBucket::Points Points;

const int RASTER_SIZE = 1600;       // longest side of the picture of the lines
const float WALL_ALPHA = 0.3f;      // line pixels with less than this are empty
const Real FIT_ERROR = 0.7;         // pixels
const Real MIN_HOLE = 16.0;         // pixels of area

// --- Area -------------------------------------------------------------------

//! Squared distance to the closest wall, one axis at a time (Felzenszwalb and Huttenlocher).
std::vector<float> wall_distance(const Mask& walls, int w, int h)
{
	const float far = 1e12f;
	std::vector<float> d(walls.size());
	for (size_t i = 0; i < d.size(); ++i)
		d[i] = walls[i] ? 0.f : far;

	const int longest = std::max(w, h);
	std::vector<double> f(longest), z(longest + 1);
	std::vector<int> v(longest);
	auto pass = [&](float* data, int count, int step) {
		for (int i = 0; i < count; ++i)
			f[i] = data[i*step];
		int k = 0;
		v[0] = 0;
		z[0] = -std::numeric_limits<double>::infinity();
		z[1] = std::numeric_limits<double>::infinity();
		for (int q = 1; q < count; ++q) {
			double s;
			while (true) {
				s = ((f[q] + double(q)*q) - (f[v[k]] + double(v[k])*v[k]))/(2.0*(q - v[k]));
				if (s > z[k])
					break;
				--k;
			}
			v[++k] = q;
			z[k] = s;
			z[k + 1] = std::numeric_limits<double>::infinity();
		}
		k = 0;
		for (int q = 0; q < count; ++q) {
			while (z[k + 1] < q)
				++k;
			data[q*step] = float(double(q - v[k])*(q - v[k]) + f[v[k]]);
		}
	};
	for (int x = 0; x < w; ++x)
		pass(&d[x], h, w);
	for (int y = 0; y < h; ++y)
		pass(&d[size_t(y)*w], w, 1);
	return d;
}

enum { NONE = 0, AREA = 1, OTHER = 2 };

//! Call `visit` with the index of each of the four neighbours.
template<typename F>
void for_neighbours(int i, int w, int h, const F& visit)
{
	const int x = i%w, y = i/w;
	if (x > 0)     visit(i - 1);
	if (x < w - 1) visit(i + 1);
	if (y > 0)     visit(i - w);
	if (y < h - 1) visit(i + w);
}

//! Mark what can be reached from `start` without coming closer than `radius` to a wall. False when it is open.
bool flood(const std::vector<float>& distance, int w, int h, int start, Real radius, Mask& label)
{
	const float limit = float(radius*radius);
	label.assign(distance.size(), NONE);
	if (distance[start] <= limit)
		return false;
	std::vector<int> stack(1, start);
	label[start] = AREA;
	while (!stack.empty()) {
		const int i = stack.back();
		stack.pop_back();
		const int x = i%w, y = i/w;
		if (x == 0 || y == 0 || x == w - 1 || y == h - 1)
			return false;
		for_neighbours(i, w, h, [&](int n) {
			if (!label[n] && distance[n] > limit) {
				label[n] = AREA;
				stack.push_back(n);
			}
		});
	}
	return true;
}

//! Labels grow at the same speed and stop where they meet.
void grow(Mask& label, int w, int h, const Mask* walls)
{
	std::vector<int> front, next;
	for (size_t i = 0; i < label.size(); ++i)
		if (label[i])
			front.push_back(int(i));
	while (!front.empty()) {
		next.clear();
		for (int i : front)
			for_neighbours(i, w, h, [&](int n) {
				if (!label[n] && !(walls && (*walls)[n])) {
					label[n] = label[i];
					next.push_back(n);
				}
			});
		front.swap(next);
	}
}

// --- Outline ----------------------------------------------------------------

//! Closed outlines of the area, through the middle of the pixel edges. Holes turn the other way.
std::vector<Points> trace_outlines(const Mask& label, int w, int h)
{
	auto inside = [&](int x, int y) {
		return x >= 0 && y >= 0 && x < w && y < h && label[size_t(y)*w + x] == AREA;
	};
	// East, south, west and north, with the area on the right hand.
	static const int dx[] = { 1, 0, -1, 0 }, dy[] = { 0, 1, 0, -1 };
	static const int right_x[] = { 0, -1, -1, 0 }, right_y[] = { 0, 0, -1, -1 };
	static const int left_x[] = { 0, 0, -1, -1 }, left_y[] = { -1, 0, 0, -1 };

	std::vector<Points> outlines;
	Mask visited(label.size(), 0);
	for (int sy = 0; sy < h; ++sy)
		for (int sx = 0; sx < w; ++sx) {
			if (visited[size_t(sy)*w + sx] || !inside(sx, sy) || inside(sx, sy - 1))
				continue;
			Points points;
			int x = sx, y = sy, d = 0;
			do {
				if (d == 0)
					visited[size_t(y)*w + x] = 1;
				points.push_back(Vector(x + 0.5*dx[d], y + 0.5*dy[d]));
				x += dx[d];
				y += dy[d];
				if (!inside(x + right_x[d], y + right_y[d]))
					d = (d + 1)%4;
				else if (inside(x + left_x[d], y + left_y[d]))
					d = (d + 3)%4;
			} while (x != sx || y != sy || d != 0);
			outlines.push_back(points);
		}
	return outlines;
}

Real signed_area(const Points& p)
{
	Real area = 0.0;
	for (size_t i = 0; i < p.size(); ++i) {
		const Vector& a = p[i];
		const Vector& b = p[(i + 1)%p.size()];
		area += a[0]*b[1] - a[1]*b[0];
	}
	return area*0.5;
}

//! Take away the steps of the pixels.
void smooth(Points& p)
{
	const size_t n = p.size();
	for (int pass = 0; pass < 2; ++pass) {
		const Points q = p;
		for (size_t i = 0; i < n; ++i)
			p[i] = q[(i + n - 1)%n]*0.25 + q[i]*0.5 + q[(i + 1)%n]*0.25;
	}
}

Vector unit(const Vector& v)
{
	const Real mag = v.mag();
	return mag > 1e-9 ? v/mag : Vector(0.0, 0.0);
}

//! Fit cubic curves to the points from `first` to `last` (Schneider). The last vertex of `out` is the start.
void fit_curve(const Points& p, size_t first, size_t last, const Vector& t1, const Vector& t2, std::vector<BLinePoint>& out)
{
	const Vector a = p[first], b = p[last];
	const size_t count = last - first;
	Real len1 = (b - a).mag()/3.0, len2 = len1;
	size_t split = first + count/2;

	if (count > 2) {
		std::vector<Real> u(count + 1, 0.0);
		for (size_t i = 1; i <= count; ++i)
			u[i] = u[i - 1] + (p[first + i] - p[first + i - 1]).mag();
		const Real length = u[count];
		for (Real& value : u)
			value /= std::max(length, Real(1e-9));

		Real worst = 0.0;
		for (int attempt = 0; attempt < 4; ++attempt) {
			Real c00 = 0.0, c01 = 0.0, c11 = 0.0, x0 = 0.0, x1 = 0.0;
			for (size_t i = 0; i <= count; ++i) {
				const Real t = u[i], s = 1.0 - t;
				const Vector a1 = t1*(3.0*s*s*t), a2 = t2*(3.0*s*t*t);
				const Vector rest = p[first + i] - a*(s*s*s + 3.0*s*s*t) - b*(3.0*s*t*t + t*t*t);
				c00 += a1*a1; c01 += a1*a2; c11 += a2*a2;
				x0 += a1*rest; x1 += a2*rest;
			}
			const Real det = c00*c11 - c01*c01;
			len1 = len2 = length/3.0;
			if (std::fabs(det) > 1e-9) {
				const Real l1 = (x0*c11 - x1*c01)/det, l2 = (c00*x1 - c01*x0)/det;
				if (l1 > length*0.01 && l2 > length*0.01 && l1 < length*2.0 && l2 < length*2.0)
					{ len1 = l1; len2 = l2; }
			}

			const Vector c1 = a + t1*len1, c2 = b + t2*len2;
			worst = 0.0;
			for (size_t i = 1; i < count; ++i) {
				const Real t = u[i], s = 1.0 - t;
				const Vector q = a*(s*s*s) + c1*(3.0*s*s*t) + c2*(3.0*s*t*t) + b*(t*t*t);
				const Vector d1 = ((c1 - a)*(s*s) + (c2 - c1)*(2.0*s*t) + (b - c2)*(t*t))*3.0;
				const Vector d2 = ((c2 - c1*2.0 + a)*s + (b - c2*2.0 + c1)*t)*6.0;
				const Vector off = q - p[first + i];
				if (off.mag() > worst) {
					worst = off.mag();
					split = first + i;
				}
				const Real bottom = d1*d1 + off*d2;
				if (std::fabs(bottom) > 1e-9)
					u[i] = std::max(Real(0.0), std::min(Real(1.0), t - (off*d1)/bottom));
			}
			if (worst <= FIT_ERROR)
				break;
		}
		if (worst > FIT_ERROR) {
			const size_t reach = std::min(size_t(3), std::min(split - first, last - split));
			const Vector t = unit(p[split - reach] - p[split + reach]);
			fit_curve(p, first, split, t1, t, out);
			fit_curve(p, split, last, -t, t2, out);
			return;
		}
	}

	out.back().set_tangent2(t1*(len1*3.0));
	BLinePoint end;
	end.set_width(1.0);
	end.set_split_tangent_both(true);
	end.set_vertex(b);
	end.set_tangent1(t2*(-len2*3.0));
	end.set_tangent2(Vector(0.0, 0.0));
	out.push_back(end);
}

std::vector<BLinePoint> fit_outline(Points p)
{
	smooth(p);
	const size_t n = p.size();
	const size_t reach = std::max(size_t(1), std::min(size_t(6), n/8));

	// Corners: the sharpest point of each turn of more than 50 degrees.
	std::vector<Real> turn(n);
	for (size_t i = 0; i < n; ++i)
		turn[i] = unit(p[i] - p[(i + n - reach)%n])*unit(p[(i + reach)%n] - p[i]);
	std::vector<size_t> corners;
	for (size_t i = 0; i < n; ++i) {
		bool sharpest = turn[i] < 0.64;
		for (size_t k = 1; k <= reach && sharpest; ++k)
			sharpest = turn[i] <= turn[(i + k)%n] && turn[i] < turn[(i + n - k)%n];
		if (sharpest)
			corners.push_back(i);
	}

	const bool round = corners.empty();
	if (round)
		corners.push_back(0);
	std::rotate(p.begin(), p.begin() + corners.front(), p.end());
	const size_t shift = corners.front();
	for (size_t& corner : corners)
		corner -= shift;
	corners.push_back(n);
	p.push_back(p.front());

	std::vector<BLinePoint> curve(1);
	curve[0].set_width(1.0);
	curve[0].set_split_tangent_both(true);
	curve[0].set_vertex(p[0]);
	for (size_t i = 1; i < corners.size(); ++i) {
		const size_t first = corners[i - 1], last = corners[i];
		const size_t step = std::max(size_t(1), std::min(size_t(3), last - first));
		Vector t1 = unit(p[first + step] - p[first]);
		Vector t2 = unit(p[last - step] - p[last]);
		if (round) {
			t1 = unit(p[step] - p[n - step]);
			t2 = -t1;
		}
		fit_curve(p, first, last, t1, t2, curve);
	}
	curve.front().set_tangent1(curve.back().get_tangent1());
	curve.pop_back();
	return curve;
}

//! Join a hole to the outline with a double edge, which adds no area.
void join_hole(std::vector<BLinePoint>& outline, std::vector<std::vector<BLinePoint> >& holes)
{
	// The closest hole first, so that the edge crosses nothing.
	size_t best = 0, from = 0, to = 0;
	Real best_distance = std::numeric_limits<Real>::max();
	for (size_t k = 0; k < holes.size(); ++k)
		for (size_t i = 0; i < outline.size(); ++i)
			for (size_t j = 0; j < holes[k].size(); ++j) {
				const Real distance = (outline[i].get_vertex() - holes[k][j].get_vertex()).mag_squared();
				if (distance < best_distance)
					{ best_distance = distance; best = k; from = i; to = j; }
			}

	std::vector<BLinePoint> hole = holes[best];
	holes.erase(holes.begin() + best);
	std::rotate(hole.begin(), hole.begin() + to, hole.end());
	hole.push_back(hole.front());
	hole.front().set_tangent1(Vector(0.0, 0.0));
	hole.back().set_tangent2(Vector(0.0, 0.0));
	BLinePoint back = outline[from];
	back.set_tangent1(Vector(0.0, 0.0));
	hole.push_back(back);
	outline[from].set_tangent2(Vector(0.0, 0.0));
	outline.insert(outline.begin() + from + 1, hole.begin(), hole.end());
}

// --- Drawing ----------------------------------------------------------------

Canvas::Handle sub_canvas(const Layer::Handle& layer)
{
	Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(layer);
	return pc ? pc->get_sub_canvas() : Canvas::Handle();
}

//! Add to `walls` what an art group shows inside `window`.
bool add_walls(const Layer::Handle& group, const Rect& window, int w, int h, Mask& walls)
{
	rendering::Task::Handle task = sub_canvas(group)->get_context(ContextParams()).build_rendering_task();
	if (!task)
		return true;
	Matrix flip; // the first row is the top
	flip.m11 = -1.0;
	flip.m21 = window.miny + window.maxy;
	rendering::TaskTransformationAffine::Handle transformation(new rendering::TaskTransformationAffine());
	transformation->transformation->matrix =
		flip*Layer_PasteCanvas::Handle::cast_dynamic(group)->get_summary_transformation().get_matrix();
	transformation->sub_task() = task;
	task = transformation;

	rendering::SurfaceResource::Handle surface = new rendering::SurfaceResource();
	surface->create(w, h);
	task->target_surface = surface;
	task->target_rect = RectInt(0, 0, w, h);
	task->source_rect = window;
	rendering::Renderer::Handle renderer = rendering::Renderer::get_renderer("software");
	if (!renderer)
		return false;
	rendering::Task::List list(1, task);
	if (!renderer->run(list))
		return false;

	std::vector<Color> pixels(size_t(w)*h);
	rendering::SurfaceResource::LockReadBase lock(surface);
	if (!lock.convert(rendering::Surface::Token::Handle(), false, true) || !lock.get_surface()->get_pixels(&pixels[0]))
		return false;
	for (size_t i = 0; i < pixels.size(); ++i)
		if (pixels[i].get_a() > WALL_ALPHA)
			walls[i] = 1;
	return true;
}

static bool is_invisible_boundary_stroke(const Layer::Handle& l)
{
	if (!l) return false;
	const String desc = l->get_description();
	return desc == "CloseGapStroke" || desc == "InvisibleStroke";
}

static bool is_line_layer(const Layer::Handle& l)
{
	if (!l) return false;
	const String n = l->get_name();
	return n == "outline" || n == "advanced_outline" || n == "lullaby_textured_outline";
}

static bool add_walls_with_invisibles(const Layer::Handle& group, const Rect& bounds, int w, int h, Mask& walls)
{
	Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(group);
	std::vector<std::pair<Layer::Handle, Real> > saved_amounts;
	if (pc && pc->get_sub_canvas()) {
		for (Canvas::const_iterator it = pc->get_sub_canvas()->begin(); it != pc->get_sub_canvas()->end(); ++it) {
			if (is_invisible_boundary_stroke(*it)) {
				saved_amounts.push_back(std::make_pair(*it, (*it)->get_param("amount").get(Real())));
				(*it)->set_param("amount", ValueBase(Real(1.0)));
			}
		}
	}
	const bool ok = add_walls(group, bounds, w, h, walls);
	for (size_t i = 0; i < saved_amounts.size(); ++i)
		saved_amounts[i].first->set_param("amount", ValueBase(saved_amounts[i].second));
	return ok;
}

static bool add_invisible_only_walls(const Layer::Handle& color_art_group, const Rect& bounds, int w, int h, Mask& walls)
{
	Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(color_art_group);
	if (!pc || !pc->get_sub_canvas())
		return true;
	bool has_any = false;
	std::vector<std::pair<Layer::Handle, bool> > saved_active;
	std::vector<std::pair<Layer::Handle, Real> > saved_amounts;
	for (Canvas::const_iterator it = pc->get_sub_canvas()->begin(); it != pc->get_sub_canvas()->end(); ++it) {
		const Layer::Handle& l = *it;
		if (!l) continue;
		if (is_invisible_boundary_stroke(l)) {
			has_any = true;
			saved_amounts.push_back(std::make_pair(l, l->get_param("amount").get(Real())));
			l->set_param("amount", ValueBase(Real(1.0)));
		} else {
			saved_active.push_back(std::make_pair(l, l->active()));
			l->set_active(false);
		}
	}
	bool ok = true;
	if (has_any)
		ok = add_walls(color_art_group, bounds, w, h, walls);
	for (size_t i = 0; i < saved_amounts.size(); ++i)
		saved_amounts[i].first->set_param("amount", ValueBase(saved_amounts[i].second));
	for (size_t i = 0; i < saved_active.size(); ++i)
		saved_active[i].first->set_active(saved_active[i].second);
	return ok;
}

} // anonymous namespace

std::vector<Points>
PaintBucket::trace_mask(const Mask& mask, int w, int h)
{
	std::vector<Points> outlines = trace_outlines(mask, w, h);
	for (Points& points : outlines)
		smooth(points);
	return outlines;
}

std::vector<BLinePoint>
PaintBucket::fit_closed(const Points& points)
{
	return fit_outline(points);
}

std::vector<BLinePoint>
PaintBucket::fit_open(const Points& p)
{
	std::vector<BLinePoint> curve;
	if (p.size() < 2)
		return curve;
	curve.resize(1);
	curve[0].set_width(1.0);
	curve[0].set_split_tangent_both(true);
	curve[0].set_vertex(p[0]);
	const size_t last = p.size() - 1, step = std::min(size_t(3), last);
	fit_curve(p, 0, last, unit(p[step] - p[0]), unit(p[last - step] - p[last]), curve);
	return curve;
}

void
PaintBucket::join_loops(std::vector<BLinePoint>& outline, std::vector<std::vector<BLinePoint> > loops)
{
	while (!loops.empty())
		join_hole(outline, loops);
}

std::vector<BLinePoint>
PaintBucket::trace_area(const Mask& walls, int w, int h, int x, int y, Real max_gap, Mask* out_area)
{
	std::vector<BLinePoint> outline;
	if (x < 0 || y < 0 || x >= w || y >= h || walls.size() != size_t(w)*h)
		return outline;
	const int start = y*w + x;
	const std::vector<float> distance = wall_distance(walls, w, h);

	// The smallest tolerance that closes the area changes its shape the least.
	Mask label;
	Real radius = 0.0;
	while (!flood(distance, w, h, start, radius, label)) {
		const Real next = std::min(max_gap*0.5, std::max(radius + 1.0, radius*1.35));
		if (next <= radius || distance[start] <= next*next)
			return outline;
		radius = next;
	}

	// Give the tight places back to the area that reaches them first, then share the lines.
	for (size_t i = 0; i < label.size(); ++i)
		if (!label[i] && distance[i] > radius*radius)
			label[i] = OTHER;
	grow(label, w, h, &walls);
	for (size_t i = 0; i < label.size(); ++i)
		if (!label[i] && !walls[i])
			label[i] = OTHER;
	grow(label, w, h, nullptr);

	std::vector<Points> outlines = trace_outlines(label, w, h);
	size_t outer = 0;
	for (size_t i = 1; i < outlines.size(); ++i)
		if (signed_area(outlines[i]) > signed_area(outlines[outer]))
			outer = i;
	if (outlines.empty() || outlines[outer].size() < 8)
		return outline;
	outline = fit_outline(outlines[outer]);
	std::vector<std::vector<BLinePoint> > holes;
	for (const Points& points : outlines)
		if (signed_area(points) < -MIN_HOLE)
			holes.push_back(fit_outline(points));
	while (!holes.empty())
		join_hole(outline, holes);

	if (out_area) {
		out_area->resize(label.size());
		for (size_t i = 0; i < label.size(); ++i)
			(*out_area)[i] = label[i] == AREA;
	}
	return outline;
}

PaintBucket::Result
PaintBucket::fill(CanvasInterface& canvas_interface, const Layer::Handle& drawing, const Point& point, Real max_gap, const Color& color)
{
	return fill_advanced(canvas_interface, drawing, point, max_gap, color, MODE_PAINT, false, true);
}

PaintBucket::Result
PaintBucket::fill_advanced(
	CanvasInterface& canvas_interface,
	const Layer::Handle& drawing,
	const Point& point,
	Real max_gap,
	const Color& color,
	PaintMode mode,
	bool paint_pencil_lines,
	bool keep_unpainted_zone)
{
	const std::vector<Layer::Handle> path = ArtLayers::path_to_exposure(drawing);
	if (path.empty())
		return FAILED;
	Canvas::Handle exposure = sub_canvas(path.back());

	std::vector<Layer::Handle> lines;
	Layer::Handle color_art;
	Rect bounds = Rect::zero();
	for (Canvas::const_iterator it = exposure->begin(); it != exposure->end(); ++it) {
		Layer_PasteCanvas::Handle group = Layer_PasteCanvas::Handle::cast_dynamic(*it);
		if (!group || !group->active() || !group->get_sub_canvas())
			continue;
		if (group->get_description() == "ColorArt") {
			color_art = group;
			// Include bounds of invisible boundary strokes inside ColorArt
			for (Canvas::const_iterator cit = group->get_sub_canvas()->begin(); cit != group->get_sub_canvas()->end(); ++cit) {
				if (is_invisible_boundary_stroke(*cit)) {
					Rect r = (*cit)->get_bounding_rect();
					r = group->get_summary_transformation().transform_bounds(r);
					if (r.is_valid())
						bounds = bounds.is_valid() ? (bounds | r) : r;
				}
			}
		} else if ((group->get_description() == "LineArt" || group->get_description() == "Overlay") && !group->get_sub_canvas()->empty()) {
			Rect rect = group->get_sub_canvas()->get_context(ContextParams()).get_full_bounding_rect();
			rect = group->get_summary_transformation().transform_bounds(rect);
			bounds = (lines.empty() && !bounds.is_valid()) ? rect : (bounds | rect);
			lines.push_back(group);
		}
	}

	// 1. Check if clicking directly on a pencil / outline stroke in LineArt (Paint tool paints lines!)
	if (paint_pencil_lines && (mode == MODE_PAINT || mode == MODE_REPAINT)) {
		for (size_t i = 0; i < lines.size(); ++i) {
			Layer_PasteCanvas::Handle lg = Layer_PasteCanvas::Handle::cast_dynamic(lines[i]);
			if (!lg || !lg->get_sub_canvas()) continue;
			const Matrix mat = lg->get_summary_transformation().get_matrix();
			if (!mat.is_invertible()) continue;
			Layer::Handle hit_line = lg->get_sub_canvas()->find_layer(ContextParams(), mat.get_inverted().get_transformed(point));
			if (hit_line && is_line_layer(hit_line) && !is_invisible_boundary_stroke(hit_line)) {
				return canvas_interface.change_value(ValueDesc(hit_line, "color"), ValueBase(color))
					? LINE_PAINTED : FAILED;
			}
		}
	}

	// 2. Check existing painted shape in ColorArt under pointer
	Layer::Handle shape;
	Matrix to_color_art;
	if (color_art) {
		const Matrix matrix = Layer_PasteCanvas::Handle::cast_dynamic(color_art)->get_summary_transformation().get_matrix();
		if (matrix.is_invertible()) {
			to_color_art = matrix.get_inverted();
			Layer::Handle hit = sub_canvas(color_art)->find_layer(ContextParams(), to_color_art.get_transformed(point));
			if (hit && !is_invisible_boundary_stroke(hit))
				shape = hit;
		}
	}

	const bool shape_is_painted = shape && (shape->get_param("color").get(Color()).get_a() > 0.01f);

	// Handle Unpaint mode directly
	if (mode == MODE_UNPAINT) {
		if (!shape_is_painted)
			return IGNORED;
		if (keep_unpainted_zone) {
			Color transparent = shape->get_param("color").get(Color());
			transparent.set_a(0.0f);
			return canvas_interface.change_value(ValueDesc(shape, "color"), ValueBase(transparent))
				? UNPAINTED : FAILED;
		} else {
			Action::Handle act = Action::create("LayerRemove");
			if (act && canvas_interface.get_instance()) {
				act->set_param("canvas", shape->get_canvas());
				act->set_param("canvas_interface", etl::handle<CanvasInterface>(&canvas_interface));
				act->set_param("layer", shape);
				if (act->is_ready() && canvas_interface.get_instance()->perform_action(act))
					return UNPAINTED;
			}
			return FAILED;
		}
	}

	// Handle Repaint mode strictly: NEVER paint unpainted zones!
	if (mode == MODE_REPAINT) {
		if (!shape_is_painted)
			return IGNORED;
		return canvas_interface.change_value(ValueDesc(shape, "color"), ValueBase(color))
			? RECOLORED : FAILED;
	}

	// Handle Paint Unpainted: if area is already painted, leave it untouched!
	if (mode == MODE_PAINT_UNPAINTED && shape_is_painted)
		return IGNORED;

	auto recolor = [&]() -> Result {
		if (mode == MODE_PAINT_UNPAINTED && shape_is_painted)
			return IGNORED;
		return canvas_interface.change_value(ValueDesc(shape, "color"), ValueBase(color)) ? RECOLORED : FAILED;
	};

	// Endless layers in the line art must not make the lines too small.
	const RendDesc& desc = exposure->get_root()->rend_desc();
	const Real reach = 4.0*(desc.get_br() - desc.get_tl()).mag();
	bounds &= Rect(point[0] - reach, point[1] - reach, point[0] + reach, point[1] + reach);
	const Real longest = std::max(bounds.maxx - bounds.minx, bounds.maxy - bounds.miny);
	if ((lines.empty() && !color_art) || !bounds.is_valid() || !(longest > 1e-6))
		return shape ? recolor() : OPEN;

	const Real margin = longest*0.02 + max_gap;
	bounds.minx -= margin; bounds.miny -= margin;
	bounds.maxx += margin; bounds.maxy += margin;
	const Real pixel = (longest + 2.0*margin)/RASTER_SIZE;
	const int w = std::max(4, int(std::ceil((bounds.maxx - bounds.minx)/pixel)));
	const int h = std::max(4, int(std::ceil((bounds.maxy - bounds.miny)/pixel)));
	bounds.maxx = bounds.minx + w*pixel;
	bounds.miny = bounds.maxy - h*pixel;

	Mask walls(size_t(w)*h, 0), area;
	for (const Layer::Handle& group : lines)
		if (!add_walls_with_invisibles(group, bounds, w, h, walls))
			return FAILED;
	if (color_art)
		add_invisible_only_walls(color_art, bounds, w, h, walls);

	std::vector<BLinePoint> outline = trace_area(
		walls, w, h,
		int(std::floor((point[0] - bounds.minx)/pixel)), int(std::floor((bounds.maxy - point[1])/pixel)),
		max_gap/pixel, &area );
	if (outline.empty())
		return shape ? recolor() : OPEN;

	// When the shape covers the same area, it only changes color. A face under a new eye stays.
	if (shape) {
		int both = 0, any = 0;
		const int step = std::max(1, std::max(w, h)/64);
		for (int y = step/2; y < h; y += step)
			for (int x = step/2; x < w; x += step) {
				const Point p(bounds.minx + (x + 0.5)*pixel, bounds.maxy - (y + 0.5)*pixel);
				const bool in_shape = sub_canvas(color_art)->find_layer(ContextParams(), to_color_art.get_transformed(p)) == shape;
				const bool in_area = area[size_t(y)*w + x];
				both += in_shape && in_area;
				any += in_shape || in_area;
			}
		if (any == 0 || both > any*0.8)
			return recolor();
	}

	for (BLinePoint& p : outline) {
		const Vector v = p.get_vertex(), t1 = p.get_tangent1(), t2 = p.get_tangent2();
		p.set_vertex(to_color_art.get_transformed(Point(bounds.minx + v[0]*pixel, bounds.maxy - v[1]*pixel)));
		p.set_tangents(
			to_color_art.get_transformed(Vector(t1[0]*pixel, -t1[1]*pixel), false),
			to_color_art.get_transformed(Vector(t2[0]*pixel, -t2[1]*pixel), false) );
	}

	Action::PassiveGrouper group(canvas_interface.get_instance().get(), _("Paint Area"));
	const ArtLayers::Art art = ArtLayers::get_current();
	ArtLayers::set_current(ArtLayers::COLOR_ART);
	Canvas::Handle canvas = drawing->get_canvas();
	int depth = drawing->get_depth();
	ArtLayers::get_target(canvas_interface, "region", canvas, depth);
	ArtLayers::set_current(art);

	Layer::Handle layer = canvas_interface.layer_create("region", canvas);
	if (!layer)
		return FAILED;
	layer->set_description(_("Paint"));
	layer->set_param("color", ValueBase(color));
	ValueBase value;
	value.set_list_of(outline);
	value.set_loop(true);
	layer->disconnect_dynamic_param("bline");
	layer->set_param("bline", value);
	ValueNode_BLine::Handle node(ValueNode_BLine::create(value, canvas));
	node->set_loop(true);
	layer->connect_dynamic_param("bline", ValueNode::LooseHandle(node));
	if (!canvas_interface.layer_add_action(layer)) {
		group.cancel();
		return FAILED;
	}
	return PAINTED;
}

Layer::Handle
PaintBucket::close_gap_stroke(
	CanvasInterface& canvas_interface,
	const Layer::Handle& drawing,
	const Point& p0,
	const Point& p1)
{
	if (!drawing)
		return Layer::Handle();
	Action::PassiveGrouper group(canvas_interface.get_instance().get(), _("Close Gap Stroke"));

	const ArtLayers::Art prev_art = ArtLayers::get_current();
	ArtLayers::set_current(ArtLayers::COLOR_ART);
	Canvas::Handle target_canvas = drawing->get_canvas();
	int depth = drawing->get_depth();
	ArtLayers::get_target(canvas_interface, "outline", target_canvas, depth);
	ArtLayers::set_current(prev_art);

	Layer::Handle stroke = canvas_interface.layer_create("outline", target_canvas);
	if (!stroke) {
		group.cancel();
		return Layer::Handle();
	}
	stroke->set_description("CloseGapStroke");
	stroke->disconnect_dynamic_param("bline");
	stroke->disconnect_dynamic_param("width");
	stroke->set_param("color", ValueBase(Color::black()));
	stroke->set_param("amount", ValueBase(Real(0.0))); // invisible to final render, active as wall!
	stroke->set_param("width", ValueBase(Real(0.08)));

	std::vector<BLinePoint> pts(2);
	pts[0].set_vertex(p0); pts[0].set_tangent((p1 - p0) * 0.33); pts[0].set_width(1.0f);
	pts[1].set_vertex(p1); pts[1].set_tangent((p1 - p0) * 0.33); pts[1].set_width(1.0f);
	ValueBase vb;
	vb.set_list_of(pts);
	vb.set_loop(false);
	stroke->set_param("bline", vb);
	ValueNode_BLine::Handle vn(ValueNode_BLine::create(vb, target_canvas));
	stroke->connect_dynamic_param("bline", ValueNode::LooseHandle(vn));

	if (!canvas_interface.layer_add_action(stroke)) {
		group.cancel();
		return Layer::Handle();
	}
	return stroke;
}

int
PaintBucket::close_gaps_auto(
	CanvasInterface& canvas_interface,
	const Layer::Handle& drawing,
	Real max_gap)
{
	if (!drawing || max_gap <= 1e-6)
		return 0;
	const std::vector<Layer::Handle> path = ArtLayers::path_to_exposure(drawing);
	if (path.empty())
		return 0;
	Canvas::Handle exposure = sub_canvas(path.back());
	if (!exposure)
		return 0;

	// Collect open endpoints from all LineArt outlines
	struct OpenEnd { Point pt; size_t stroke_id; };
	std::vector<OpenEnd> ends;
	size_t sid = 0;

	for (Canvas::const_iterator it = exposure->begin(); it != exposure->end(); ++it) {
		Layer_PasteCanvas::Handle lg = Layer_PasteCanvas::Handle::cast_dynamic(*it);
		if (!lg || !lg->active() || !lg->get_sub_canvas()) continue;
		if (lg->get_description() != "LineArt") continue;
		for (Canvas::const_iterator lit = lg->get_sub_canvas()->begin(); lit != lg->get_sub_canvas()->end(); ++lit) {
			const Layer::Handle& l = *lit;
			if (!l || !l->active() || !is_line_layer(l)) continue;
			ValueBase vb = l->dynamic_param_list().count("bline")
				? (*l->dynamic_param_list().at("bline"))(canvas_interface.get_time())
				: l->get_param("bline");
			if (vb.get_type() != type_list || vb.get_loop()) continue;
			std::vector<BLinePoint> pts = vb.get_list_of(BLinePoint());
			if (pts.size() < 2) continue;
			const Point org = l->get_param("origin").get(Point());
			ends.push_back({ pts.front().get_vertex() + org, sid });
			ends.push_back({ pts.back().get_vertex() + org, sid });
			++sid;
		}
	}

	if (ends.size() < 2)
		return 0;

	Action::PassiveGrouper group(canvas_interface.get_instance().get(), _("Close Gaps"));
	std::vector<bool> used(ends.size(), false);
	int closed = 0;

	for (size_t i = 0; i < ends.size(); ++i) {
		if (used[i]) continue;
		size_t best_j = ends.size();
		double best_d = double(max_gap);
		for (size_t j = i + 1; j < ends.size(); ++j) {
			if (used[j]) continue;
			const double d = (ends[i].pt - ends[j].pt).mag();
			if (d > 1e-4 && d <= best_d) {
				best_d = d;
				best_j = j;
			}
		}
		if (best_j < ends.size()) {
			if (close_gap_stroke(canvas_interface, drawing, ends[i].pt, ends[best_j].pt)) {
				used[i] = true;
				used[best_j] = true;
				++closed;
			}
		}
	}
	return closed;
}

int
PaintBucket::create_colour_art_from_line_art(
	CanvasInterface& canvas_interface,
	const Layer::Handle& drawing)
{
	if (!drawing)
		return 0;
	const std::vector<Layer::Handle> path = ArtLayers::path_to_exposure(drawing);
	if (path.empty())
		return 0;
	Canvas::Handle exposure = sub_canvas(path.back());
	if (!exposure)
		return 0;

	Layer::Handle line_art_group;
	for (Canvas::const_iterator it = exposure->begin(); it != exposure->end(); ++it) {
		if (*it && (*it)->get_description() == "LineArt") {
			line_art_group = *it;
			break;
		}
	}
	Layer_PasteCanvas::Handle lg = Layer_PasteCanvas::Handle::cast_dynamic(line_art_group);
	if (!lg || !lg->get_sub_canvas())
		return 0;

	Action::PassiveGrouper group(canvas_interface.get_instance().get(), _("Create Colour Art from Line Art"));

	const ArtLayers::Art prev_art = ArtLayers::get_current();
	ArtLayers::set_current(ArtLayers::COLOR_ART);
	Canvas::Handle color_canvas = drawing->get_canvas();
	int depth = drawing->get_depth();
	ArtLayers::get_target(canvas_interface, "outline", color_canvas, depth);
	ArtLayers::set_current(prev_art);

	int created = 0;
	for (Canvas::const_iterator it = lg->get_sub_canvas()->begin(); it != lg->get_sub_canvas()->end(); ++it) {
		const Layer::Handle& src = *it;
		if (!src || !src->active() || !is_line_layer(src)) continue;
		ValueBase vb = src->dynamic_param_list().count("bline")
			? (*src->dynamic_param_list().at("bline"))(canvas_interface.get_time())
			: src->get_param("bline");
		if (vb.get_type() != type_list) continue;

		Layer::Handle inv = canvas_interface.layer_create("outline", color_canvas);
		if (!inv) continue;
		inv->set_description("InvisibleStroke");
		inv->disconnect_dynamic_param("bline");
		inv->disconnect_dynamic_param("width");
		inv->set_param("color", ValueBase(Color::black()));
		inv->set_param("amount", ValueBase(Real(0.0))); // invisible vector boundary stroke in ColorArt!
		inv->set_param("origin", src->get_param("origin"));
		inv->set_param("width", ValueBase(Real(0.06)));
		inv->set_param("bline", vb);
		ValueNode_BLine::Handle vn(ValueNode_BLine::create(vb, color_canvas));
		vn->set_loop(vb.get_loop());
		inv->connect_dynamic_param("bline", ValueNode::LooseHandle(vn));
		if (canvas_interface.layer_add_action(inv))
			++created;
	}
	return created;
}

static void recolour_canvas_recursive(
	CanvasInterface& ci,
	const Canvas::Handle& canvas,
	const Color& from_c,
	const Color& to_c,
	double tol,
	bool include_lines,
	int& count)
{
	if (!canvas) return;
	for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it) {
		const Layer::Handle& l = *it;
		if (!l) continue;
		if (Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(l)) {
			if (pc->get_sub_canvas())
				recolour_canvas_recursive(ci, pc->get_sub_canvas(), from_c, to_c, tol, include_lines, count);
			continue;
		}
		if (is_invisible_boundary_stroke(l)) continue;
		if (!include_lines && is_line_layer(l)) continue;
		ValueBase cv = l->get_param("color");
		if (cv.get_type() != type_color) continue;
		const Color cur = cv.get(Color());
		if (std::fabs(cur.get_r() - from_c.get_r()) <= tol
		 && std::fabs(cur.get_g() - from_c.get_g()) <= tol
		 && std::fabs(cur.get_b() - from_c.get_b()) <= tol
		 && std::fabs(cur.get_a() - from_c.get_a()) <= tol)
		{
			if (ci.change_value(ValueDesc(l, "color"), ValueBase(to_c)))
				++count;
		}
	}
}

int
PaintBucket::recolour_drawings(
	CanvasInterface& canvas_interface,
	const std::vector<Layer::Handle>& targets,
	const Color& from_color,
	const Color& to_color,
	double tolerance,
	bool include_lines)
{
	if (targets.empty())
		return 0;
	Action::PassiveGrouper group(canvas_interface.get_instance().get(), _("Recolour Drawings"));
	int count = 0;
	for (size_t i = 0; i < targets.size(); ++i) {
		const Layer::Handle& t = targets[i];
		if (!t) continue;
		if (Layer_PasteCanvas::Handle pc = Layer_PasteCanvas::Handle::cast_dynamic(t)) {
			if (pc->get_sub_canvas())
				recolour_canvas_recursive(canvas_interface, pc->get_sub_canvas(), from_color, to_color, tolerance, include_lines, count);
		} else {
			if (!include_lines && is_line_layer(t)) continue;
			ValueBase cv = t->get_param("color");
			if (cv.get_type() != type_color) continue;
			const Color cur = cv.get(Color());
			if (std::fabs(cur.get_r() - from_color.get_r()) <= tolerance
			 && std::fabs(cur.get_g() - from_color.get_g()) <= tolerance
			 && std::fabs(cur.get_b() - from_color.get_b()) <= tolerance
			 && std::fabs(cur.get_a() - from_color.get_a()) <= tolerance)
			{
				if (canvas_interface.change_value(ValueDesc(t, "color"), ValueBase(to_color)))
					++count;
			}
		}
	}
	return count;
}

int
PaintBucket::fill_bitmap_surface(
	Surface& target,
	const Surface* reference_source,
	int seed_x,
	int seed_y,
	const Color& fill_color,
	const BitmapFillOptions& opts,
	PaintMode mode)
{
	const int w = target.get_w();
	const int h = target.get_h();
	if (w <= 0 || h <= 0 || seed_x < 0 || seed_x >= w || seed_y < 0 || seed_y >= h)
		return 0;

	const Surface& src = (opts.source == BITMAP_SRC_ALL_VISIBLE && reference_source
		&& reference_source->get_w() == w && reference_source->get_h() == h)
		? *reference_source : target;

	const Color seed_c = src[seed_y][seed_x];
	const bool seed_painted = (seed_c.get_a() >= opts.alpha_threshold);

	if (mode == MODE_REPAINT && !seed_painted)
		return 0;
	if (mode == MODE_PAINT_UNPAINTED && seed_painted)
		return 0;
	if (mode == MODE_UNPAINT && !seed_painted)
		return 0;

	const float tol = std::max(0.0f, std::min(1.0f, opts.colour_tolerance));
	const float a_thr = std::max(0.01f, std::min(1.0f, opts.alpha_threshold));

	auto matches_seed = [&](const Color& c) -> bool {
		if (!seed_painted) {
			return c.get_a() < a_thr;
		}
		if (c.get_a() < a_thr)
			return false;
		const float dr = c.get_r() - seed_c.get_r();
		const float dg = c.get_g() - seed_c.get_g();
		const float db = c.get_b() - seed_c.get_b();
		const float da = c.get_a() - seed_c.get_a();
		return std::sqrt((dr*dr + dg*dg + db*db + da*da) * 0.25f) <= tol;
	};

	std::vector<unsigned char> mask(static_cast<size_t>(w) * h, 0);
	std::vector<int> queue;
	queue.reserve(static_cast<size_t>(w) * h / 4);
	const int start_idx = seed_y * w + seed_x;
	mask[static_cast<size_t>(start_idx)] = 1;
	queue.push_back(start_idx);

	for (size_t head = 0; head < queue.size(); ++head) {
		const int idx = queue[head];
		const int x = idx % w;
		const int y = idx / w;
		const int nx[4] = { x - 1, x + 1, x, x };
		const int ny[4] = { y, y, y - 1, y + 1 };
		for (int k = 0; k < 4; ++k) {
			if (nx[k] < 0 || nx[k] >= w || ny[k] < 0 || ny[k] >= h) continue;
			const int ni = ny[k] * w + nx[k];
			if (mask[static_cast<size_t>(ni)]) continue;
			if (matches_seed(src[ny[k]][nx[k]])) {
				mask[static_cast<size_t>(ni)] = 1;
				queue.push_back(ni);
			}
		}
	}

	// Maximum Overlap: dilate fill mask under line edges
	const int overlap = std::max(0, std::min(16, opts.max_overlap_px));
	for (int iter = 0; iter < overlap; ++iter) {
		std::vector<unsigned char> grown = mask;
		for (int y = 0; y < h; ++y) {
			for (int x = 0; x < w; ++x) {
				if (mask[static_cast<size_t>(y * w + x)]) continue;
				const bool adj = (x > 0 && mask[static_cast<size_t>(y * w + x - 1)])
				              || (x + 1 < w && mask[static_cast<size_t>(y * w + x + 1)])
				              || (y > 0 && mask[static_cast<size_t>((y - 1) * w + x)])
				              || (y + 1 < h && mask[static_cast<size_t>((y + 1) * w + x)]);
				if (adj)
					grown[static_cast<size_t>(y * w + x)] = 2; // overlap pixel
			}
		}
		mask.swap(grown);
	}

	const Color out_col = (mode == MODE_UNPAINT) ? Color(0, 0, 0, 0) : fill_color;
	int filled = 0;
	for (int y = 0; y < h; ++y) {
		for (int x = 0; x < w; ++x) {
			const unsigned char m = mask[static_cast<size_t>(y * w + x)];
			if (!m) continue;
			if (opts.smooth_edges && m == 2 && mode != MODE_UNPAINT) {
				// Smooth anti-aliased blend on overlap perimeter (no dark fringe on transparent pixels)
				const Color& dst = target[y][x];
				if (dst.get_a() <= 0.01f) {
					target[y][x] = Color(out_col.get_r(), out_col.get_g(), out_col.get_b(), out_col.get_a() * 0.65f);
				} else {
					target[y][x] = Color(
						dst.get_r() * 0.5f + out_col.get_r() * 0.5f,
						dst.get_g() * 0.5f + out_col.get_g() * 0.5f,
						dst.get_b() * 0.5f + out_col.get_b() * 0.5f,
						std::max(dst.get_a(), out_col.get_a() * 0.65f) );
				}
			} else {
				target[y][x] = out_col;
			}
			++filled;
		}
	}
	return filled;
}
