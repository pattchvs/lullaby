/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/soundmanager.cpp
**	\brief T8.10 Harmony-style Sound & Lip-Sync Engine implementation.
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "soundmanager.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>

#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/waypoint.h>

#include <synfigapp/action.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/localization.h>

#endif

using namespace synfig;
using namespace synfigapp;

namespace {

static uint16_t read_u16_le(const unsigned char* p)
{
	return static_cast<uint16_t>(p[0] | (uint16_t(p[1]) << 8));
}

static uint32_t read_u32_le(const unsigned char* p)
{
	return static_cast<uint32_t>(p[0] | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24));
}

static uint16_t read_u16_be(const unsigned char* p)
{
	return static_cast<uint16_t>((uint16_t(p[0]) << 8) | p[1]);
}

static uint32_t read_u32_be(const unsigned char* p)
{
	return static_cast<uint32_t>((uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3]);
}

static double decode_ieee80_be(const unsigned char* p)
{
	const int sign = (p[0] & 0x80) ? -1 : 1;
	const int expon = ((int(p[0] & 0x7F) << 8) | p[1]) - 16383;
	uint64_t hi = (uint64_t(p[2]) << 24) | (uint64_t(p[3]) << 16) | (uint64_t(p[4]) << 8) | p[5];
	uint64_t lo = (uint64_t(p[6]) << 24) | (uint64_t(p[7]) << 16) | (uint64_t(p[8]) << 8) | p[9];
	if (expon == -16383 && hi == 0 && lo == 0)
		return 0.0;
	double val = std::ldexp(double(hi), expon - 31) + std::ldexp(double(lo), expon - 63);
	return sign < 0 ? -val : val;
}

static String basename_of(const String& path)
{
	const size_t pos = path.find_last_of("/\\");
	return (pos == String::npos) ? path : path.substr(pos + 1);
}

static String lower_ext(const String& path)
{
	const size_t dot = path.find_last_of('.');
	if (dot == String::npos) return String();
	String ext = path.substr(dot);
	for (size_t i = 0; i < ext.size(); ++i)
		ext[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(ext[i])));
	return ext;
}

static bool parse_wav(const std::vector<unsigned char>& buf, AudioFileInfo& info, std::vector<float>* out_mono)
{
	if (buf.size() < 44) return false;
	if (std::memcmp(&buf[0], "RIFF", 4) != 0 || std::memcmp(&buf[8], "WAVE", 4) != 0)
		return false;

	uint16_t audio_fmt = 0;
	uint16_t channels = 0;
	uint32_t sample_rate = 0;
	uint16_t bits_per_sample = 0;
	size_t data_offset = 0;
	size_t data_size = 0;

	size_t off = 12;
	while (off + 8 <= buf.size()) {
		const uint32_t csize = read_u32_le(&buf[off + 4]);
		const size_t body = off + 8;
		if (std::memcmp(&buf[off], "fmt ", 4) == 0 && body + 16 <= buf.size()) {
			audio_fmt = read_u16_le(&buf[body + 0]);
			channels = read_u16_le(&buf[body + 2]);
			sample_rate = read_u32_le(&buf[body + 4]);
			bits_per_sample = read_u16_le(&buf[body + 14]);
		} else if (std::memcmp(&buf[off], "data", 4) == 0) {
			data_offset = body;
			data_size = std::min(size_t(csize), buf.size() - body);
			break;
		}
		off = body + csize + (csize & 1u);
	}

	if (channels == 0 || sample_rate == 0 || bits_per_sample == 0 || data_offset == 0)
		return false;

	const size_t bytes_per_sample = std::max<size_t>(1, bits_per_sample / 8);
	const size_t frame_bytes = bytes_per_sample * channels;
	const size_t num_frames = frame_bytes > 0 ? (data_size / frame_bytes) : 0;

	info.format = SOUND_FMT_WAV;
	info.format_label = "WAV";
	info.sample_rate = static_cast<int>(sample_rate);
	info.channels = static_cast<int>(channels);
	info.bits_per_sample = static_cast<int>(bits_per_sample);
	info.bitrate_kbps = static_cast<int>((uint64_t(sample_rate) * channels * bits_per_sample) / 1000u);
	info.total_samples = num_frames;
	info.duration_sec = double(num_frames) / double(sample_rate);
	info.valid = true;

	if (out_mono) {
		out_mono->assign(num_frames, 0.0f);
		for (size_t i = 0; i < num_frames; ++i) {
			double acc = 0.0;
			for (size_t ch = 0; ch < channels; ++ch) {
				const size_t p = data_offset + i * frame_bytes + ch * bytes_per_sample;
				if (p + bytes_per_sample > buf.size()) break;
				double s = 0.0;
				if (audio_fmt == 3 && bits_per_sample == 32) {
					float fv = 0.0f;
					std::memcpy(&fv, &buf[p], 4);
					s = fv;
				} else if (bits_per_sample == 8) {
					s = (double(buf[p]) - 128.0) / 128.0;
				} else if (bits_per_sample == 16) {
					const int16_t iv = static_cast<int16_t>(read_u16_le(&buf[p]));
					s = double(iv) / 32768.0;
				} else if (bits_per_sample == 24) {
					int32_t iv = int32_t(buf[p]) | (int32_t(buf[p + 1]) << 8) | (int32_t(buf[p + 2]) << 16);
					if (iv & 0x800000) iv |= ~0xFFFFFF;
					s = double(iv) / 8388608.0;
				} else if (bits_per_sample == 32) {
					const int32_t iv = static_cast<int32_t>(read_u32_le(&buf[p]));
					s = double(iv) / 2147483648.0;
				}
				acc += s;
			}
			(*out_mono)[i] = static_cast<float>(std::max(-1.0, std::min(1.0, acc / double(channels))));
		}
	}
	return true;
}

static bool parse_aiff(const std::vector<unsigned char>& buf, AudioFileInfo& info, std::vector<float>* out_mono)
{
	if (buf.size() < 38) return false;
	if (std::memcmp(&buf[0], "FORM", 4) != 0) return false;
	if (std::memcmp(&buf[8], "AIFF", 4) != 0 && std::memcmp(&buf[8], "AIFC", 4) != 0)
		return false;

	uint16_t channels = 0;
	uint32_t num_frames = 0;
	uint16_t bits_per_sample = 0;
	double sample_rate = 0.0;
	size_t ssnd_offset = 0;
	size_t ssnd_size = 0;

	size_t off = 12;
	while (off + 8 <= buf.size()) {
		const uint32_t csize = read_u32_be(&buf[off + 4]);
		const size_t body = off + 8;
		if (std::memcmp(&buf[off], "COMM", 4) == 0 && body + 18 <= buf.size()) {
			channels = read_u16_be(&buf[body + 0]);
			num_frames = read_u32_be(&buf[body + 2]);
			bits_per_sample = read_u16_be(&buf[body + 6]);
			sample_rate = decode_ieee80_be(&buf[body + 8]);
		} else if (std::memcmp(&buf[off], "SSND", 4) == 0 && body + 8 <= buf.size()) {
			const uint32_t data_off = read_u32_be(&buf[body + 0]);
			ssnd_offset = body + 8 + data_off;
			ssnd_size = (ssnd_offset <= buf.size())
				? std::min(size_t(csize > 8 + data_off ? csize - 8 - data_off : 0), buf.size() - ssnd_offset)
				: 0;
		}
		off = body + csize + (csize & 1u);
	}

	if (channels == 0 || sample_rate <= 1.0 || bits_per_sample == 0)
		return false;

	const size_t bytes_per_sample = std::max<size_t>(1, bits_per_sample / 8);
	const size_t frame_bytes = bytes_per_sample * channels;
	const size_t avail_frames = (ssnd_offset > 0 && frame_bytes > 0) ? (ssnd_size / frame_bytes) : 0;
	const size_t final_frames = num_frames > 0 ? std::min(size_t(num_frames), std::max(size_t(num_frames), avail_frames)) : avail_frames;

	info.format = SOUND_FMT_AIFF;
	info.format_label = "AIFF";
	info.sample_rate = static_cast<int>(std::round(sample_rate));
	info.channels = static_cast<int>(channels);
	info.bits_per_sample = static_cast<int>(bits_per_sample);
	info.bitrate_kbps = static_cast<int>((sample_rate * channels * bits_per_sample) / 1000.0);
	info.total_samples = final_frames;
	info.duration_sec = double(final_frames) / sample_rate;
	info.valid = true;

	if (out_mono) {
		const size_t decode_n = std::min(final_frames, avail_frames);
		out_mono->assign(decode_n, 0.0f);
		for (size_t i = 0; i < decode_n; ++i) {
			double acc = 0.0;
			for (size_t ch = 0; ch < channels; ++ch) {
				const size_t p = ssnd_offset + i * frame_bytes + ch * bytes_per_sample;
				if (p + bytes_per_sample > buf.size()) break;
				double s = 0.0;
				if (bits_per_sample == 8) {
					s = double(static_cast<int8_t>(buf[p])) / 128.0;
				} else if (bits_per_sample == 16) {
					const int16_t iv = static_cast<int16_t>(read_u16_be(&buf[p]));
					s = double(iv) / 32768.0;
				} else if (bits_per_sample == 24) {
					int32_t iv = (int32_t(buf[p]) << 16) | (int32_t(buf[p + 1]) << 8) | int32_t(buf[p + 2]);
					if (iv & 0x800000) iv |= ~0xFFFFFF;
					s = double(iv) / 8388608.0;
				}
				acc += s;
			}
			(*out_mono)[i] = static_cast<float>(std::max(-1.0, std::min(1.0, acc / double(channels))));
		}
	}
	return true;
}

static bool parse_mp3(const std::vector<unsigned char>& buf, AudioFileInfo& info, std::vector<float>* out_mono)
{
	if (buf.size() < 4) return false;
	size_t off = 0;
	// Skip optional ID3v2 header
	if (buf.size() >= 10 && std::memcmp(&buf[0], "ID3", 3) == 0) {
		const uint32_t tag_size =
			(uint32_t(buf[6] & 0x7F) << 21) |
			(uint32_t(buf[7] & 0x7F) << 14) |
			(uint32_t(buf[8] & 0x7F) << 7) |
			uint32_t(buf[9] & 0x7F);
		off = 10 + tag_size;
	}

	static const int kBitratesV1L3[16] = { 0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0 };
	static const int kBitratesV2L3[16] = { 0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0 };
	static const int kSampleRatesV1[4] = { 44100, 48000, 32000, 0 };
	static const int kSampleRatesV2[4] = { 22050, 24000, 16000, 0 };
	static const int kSampleRatesV25[4] = { 11025, 12000, 8000, 0 };

	// Locate first valid MPEG frame sync
	size_t frame_count = 0;
	int first_sr = 0;
	int first_ch = 0;
	int first_br = 0;
	int samples_per_frame = 1152;
	std::vector<float> frame_energies;

	while (off + 4 <= buf.size()) {
		if (buf[off] == 0xFF && (buf[off + 1] & 0xE0) == 0xE0) {
			const int version_id = (buf[off + 1] >> 3) & 0x03; // 3=MPEG1, 2=MPEG2, 0=MPEG2.5
			const int layer = (buf[off + 1] >> 1) & 0x03;      // 1=Layer III
			const int br_idx = (buf[off + 2] >> 4) & 0x0F;
			const int sr_idx = (buf[off + 2] >> 2) & 0x03;
			const int padding = (buf[off + 2] >> 1) & 0x01;
			const int ch_mode = (buf[off + 3] >> 6) & 0x03;

			if (version_id != 1 && layer != 0 && br_idx > 0 && br_idx < 15 && sr_idx < 3) {
				const int sr = (version_id == 3) ? kSampleRatesV1[sr_idx]
				             : (version_id == 2) ? kSampleRatesV2[sr_idx]
				                                 : kSampleRatesV25[sr_idx];
				const int br = (version_id == 3) ? kBitratesV1L3[br_idx] : kBitratesV2L3[br_idx];
				const int spf = (version_id == 3) ? 1152 : 576;
				const size_t flen = static_cast<size_t>((spf / 8) * (br * 1000) / sr + padding);
				if (flen >= 4) {
					if (frame_count == 0) {
						first_sr = sr;
						first_ch = (ch_mode == 3) ? 1 : 2;
						first_br = br;
						samples_per_frame = spf;
					}
					// Approximate frame payload energy for waveform preview
					double sum = 0.0;
					const size_t end_p = std::min(buf.size(), off + flen);
					const size_t start_p = std::min(end_p, off + 4);
					for (size_t k = start_p; k < end_p; ++k) {
						const double d = (double(buf[k]) - 128.0) / 128.0;
						sum += d * d;
					}
					const double rms = (end_p > start_p) ? std::sqrt(sum / double(end_p - start_p)) : 0.0;
					frame_energies.push_back(static_cast<float>(std::min(1.0, rms)));
					++frame_count;
					off += flen;
					continue;
				}
			}
		}
		++off;
	}

	if (frame_count == 0 || first_sr <= 0)
		return false;

	info.format = SOUND_FMT_MP3;
	info.format_label = "MP3";
	info.sample_rate = first_sr;
	info.channels = first_ch;
	info.bits_per_sample = 16;
	info.bitrate_kbps = first_br;
	info.total_samples = frame_count * static_cast<size_t>(samples_per_frame);
	info.duration_sec = double(info.total_samples) / double(first_sr);
	info.valid = true;

	if (out_mono) {
		// Expand frame energies into lightweight mono envelope at ~16 samples per MPEG frame
		// (preserve total_samples ratio via resampled envelope if needed)
		const size_t max_out = std::min<size_t>(info.total_samples, 200000);
		out_mono->assign(max_out, 0.0f);
		for (size_t i = 0; i < max_out; ++i) {
			const size_t fidx = std::min(frame_energies.size() - 1, (i * frame_energies.size()) / std::max<size_t>(1, max_out));
			const float sign = ((i & 1u) == 0) ? 1.0f : -1.0f;
			(*out_mono)[i] = sign * frame_energies[fidx];
		}
	}
	return true;
}

static void sort_and_dedup_envelope(std::vector<VolumeEnvelopePoint>& env)
{
	std::sort(env.begin(), env.end(), [](const VolumeEnvelopePoint& a, const VolumeEnvelopePoint& b) {
		return a.frame < b.frame;
	});
	std::vector<VolumeEnvelopePoint> out;
	for (size_t i = 0; i < env.size(); ++i) {
		if (!out.empty() && std::fabs(out.back().frame - env[i].frame) < 1e-4)
			out.back().gain = env[i].gain;
		else
			out.push_back(env[i]);
	}
	env.swap(out);
}

} // anonymous namespace

/* === AudioFileInfo ======================================================= */

int
AudioFileInfo::total_frames(double fps) const
{
	if (!valid || duration_sec <= 0.0 || fps <= 0.0)
		return 0;
	return std::max(1, static_cast<int>(std::ceil(duration_sec * fps)));
}

/* === SoundManager ======================================================== */

SoundManager&
SoundManager::instance()
{
	static SoundManager mgr;
	return mgr;
}

String
SoundManager::alloc_id()
{
	char buf[32];
	std::snprintf(buf, sizeof(buf), "snd_%d", next_clip_id_++);
	return String(buf);
}

SoundFormat
SoundManager::detect_format(const String& filepath)
{
	const String ext = lower_ext(filepath);
	if (ext == ".wav" || ext == ".wave") return SOUND_FMT_WAV;
	if (ext == ".aif" || ext == ".aiff" || ext == ".aifc") return SOUND_FMT_AIFF;
	if (ext == ".mp3") return SOUND_FMT_MP3;
	return SOUND_FMT_UNKNOWN;
}

std::vector<String>
SoundManager::supported_extensions()
{
	std::vector<String> exts;
	exts.push_back(".wav");
	exts.push_back(".aiff");
	exts.push_back(".aif");
	exts.push_back(".mp3");
	return exts;
}

AudioFileInfo
SoundManager::inspect_audio_file(const String& filepath, std::vector<float>* out_mono)
{
	AudioFileInfo info;
	std::ifstream ifs(filepath.c_str(), std::ios::binary | std::ios::ate);
	if (!ifs.is_open())
		return info;

	const std::streamsize sz = ifs.tellg();
	if (sz <= 0 || sz > 64 * 1024 * 1024) // cap at 64 MB for safety
		return info;

	ifs.seekg(0, std::ios::beg);
	std::vector<unsigned char> buf(static_cast<size_t>(sz));
	if (!ifs.read(reinterpret_cast<char*>(&buf[0]), sz))
		return info;

	// Try magic bytes first, then fallback by extension
	if (parse_wav(buf, info, out_mono)) return info;
	if (parse_aiff(buf, info, out_mono)) return info;
	if (parse_mp3(buf, info, out_mono)) return info;

	return info;
}

String
SoundManager::mouth_shape_name(MouthShape shape)
{
	switch (shape) {
	case MOUTH_A: return "A";
	case MOUTH_B: return "B";
	case MOUTH_C: return "C";
	case MOUTH_D: return "D";
	case MOUTH_E: return "E";
	case MOUTH_F: return "F";
	case MOUTH_G: return "G";
	case MOUTH_X:
	default:      return "X";
	}
}

MouthShape
SoundManager::mouth_shape_from_name(const String& name)
{
	if (name.empty()) return MOUTH_X;
	const char c = static_cast<char>(std::toupper(static_cast<unsigned char>(name[0])));
	switch (c) {
	case 'A': return MOUTH_A;
	case 'B': return MOUTH_B;
	case 'C': return MOUTH_C;
	case 'D': return MOUTH_D;
	case 'E': return MOUTH_E;
	case 'F': return MOUTH_F;
	case 'G': return MOUTH_G;
	default:  return MOUTH_X;
	}
}

double
SoundManager::evaluate_volume_at_frame(const SoundClip& clip, double frame)
{
	if (clip.muted)
		return 0.0;
	if (frame < double(clip.start_frame) || frame > double(clip.end_frame))
		return 0.0;

	double env_gain = 1.0;
	if (!clip.envelope.empty()) {
		if (frame <= clip.envelope.front().frame) {
			env_gain = clip.envelope.front().gain;
		} else if (frame >= clip.envelope.back().frame) {
			env_gain = clip.envelope.back().gain;
		} else {
			for (size_t i = 0; i + 1 < clip.envelope.size(); ++i) {
				const VolumeEnvelopePoint& a = clip.envelope[i];
				const VolumeEnvelopePoint& b = clip.envelope[i + 1];
				if (frame >= a.frame && frame <= b.frame) {
					const double span = std::max(1e-6, b.frame - a.frame);
					const double t = (frame - a.frame) / span;
					env_gain = a.gain * (1.0 - t) + b.gain * t;
					break;
				}
			}
		}
	}
	return std::max(0.0, clip.volume * env_gain);
}

void
SoundManager::sync_layer_params(CanvasInterface& /*ci*/, const SoundClip& clip, double fps)
{
	if (!clip.sound_layer)
		return;
	const double safe_fps = std::max(1.0, fps);
	const double delay_sec = (double(clip.start_frame - clip.source_offset_frames) / safe_fps) + clip.sync_offset_sec;
	clip.sound_layer->set_param("filename", ValueBase(clip.filepath));
	clip.sound_layer->set_param("delay", ValueBase(Time(delay_sec)));
	clip.sound_layer->set_param("volume", ValueBase(Real(clip.muted ? 0.0 : clip.volume)));

	// Sync crop boundaries + fade/volume envelope as animated waypoints on `volume`
	ValueNode_Animated::Handle anim = ValueNode_Animated::create(type_real);
	if (anim) {
		auto add_wp = [&anim, safe_fps](double frame, double vol) {
			Waypoint wp(ValueBase(Real(vol)), Time(frame / safe_fps));
			wp.set_before(INTERPOLATION_LINEAR);
			wp.set_after(INTERPOLATION_LINEAR);
			anim->add(wp);
		};

		if (clip.start_frame > 0)
			add_wp(double(clip.start_frame) - 0.01, 0.0);

		if (clip.envelope.empty()) {
			const double v = clip.muted ? 0.0 : clip.volume;
			add_wp(double(clip.start_frame), v);
			add_wp(double(clip.end_frame), v);
		} else {
			for (size_t i = 0; i < clip.envelope.size(); ++i) {
				const double f = clip.envelope[i].frame;
				add_wp(f, evaluate_volume_at_frame(clip, f));
			}
		}
		add_wp(double(clip.end_frame) + 0.01, 0.0);
		clip.sound_layer->connect_dynamic_param("volume", ValueNode::LooseHandle(anim));
	}
}

String
SoundManager::import_sound_layer(
	CanvasInterface& ci,
	const String& filepath,
	int start_frame,
	int end_frame,
	double fps)
{
	Canvas::Handle canvas = ci.get_canvas();
	if (!canvas || !ci.get_instance())
		return String();

	Action::PassiveGrouper group(ci.get_instance().get(), _("Import Sound Layer"));

	SoundClip clip;
	clip.id = alloc_id();
	clip.filepath = filepath;
	clip.name = basename_of(filepath);
	clip.info = inspect_audio_file(filepath, &clip.mono_samples);
	clip.start_frame = std::max(0, start_frame);

	if (end_frame >= clip.start_frame) {
		clip.end_frame = end_frame;
	} else if (clip.info.valid && clip.info.total_frames(fps) > 0) {
		clip.end_frame = clip.start_frame + clip.info.total_frames(fps) - 1;
	} else {
		clip.end_frame = clip.start_frame + 48;
	}

	Layer::Handle layer = ci.layer_create("sound", canvas);
	if (layer) {
		layer->set_description(clip.name.empty() ? String("Sound") : clip.name);
		clip.sound_layer = layer;
		sync_layer_params(ci, clip, fps);
		ci.layer_add_action(layer);
	}

	clips_.push_back(clip);
	return clip.id;
}

bool
SoundManager::crop_sound(
	CanvasInterface& ci,
	const String& clip_id,
	int new_start_frame,
	int new_end_frame,
	double fps)
{
	SoundClip* clip = find_clip(clip_id);
	if (!clip || new_end_frame < new_start_frame)
		return false;

	const int delta_start = new_start_frame - clip->start_frame;
	clip->source_offset_frames = std::max(0, clip->source_offset_frames + delta_start);
	clip->start_frame = new_start_frame;
	clip->end_frame = new_end_frame;

	// Re-apply fade envelope if fades were configured
	if (clip->fade_in_frames > 0 || clip->fade_out_frames > 0) {
		return apply_fade_in_out(ci, clip_id, clip->fade_in_frames, clip->fade_out_frames, fps);
	}
	sync_layer_params(ci, *clip, fps);
	return true;
}

String
SoundManager::split_clip(
	CanvasInterface& ci,
	const String& clip_id,
	int split_frame,
	double fps)
{
	SoundClip* orig = find_clip(clip_id);
	if (!orig || split_frame <= orig->start_frame || split_frame > orig->end_frame)
		return String();
	if (!ci.get_canvas() || !ci.get_instance())
		return String();

	Action::PassiveGrouper group(ci.get_instance().get(), _("Split Sound Clip"));

	SoundClip right = *orig;
	right.id = alloc_id();
	right.name = orig->name + " (Part 2)";
	right.source_offset_frames = orig->source_offset_frames + (split_frame - orig->start_frame);
	right.start_frame = split_frame;
	right.sound_layer = Layer::Handle();

	// Trim left clip end
	orig->end_frame = split_frame - 1;
	sync_layer_params(ci, *orig, fps);

	// Create second sound layer for right half
	Layer::Handle layer = ci.layer_create("sound", ci.get_canvas());
	if (layer) {
		layer->set_description(right.name);
		right.sound_layer = layer;
		sync_layer_params(ci, right, fps);
		ci.layer_add_action(layer);
	}

	clips_.push_back(right);
	return right.id;
}

bool
SoundManager::set_clip_volume(CanvasInterface& ci, const String& clip_id, double volume, double fps)
{
	SoundClip* clip = find_clip(clip_id);
	if (!clip) return false;
	clip->volume = std::max(0.0, std::min(2.0, volume));
	sync_layer_params(ci, *clip, fps);
	return true;
}

bool
SoundManager::set_clip_muted(CanvasInterface& ci, const String& clip_id, bool muted, double fps)
{
	SoundClip* clip = find_clip(clip_id);
	if (!clip) return false;
	clip->muted = muted;
	sync_layer_params(ci, *clip, fps);
	return true;
}

bool
SoundManager::apply_fade_in_out(
	CanvasInterface& ci,
	const String& clip_id,
	int fade_in_frames,
	int fade_out_frames,
	double fps)
{
	SoundClip* clip = find_clip(clip_id);
	if (!clip) return false;

	const int span = std::max(1, clip->end_frame - clip->start_frame);
	clip->fade_in_frames = std::max(0, std::min(fade_in_frames, span));
	clip->fade_out_frames = std::max(0, std::min(fade_out_frames, span));

	clip->envelope.clear();
	if (clip->fade_in_frames > 0) {
		clip->envelope.push_back(VolumeEnvelopePoint(double(clip->start_frame), 0.0));
		clip->envelope.push_back(VolumeEnvelopePoint(double(clip->start_frame + clip->fade_in_frames), 1.0));
	} else {
		clip->envelope.push_back(VolumeEnvelopePoint(double(clip->start_frame), 1.0));
	}

	if (clip->fade_out_frames > 0) {
		clip->envelope.push_back(VolumeEnvelopePoint(double(clip->end_frame - clip->fade_out_frames), 1.0));
		clip->envelope.push_back(VolumeEnvelopePoint(double(clip->end_frame), 0.0));
	} else {
		clip->envelope.push_back(VolumeEnvelopePoint(double(clip->end_frame), 1.0));
	}

	sort_and_dedup_envelope(clip->envelope);
	sync_layer_params(ci, *clip, fps);
	return true;
}

bool
SoundManager::add_envelope_point(CanvasInterface& ci, const String& clip_id, double frame, double gain, double fps)
{
	SoundClip* clip = find_clip(clip_id);
	if (!clip) return false;
	clip->envelope.push_back(VolumeEnvelopePoint(frame, std::max(0.0, std::min(2.0, gain))));
	sort_and_dedup_envelope(clip->envelope);
	sync_layer_params(ci, *clip, fps);
	return true;
}

bool
SoundManager::synchronize_to_audio_track(
	CanvasInterface& ci,
	const String& clip_id,
	int target_timeline_frame,
	double audio_cue_sec,
	double fps)
{
	SoundClip* clip = find_clip(clip_id);
	if (!clip || fps <= 0.0) return false;

	const double target_sec = double(target_timeline_frame) / fps;
	const double base_delay_sec = double(clip->start_frame - clip->source_offset_frames) / fps;
	const double old_offset = clip->sync_offset_sec;
	clip->sync_offset_sec = (target_sec - audio_cue_sec) - base_delay_sec;

	// Shift existing lip-sync entries to remain aligned with audio
	const int delta_frames = static_cast<int>(std::round((clip->sync_offset_sec - old_offset) * fps));
	if (delta_frames != 0 && !clip->lipsync_map.empty()) {
		std::map<int, MouthShape> shifted;
		for (std::map<int, MouthShape>::const_iterator it = clip->lipsync_map.begin(); it != clip->lipsync_map.end(); ++it)
			shifted[it->first + delta_frames] = it->second;
		clip->lipsync_map.swap(shifted);
	}

	sync_layer_params(ci, *clip, fps);
	return true;
}

std::vector<FrameWaveformSample>
SoundManager::compute_timeline_waveform(
	const String& clip_id,
	int from_frame,
	int to_frame,
	double fps) const
{
	std::vector<FrameWaveformSample> out;
	const SoundClip* clip = find_clip(clip_id);
	if (!clip || to_frame < from_frame || fps <= 0.0)
		return out;

	const size_t total_s = clip->mono_samples.size();
	const double sr = (clip->info.duration_sec > 1e-6 && total_s > 0)
		? (double(total_s) / clip->info.duration_sec)
		: double(std::max(1, clip->info.sample_rate));

	out.reserve(static_cast<size_t>(to_frame - from_frame + 1));
	for (int f = from_frame; f <= to_frame; ++f) {
		FrameWaveformSample s;
		s.frame = f;
		const double vol = evaluate_volume_at_frame(*clip, double(f));
		if (vol <= 1e-6 || total_s == 0) {
			out.push_back(s);
			continue;
		}
		const double t0 = (double(f - clip->start_frame + clip->source_offset_frames) / fps) - clip->sync_offset_sec;
		const double t1 = t0 + (1.0 / fps);
		const int64_t i0 = std::max<int64_t>(0, static_cast<int64_t>(std::floor(t0 * sr)));
		const int64_t i1 = std::min<int64_t>(int64_t(total_s), static_cast<int64_t>(std::ceil(t1 * sr)));
		if (i1 > i0) {
			float mn = 1.0f, mx = -1.0f;
			double sq = 0.0;
			for (int64_t i = i0; i < i1; ++i) {
				const float v = static_cast<float>(clip->mono_samples[static_cast<size_t>(i)] * vol);
				if (v < mn) mn = v;
				if (v > mx) mx = v;
				sq += double(v) * double(v);
			}
			s.min_val = mn;
			s.max_val = mx;
			s.rms = static_cast<float>(std::sqrt(sq / double(i1 - i0)));
		}
		out.push_back(s);
	}
	return out;
}

ScrubPreview
SoundManager::scrub_frame(int frame, double fps) const
{
	ScrubPreview res;
	res.frame = frame;
	if (!is_sound_scrubbing_enabled() || fps <= 0.0)
		return res;

	const size_t slice_len = 64;
	res.pcm_slice.assign(slice_len, 0.0f);
	bool any_audio = false;

	for (size_t c = 0; c < clips_.size(); ++c) {
		const SoundClip& clip = clips_[c];
		const double vol = evaluate_volume_at_frame(clip, double(frame));
		if (vol <= 1e-6 || clip.mono_samples.empty())
			continue;

		const size_t total_s = clip.mono_samples.size();
		const double sr = (clip.info.duration_sec > 1e-6)
			? (double(total_s) / clip.info.duration_sec)
			: double(std::max(1, clip.info.sample_rate));
		const double t0 = (double(frame - clip.start_frame + clip.source_offset_frames) / fps) - clip.sync_offset_sec;
		const int64_t i0 = std::max<int64_t>(0, static_cast<int64_t>(std::floor(t0 * sr)));
		const int64_t i1 = std::min<int64_t>(int64_t(total_s), static_cast<int64_t>(std::ceil((t0 + 1.0 / fps) * sr)));
		if (i1 <= i0)
			continue;

		any_audio = true;
		for (size_t k = 0; k < slice_len; ++k) {
			const size_t idx = static_cast<size_t>(i0 + (int64_t(k) * (i1 - i0)) / int64_t(slice_len));
			if (idx < total_s)
				res.pcm_slice[k] += static_cast<float>(clip.mono_samples[idx] * vol);
		}
		if (res.mouth == MOUTH_X) {
			std::map<int, MouthShape>::const_iterator it = clip.lipsync_map.find(frame);
			if (it != clip.lipsync_map.end())
				res.mouth = it->second;
		}
	}

	if (!any_audio) {
		res.pcm_slice.clear();
		return res;
	}

	double sq = 0.0;
	float pk = 0.0f;
	for (size_t k = 0; k < res.pcm_slice.size(); ++k) {
		const float v = std::max(-1.0f, std::min(1.0f, res.pcm_slice[k]));
		res.pcm_slice[k] = v;
		pk = std::max(pk, std::fabs(v));
		sq += double(v) * double(v);
	}
	res.active = true;
	res.peak = pk;
	res.rms = static_cast<float>(std::sqrt(sq / double(res.pcm_slice.size())));
	return res;
}

size_t
SoundManager::auto_detect_lipsync(const String& clip_id, double fps)
{
	SoundClip* clip = find_clip(clip_id);
	if (!clip || fps <= 0.0)
		return 0;

	clip->lipsync_map.clear();
	const size_t total_s = clip->mono_samples.size();
	const double sr = (clip->info.duration_sec > 1e-6 && total_s > 0)
		? (double(total_s) / clip->info.duration_sec)
		: double(std::max(1, clip->info.sample_rate));

	for (int f = clip->start_frame; f <= clip->end_frame; ++f) {
		const double vol = evaluate_volume_at_frame(*clip, double(f));
		if (vol <= 1e-6 || total_s == 0) {
			clip->lipsync_map[f] = MOUTH_X;
			continue;
		}
		const double t0 = (double(f - clip->start_frame + clip->source_offset_frames) / fps) - clip->sync_offset_sec;
		const int64_t i0 = std::max<int64_t>(0, static_cast<int64_t>(std::floor(t0 * sr)));
		const int64_t i1 = std::min<int64_t>(int64_t(total_s), static_cast<int64_t>(std::ceil((t0 + 1.0 / fps) * sr)));
		if (i1 <= i0) {
			clip->lipsync_map[f] = MOUTH_X;
			continue;
		}
		double sq = 0.0;
		int zcr = 0;
		float prev = clip->mono_samples[static_cast<size_t>(i0)];
		for (int64_t i = i0; i < i1; ++i) {
			const float v = static_cast<float>(clip->mono_samples[static_cast<size_t>(i)] * vol);
			sq += double(v) * double(v);
			if ((v >= 0.0f && prev < 0.0f) || (v < 0.0f && prev >= 0.0f))
				++zcr;
			prev = v;
		}
		const double rms = std::sqrt(sq / double(i1 - i0));
		const double zcr_rate = double(zcr) / double(std::max<int64_t>(1, i1 - i0));

		// Classify RMS + zero-crossing rate into Preston Blair / Harmony mouth shapes
		MouthShape m = MOUTH_X;
		if (rms < 0.03) {
			m = MOUTH_X;
		} else if (rms < 0.08) {
			m = (zcr_rate > 0.25) ? MOUTH_G : MOUTH_A;
		} else if (rms < 0.18) {
			m = (zcr_rate > 0.20) ? MOUTH_B : MOUTH_F;
		} else if (rms < 0.35) {
			m = (zcr_rate > 0.15) ? MOUTH_C : MOUTH_E;
		} else {
			m = MOUTH_D;
		}
		clip->lipsync_map[f] = m;
	}
	return clip->lipsync_map.size();
}

bool
SoundManager::set_phoneme_at_frame(const String& clip_id, int frame, MouthShape shape)
{
	SoundClip* clip = find_clip(clip_id);
	if (!clip) return false;
	clip->lipsync_map[frame] = shape;
	return true;
}

MouthShape
SoundManager::preview_mouth_at_frame(const String& clip_id, int frame) const
{
	const SoundClip* clip = find_clip(clip_id);
	if (!clip) return MOUTH_X;
	std::map<int, MouthShape>::const_iterator it = clip->lipsync_map.find(frame);
	return (it != clip->lipsync_map.end()) ? it->second : MOUTH_X;
}

bool
SoundManager::apply_lipsync_to_switch_layer(
	CanvasInterface& ci,
	const Layer::Handle& switch_layer,
	const String& clip_id,
	double fps)
{
	const SoundClip* clip = find_clip(clip_id);
	if (!clip || !switch_layer || !ci.get_instance() || fps <= 0.0 || clip->lipsync_map.empty())
		return false;

	Action::PassiveGrouper group(ci.get_instance().get(), _("Apply Lip-Sync to Switch Layer"));

	ValueNode_Animated::Handle anim = ValueNode_Animated::create(type_string);
	if (!anim)
		return false;

	for (std::map<int, MouthShape>::const_iterator it = clip->lipsync_map.begin(); it != clip->lipsync_map.end(); ++it) {
		Waypoint wp(ValueBase(mouth_shape_name(it->second)), Time(double(it->first) / fps));
		wp.set_before(INTERPOLATION_CONSTANT);
		wp.set_after(INTERPOLATION_CONSTANT);
		anim->add(wp);
	}

	switch_layer->disconnect_dynamic_param("layer_name");
	switch_layer->set_param("layer_name", ValueBase(mouth_shape_name(clip->lipsync_map.begin()->second)));
	switch_layer->connect_dynamic_param("layer_name", ValueNode::LooseHandle(anim));
	return true;
}

std::vector<AudioBinEntry>
SoundManager::get_audio_bin(const Canvas::Handle& canvas, double fps) const
{
	std::vector<AudioBinEntry> bin;
	std::vector<Layer::Handle> seen_layers;

	for (size_t i = 0; i < clips_.size(); ++i) {
		const SoundClip& c = clips_[i];
		AudioBinEntry e;
		e.clip_id = c.id;
		e.display_name = c.name;
		e.filepath = c.filepath;
		e.format_label = c.info.format_label;
		e.sample_rate = c.info.sample_rate;
		e.channels = c.info.channels;
		e.bits_per_sample = c.info.bits_per_sample;
		e.duration_sec = c.info.duration_sec;
		e.start_frame = c.start_frame;
		e.end_frame = c.end_frame;
		e.volume = c.volume;
		e.fade_in_frames = c.fade_in_frames;
		e.fade_out_frames = c.fade_out_frames;
		e.phoneme_count = c.lipsync_map.size();
		e.muted = c.muted;
		if (c.sound_layer) {
			e.layer_name = c.sound_layer->get_description();
			seen_layers.push_back(c.sound_layer);
		}
		bin.push_back(e);
	}

	// Include unmanaged native `sound` layers already present in the canvas
	if (canvas) {
		for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it) {
			if (!(*it) || (*it)->get_name() != "sound") continue;
			if (std::find(seen_layers.begin(), seen_layers.end(), *it) != seen_layers.end())
				continue;
			AudioBinEntry e;
			e.filepath = (*it)->get_param("filename").get(String());
			e.display_name = (*it)->get_description().empty() ? basename_of(e.filepath) : (*it)->get_description();
			e.layer_name = e.display_name;
			e.volume = double((*it)->get_param("volume").get(Real()));
			const double delay_sec = double((*it)->get_param("delay").get(Time()));
			e.start_frame = static_cast<int>(std::round(delay_sec * std::max(1.0, fps)));
			const AudioFileInfo info = inspect_audio_file(e.filepath, nullptr);
			e.format_label = info.format_label;
			e.sample_rate = info.sample_rate;
			e.channels = info.channels;
			e.bits_per_sample = info.bits_per_sample;
			e.duration_sec = info.duration_sec;
			e.end_frame = e.start_frame + std::max(0, info.total_frames(fps) - 1);
			e.muted = !(*it)->active();
			bin.push_back(e);
		}
	}
	return bin;
}

SoundClip*
SoundManager::find_clip(const String& id)
{
	for (size_t i = 0; i < clips_.size(); ++i)
		if (clips_[i].id == id)
			return &clips_[i];
	return nullptr;
}

const SoundClip*
SoundManager::find_clip(const String& id) const
{
	for (size_t i = 0; i < clips_.size(); ++i)
		if (clips_[i].id == id)
			return &clips_[i];
	return nullptr;
}

SoundClip*
SoundManager::active_clip()
{
	return clips_.empty() ? nullptr : &clips_.back();
}
