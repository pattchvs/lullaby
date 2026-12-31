/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/exportpresets.h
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

#ifndef __SYNFIGAPP_EXPORTPRESETS_H
#define __SYNFIGAPP_EXPORTPRESETS_H

#include <string>
#include <vector>

namespace synfigapp {

//! One entry of the Export menu. Exporting opens the real render dialog with
//! this target, file extension and video codec already chosen, so every format
//! goes through the same renderer as File > Render (progress, cancel, sound).
struct ExportPreset
{
	std::string id;          //!< stable id, kept in settings
	std::string label;       //!< untranslated label (translate with _())
	std::string target;      //!< synfig target name, e.g. "ffmpeg", "png"
	std::string extension;   //!< with the dot, e.g. ".mp4"
	std::string video_codec; //!< ffmpeg codec, or "none" for image targets
	int bitrate_kbps;        //!< -1 lets the target choose
	bool is_movie;           //!< one file (true) or one file per frame (false)
	bool keeps_alpha;        //!< transparency survives in the file
};

//! All presets, movies first.
const std::vector<ExportPreset>& export_presets();

//! Preset with this id, or nullptr.
const ExportPreset* find_export_preset(const std::string& id);

}; // END of namespace synfigapp

#endif
