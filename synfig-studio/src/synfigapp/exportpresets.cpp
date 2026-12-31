/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/exportpresets.cpp
**	\brief Export formats offered by the Export menu, mapped onto synfig render targets.
**
**	Lullaby Studio, a fork of Synfig Studio.
**
**	This file is part of Lullaby.
**
**	Lullaby is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**	\endlegal
*/
/* ========================================================================= */

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "exportpresets.h"
#include <synfigapp/localization.h>

#endif

using namespace synfigapp;

const std::vector<ExportPreset>&
synfigapp::export_presets()
{
	// Labels are translated where they are shown; N_ only marks them for xgettext.
	static const std::vector<ExportPreset> presets = {
		{ "mp4_h264",    N_("Video MP4 (H.264)"),                    "ffmpeg",          ".mp4",  "libx264",    8000,  true,  false },
		{ "mov_prores",  N_("Video MOV (ProRes 422)"),               "ffmpeg",          ".mov",  "prores_ks",  50000, true,  false },
		{ "webm_alpha",  N_("Video WebM with transparency (VP9)"),   "ffmpeg",          ".webm", "libvpx-vp9", 8000,  true,  true  },
		{ "gif",         N_("Animated GIF"),                         "gif",             ".gif",  "none",       -1,    true,  true  },
		{ "png_seq",     N_("PNG image sequence"),                   "png",             ".png",  "none",       -1,    false, true  },
		{ "exr_seq",     N_("OpenEXR image sequence"),               "openexr",         ".exr",  "none",       -1,    false, true  },
		{ "jpeg_seq",    N_("JPEG image sequence"),                  "jpeg",            ".jpg",  "none",       -1,    false, false },
		{ "tga_seq",     N_("TGA image sequence"),                   "magick++",        ".tga",  "image-sequence",       -1,    false, true  },
		{ "tiff_seq",    N_("TIFF image sequence"),                  "magick++",        ".tif",  "image-sequence",       -1,    false, true  },
		{ "psd_seq",     N_("PSD image sequence"),                   "magick++",        ".psd",  "image-sequence",       -1,    false, true  },
		{ "spritesheet", N_("PNG sprite sheet (games)"),             "png-spritesheet", ".png",  "none",       -1,    true,  true  },
	};
	return presets;
}

const ExportPreset*
synfigapp::find_export_preset(const std::string& id)
{
	for (const ExportPreset& p : export_presets())
		if (p.id == id)
			return &p;
	return nullptr;
}
