/* === S Y N F I G ========================================================= */
/*!	\file sound_recorder.h
**	\brief Records a speech line from the microphone with FFmpeg
**
**	\legal
**	Copyright (c) 2026 Lullaby contributors
**
**	This file is part of Lullaby, a fork of Synfig Studio.
**
**	Lullaby is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**	\endlegal
*/

#ifndef __SYNFIG_STUDIO_SOUND_RECORDER_H
#define __SYNFIG_STUDIO_SOUND_RECORDER_H

#include <functional>
#include <string>
#include <vector>

#include <glibmm/spawn.h>

namespace studio {

//! FFmpeg reads the system's default microphone into a WAV file. What differs per system
//! (PulseAudio on Linux, AVFoundation on macOS, DirectShow on Windows) is only in input_args().
class SoundRecorder
{
public:
	~SoundRecorder();

	//! FFmpeg next to Lullaby, or on the PATH; empty when there is none
	static std::string find_ffmpeg();
	//! The input arguments for this system's default microphone; empty when none is found
	static std::vector<std::string> input_args(const std::string& ffmpeg);

	//! Starts recording into file; false (and the reason in error) if it cannot
	bool start(const std::string& file, std::string& error);
	//! Asks FFmpeg to finish the file; done(ok) is called when it has
	void stop(std::function<void(bool)> done);
	bool recording() const { return pid_ != 0; }
	const std::string& file() const { return file_; }

private:
	Glib::Pid pid_ = 0;
	int stdin_ = -1;
	std::string file_;
	std::function<void(bool)> done_;
	bool stopping_ = false;
};

} // namespace studio

#endif
