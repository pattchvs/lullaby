/* === L U L L A B Y ======================================================= */
/*!	\file test/app_lipsyncmouths.cpp
**	\brief Tests for synfigapp::LipSyncMouths: Rhubarb cues to the mouths of a switch.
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

#include <iostream>
#include <string>
#include <vector>

#include <synfigapp/lipsyncmouths.h>

using namespace synfig;
using namespace synfigapp;

#define CHECK(cond) \
	do { \
		if (!(cond)) { \
			std::cerr << "FAIL at line " << __LINE__ << ": " #cond << std::endl; \
			return 1; \
		} \
	} while (0)

namespace {

std::vector<String>
mouths_of(const std::string& tsv, const std::vector<String>& names)
{
	std::vector<String> out;
	for (const auto& cue : LipSyncMouths::cues_to_mouths(tsv, names))
		out.push_back(cue.second);
	return out;
}

} // END of anonymous namespace

int main()
{
	const std::string tsv = "0.00\tX\n0.20\tA\n0.30\tB\n0.40\tC\n0.50\tD\n0.60\tE\n0.70\tF\n0.80\tG\n0.90\tH\n1.00\tX\n";

	// Rhubarb's own letters
	{
		const std::vector<String> names = { "X", "A", "B", "C", "D", "E", "F", "G", "H" };
		CHECK(mouths_of(tsv, names) == std::vector<String>({ "X", "A", "B", "C", "D", "E", "F", "G", "H", "X" }));
	}
	// The mouths of the Harmony course. C and D are both A/E/I: one cue
	{
		const std::vector<String> names = { "Repouso", "M/P/B", "F/V", "S/Z/X", "A/E/I", "L", "O", "U", "Bico" };
		const std::vector<String> got = mouths_of(tsv, names);
		CHECK(got == std::vector<String>({ "Repouso", "M/P/B", "S/Z/X", "A/E/I", "O", "U", "F/V", "L", "Repouso" }));
	}
	// A pucker without a U mouth, and a chart with spaces
	{
		const std::vector<String> names = { "Rest", "M B P", "A E I", "Bico", "F V" };
		const std::vector<String> got = mouths_of("0.00\tF\n0.10\tA\n0.20\tD\n0.30\tG\n", names);
		CHECK(got == std::vector<String>({ "Bico", "M B P", "A E I", "F V" }));
	}
	// The same mouth twice in a row is one cue; lines that are not cues are skipped
	{
		const std::vector<String> names = { "X", "A", "B", "C" };
		CHECK(LipSyncMouths::cues_to_mouths("0.00\tX\n0.10\tX\njunk\n0.20\tA\n", names).size() == 2);
	}

	std::cout << "test_app_lipsyncmouths: OK" << std::endl;
	return 0;
}
