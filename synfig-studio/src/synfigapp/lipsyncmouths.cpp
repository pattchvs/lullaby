/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/lipsyncmouths.cpp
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

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "lipsyncmouths.h"

#include <cctype>
#include <map>
#include <sstream>

#endif

using namespace synfig;
using namespace synfigapp;

std::vector<std::pair<double, String>>
LipSyncMouths::cues_to_mouths(const std::string& tsv, const std::vector<String>& names)
{
	// Rhubarb's letters and the names a chart of the design uses for them, as they compare: lower case,
	// without spaces, slashes, dashes or dots. Also the mouths of the Harmony course (M/P/B, F/V, S/Z/X,
	// A/E/I, L, O, U and the pucker, "bico").
	const std::map<char, std::vector<String>> friendly = {
		{ 'X', { "repouso", "rest", "descanso", "neutra", "neutral" } },
		{ 'A', { "mbp", "mpb", "bmp", "pbm", "fechada", "closed" } },
		{ 'B', { "szx", "sz", "s", "dentes", "teeth", "e" } },
		{ 'C', { "aei", "ei", "e" } },
		{ 'D', { "a", "ai", "aberta", "open" } },
		{ 'E', { "o" } },
		{ 'F', { "u", "bico", "w", "oo", "uw" } },
		{ 'G', { "fv" } },
		{ 'H', { "l", "ln", "lingua", "l\xc3\xadngua" } } };
	const std::map<char, char> fallback = { { 'G', 'B' }, { 'H', 'C' }, { 'C', 'B' }, { 'D', 'C' }, { 'B', 'C' } };
	auto lower = [](const String& s) {
		String out;
		for (char c : s)
			if (c != ' ' && c != '/' && c != '-' && c != '_' && c != '.' && c != ',')
				out += char(std::tolower((unsigned char)c));
		return out;
	};
	// A chart named after Rhubarb's letters (it has X, B, C, D, G or H) takes them as they are;
	// otherwise "A" is the vowel of the design's chart, not Rhubarb's closed mouth
	bool letters = false;
	for (const String& n : names)
		for (const char* l : { "x", "b", "c", "d", "g", "h" }) if (lower(n) == l) letters = true;
	auto name_for = [&](char letter) -> String {
		for (int hop = 0; hop < 3; ++hop) {
			if (letters)
				for (const String& n : names) if (lower(n) == lower(String(1, letter))) return n;
			auto f = friendly.find(letter);
			if (f != friendly.end())
				for (const String& want : f->second)
					for (const String& n : names) if (lower(n) == want) return n;
			auto next = fallback.find(letter);
			if (next == fallback.end()) break;
			letter = next->second;
		}
		return String();
	};
	std::vector<std::pair<double, String>> out;
	std::istringstream in(tsv);
	std::string line;
	while (std::getline(in, line)) {
		const size_t tab = line.find('\t');
		if (tab == std::string::npos || tab + 1 >= line.size()) continue;
		// Seconds with a dot, whatever the locale
		double t = 0, scale = 1;
		bool frac = false, ok = false;
		for (char c : line.substr(0, tab)) {
			if (c == '.') { frac = true; continue; }
			if (c < '0' || c > '9') { ok = false; break; }
			ok = true;
			if (frac) { scale /= 10; t += (c - '0') * scale; } else t = t * 10 + (c - '0');
		}
		if (!ok) continue;
		const String n = name_for(char(std::toupper((unsigned char)line[tab + 1])));
		if (n.empty()) continue;
		if (!out.empty() && out.back().second == n) continue;
		out.push_back({ t, n });
	}
	return out;
}

