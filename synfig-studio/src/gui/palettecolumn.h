/* === S Y N F I G ========================================================= */
/*!	\file palettecolumn.h
**	\brief The colours beside the stage in the Pérola Drawing screen
**
**	\legal
**	Copyright (c) 2026 Lullaby contributors
**
**	This file is part of Lullaby, a fork of Synfig Studio.
**
**	Lullaby is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**	\endlegal
*/

#ifndef __SYNFIG_STUDIO_PALETTECOLUMN_H
#define __SYNFIG_STUDIO_PALETTECOLUMN_H

#include <gtkmm/box.h>
#include <synfig/palette.h>

namespace studio {

//! Screen 06: "Colour", one round button per colour of the palette and "Add colour".
//! A click makes the colour the outline colour (lines and brush strokes); the current
//! one is drawn as a scalloped disc.
class PaletteColumn : public Gtk::Box
{
public:
	PaletteColumn();

	//! The palette changed (the Palette panel, a new scene) or the outline colour did
	void refresh();

private:
	Gtk::Box* swatches_ = nullptr;
	bool refresh_queued_ = false;
	synfig::Palette fallback_;   //!< the design's colours, when no Palette panel exists
	const synfig::Palette& palette() const;
};

} // namespace studio

#endif
