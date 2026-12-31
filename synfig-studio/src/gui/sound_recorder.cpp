/* === S Y N F I G ========================================================= */
/*!	\file sound_recorder.cpp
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

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include <gui/sound_recorder.h>

#include <glibmm/fileutils.h>
#include <glibmm/main.h>
#include <glibmm/miscutils.h>

#include <gui/localization.h>
#include <synfig/os.h>

#ifdef _WIN32
#	include <io.h>
#	define lb_write _write
#	define lb_close _close
#else
#	include <unistd.h>
#	define lb_write ::write
#	define lb_close ::close
#endif

#endif

using namespace studio;

SoundRecorder::~SoundRecorder()
{
	if (stdin_ >= 0) { lb_write(stdin_, "q\n", 2); lb_close(stdin_); }
	if (pid_) Glib::spawn_close_pid(pid_);
}

std::string
SoundRecorder::find_ffmpeg()
{
#ifdef _WIN32
	const char* name = "ffmpeg.exe";
#else
	const char* name = "ffmpeg";
#endif
	// The one Lullaby ships with its video export comes first
	const std::string beside = Glib::build_filename(synfig::OS::get_binary_path().parent_path().u8string(), name);
	if (Glib::file_test(beside, Glib::FILE_TEST_IS_EXECUTABLE)) return beside;
	return Glib::find_program_in_path("ffmpeg");
}

std::vector<std::string>
SoundRecorder::input_args(const std::string& ffmpeg)
{
#if defined(_WIN32)
	// DirectShow names its devices: take the first microphone FFmpeg lists
	std::string out, err;
	int code = 0;
	try {
		const std::vector<std::string> argv = { ffmpeg, "-hide_banner", "-list_devices", "true", "-f", "dshow", "-i", "dummy" };
		Glib::spawn_sync("", argv, Glib::SPAWN_DEFAULT, Glib::SlotSpawnChildSetup(), &out, &err, &code);
	} catch (...) { return {}; }
	const std::string text = out + err;
	size_t pos = 0;
	while ((pos = text.find('"', pos)) != std::string::npos) {
		const size_t end = text.find('"', pos + 1);
		if (end == std::string::npos) break;
		const size_t line_end = text.find('\n', end);
		const std::string rest = text.substr(end, line_end == std::string::npos ? std::string::npos : line_end - end);
		if (rest.find("(audio)") != std::string::npos)
			return { "-f", "dshow", "-i", "audio=" + text.substr(pos + 1, end - pos - 1) };
		pos = end + 1;
	}
	return {};
#elif defined(__APPLE__)
	(void)ffmpeg;
	return { "-f", "avfoundation", "-i", ":0" };
#else
	(void)ffmpeg;
	return { "-f", "pulse", "-i", "default" };
#endif
}

bool
SoundRecorder::start(const std::string& file, std::string& error)
{
	if (pid_) return false;
	const std::string ffmpeg = find_ffmpeg();
	if (ffmpeg.empty()) { error = _("FFmpeg was not found: install it, or put it beside Lullaby, to record sound."); return false; }
	std::vector<std::string> args = { ffmpeg, "-hide_banner", "-loglevel", "error", "-y" };
	const std::vector<std::string> input = input_args(ffmpeg);
	if (input.empty()) { error = _("No microphone was found."); return false; }
	args.insert(args.end(), input.begin(), input.end());
	for (const char* a : { "-ac", "1", "-ar", "44100", "-c:a", "pcm_s16le" }) args.push_back(a);
	args.push_back(file);
	try {
		Glib::spawn_async_with_pipes("", args, Glib::SPAWN_DO_NOT_REAP_CHILD, Glib::SlotSpawnChildSetup(),
			&pid_, &stdin_, nullptr, nullptr);
	} catch (const Glib::Error& e) {
		error = e.what();
		pid_ = 0;
		return false;
	}
	file_ = file;
	stopping_ = false;
	Glib::signal_child_watch().connect([this](Glib::Pid pid, int status) {
		Glib::spawn_close_pid(pid);
		pid_ = 0;
		if (stdin_ >= 0) { lb_close(stdin_); stdin_ = -1; }
		const bool ok = Glib::file_test(file_, Glib::FILE_TEST_IS_REGULAR) && (stopping_ || status == 0);
		if (done_) { auto done = done_; done_ = nullptr; done(ok); }
	}, pid_);
	return true;
}

void
SoundRecorder::stop(std::function<void(bool)> done)
{
	if (!pid_) { if (done) done(false); return; }
	done_ = done;
	stopping_ = true;
	// "q" makes FFmpeg close the file properly
	if (stdin_ >= 0) { lb_write(stdin_, "q\n", 2); lb_close(stdin_); stdin_ = -1; }
}
