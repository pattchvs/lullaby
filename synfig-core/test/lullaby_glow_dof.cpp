/* === L U L L A B Y ======================================================= */
/*!	\file test/lullaby_glow_dof.cpp
**	\brief Tests for the Compositing screen's effects: the lullaby_glow layer and
**	       the camera's depth of field (blur out of focus). Both must glow / blur,
**	       and render the same pixels every time.
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#include <algorithm>
#include <cmath>
#include <iostream>
#include <vector>

#include <synfig/canvas.h>
#include <synfig/context.h>
#include <synfig/filesystem_path.h>
#include <synfig/layer.h>
#include <synfig/main.h>
#include <synfig/rendering/common/task/tasktransformation.h>
#include <synfig/rendering/renderer.h>
#include <synfig/rendering/surface.h>

using namespace synfig;

static int g_failures = 0;

#define CHECK(cond, msg) do { \
	if (!(cond)) { \
		std::cerr << "FAIL [" << __LINE__ << "]: " << (msg) << std::endl; \
		++g_failures; \
	} \
} while (0)

static std::vector<Color> render_at_time(const Canvas::Handle& canvas, Time t, int w, int h)
{
	RendDesc rd = canvas->rend_desc();
	rd.set_wh(w, h);
	canvas->set_time(t);

	rendering::Task::Handle task = canvas->build_rendering_task(ContextParams());
	std::vector<Color> pixels(static_cast<size_t>(w) * h, Color(0, 0, 0, 0));
	if (!task)
		return pixels;

	Vector p0 = rd.get_tl();
	Vector p1 = rd.get_br();
	if (p0[0] > p1[0] || p0[1] > p1[1]) {
		Matrix m;
		if (p0[0] > p1[0]) { m.m00 = -1.0; m.m20 = p0[0] + p1[0]; std::swap(p0[0], p1[0]); }
		if (p0[1] > p1[1]) { m.m11 = -1.0; m.m21 = p0[1] + p1[1]; std::swap(p0[1], p1[1]); }
		rendering::TaskTransformationAffine::Handle tr(new rendering::TaskTransformationAffine());
		tr->transformation->matrix = m;
		tr->sub_task() = task;
		task = tr;
	}

	rendering::SurfaceResource::Handle surf = new rendering::SurfaceResource();
	surf->create(w, h);
	task->target_surface = surf;
	task->target_rect = RectInt(0, 0, w, h);
	task->source_rect = Rect(p0, p1);

	rendering::Renderer::Handle renderer = rendering::Renderer::get_renderer("software");
	rendering::Task::List list;
	list.push_back(task);
	renderer->run(list);

	rendering::SurfaceResource::LockReadBase lock(surf);
	if (lock.convert(rendering::Surface::Token::Handle(), false, true)) {
		lock.get_surface()->get_pixels(&pixels[0]);
	}
	return pixels;
}

static Canvas::Handle make_canvas(int w, int h)
{
	Canvas::Handle c = Canvas::create();
	RendDesc rd;
	rd.set_wh(w, h);
	rd.set_tl(Point(-3.0, 2.25));
	rd.set_br(Point(3.0, -2.25));
	rd.set_frame_rate(24.0f);
	c->rend_desc() = rd;
	return c;
}

static Layer::Handle rectangle(Point a, Point b, Color c)
{
	Layer::Handle r = Layer::create("rectangle");
	if (!r) return r;
	r->set_param("point1", ValueBase(a));
	r->set_param("point2", ValueBase(b));
	r->set_param("color", ValueBase(c));
	return r;
}

static bool same(const std::vector<Color>& a, const std::vector<Color>& b)
{
	if (a.size() != b.size()) return false;
	for (size_t i = 0; i < a.size(); ++i)
		if (a[i] != b[i]) return false;
	return true;
}

//! Pixels that are neither empty nor full: a soft edge has many
static int soft_pixels(const std::vector<Color>& px)
{
	int n = 0;
	for (const Color& c : px)
		if (c.get_a() > 0.05f && c.get_a() < 0.95f) ++n;
	return n;
}

int main(int /*argc*/, const char* argv[])
{
#ifdef _WIN32
	const std::string root_path = filesystem::Path::absolute_path(std::string(argv[0]) + "/../../");
#else
	const std::string root_path = filesystem::Path::absolute_path(std::string(argv[0]) + "/../../../");
#endif
	synfig::Main synfig_main(root_path);
	const int W = 160, H = 120;

	// 1. Glow brightens around a bright shape, and renders the same each time
	{
		Canvas::Handle canvas = make_canvas(W, H);
		Layer::Handle bg = rectangle(Point(-4, 3), Point(4, -3), Color(0, 0, 0, 1));
		Layer::Handle lamp = rectangle(Point(-0.3, 0.3), Point(0.3, -0.3), Color(1, 0.9f, 0.5f, 1));
		CHECK(bg && lamp, "rectangle layers");
		if (!bg || !lamp) return 1;
		canvas->push_back(lamp);
		canvas->push_back(bg);
		const std::vector<Color> plain = render_at_time(canvas, Time(0), W, H);

		Layer::Handle glow = Layer::create("lullaby_glow");
		CHECK(bool(glow), "lullaby_glow layer created");
		if (!glow) return 1;
		CHECK(glow->get_param("softness").get(Real()) > 0, "glow has a softness");
		canvas->push_front(glow);
		const std::vector<Color> lit = render_at_time(canvas, Time(0), W, H);
		const std::vector<Color> again = render_at_time(canvas, Time(0), W, H);
		CHECK(same(lit, again), "glow renders the same pixels twice");

		// a point just outside the lamp: black without glow, lit with it
		const int x = W/2 + 12, y = H/2;
		const Color a = plain[y*W + x], b = lit[y*W + x];
		CHECK(a.get_r() < 0.02f, "outside the lamp is dark without glow");
		CHECK(b.get_r() > a.get_r() + 0.05f, "glow lights around the lamp");
		// the lamp itself does not get darker
		CHECK(lit[(H/2)*W + W/2].get_r() >= plain[(H/2)*W + W/2].get_r() - 1e-4f, "lamp keeps its light");

		glow->set_param("amount", ValueBase(Real(0)));
		CHECK(same(render_at_time(canvas, Time(0), W, H), plain), "glow at zero intensity changes nothing");
	}

	// 2. Depth of field: a layer away from the focus gets soft edges; at the focus it stays sharp
	{
		Canvas::Handle canvas = make_canvas(W, H);
		Layer::Handle camera = Layer::create("lullaby_camera");
		Layer::Handle card = rectangle(Point(-0.8, 0.6), Point(0.8, -0.6), Color(0.2f, 0.4f, 0.9f, 1));
		CHECK(camera && card, "camera and card");
		if (!camera || !card) return 1;
		card->set_param("z_depth", ValueBase(Real(3.0)));
		canvas->push_back(camera);
		canvas->push_back(card);

		const std::vector<Color> sharp = render_at_time(canvas, Time(0), W, H);
		camera->set_param("depth_of_field", ValueBase(true));
		camera->set_param("focus_z", ValueBase(Real(0.0)));
		camera->set_param("aperture", ValueBase(Real(2.8)));
		const std::vector<Color> soft = render_at_time(canvas, Time(0), W, H);
		CHECK(soft_pixels(soft) > soft_pixels(sharp) + 100, "out of focus edges are soft");
		CHECK(same(soft, render_at_time(canvas, Time(0), W, H)), "depth of field renders the same pixels twice");

		// a wider f-number blurs less
		camera->set_param("aperture", ValueBase(Real(16.0)));
		CHECK(soft_pixels(render_at_time(canvas, Time(0), W, H)) < soft_pixels(soft), "f/16 blurs less than f/2.8");

		// the focus on the card: sharp again
		camera->set_param("focus_z", ValueBase(Real(3.0)));
		CHECK(same(render_at_time(canvas, Time(0), W, H), sharp), "a layer at the focus stays sharp");
	}

	// 3. Under a camera, an effect acts on what is below it (a tint multiplies the card)
	{
		Canvas::Handle canvas = make_canvas(W, H);
		Layer::Handle camera = Layer::create("lullaby_camera");
		Layer::Handle card = rectangle(Point(-0.8, 0.6), Point(0.8, -0.6), Color(1, 1, 1, 1));
		Layer::Handle tint = Layer::create("solid_color");
		Layer::Handle glow = Layer::create("lullaby_glow");
		CHECK(camera && card && tint && glow, "camera, card, tint and glow");
		if (!camera || !card || !tint || !glow) return 1;
		tint->set_param("color", ValueBase(Color(0.2f, 0.4f, 1.0f, 1)));
		tint->set_param("blend_method", ValueBase(int(Color::BLEND_MULTIPLY)));
		canvas->push_back(camera);
		canvas->push_back(tint);
		canvas->push_back(card);
		const std::vector<Color> px = render_at_time(canvas, Time(0), W, H);
		const Color mid = px[(H/2)*W + W/2];
		CHECK(mid.get_r() < 0.5f && mid.get_b() > 0.8f, "the tint multiplies the card under the camera");
		CHECK(px[2*W + 2].get_a() < 0.05f, "outside the card stays empty");
		// a glow under the camera spreads past the card's edge (Screen lights what is there: a night sky)
		canvas->erase(std::find(canvas->begin(), canvas->end(), tint));
		canvas->push_back(rectangle(Point(-4, 3), Point(4, -3), Color(0, 0, 0, 1)));
		canvas->insert(std::next(canvas->begin()), glow);
		const std::vector<Color> lit = render_at_time(canvas, Time(0), W, H);
		const int edge = W/2 + int(0.8 / 6.0 * W) + 6;
		CHECK(lit[(H/2)*W + edge].get_r() > 0.05f, "the glow spreads past the card under the camera");
	}

	if (g_failures) {
		std::cerr << g_failures << " failure(s)" << std::endl;
		return 1;
	}
	std::cout << "lullaby_glow_dof: all checks passed" << std::endl;
	return 0;
}
