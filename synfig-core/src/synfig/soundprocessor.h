/* === S Y N F I G ========================================================= */
/*!	\file synfig/soundprocessor.h
**	\brief Audio playback, synchronization & scrubbing engine (MLT-7 ready)
**
**	\legal
**	......... ... 2014 Ivan Mahonin
**	Copyright (c) 2026 Lullaby Contributors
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

#ifndef __SYNFIG_SOUNDPROCESSOR_H
#define __SYNFIG_SOUNDPROCESSOR_H

#include <limits>
#include <map>

#include <synfig/handle.h>
#include "filesystem.h"
#include "real.h"
#include "time.h"

namespace synfig
{

class SoundProcessor
{
public:
	class PlayOptions {
	public:
		Time delay;
		Real volume;
		Time crop_start;   //!< Optional trim in-point inside source audio (>= 0)
		Time crop_end;     //!< Optional trim out-point inside source audio (< 0 = full length)
		Time fade_in;      //!< Fade-in duration in seconds
		Time fade_out;     //!< Fade-out duration in seconds

		PlayOptions(): delay(0.0), volume(1.0), crop_start(0.0), crop_end(-1.0), fade_in(0.0), fade_out(0.0) { }
		explicit PlayOptions(Time delay, Real volume, Time crop_start = Time(0.0), Time crop_end = Time(-1.0), Time fade_in = Time(0.0), Time fade_out = Time(0.0)):
			delay(delay), volume(volume), crop_start(crop_start), crop_end(crop_end), fade_in(fade_in), fade_out(fade_out) { }
	};

	class Sound {
	public:
		String filename;
		Sound(): filename() { }
		explicit Sound(const String &filename): filename(FileSystem::fix_slashes(filename)) { }
	};

private:
	class Internal;
	Internal *internal;
	bool infinite;

public:
	SoundProcessor();
	~SoundProcessor();

	void clear();

	//! Align MLT profile frame rate to the scene frame rate (e.g. 24, 25, 30, 60 fps)
	void set_frame_rate(double fps);
	double get_frame_rate() const;

	//! True if at least one audible sound track was added since last clear()
	bool has_audio() const;

	void beginGroup(const PlayOptions &playOptions);
	void endGroup();

	void addSound(const PlayOptions &playOptions, const Sound &sound);

	Time get_position() const;
	void set_position(Time value);

	void set_infinite(bool value);

	bool get_playing() const;
	void set_playing(bool value);

	//! Play a brief audio snippet at `value` for Harmony-style audio scrubbing
	void scrub_slice(Time value, double duration_sec = 0.06);

	//! Name of active MLT audio consumer ("sdl2_audio", "rtaudio", "sdl_audio", or "")
	static String preferred_audio_consumer();

	void do_export(String path);

	static bool subsys_init();
	static bool subsys_stop();
};

}; /* end namespace synfig */

#endif
