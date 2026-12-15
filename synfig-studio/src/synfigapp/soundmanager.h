/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/soundmanager.h
**	\brief T8.10 Harmony-style Sound & Lip-Sync Engine (Enable Sound / Scrubbing,
**	       Sound Display modes, Sound Layer & Element Editor, Crop Start/End,
**	       Timeline Waveforms, Lip-Sync Auto/Manual Phonemes & Switch sync,
**	       Audio Track Synchronization, .wav/.aiff/.mp3 Import, Fade In/Out
**	       Volume Envelopes, Playback Sound Toggle, and Detailed Audio Bin).
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIGAPP_SOUNDMANAGER_H
#define __SYNFIGAPP_SOUNDMANAGER_H

#include <cstdint>
#include <map>
#include <vector>

#include <synfig/canvas.h>
#include <synfig/layer.h>
#include <synfig/string.h>
#include <synfig/time.h>

namespace synfigapp {

class CanvasInterface;

enum SoundFormat {
	SOUND_FMT_UNKNOWN = 0,
	SOUND_FMT_WAV = 1,
	SOUND_FMT_AIFF = 2,
	SOUND_FMT_MP3 = 3
};

enum SoundDisplayFlags {
	SOUND_DISPLAY_NAME         = 1u << 0,
	SOUND_DISPLAY_MOUTH_SHAPES = 1u << 1,
	SOUND_DISPLAY_WAVEFORM     = 1u << 2,
	SOUND_DISPLAY_ALL          = SOUND_DISPLAY_NAME | SOUND_DISPLAY_MOUTH_SHAPES | SOUND_DISPLAY_WAVEFORM
};

//! Preston Blair / Harmony 8 standard lip-sync mouth shapes
enum MouthShape {
	MOUTH_X = 0, //!< Closed / silence / rest
	MOUTH_A = 1, //!< Closed consonant (M, B, P)
	MOUTH_B = 2, //!< Slightly open consonant (K, S, T, N, EE)
	MOUTH_C = 3, //!< Open vowel (E, EH, AE)
	MOUTH_D = 4, //!< Wide open vowel (AA, AI)
	MOUTH_E = 5, //!< Rounded medium vowel (O, OH)
	MOUTH_F = 6, //!< Narrow puckered (OO, U, W)
	MOUTH_G = 7  //!< Upper teeth on lower lip (F, V)
};

struct AudioFileInfo {
	SoundFormat format;
	synfig::String format_label;
	int sample_rate;
	int channels;
	int bits_per_sample;
	int bitrate_kbps;
	double duration_sec;
	size_t total_samples;
	bool valid;

	AudioFileInfo():
		format(SOUND_FMT_UNKNOWN),
		format_label("UNKNOWN"),
		sample_rate(0),
		channels(0),
		bits_per_sample(0),
		bitrate_kbps(0),
		duration_sec(0.0),
		total_samples(0),
		valid(false) {}

	int total_frames(double fps = 24.0) const;
};

struct FrameWaveformSample {
	int frame;
	float min_val;
	float max_val;
	float rms;

	FrameWaveformSample(): frame(0), min_val(0.0f), max_val(0.0f), rms(0.0f) {}
};

struct VolumeEnvelopePoint {
	double frame; //!< Timeline frame coordinate
	double gain;  //!< Linear gain [0.0 .. 2.0]

	VolumeEnvelopePoint(): frame(0.0), gain(1.0) {}
	VolumeEnvelopePoint(double f, double g): frame(f), gain(g) {}
};

struct ScrubPreview {
	bool active;
	int frame;
	float rms;
	float peak;
	MouthShape mouth;
	std::vector<float> pcm_slice;

	ScrubPreview(): active(false), frame(0), rms(0.0f), peak(0.0f), mouth(MOUTH_X) {}
};

struct SoundClip {
	synfig::String id;
	synfig::String name;
	synfig::String filepath;
	AudioFileInfo info;

	int start_frame;          //!< Exposed start frame on timeline (crop start)
	int end_frame;            //!< Exposed end frame on timeline (crop end, inclusive)
	int source_offset_frames; //!< Trim offset into source audio in frames
	double sync_offset_sec;   //!< Fine audio synchronization offset (seconds)

	double volume;
	bool muted;
	bool solo;
	int fade_in_frames;
	int fade_out_frames;
	std::vector<VolumeEnvelopePoint> envelope;

	//! Cached normalized mono samples [-1..1] for waveform, scrubbing & lip-sync analysis
	std::vector<float> mono_samples;
	//! Per-frame lip-sync phoneme map (timeline frame -> MouthShape)
	std::map<int, MouthShape> lipsync_map;
	//! Linked native Synfig `sound` layer in the scene
	synfig::Layer::Handle sound_layer;

	SoundClip():
		start_frame(0),
		end_frame(48),
		source_offset_frames(0),
		sync_offset_sec(0.0),
		volume(1.0),
		muted(false),
		solo(false),
		fade_in_frames(0),
		fade_out_frames(0) {}
};

struct AudioBinEntry {
	synfig::String clip_id;
	synfig::String display_name;
	synfig::String filepath;
	synfig::String format_label;
	int sample_rate;
	int channels;
	int bits_per_sample;
	double duration_sec;
	int start_frame;
	int end_frame;
	double volume;
	int fade_in_frames;
	int fade_out_frames;
	size_t phoneme_count;
	bool muted;
	synfig::String layer_name;

	AudioBinEntry():
		sample_rate(0),
		channels(0),
		bits_per_sample(0),
		duration_sec(0.0),
		start_frame(0),
		end_frame(0),
		volume(1.0),
		fade_in_frames(0),
		fade_out_frames(0),
		phoneme_count(0),
		muted(false) {}
};

class SoundManager {
	std::vector<SoundClip> clips_;
	int next_clip_id_;
	bool sound_enabled_;
	bool playback_sound_enabled_;
	bool sound_scrubbing_enabled_;
	bool show_waveforms_in_timeline_;
	unsigned int display_flags_;

	synfig::String alloc_id();
	static void sync_layer_params(CanvasInterface& ci, const SoundClip& clip, double fps);

public:
	SoundManager():
		next_clip_id_(1),
		sound_enabled_(true),
		playback_sound_enabled_(true),
		sound_scrubbing_enabled_(true),
		show_waveforms_in_timeline_(true),
		display_flags_(SOUND_DISPLAY_ALL) {}

	static SoundManager& instance();

	// Global Sound / Scrubbing / Playback / Display settings
	void set_sound_enabled(bool enabled) { sound_enabled_ = enabled; }
	bool is_sound_enabled() const { return sound_enabled_; }

	void set_playback_sound_enabled(bool enabled) { playback_sound_enabled_ = enabled; }
	bool is_playback_sound_enabled() const { return sound_enabled_ && playback_sound_enabled_; }

	void set_sound_scrubbing_enabled(bool enabled) { sound_scrubbing_enabled_ = enabled; }
	bool is_sound_scrubbing_enabled() const { return sound_enabled_ && sound_scrubbing_enabled_; }

	void set_show_waveforms_in_timeline(bool show) { show_waveforms_in_timeline_ = show; }
	bool show_waveforms_in_timeline() const { return show_waveforms_in_timeline_; }

	void set_display_flags(unsigned int flags) { display_flags_ = flags; }
	unsigned int display_flags() const { return display_flags_; }
	bool has_display_flag(SoundDisplayFlags f) const { return (display_flags_ & static_cast<unsigned int>(f)) != 0; }

	// Format inspection & decoding (.wav, .aiff, .mp3)
	static SoundFormat detect_format(const synfig::String& filepath);
	static AudioFileInfo inspect_audio_file(const synfig::String& filepath, std::vector<float>* out_mono = nullptr);
	static std::vector<synfig::String> supported_extensions();

	// Mouth shape helpers
	static synfig::String mouth_shape_name(MouthShape shape);
	static MouthShape mouth_shape_from_name(const synfig::String& name);

	// Sound Layer creation & Sound Element Editor operations
	synfig::String import_sound_layer(
		CanvasInterface& ci,
		const synfig::String& filepath,
		int start_frame = 0,
		int end_frame = -1,
		double fps = 24.0);

	bool crop_sound(
		CanvasInterface& ci,
		const synfig::String& clip_id,
		int new_start_frame,
		int new_end_frame,
		double fps = 24.0);

	synfig::String split_clip(
		CanvasInterface& ci,
		const synfig::String& clip_id,
		int split_frame,
		double fps = 24.0);

	bool set_clip_volume(CanvasInterface& ci, const synfig::String& clip_id, double volume, double fps = 24.0);
	bool set_clip_muted(CanvasInterface& ci, const synfig::String& clip_id, bool muted, double fps = 24.0);

	// Fade In / Fade Out & Custom Volume Envelope
	bool apply_fade_in_out(
		CanvasInterface& ci,
		const synfig::String& clip_id,
		int fade_in_frames,
		int fade_out_frames,
		double fps = 24.0);
	bool add_envelope_point(CanvasInterface& ci, const synfig::String& clip_id, double frame, double gain, double fps = 24.0);
	static double evaluate_volume_at_frame(const SoundClip& clip, double frame);

	// Synchronize animation / cue point to audio track
	bool synchronize_to_audio_track(
		CanvasInterface& ci,
		const synfig::String& clip_id,
		int target_timeline_frame,
		double audio_cue_sec,
		double fps = 24.0);

	// Timeline Waveform & Scrubbing
	std::vector<FrameWaveformSample> compute_timeline_waveform(
		const synfig::String& clip_id,
		int from_frame,
		int to_frame,
		double fps = 24.0) const;

	ScrubPreview scrub_frame(int frame, double fps = 24.0) const;

	// Lip-Sync Analysis, Preview, Manual Phoneme Override & Switch Layer Sync
	size_t auto_detect_lipsync(const synfig::String& clip_id, double fps = 24.0);
	bool set_phoneme_at_frame(const synfig::String& clip_id, int frame, MouthShape shape);
	MouthShape preview_mouth_at_frame(const synfig::String& clip_id, int frame) const;
	bool apply_lipsync_to_switch_layer(
		CanvasInterface& ci,
		const synfig::Layer::Handle& switch_layer,
		const synfig::String& clip_id,
		double fps = 24.0);

	// Detailed Audio Bin view
	std::vector<AudioBinEntry> get_audio_bin(const synfig::Canvas::Handle& canvas, double fps = 24.0) const;

	// Clip registry access
	SoundClip* find_clip(const synfig::String& id);
	const SoundClip* find_clip(const synfig::String& id) const;
	SoundClip* active_clip();
	const std::vector<SoundClip>& clips() const { return clips_; }
	void clear_registry() { clips_.clear(); next_clip_id_ = 1; }
};

} // namespace synfigapp

#endif // __SYNFIGAPP_SOUNDMANAGER_H
