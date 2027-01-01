/*!	\file product.cpp
**	\brief Tests for the product name in user-visible texts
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

#include <synfig/product.h>

#include "test_base.h"

void
test_brand_replaces_every_mention()
{
	ASSERT_EQUAL(std::string("Lullaby files; restart Lullaby."), std::string(lullaby::brand("Synfig files; restart Synfig Studio.")))
}

void
test_brand_keeps_other_texts_and_addresses()
{
	const char* text = "https://synfig.readthedocs.io";
	ASSERT_EQUAL(text, lullaby::brand(text))
}

void
test_brand_result_stays_valid()
{
	const char* first = lullaby::brand("About Synfig Studio");
	for (int i = 0; i < 100; ++i)
		lullaby::brand(("Synfig " + std::to_string(i)).c_str());
	ASSERT_EQUAL(std::string("About Lullaby"), std::string(first))
	ASSERT_EQUAL(first, lullaby::brand("About Synfig Studio"))
}

static void
test_brand_keeps_the_credit()
{
	ASSERT_EQUAL(std::string("Based on Synfig Studio. GPL-3.0 license."), std::string(lullaby::brand("Based on Synfig Studio. GPL-3.0 license.")))
	ASSERT_EQUAL(std::string("Baseado no Synfig Studio. Licen\xC3\xA7" "a GPL-3.0."), std::string(lullaby::brand("Baseado no Synfig Studio. Licen\xC3\xA7" "a GPL-3.0.")))
}

int main()
{
	TEST_SUITE_BEGIN()
	TEST_FUNCTION(test_brand_replaces_every_mention)
	TEST_FUNCTION(test_brand_keeps_other_texts_and_addresses)
	TEST_FUNCTION(test_brand_result_stays_valid)
	TEST_FUNCTION(test_brand_keeps_the_credit)
	TEST_SUITE_END()
	return tst_exit_status;
}
