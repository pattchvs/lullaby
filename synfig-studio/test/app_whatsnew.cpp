/* === L U L L A B Y ======================================================= */
/*!	\file test/app_whatsnew.cpp
**	\brief Tests of the changelog: both languages have the news of the current version.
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

#include <fstream>
#include <iostream>
#include <iterator>

#include <synfigapp/whatsnew.h>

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

std::vector<WhatsNew::Section>
load(const String& name)
{
	std::ifstream file(String(CHANGELOG_DIR) + "/" + name, std::ios::binary);
	return WhatsNew::parse(String(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()));
}

} // END of anonymous namespace

int main()
{
	// The format
	const std::vector<WhatsNew::Section> sample = WhatsNew::parse(
		"# Title\r\n<!-- a\n## 9 \xC2\xB7 comment\n-->\n## 2.0 \xC2\xB7 Two\r\n### Head\r\n- One\r\nText\r\n\r\n## 1.0\n- Old\n");
	CHECK(sample.size() == 2 && sample[0].version == "2.0" && sample[0].title == "Two" && sample[1].version == "1.0" && sample[1].title.empty());
	CHECK(sample[0].entries.size() == 3 && sample[0].entries[0].type == WhatsNew::Entry::HEADING);
	CHECK(sample[0].entries[1].type == WhatsNew::Entry::ITEM && sample[0].entries[1].text == "One");
	CHECK(sample[0].entries[2].type == WhatsNew::Entry::TEXT);
	CHECK(WhatsNew::parse("").empty());
	CHECK(WhatsNew::to_markup("**A & B** > `x**2`") == "<b>A &amp; B</b> &gt; <tt>x**2</tt>");
	CHECK(WhatsNew::to_markup("2 ** 3 ` <") == "2 ** 3 ` &lt;");

	// Once per version, also in a new installation
	CHECK(WhatsNew::should_open("", true) && WhatsNew::should_open("0.0.1", true));
	CHECK(!WhatsNew::should_open(WhatsNew::get_version(), true) && !WhatsNew::should_open("0.0.1", false));

	// The version of the program needs its section, with the same entries in both languages
	const std::vector<WhatsNew::Section> en = load("CHANGELOG.en.md"), pt = load("CHANGELOG.pt_BR.md");
	CHECK(!en.empty() && en.size() == pt.size());
	CHECK(en.front().version == WhatsNew::get_version());
	for (size_t i = 0; i < en.size(); ++i) {
		CHECK(en[i].version == pt[i].version && !en[i].title.empty() && !pt[i].title.empty());
		CHECK(!en[i].entries.empty() && en[i].entries.size() == pt[i].entries.size());
		for (size_t j = 0; j < en[i].entries.size(); ++j)
			CHECK(en[i].entries[j].type == pt[i].entries[j].type);
	}

	std::cout << "OK" << std::endl;
	return 0;
}
