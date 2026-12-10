/* === L U L L A B Y ======================================================= */
/*!	\file filesystem_temporary.cpp
**	\brief Test FileSystemTemporary::reserve_temporary_filename()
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
**	\endlegal
*/
/* ========================================================================= */

#include <synfig/filesystemnative.h>
#include <synfig/filesystemtemporary.h>
#include <synfig/guid.h>

#include "test_base.h"

using namespace synfig;

//! A new install has no folder for temporary files yet, and user names may have accents.
void test_reserve_creates_missing_folder()
{
	const filesystem::Path root = FileSystemTemporary::get_system_temporary_directory() / ("lullaby_test_" + GUID().get_string());
	const filesystem::Path dir = root / filesystem::Path("Usuária") / filesystem::Path("Lullaby") / filesystem::Path("tmp");
	ASSERT_FALSE(FileSystemNative::instance()->is_directory(dir.u8string()))

	auto reserved = FileSystemTemporary::reserve_temporary_filename(dir, "synfig", ".sif");
	ASSERT(bool(reserved.second))
	ASSERT(FileSystemNative::instance()->is_directory(dir.u8string()))
	ASSERT_EQUAL(dir.u8string(), reserved.first.parent_path().u8string())

	// A second name is another file.
	auto other = FileSystemTemporary::reserve_temporary_filename(dir, "synfig", ".sif");
	ASSERT(bool(other.second))
	ASSERT_NOT_EQUAL(reserved.first.u8string(), other.first.u8string())

	reserved.second.reset();
	other.second.reset();
	for (const auto& name : { reserved.first, other.first }) {
		filesystem::Path lock = name;
		lock.concat(".lock");
		FileSystemNative::instance()->file_remove(lock.u8string());
	}
	FileSystemNative::instance()->file_remove(dir.u8string());
	FileSystemNative::instance()->file_remove((root / filesystem::Path("Usuária") / filesystem::Path("Lullaby")).u8string());
	FileSystemNative::instance()->file_remove((root / filesystem::Path("Usuária")).u8string());
	FileSystemNative::instance()->file_remove(root.u8string());
}

int main()
{
	TEST_SUITE_BEGIN()
	TEST_FUNCTION(test_reserve_creates_missing_folder)
	TEST_SUITE_END()
	return tst_exit_status;
}
