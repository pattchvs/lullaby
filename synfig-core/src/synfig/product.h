/*!	\file product.h
**	\brief Product name, and the one place that puts it into the interface
**
**	\legal
**	Copyright (c) 2026 Lullaby contributors
**
**	This file is part of Lullaby, based on Synfig.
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

#ifndef LULLABY_PRODUCT_H
#define LULLABY_PRODUCT_H

#define LULLABY_PRODUCT_NAME "Lullaby"
#define LULLABY_APP_ID "io.github.pattchvs.Lullaby"

namespace lullaby {

//! Replaces "Synfig Studio" and "Synfig" in a user-visible text by the product name.
/*! The translation macros call this on every text, so upstream sources and
 *  translations stay untouched and upstream merges stay cheap. The returned
 *  pointer is \a text itself or lives until the program ends. Thread-safe. */
#ifdef __GNUC__
__attribute__((format_arg(1)))
#endif
const char* brand(const char* text);

} // namespace lullaby

#endif
