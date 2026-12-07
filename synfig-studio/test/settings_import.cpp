/*!	\file settings_import.cpp
**	\brief Tests for the settings folder and the import from Synfig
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

#include <glib/gstdio.h>
#include <giomm/init.h>
#include <glibmm.h>

#include <synfigapp/action.h>
#include <synfigapp/main.h>

#include "test_base.h"

using synfig::filesystem::Path;

static std::string root;

static std::string at(const std::string& name) { return Glib::build_filename(root, name); }

static Path path(const std::string& name) { return Path(Glib::filename_to_utf8(at(name))); }

void
test_lullaby_and_synfig_folders_differ()
{
	Glib::unsetenv("LULLABY_USER_SETTINGS");
	ASSERT(synfigapp::Main::get_user_app_directory().u8string() != synfigapp::Main::get_synfig_app_directory().u8string())

	// A variable meant for Synfig must not move Lullaby's folder
	const std::string before = synfigapp::Main::get_user_app_directory().u8string();
	Glib::setenv("SYNFIG_USER_SETTINGS", root);
	ASSERT_EQUAL(before, synfigapp::Main::get_user_app_directory().u8string())
	Glib::unsetenv("SYNFIG_USER_SETTINGS");
}

void
test_import_copies_preferences_and_plugins_only()
{
	ASSERT(synfigapp::Main::import_synfig_settings(path("synfig"), path("new/lullaby")))
	ASSERT_EQUAL(std::string("prefs"), Glib::file_get_contents(at("new/lullaby/settings-1.4")))
	ASSERT_EQUAL(std::string("xml"), Glib::file_get_contents(at("new/lullaby/plugins/one/plugin.xml")))
	ASSERT(!Glib::file_test(at("new/lullaby/tmp"), Glib::FILE_TEST_EXISTS))
	ASSERT_EQUAL(std::string("prefs"), Glib::file_get_contents(at("synfig/settings-1.4")))
}

void
test_import_never_overwrites()
{
	Glib::file_set_contents(at("new/lullaby/settings-1.4"), "mine");
	ASSERT(synfigapp::Main::import_synfig_settings(path("synfig"), path("new/lullaby")))
	ASSERT_EQUAL(std::string("mine"), Glib::file_get_contents(at("new/lullaby/settings-1.4")))
}

int main()
{
	Glib::init();
	Gio::init();

	gchar* dir = g_dir_make_tmp("lullaby-test-XXXXXX", nullptr);
	root = dir;
	g_free(dir);
	g_mkdir_with_parents(at("synfig/plugins/one").c_str(), 0755);
	g_mkdir_with_parents(at("synfig/tmp").c_str(), 0755);
	Glib::file_set_contents(at("synfig/settings-1.4"), "prefs");
	Glib::file_set_contents(at("synfig/plugins/one/plugin.xml"), "xml");
	Glib::file_set_contents(at("synfig/tmp/scene.sif"), "temporary");

	TEST_SUITE_BEGIN()
	TEST_FUNCTION(test_lullaby_and_synfig_folders_differ)
	TEST_FUNCTION(test_import_copies_preferences_and_plugins_only)
	TEST_FUNCTION(test_import_never_overwrites)
	TEST_SUITE_END()
	return tst_exit_status;
}
