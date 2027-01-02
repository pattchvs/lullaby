/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/lipsyncmouths.h
**	\brief Mouths of a switch for the cues of an automatic lip sync (Rhubarb).
**
**	\legal
**	Copyright (c) 2027 Lullaby Contributors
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

#ifndef __SYNFIGAPP_LIPSYNCMOUTHS_H
#define __SYNFIGAPP_LIPSYNCMOUTHS_H

#include <string>
#include <utility>
#include <vector>

#include <synfig/string.h>

namespace synfigapp {
namespace LipSyncMouths {

/*!	Mouths from Rhubarb's cues ("0.00\tX" lines), named after the switch's own mouths: Rhubarb's letters
**	A to H and X, or the names of a mouth chart such as Rest, M B P, A/E/I, O, U, F/V, L, S/Z/X. A mouth the
**	switch does not have falls back to a close one. Returns (seconds, mouth) pairs, one for each change.
*/
std::vector<std::pair<double, synfig::String>> cues_to_mouths(const std::string& tsv, const std::vector<synfig::String>& names);

} // namespace LipSyncMouths
} // namespace synfigapp

#endif
