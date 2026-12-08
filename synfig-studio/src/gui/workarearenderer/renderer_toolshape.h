/* === L U L L A B Y ======================================================= */
/*!	\file renderer_toolshape.h
**	\brief What a tool is about to do: lines, areas and the size of a brush
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIG_RENDERER_TOOLSHAPE_H
#define __SYNFIG_RENDERER_TOOLSHAPE_H

#include <vector>

#include <synfig/vector.h>

#include "workarearenderer.h"

namespace studio {

class Renderer_ToolShape : public studio::WorkAreaRenderer
{
public:
	struct Item {
		std::vector<synfig::Point> points; //!< in canvas units
		std::vector<synfig::Real> radii;   //!< for a brush, one for each point
		bool closed;
		bool marker; //!< solid and pink, to stand out
		Item(): closed(false), marker(false) { }
	};
	typedef std::vector<Item> ItemList;

	void set(const ItemList& items);
	void clear() { set(ItemList()); }

protected:
	bool get_enabled_vfunc() const override { return !items_.empty(); }
	void render_vfunc(const Glib::RefPtr<Gdk::Window>& drawable, const Gdk::Rectangle& expose_area) override;

private:
	ItemList items_;
};

} // namespace studio

#endif
