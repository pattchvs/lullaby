/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/whatsnew.cpp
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

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "whatsnew.h"

#include <sstream>

#endif

using namespace synfig;
using namespace synfigapp;

namespace {

bool
starts_with(const String& text, const String& start)
{
	return text.compare(0, start.size(), start) == 0;
}

} // END of anonymous namespace

String
WhatsNew::get_version()
{
	return LULLABY_VERSION;
}

std::vector<WhatsNew::Section>
WhatsNew::parse(const String& text)
{
	static const String separator = " \xC2\xB7 "; // middle dot
	std::vector<Section> sections;
	std::istringstream stream(text);
	bool comment = false;
	for (String line; std::getline(stream, line); ) {
		// A Windows checkout may have CRLF
		line.erase(line.find_last_not_of(" \t\r") + 1);
		if (starts_with(line, "<!--"))
			comment = true;
		if (comment) {
			comment = line.find("-->") == String::npos;
			continue;
		}
		if (starts_with(line, "## ")) {
			const String heading = line.substr(3);
			const String::size_type dot = heading.find(separator);
			Section section;
			section.version = heading.substr(0, dot);
			if (dot != String::npos)
				section.title = heading.substr(dot + separator.size());
			sections.push_back(section);
		} else if (line.empty() || sections.empty()) {
			continue;
		} else if (starts_with(line, "### ")) {
			sections.back().entries.push_back({ Entry::HEADING, line.substr(4) });
		} else if (starts_with(line, "- ")) {
			sections.back().entries.push_back({ Entry::ITEM, line.substr(2) });
		} else {
			sections.back().entries.push_back({ Entry::TEXT, line });
		}
	}
	return sections;
}

String
WhatsNew::to_markup(const String& text)
{
	String result;
	bool bold = false, code = false;
	for (String::size_type i = 0; i < text.size(); ++i) {
		if (text[i] == '`' && (code || text.find('`', i + 1) != String::npos)) {
			code = !code;
			result += code ? "<tt>" : "</tt>";
		} else if (!code && text.compare(i, 2, "**") == 0 && (bold || text.find("**", i + 2) != String::npos)) {
			bold = !bold;
			result += bold ? "<b>" : "</b>";
			++i;
		} else if (text[i] == '&') {
			result += "&amp;";
		} else if (text[i] == '<') {
			result += "&lt;";
		} else if (text[i] == '>') {
			result += "&gt;";
		} else {
			result += text[i];
		}
	}
	return result;
}

bool
WhatsNew::should_open(const String& seen, bool allowed)
{
	return allowed && seen != get_version();
}
