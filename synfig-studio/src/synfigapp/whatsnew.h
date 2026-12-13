/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/whatsnew.h
**	\brief Reads the changelog of the What's New window (T8.16)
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

#ifndef __SYNFIG_APP_WHATSNEW_H
#define __SYNFIG_APP_WHATSNEW_H

#include <vector>

#include <synfig/string.h>

namespace synfigapp {

/*!	The text comes from docs/changelog, one file per language. Only a small part of Markdown:
**	"## version · title", "### heading", "- item", **bold** and `code`.
*/
namespace WhatsNew {

struct Entry {
	enum Type { HEADING, ITEM, TEXT };
	Type type;
	synfig::String text;
};

struct Section {
	synfig::String version;
	synfig::String title;
	std::vector<Entry> entries;
};

//! Version of Lullaby, apart from the one of Synfig that the scenes and the engine use
synfig::String get_version();

//! Sections in the order of the file: the newest version first
std::vector<Section> parse(const synfig::String& text);

//! Text with **bold** and `code` as Pango markup, everything else escaped
synfig::String to_markup(const synfig::String& text);

//! Should the window open by itself? \a seen is the last version whose news were shown, empty in a new installation.
bool should_open(const synfig::String& seen, bool allowed);

}; // END of namespace WhatsNew

}; // END of namespace synfigapp

#endif
