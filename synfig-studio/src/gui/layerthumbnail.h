/* === L U L L A B Y ======================================================= */
/*!	\file layerthumbnail.h
**	\brief Small picture of a layer
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIG_STUDIO_LAYERTHUMBNAIL_H
#define __SYNFIG_STUDIO_LAYERTHUMBNAIL_H

#include <cairomm/surface.h>

#include <synfig/layer.h>

namespace studio {

//! Draw a layer alone, as it is now, to fill a small image. Null when there is nothing to see.
Cairo::RefPtr<Cairo::ImageSurface> render_layer_thumbnail(const synfig::Layer::Handle& layer, int w, int h);

//! A drawing of a Switch, or a cel of a bitmap animation, exposed or not.
Cairo::RefPtr<Cairo::ImageSurface> render_drawing_thumbnail(
	const synfig::Layer::Handle& column_layer, const synfig::String& name, const synfig::Time& time, int w, int h);

} // namespace studio

#endif
