/* === S Y N F I G ========================================================= */
/*!	\file macos_fonts.cpp
**	\brief Registers the bundled interface fonts with CoreText (macOS only)
**
**	This file is part of Lullaby, a fork of Synfig Studio.
**	Licensed under the GNU General Public License, version 3 or later.
*/
/* ========================================================================= */

#include <CoreText/CoreText.h>
#include <cstring>

// Kept apart from app.cpp: the CoreFoundation headers define names (Point, Rect)
// that clash with synfig's.
bool
lullaby_register_font_file_macos(const char* path)
{
	CFURLRef url = CFURLCreateFromFileSystemRepresentation(nullptr,
		reinterpret_cast<const UInt8*>(path), (CFIndex)std::strlen(path), false);
	if (!url)
		return false;
	CFErrorRef err = nullptr;
	const bool ok = CTFontManagerRegisterFontsForURL(url, kCTFontManagerScopeProcess, &err);
	if (err)
		CFRelease(err);
	CFRelease(url);
	return ok;
}
