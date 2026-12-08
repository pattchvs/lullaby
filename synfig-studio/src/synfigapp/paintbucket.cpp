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
		} else if ((group->get_description() == "LineArt" || group->get_description() == "Overlay") && !group->get_sub_canvas()->empty()) {
			Rect rect = group->get_sub_canvas()->get_context(ContextParams()).get_full_bounding_rect();
			rect = group->get_summary_transformation().transform_bounds(rect);
			bounds = lines.empty() ? rect : (bounds | rect);
			lines.push_back(group);
		}
	}

	// A shape under the pointer can always take the new color.
	Layer::Handle shape;
	Matrix to_color_art;
	if (color_art) {
		const Matrix matrix = Layer_PasteCanvas::Handle::cast_dynamic(color_art)->get_summary_transformation().get_matrix();
		if (matrix.is_invertible()) {
			to_color_art = matrix.get_inverted();
			shape = sub_canvas(color_art)->find_layer(ContextParams(), to_color_art.get_transformed(point));
		}
	}
	auto recolor = [&]() {
		return canvas_interface.change_value(ValueDesc(shape, "color"), ValueBase(color)) ? RECOLORED : FAILED;
	};

	// Endless layers in the line art must not make the lines too small.
	const RendDesc& desc = exposure->get_root()->rend_desc();
	const Real reach = 4.0*(desc.get_br() - desc.get_tl()).mag();
	bounds &= Rect(point[0] - reach, point[1] - reach, point[0] + reach, point[1] + reach);
	const Real longest = std::max(bounds.maxx - bounds.minx, bounds.maxy - bounds.miny);
	if (lines.empty() || !bounds.is_valid() || !(longest > 1e-6))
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
		if (!add_walls(group, bounds, w, h, walls))
			return FAILED;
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
	ValueNode_BLine::Handle node(ValueNode_BLine::create(value, canvas));
	node->set_loop(true);
	layer->connect_dynamic_param("bline", ValueNode::LooseHandle(node));
	if (!canvas_interface.layer_add_action(layer)) {
		group.cancel();
		return FAILED;
	}
	return PAINTED;
}
