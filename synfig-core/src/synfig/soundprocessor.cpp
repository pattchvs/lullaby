/* === S Y N F I G ========================================================= */
/*!	\file synfig/soundprocessor.cpp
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

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>
#include <chrono>
#include <thread>

#ifndef WITHOUT_MLT
#include <Mlt.h>
#endif

#include "general.h"
#include "soundprocessor.h"

#endif

using namespace synfig;

class SoundProcessor::Internal
{
public:
	static bool initialized;
	static String cached_consumer_name;
	std::vector<PlayOptions> stack;
#ifndef WITHOUT_MLT
	static Mlt::Repository* repository;
	Mlt::Profile profile;
	Mlt::Producer *last_track;
	Mlt::Consumer *consumer;
#endif
	double fps;
	bool playing;
	bool has_sound_tracks;
	Time position;

	void apply_fps_to_profile() {
#ifndef WITHOUT_MLT
		// MLT's per-frame audio buffer truncates at very low FPS (e.g. --fps 1 audio extraction);
		// keep MLT's internal audio profile in [12, 240] fps and use exact integer ratios when possible.
		const double clamped = (fps < 12.0) ? 24.0 : std::min(240.0, fps);
		const double rounded = std::round(clamped);
		if (std::fabs(clamped - rounded) < 1e-4) {
			profile.set_frame_rate(static_cast<int>(rounded), 1);
		} else {
			profile.set_frame_rate(static_cast<int>(std::round(clamped * 1000.0)), 1000);
		}
#endif
	}

	void clear() {
#ifndef WITHOUT_MLT
		if (consumer) {
			consumer->stop();
			delete consumer;
			consumer = nullptr;
		}
		if (last_track) {
			delete last_track;
			last_track = nullptr;
		}
		stack.clear();
		stack.push_back(PlayOptions());
#else
		stack.clear();
		stack.push_back(PlayOptions());
#endif
		playing = false;
		has_sound_tracks = false;
		position = Time(0.0);
	}

#ifndef WITHOUT_MLT
	Mlt::Consumer* create_audio_consumer() {
		// MLT-7 ships sdl2_audio / rtaudio (SDL 1.2 sdl_audio was removed in MLT-7)
		static const char* const kCandidates[] = { "sdl2_audio", "rtaudio", "sdl_audio" };
		for (size_t i = 0; i < sizeof(kCandidates) / sizeof(kCandidates[0]); ++i) {
			Mlt::Consumer* c = new Mlt::Consumer(profile, kCandidates[i]);
			if (c->is_valid()) {
				cached_consumer_name = kCandidates[i];
				c->set("real_time", 1);
				c->set("buffer", 2);
				return c;
			}
			delete c;
		}
		return nullptr;
	}
#endif

	Internal():
#ifndef WITHOUT_MLT
		last_track(nullptr), consumer(nullptr),
#endif
		fps(24.0), playing(false), has_sound_tracks(false), position(0.0)
	{
		apply_fps_to_profile();
		clear();
	}
	~Internal() { clear(); }
};

bool SoundProcessor::Internal::initialized = false;
String SoundProcessor::Internal::cached_consumer_name;
#ifndef WITHOUT_MLT
Mlt::Repository* SoundProcessor::Internal::repository = nullptr;
#endif

SoundProcessor::SoundProcessor()
{
	assert(Internal::initialized);
	internal = new Internal();
	infinite = true;
}

SoundProcessor::~SoundProcessor() { delete internal; }

void SoundProcessor::clear()
	{ internal->clear(); }

void SoundProcessor::set_frame_rate(double fps)
{
	if (fps <= 0.0) return;
	internal->fps = fps;
	internal->apply_fps_to_profile();
}

double SoundProcessor::get_frame_rate() const
{
	return internal->fps;
}

bool SoundProcessor::has_audio() const
{
	return internal->has_sound_tracks;
}

String SoundProcessor::preferred_audio_consumer()
{
#ifndef WITHOUT_MLT
	if (!Internal::cached_consumer_name.empty())
		return Internal::cached_consumer_name;
	if (!Internal::initialized)
		return String();
	Mlt::Profile prof;
	static const char* const kCandidates[] = { "sdl2_audio", "rtaudio", "sdl_audio" };
	for (size_t i = 0; i < sizeof(kCandidates) / sizeof(kCandidates[0]); ++i) {
		Mlt::Consumer c(prof, kCandidates[i]);
		if (c.is_valid()) {
			Internal::cached_consumer_name = kCandidates[i];
			return Internal::cached_consumer_name;
		}
	}
#endif
	return String();
}

void SoundProcessor::beginGroup(const PlayOptions &playOptions)
{
	internal->stack.push_back(PlayOptions(
		internal->stack.back().delay + playOptions.delay,
		internal->stack.back().volume * playOptions.volume ));
}

void SoundProcessor::endGroup()
{
	assert(internal->stack.size() > 1);
	if (internal->stack.size() > 1)
		internal->stack.pop_back();
}

void SoundProcessor::addSound(const PlayOptions &playOptions, const Sound &sound)
{
#ifndef WITHOUT_MLT
	PlayOptions options(
			internal->stack.back().delay + playOptions.delay,
			internal->stack.back().volume * playOptions.volume,
			playOptions.crop_start,
			playOptions.crop_end,
			playOptions.fade_in,
			playOptions.fade_out );
	if (options.volume <= 0.0 || sound.filename.empty()) return;

	// Create track
	Mlt::Producer *track = new Mlt::Producer(internal->profile, (String("avformat:") + sound.filename).c_str());
	if (!track->get_producer() || track->get_length() <= 0) {
		delete track;
		track = new Mlt::Producer(internal->profile, (String("vorbis:") + sound.filename).c_str());
		if (!track->get_producer() || track->get_length() <= 0) { delete track; return; }
	}

	const double prof_fps = std::max(1.0, internal->profile.fps());
	int delay = (int)std::round(double(options.delay) * prof_fps);
	int in_f = std::max(0, (int)std::round(double(options.crop_start) * prof_fps));
	const bool has_crop_end = (double(options.crop_end) >= 0.0);
	int out_f = has_crop_end
		? std::min(track->get_length() - 1, (int)std::round(double(options.crop_end) * prof_fps))
		: (track->get_length() - 1);

	if (delay < 0) {
		in_f += -delay;
		delay = 0;
	}
	if (in_f > out_f || in_f >= track->get_length()) {
		delete track;
		return;
	}
	if (in_f > 0 || has_crop_end) {
		track->set_in_and_out(in_f, has_crop_end ? out_f : -1);
	}

	// Volume & Fade In / Fade Out envelope
	if (!approximate_equal(options.volume, Real(1))) {
		Mlt::Filter *filter = new Mlt::Filter(internal->profile, "volume");
		filter->set("gain", double(options.volume));
		track->attach(*filter);
	}
	if (double(options.fade_in) > 0.0) {
		const int fin_frames = std::max(1, (int)std::round(double(options.fade_in) * prof_fps));
		Mlt::Filter *fin = new Mlt::Filter(internal->profile, "volume");
		fin->set("in", in_f);
		fin->set("out", std::min(out_f, in_f + fin_frames));
		fin->set("gain", 0.0);
		fin->set("end", 1.0);
		track->attach(*fin);
	}
	if (double(options.fade_out) > 0.0) {
		const int fout_frames = std::max(1, (int)std::round(double(options.fade_out) * prof_fps));
		Mlt::Filter *fout = new Mlt::Filter(internal->profile, "volume");
		fout->set("in", std::max(in_f, out_f - fout_frames));
		fout->set("out", out_f);
		fout->set("gain", 1.0);
		fout->set("end", 0.0);
		track->attach(*fout);
	}

	if (delay > 0) {
		Mlt::Playlist *playlist = new Mlt::Playlist(internal->profile);
		playlist->blank(delay);
		playlist->append(*track);
		delete track;
		track = playlist;
	}

	internal->has_sound_tracks = true;

	if (!internal->last_track) {
		if (!infinite) {
			internal->last_track = track;
			return;
		}

		bool success = true;
		Mlt::Producer *infinite_track = new Mlt::Producer(internal->profile, "tone");
		if (success && !infinite_track->get_producer()) {
			success = false;
			error("SoundProcessor: cannot create the 'tone' MLT producer for fake infinite track");
		}
		if (success && infinite_track->set("frequency", 1.0)) {
			success = false;
		}
		if (success && infinite_track->set("level", -1000000.0)) {
			success = false;
		}
		if (!infinite_track->get_producer()) {
			delete infinite_track;
			internal->last_track = track;
			return;
		}
		internal->last_track = infinite_track;
	}

	set_position(0.0);

	// Combine tracks
	Mlt::Tractor *tractor = new Mlt::Tractor(internal->profile);
	Mlt::Multitrack *multitrack = tractor->multitrack();
	multitrack->connect(*internal->last_track, 0);
	multitrack->connect(*track, 1);
	delete multitrack;

	Mlt::Transition transition(internal->profile, "mix");
	transition.set("combine", 1);
	Mlt::Field *field = tractor->field();
	field->plant_transition(transition, 0, 1);
	delete field;

	delete internal->last_track;
	internal->last_track = tractor;
#else
	(void)playOptions;
	(void)sound;
#endif
}

void SoundProcessor::set_infinite(bool value)
{
	infinite = value;
}

Time SoundProcessor::get_position() const
{
#ifndef WITHOUT_MLT
	if (!internal->last_track)
		return internal->position;
	return Time(double(internal->last_track->position()) / std::max(1.0, internal->profile.fps()));
#else
	return internal->position;
#endif
}

void SoundProcessor::set_position(Time value)
{
	internal->position = value;
#ifndef WITHOUT_MLT
	const double prof_fps = std::max(1.0, internal->profile.fps());
	const int target_frame = std::max(0, (int)std::round(double(value) * prof_fps));
	if (internal->last_track) {
		if (std::abs(internal->last_track->position() - target_frame) < 1)
			return;
		// Glitch-free seek: seek track and purge consumer buffer without tearing down audio device
		internal->last_track->seek(target_frame);
		if (internal->playing && internal->consumer)
			internal->consumer->purge();
	}
#endif
}

bool SoundProcessor::get_playing() const
	{ return internal->playing; }

void SoundProcessor::set_playing(bool value)
{
#ifndef WITHOUT_MLT
	if (value == internal->playing) return;
	internal->playing = value;
	if (internal->playing) {
		if (internal->last_track) {
			internal->last_track->set_speed(1.0);
			if (!internal->consumer) {
				internal->consumer = internal->create_audio_consumer();
				if (internal->consumer)
					internal->consumer->connect(*internal->last_track);
			}
			if (internal->consumer) {
				internal->consumer->start();
			} else {
				internal->playing = false;
			}
		}
	} else {
		if (internal->consumer) {
			internal->consumer->stop();
			delete internal->consumer;
			internal->consumer = nullptr;
		}
	}
#else
	internal->playing = value;
#endif
}

void SoundProcessor::scrub_slice(Time value, double /*duration_sec*/)
{
	internal->position = value;
#ifndef WITHOUT_MLT
	if (!internal->last_track || !internal->has_sound_tracks)
		return;
	const double prof_fps = std::max(1.0, internal->profile.fps());
	const int target_frame = std::max(0, (int)std::round(double(value) * prof_fps));
	internal->last_track->seek(target_frame);
	if (internal->consumer)
		internal->consumer->purge();
#endif
}

void SoundProcessor::do_export(String path)
{
#ifndef WITHOUT_MLT
	if (!internal->last_track)
		return;
	// Not Consumer::run(): it checks is_stopped() and only then listens for
	// "consumer-stopped", so a short track that ends in between waits forever. Under load
	// the avformat consumer can also fail to get going without reporting anything. Start
	// it, watch that it makes progress, and retry a stalled export a few times.
	for (int attempt = 0; attempt < 3; ++attempt) {
		if (internal->consumer) {
			internal->consumer->stop();
			delete internal->consumer;
			internal->consumer = nullptr;
		}
		internal->last_track->set_speed(1.0);
		internal->last_track->seek(0);
		internal->consumer = new Mlt::Consumer(internal->profile, "avformat");
		internal->consumer->connect(*internal->last_track);
		internal->consumer->set("target", path.c_str());
		// A file export must not run in real time: under load the real-time consumer drops audio.
		internal->consumer->set("real_time", 0);
		internal->consumer->set("terminate_on_pause", 1);
		if (internal->consumer->start() != 0)
			continue;

		int last_position = -1;
		auto last_change = std::chrono::steady_clock::now();
		bool stalled = false;
		while (!internal->consumer->is_stopped()) {
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
			const int position = internal->last_track->position();
			const auto now = std::chrono::steady_clock::now();
			if (position != last_position) {
				last_position = position;
				last_change = now;
			} else if (now - last_change > std::chrono::seconds(3)) {
				stalled = true;
				break;
			}
		}
		internal->consumer->stop();
		if (!stalled)
			return;
		synfig::warning("Sound export stalled, retrying (%d)", attempt + 1);
	}
	synfig::error("Sound export did not finish; the movie is written without sound");
	std::remove(path.c_str());
#else
	(void)path;
#endif
}

bool SoundProcessor::subsys_init() {
	if (!Internal::initialized) {
#ifndef WITHOUT_MLT
		Internal::repository = Mlt::Factory::init();
		Internal::initialized = (Internal::repository != nullptr);
#else
		Internal::initialized = true;
#endif
	}
	return Internal::initialized;
}

bool SoundProcessor::subsys_stop()
{
#ifndef WITHOUT_MLT
	Mlt::Factory::close();
#endif
	return true;
}
