/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/rigparts.h
**	\brief Parts of a rig (mouth, hand, eyes...) marked on its layers, so each screen finds its own
**
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**
**	This file is part of Lullaby (a fork of Synfig).
**
**	Lullaby is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 2 of the License, or
**	(at your option) any later version.
**
**	Lullaby is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with Lullaby.  If not, see <https://www.gnu.org/licenses/>.
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIG_APP_RIGPARTS_H
#define __SYNFIG_APP_RIGPARTS_H

#include <string>
#include <vector>

#include <synfig/canvas.h>
#include <synfig/layer.h>

namespace synfigapp {

class CanvasInterface;

/*!	A part is kept in the layer's set (the "group" attribute every Synfig version reads) as
**	"part:<key>", with a fixed English key, so a scene says the same in every language.
**	A layer that is not marked gets a guess from its name: "Mouth", "boca_1" and "Lips" are a mouth.
*/
namespace RigParts {

struct Part {
	const char* key;   //!< "mouth", stored in the file
	const char* label; //!< "Mouth", to be translated
	const char* words; //!< names that mean this part, in English, Portuguese and Spanish
};

//! Every part, in the order a menu shows them
const std::vector<Part>& parts();
const Part* find_part(const std::string& key);

//! A name for people: "manga-mao_3" reads "Manga mao 3"
std::string readable(const std::string& name);
//! The part a layer name means, or "" when it means none
std::string guess(const std::string& name);
//! The part marked on the layer by hand or by the importer, or ""
std::string marked(const synfig::Layer::Handle& layer);
//! The marked part, else the guess from the layer's name
std::string of(const synfig::Layer::Handle& layer);
//! Marks (or with key "" unmarks) the layer, with undo
bool mark(etl::handle<CanvasInterface> ci, const synfig::Layer::Handle& layer, const std::string& key);

//! The layers of this part, from the whole scene; switches_only keeps the drawing choosers
std::vector<synfig::Layer::Handle> find(const synfig::Canvas::Handle& canvas, const std::string& key, bool switches_only);

} // namespace RigParts
} // namespace synfigapp

#endif
