/* === S Y N F I G ========================================================= */
/*!	\file localization.h
**	\brief Localization
**
**	\legal
**	Copyright (c) 2002-2005 Robert B. Quattlebaum Jr., Adrian Bentley
**  Copyright (c) 2010 Carlos López
**
**	This file is part of Synfig.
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
/* ========================================================================= */

/* === S T A R T =========================================================== */

#ifndef __SYNFIG_LOCALIZATION_H
#define __SYNFIG_LOCALIZATION_H

/* === H E A D E R S ======================================================= */

#include <synfig/product.h>

#ifdef ENABLE_NLS
 #include <libintl.h>
 // On Windows libintl.h replaces the printf family with macros (libintl_printf...).
 // That renames methods such as OS::RunPipe::printf and breaks std::snprintf; the core
 // only needs gettext from it.
 #ifdef _WIN32
  #undef printf
  #undef fprintf
  #undef sprintf
  #undef snprintf
  #undef vprintf
  #undef vfprintf
  #undef vsprintf
  #undef vsnprintf
  #undef asprintf
  #undef vasprintf
 #endif
#endif

/* === M A C R O S ========================================================= */

#ifdef ENABLE_NLS
#define _(x) lullaby::brand(dgettext("synfig",x))
#define gettext_noop(x) x
#define N_(x) gettext_noop(x)
#else
#define dgettext(a,x) (x)
#define _(x) lullaby::brand(x)
#define N_(x) (x)
#endif

/* === C L A S S E S & S T R U C T S ======================================= */

inline const char* synfigcore_localize(const char *x)
    { return _(x); }

/* === E N D =============================================================== */

#endif
