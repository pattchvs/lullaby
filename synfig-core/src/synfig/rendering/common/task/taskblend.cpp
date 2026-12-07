/* === S Y N F I G ========================================================= */
/*!	\file synfig/rendering/common/task/taskblend.cpp
**	\brief TaskBlend
**
**	\legal
**	......... ... 2015-2018 Ivan Mahonin
**
**	This file is part of Synfig.
**
**	Synfig is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 2 of the License, or
**	(at your option) any later version.
**
**	Synfig is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with Synfig.  If not, see <https://www.gnu.org/licenses/>.
**	\endlegal
*/
/* ========================================================================= */

/* === H E A D E R S ======================================================= */

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "taskblend.h"

#endif

using namespace synfig;
using namespace rendering;

/* === M A C R O S ========================================================= */

/* === G L O B A L S ======================================================= */

/* === P R O C E D U R E S ================================================= */

/* === M E T H O D S ======================================================= */


SYNFIG_EXPORT Task::Token TaskBlend::token(
	DescAbstract<TaskBlend>("Blend") );

int
TaskBlend::get_pass_subtask_index() const
{
	bool a = (bool)sub_task_a();
	bool b = (bool)sub_task_b();
	if (!a && !b)
		return PASSTO_NO_TASK;
	if (!a && Color::is_onto(blend_method))
		return PASSTO_NO_TASK;
	if (blend_method == Color::BLEND_COMPOSITE) {
		if (!b)
			return 0;
		if (approximate_equal_lp(amount, ColorReal(0.0)))
			return a ? 0 : PASSTO_NO_TASK;
		if (!a && approximate_equal_lp(amount, ColorReal(1.0)))
			return 1;
	}
	return PASSTO_THIS_TASK;
}

Rect
TaskBlend::calc_bounds() const
{
	Rect ra = sub_task_a() ? sub_task_a()->get_bounds() : Rect::zero();
	Rect rb = sub_task_b() ? sub_task_b()->get_bounds() : Rect::zero();
	Rect bounds = ra | rb;
	if (Color::is_onto(blend_method))
		bounds &= ra;
	if (approximate_equal(amount, Color::value_type(1)) && Color::is_straight(blend_method))
		bounds &= rb;
	return bounds;
}

void
TaskBlend::set_coords_sub_tasks()
{
	if (!is_valid_coords()) {
		Task::set_coords_sub_tasks();
		return;
	}

	const Vector ppu = get_pixels_per_unit();
	const Vector upp = get_units_per_pixel();
	const VectorInt tsize = target_rect.get_size();

	for (List::iterator i = sub_tasks.begin(); i != sub_tasks.end(); ++i) {
		Task::Handle& sub = *i;
		if (!sub)
			continue;
		// When a blend operand allocates a fresh intermediate surface (e.g. Cutters,
		// Auto-Patches, Masks), size it tightly to its own pixel-aligned bounds
		// instead of allocating a full-frame buffer. Blur/transform children still
		// receive their full requested margins via Task::set_coords().
		if (!sub->target_surface && sub->source_rect.is_full_infinite()) {
			const Rect b = sub->get_bounds();
			if (!b.is_valid()) {
				sub->set_coords_zero();
				continue;
			}
			if (!b.is_full_infinite()) {
				const int minx = std::max(0, static_cast<int>(floor((b.minx - source_rect.minx) * ppu[0])) - 1);
				const int miny = std::max(0, static_cast<int>(floor((b.miny - source_rect.miny) * ppu[1])) - 1);
				const int maxx = std::min(tsize[0], static_cast<int>(ceil((b.maxx - source_rect.minx) * ppu[0])) + 1);
				const int maxy = std::min(tsize[1], static_cast<int>(ceil((b.maxy - source_rect.miny) * ppu[1])) + 1);
				if (minx < maxx && miny < maxy) {
					const Rect tight_src(
						source_rect.minx + minx * upp[0],
						source_rect.miny + miny * upp[1],
						source_rect.minx + maxx * upp[0],
						source_rect.miny + maxy * upp[1] );
					sub->set_coords(tight_src, VectorInt(maxx - minx, maxy - miny));
				} else {
					sub->set_coords_zero();
				}
				continue;
			}
		}
		sub->set_coords(source_rect, tsize);
	}
}

/* === E N T R Y P O I N T ================================================= */
