/*!	\file product.cpp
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

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "product.h"

#include <cstring>
#include <map>
#include <mutex>
#include <string>

#endif

static void
replace_all(std::string& text, const std::string& from, const std::string& to)
{
	for (size_t pos = 0; (pos = text.find(from, pos)) != std::string::npos; pos += to.size())
		text.replace(pos, from.size(), to);
}

const char*
lullaby::brand(const char* text)
{
	if (!text || !std::strstr(text, "Synfig"))
		return text;
	// The credit keeps the name of the program Lullaby is made from (About, welcome screen)
	if (std::strstr(text, "Based on Synfig") || std::strstr(text, "Baseado no Synfig"))
		return text;

	// Never freed: static objects may still translate texts during exit.
	static std::mutex& mutex = *new std::mutex;
	static std::map<std::string, std::string>& cache = *new std::map<std::string, std::string>;

	std::lock_guard<std::mutex> lock(mutex);
	std::string& branded = cache[text];
	if (branded.empty()) {
		branded = text;
		replace_all(branded, "Synfig Studio", LULLABY_PRODUCT_NAME);
		replace_all(branded, "Synfig", LULLABY_PRODUCT_NAME);
	}
	return branded.c_str();
}
