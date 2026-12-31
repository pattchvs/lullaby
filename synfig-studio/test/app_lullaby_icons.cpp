/* === S Y N F I G ========================================================= */
/*!	\file app_lullaby_icons.cpp
**	\brief Tests the SVG path reader of the interface icons
**
**	This file is part of Lullaby, a fork of Synfig Studio.
**	Licensed under the GNU General Public License, version 3 or later.
*/
/* ========================================================================= */

#include <gui/lullaby_icons.h>

#include <clocale>
#include <cstdio>
#include <cmath>

using namespace studio::lullaby_icons;

static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "FAIL at line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

// Cairo keeps path coordinates in 1/256 px
static bool near(double a, double b) { return std::fabs(a - b) < 0.01; }

// Extents of a path read in the current locale
static void
extents(const char* d, double& x1, double& y1, double& x2, double& y2)
{
	auto surf = Cairo::ImageSurface::create(Cairo::FORMAT_ARGB32, 64, 64);
	auto cr = Cairo::Context::create(surf);
	append_svg_path(cr, d);
	cr->get_path_extents(x1, y1, x2, y2);
}

static void
run_checks(const char* locale_name)
{
	std::fprintf(stderr, "locale %s\n", locale_name);
	double x1, y1, x2, y2;

	// Decimal points must be read the same in every locale (pt_BR uses a comma)
	extents("M1.5 2.25h10.5v.75z", x1, y1, x2, y2);
	CHECK(near(x1, 1.5) && near(y1, 2.25) && near(x2, 12) && near(y2, 3));

	// Packed numbers: "-.6-1.500.3" is -0.6, -1.5, 0.3
	extents("M10 10l-.6-1.500.3 1", x1, y1, x2, y2);
	CHECK(near(x1, 9.4) && near(y1, 8.5) && near(x2, 10) && near(y2, 10));

	// A full circle made of two arcs fits its square
	extents("M3 12a9 9 0 1 0 18 0a9 9 0 1 0-18 0", x1, y1, x2, y2);
	CHECK(std::fabs(x1 - 3) < 0.01 && std::fabs(y1 - 3) < 0.01 && std::fabs(x2 - 21) < 0.01 && std::fabs(y2 - 21) < 0.01);

	// Bad input stops instead of looping
	extents("M1 1L#2 3", x1, y1, x2, y2);
	extents("M1 1 2", x1, y1, x2, y2);

	// Every icon of the design draws inside its 24 x 24 box
	for (const LineIcon& icon : line_icons()) {
		extents(icon.d, x1, y1, x2, y2);
		const bool inside = x1 >= -0.5 && y1 >= -0.5 && x2 <= 24.5 && y2 <= 24.5 && x2 > x1 && y2 > y1;
		if (!inside) std::fprintf(stderr, "  icon %s: %g %g %g %g\n", icon.name, x1, y1, x2, y2);
		CHECK(inside);
	}
}

int main()
{
	run_checks("C");
	for (const char* l : { "pt_BR.UTF-8", "de_DE.UTF-8", "fr_FR.UTF-8" })
		if (std::setlocale(LC_ALL, l))
			run_checks(l);
	std::setlocale(LC_ALL, "C");
	if (failures) std::fprintf(stderr, "%d failure(s)\n", failures);
	return failures ? 1 : 0;
}
