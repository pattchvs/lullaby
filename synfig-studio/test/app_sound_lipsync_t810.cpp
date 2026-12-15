/* === L U L L A B Y ======================================================= */
/*! \file test/app_sound_lipsync_t810.cpp
**  \brief Integration tests for T8.10 Harmony-style Sound & Lip-Sync
**         (Enable Sound/Scrubbing, Sound Display, Sound Layer, Sound Element
**          Editor, Crop Start/End, Timeline Waveforms, Lip-Sync Auto/Manual
**          Phonemes & Switch sync, Synchronize to Audio Track, .wav/.aiff/.mp3
**          Import, Fade In/Out Envelope, Playback Toggle, Detailed Audio Bin).
*/
/* ========================================================================= */

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <vector>

#include <synfig/canvas.h>
#include <synfig/filesystem_path.h>
#include <synfig/general.h>
#include <synfig/layer.h>
#include <synfig/main.h>
#include <synfig/valuenodes/valuenode_animated.h>

#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>
#include <synfigapp/soundmanager.h>

using namespace synfig;
using namespace synfigapp;

#define CHECK(cond) do { \
	if (!(cond)) { \
		std::cerr << "FAIL at line " << __LINE__ << ": " #cond << std::endl; \
		return 1; \
	} \
} while (0)

static String root_path_from_argv0(const char* argv0)
{
	String s = argv0 ? String(argv0) : String();
#ifdef _WIN32
	return filesystem::Path::absolute_path(s + "/../../");
#else
	return filesystem::Path::absolute_path(s + "/../../../");
#endif
}

static void push_u16_le(std::vector<unsigned char>& b, uint16_t v)
{
	b.push_back(static_cast<unsigned char>(v & 0xFF));
	b.push_back(static_cast<unsigned char>((v >> 8) & 0xFF));
}

static void push_u32_le(std::vector<unsigned char>& b, uint32_t v)
{
	b.push_back(static_cast<unsigned char>(v & 0xFF));
	b.push_back(static_cast<unsigned char>((v >> 8) & 0xFF));
	b.push_back(static_cast<unsigned char>((v >> 16) & 0xFF));
	b.push_back(static_cast<unsigned char>((v >> 24) & 0xFF));
}

static void push_u16_be(std::vector<unsigned char>& b, uint16_t v)
{
	b.push_back(static_cast<unsigned char>((v >> 8) & 0xFF));
	b.push_back(static_cast<unsigned char>(v & 0xFF));
}

static void push_u32_be(std::vector<unsigned char>& b, uint32_t v)
{
	b.push_back(static_cast<unsigned char>((v >> 24) & 0xFF));
	b.push_back(static_cast<unsigned char>((v >> 16) & 0xFF));
	b.push_back(static_cast<unsigned char>((v >> 8) & 0xFF));
	b.push_back(static_cast<unsigned char>(v & 0xFF));
}

static void push_str(std::vector<unsigned char>& b, const char* s)
{
	while (*s) b.push_back(static_cast<unsigned char>(*s++));
}

static bool write_bytes(const String& path, const std::vector<unsigned char>& data)
{
	std::ofstream ofs(path.c_str(), std::ios::binary);
	if (!ofs.is_open()) return false;
	ofs.write(reinterpret_cast<const char*>(&data[0]), static_cast<std::streamsize>(data.size()));
	return ofs.good();
}

//! Generate a synthetic 1.0s 16-bit mono WAV with silence -> loud tone -> quiet -> loud burst
static bool make_test_wav(const String& path)
{
	const uint32_t sr = 8000;
	const uint32_t n = sr; // 1.0 second = 24 frames at 24fps
	const uint32_t data_bytes = n * 2;
	std::vector<unsigned char> b;
	push_str(b, "RIFF");
	push_u32_le(b, 36 + data_bytes);
	push_str(b, "WAVE");
	push_str(b, "fmt ");
	push_u32_le(b, 16);
	push_u16_le(b, 1);  // PCM
	push_u16_le(b, 1);  // mono
	push_u32_le(b, sr);
	push_u32_le(b, sr * 2);
	push_u16_le(b, 2);
	push_u16_le(b, 16);
	push_str(b, "data");
	push_u32_le(b, data_bytes);
	for (uint32_t i = 0; i < n; ++i) {
		double amp = 0.0;
		const double t = double(i) / double(sr);
		if (t >= 0.2 && t < 0.5) amp = 0.85 * std::sin(2.0 * 3.14159265 * 440.0 * t); // loud vowel (D)
		else if (t >= 0.5 && t < 0.75) amp = 0.12 * std::sin(2.0 * 3.14159265 * 1200.0 * t); // mid consonant (B/F)
		else if (t >= 0.75 && t < 0.9) amp = 0.55 * std::sin(2.0 * 3.14159265 * 300.0 * t);
		const int16_t s = static_cast<int16_t>(amp * 32767.0);
		push_u16_le(b, static_cast<uint16_t>(s));
	}
	return write_bytes(path, b);
}

//! Generate a synthetic 0.5s 16-bit stereo AIFF (44100 Hz IEEE80 encoded)
static bool make_test_aiff(const String& path)
{
	const uint32_t sr = 44100;
	const uint32_t n = sr / 2; // 0.5s
	const uint32_t ssnd_payload = n * 2 * 2;
	std::vector<unsigned char> b;
	push_str(b, "FORM");
	push_u32_be(b, 4 + (8 + 18) + (8 + 8 + ssnd_payload));
	push_str(b, "AIFF");
	push_str(b, "COMM");
	push_u32_be(b, 18);
	push_u16_be(b, 2);   // stereo
	push_u32_be(b, n);
	push_u16_be(b, 16);
	// 44100.0 in IEEE 754 80-bit big-endian extended: 0x400E AC44 0000 0000 0000
	const unsigned char sr44100[10] = { 0x40, 0x0E, 0xAC, 0x44, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };
	for (int i = 0; i < 10; ++i) b.push_back(sr44100[i]);
	push_str(b, "SSND");
	push_u32_be(b, 8 + ssnd_payload);
	push_u32_be(b, 0);
	push_u32_be(b, 0);
	for (uint32_t i = 0; i < n; ++i) {
		const int16_t s = static_cast<int16_t>(0.5 * std::sin(2.0 * 3.14159265 * 500.0 * double(i) / double(sr)) * 32767.0);
		push_u16_be(b, static_cast<uint16_t>(s));
		push_u16_be(b, static_cast<uint16_t>(s));
	}
	return write_bytes(path, b);
}

//! Generate a synthetic valid MPEG-1 Layer III MP3 stream (128kbps, 44100Hz, stereo, 20 frames ~= 0.52s)
static bool make_test_mp3(const String& path)
{
	std::vector<unsigned char> b;
	// Optional 10-byte ID3v2 header with 0 payload
	push_str(b, "ID3");
	b.push_back(3); b.push_back(0); b.push_back(0);
	b.push_back(0); b.push_back(0); b.push_back(0); b.push_back(0);

	// MPEG1 Layer III, no CRC, 128kbps (idx=9), 44100Hz (idx=0), no pad, stereo => 417 bytes/frame
	for (int f = 0; f < 20; ++f) {
		b.push_back(0xFF);
		b.push_back(0xFB); // sync(11) + MPEG1(3) + LayerIII(1) + noCRC(1)
		b.push_back(0x90); // 128kbps(9) + 44100(0) + pad(0) + priv(0)
		b.push_back(0x00); // stereo
		for (int k = 4; k < 417; ++k)
			b.push_back(static_cast<unsigned char>((f * 37 + k) & 0xFF));
	}
	return write_bytes(path, b);
}

static String temp_test_path(const char* name)
{
#ifdef _WIN32
	const char* td = std::getenv("TEMP");
	if (!td || !*td) td = std::getenv("TMP");
	if (!td || !*td) td = ".";
	return String(td) + "\\" + name;
#else
	const char* td = std::getenv("TMPDIR");
	if (!td || !*td) td = "/tmp";
	return String(td) + "/" + name;
#endif
}

int main(int argc, char* argv[])
{
	synfigapp::Main synfig_app_main(root_path_from_argv0(argc > 0 ? argv[0] : ""));
	(void)synfig_app_main;

	const String tmp_wav  = temp_test_path("lullaby_t810_test.wav");
	const String tmp_aiff = temp_test_path("lullaby_t810_test.aiff");
	const String tmp_mp3  = temp_test_path("lullaby_t810_test.mp3");
	CHECK(make_test_wav(tmp_wav));
	CHECK(make_test_aiff(tmp_aiff));
	CHECK(make_test_mp3(tmp_mp3));

	// 1. Import sound formats (.wav, .aiff, .mp3) & header/PCM inspection
	{
		CHECK(SoundManager::detect_format(tmp_wav)  == SOUND_FMT_WAV);
		CHECK(SoundManager::detect_format(tmp_aiff) == SOUND_FMT_AIFF);
		CHECK(SoundManager::detect_format(tmp_mp3)  == SOUND_FMT_MP3);
		CHECK(SoundManager::supported_extensions().size() >= 3);

		std::vector<float> wav_pcm, aiff_pcm, mp3_env;
		const AudioFileInfo w = SoundManager::inspect_audio_file(tmp_wav, &wav_pcm);
		CHECK(w.valid && w.format == SOUND_FMT_WAV && w.sample_rate == 8000 && w.channels == 1 && w.bits_per_sample == 16);
		CHECK(std::fabs(w.duration_sec - 1.0) < 0.01 && wav_pcm.size() == 8000);

		const AudioFileInfo a = SoundManager::inspect_audio_file(tmp_aiff, &aiff_pcm);
		CHECK(a.valid && a.format == SOUND_FMT_AIFF && a.sample_rate == 44100 && a.channels == 2 && a.bits_per_sample == 16);
		CHECK(std::fabs(a.duration_sec - 0.5) < 0.01 && aiff_pcm.size() == 22050);

		const AudioFileInfo m = SoundManager::inspect_audio_file(tmp_mp3, &mp3_env);
		CHECK(m.valid && m.format == SOUND_FMT_MP3 && m.sample_rate == 44100 && m.channels == 2 && m.bitrate_kbps == 128);
		CHECK(m.duration_sec > 0.45 && m.duration_sec < 0.60 && !mp3_env.empty());
	}

	// 2. Sound Layer creation, Crop Start/End, Split Clip, Fade In/Out Envelope, Sync to Audio Track, Undo/Redo
	{
		Canvas::Handle canvas = Canvas::create();
		canvas->rend_desc().set_frame_rate(24.0f);
		etl::handle<synfigapp::Instance> instance = synfigapp::Instance::create(canvas, FileSystem::Handle());
		etl::handle<synfigapp::CanvasInterface> ci = instance->find_canvas_interface(canvas);
		CHECK(bool(ci));

		SoundManager& sm = SoundManager::instance();
		sm.clear_registry();

		// Global Sound / Playback / Scrubbing / Display Flags / Timeline Waveforms
		sm.set_sound_enabled(true);
		sm.set_playback_sound_enabled(false);
		CHECK(!sm.is_playback_sound_enabled());
		sm.set_playback_sound_enabled(true);
		CHECK(sm.is_playback_sound_enabled());
		sm.set_sound_scrubbing_enabled(true);
		CHECK(sm.is_sound_scrubbing_enabled());
		sm.set_show_waveforms_in_timeline(true);
		CHECK(sm.show_waveforms_in_timeline());
		sm.set_display_flags(SOUND_DISPLAY_NAME | SOUND_DISPLAY_WAVEFORM);
		CHECK(sm.has_display_flag(SOUND_DISPLAY_NAME));
		CHECK(!sm.has_display_flag(SOUND_DISPLAY_MOUTH_SHAPES));
		CHECK(sm.has_display_flag(SOUND_DISPLAY_WAVEFORM));
		sm.set_display_flags(SOUND_DISPLAY_ALL);

		// Import WAV as native `sound` layer
		const String cid = sm.import_sound_layer(*ci, tmp_wav, 0, -1, 24.0);
		CHECK(!cid.empty());
		CHECK(canvas->size() == 1);
		SoundClip* clip = sm.find_clip(cid);
		CHECK(clip != nullptr && bool(clip->sound_layer) && clip->sound_layer->get_name() == "sound");
		CHECK(clip->start_frame == 0 && clip->end_frame == 23);

		// Timeline waveform extraction: frame 0..4 silent, frame 6..10 loud
		const std::vector<FrameWaveformSample> wf = sm.compute_timeline_waveform(cid, 0, 23, 24.0);
		CHECK(wf.size() == 24);
		CHECK(wf[1].rms < 0.01f);
		CHECK(wf[8].rms > 0.4f);

		// Sound Scrubbing returns active PCM slice on loud frame and silent/inactive when disabled
		const ScrubPreview sp_loud = sm.scrub_frame(8, 24.0);
		CHECK(sp_loud.active && sp_loud.rms > 0.4f && sp_loud.pcm_slice.size() == 64);
		sm.set_sound_scrubbing_enabled(false);
		CHECK(!sm.scrub_frame(8, 24.0).active);
		sm.set_sound_scrubbing_enabled(true);

		// Lip-Sync auto-detection + manual phoneme override + Switch layer sync
		const size_t detected = sm.auto_detect_lipsync(cid, 24.0);
		CHECK(detected == 24);
		CHECK(sm.preview_mouth_at_frame(cid, 1) == MOUTH_X);  // silence
		CHECK(sm.preview_mouth_at_frame(cid, 8) == MOUTH_D);  // loud vowel
		CHECK(sm.set_phoneme_at_frame(cid, 8, MOUTH_E));
		CHECK(sm.preview_mouth_at_frame(cid, 8) == MOUTH_E);
		CHECK(SoundManager::mouth_shape_name(MOUTH_E) == "E");
		CHECK(SoundManager::mouth_shape_from_name("G") == MOUTH_G);

		// Apply lip-sync to a native Switch layer
		Layer::Handle sw = ci->layer_create("switch", canvas);
		CHECK(bool(sw));
		ci->layer_add_action(sw);
		CHECK(sm.apply_lipsync_to_switch_layer(*ci, sw, cid, 24.0));
		CHECK(sw->dynamic_param_list().count("layer_name") == 1);
		ValueNode_Animated::Handle sw_anim = ValueNode_Animated::Handle::cast_dynamic(sw->dynamic_param_list().at("layer_name"));
		CHECK(bool(sw_anim));
		CHECK((*sw_anim)(Time(1.0 / 24.0)).get(String()) == "X");
		CHECK((*sw_anim)(Time(8.0 / 24.0)).get(String()) == "E");

		// Crop sound (start=4, end=20) + Fade In (4 frames) & Fade Out (4 frames)
		CHECK(sm.crop_sound(*ci, cid, 4, 20, 24.0));
		CHECK(clip->start_frame == 4 && clip->end_frame == 20 && clip->source_offset_frames == 4);
		CHECK(sm.apply_fade_in_out(*ci, cid, 4, 4, 24.0));
		CHECK(SoundManager::evaluate_volume_at_frame(*clip, 3.0) == 0.0);  // before crop start
		CHECK(SoundManager::evaluate_volume_at_frame(*clip, 4.0) == 0.0);  // fade-in start
		CHECK(std::fabs(SoundManager::evaluate_volume_at_frame(*clip, 6.0) - 0.5) < 0.05); // midpoint fade-in
		CHECK(std::fabs(SoundManager::evaluate_volume_at_frame(*clip, 12.0) - 1.0) < 0.01); // full sustain
		CHECK(std::fabs(SoundManager::evaluate_volume_at_frame(*clip, 18.0) - 0.5) < 0.05); // midpoint fade-out
		CHECK(SoundManager::evaluate_volume_at_frame(*clip, 20.0) == 0.0); // fade-out end
		CHECK(SoundManager::evaluate_volume_at_frame(*clip, 21.0) == 0.0); // after crop end

		// Synchronize audio cue (0.5s) to timeline frame 24 (1.0s)
		CHECK(sm.synchronize_to_audio_track(*ci, cid, 24, 0.5, 24.0));
		const double layer_delay = double(clip->sound_layer->get_param("delay").get(Time()));
		CHECK(std::fabs(layer_delay - 0.5) < 0.02);

		// Sound Element Editor split clip at frame 12
		const String cid2 = sm.split_clip(*ci, cid, 12, 24.0);
		CHECK(!cid2.empty());
		SoundClip* left = sm.find_clip(cid);
		SoundClip* right = sm.find_clip(cid2);
		CHECK(left->end_frame == 11 && right->start_frame == 12 && right->end_frame == 20);

		// Import AIFF & MP3 into Audio Bin and inspect detailed bin view
		const String cid_aiff = sm.import_sound_layer(*ci, tmp_aiff, 0, -1, 24.0);
		const String cid_mp3  = sm.import_sound_layer(*ci, tmp_mp3, 10, -1, 24.0);
		CHECK(!cid_aiff.empty() && !cid_mp3.empty());

		const std::vector<AudioBinEntry> bin = sm.get_audio_bin(canvas, 24.0);
		CHECK(bin.size() == 4); // split left, split right, aiff, mp3
		bool saw_wav = false, saw_aiff = false, saw_mp3 = false;
		for (size_t i = 0; i < bin.size(); ++i) {
			if (bin[i].format_label == "WAV")  saw_wav = true;
			if (bin[i].format_label == "AIFF") saw_aiff = true;
			if (bin[i].format_label == "MP3")  saw_mp3 = true;
		}
		CHECK(saw_wav && saw_aiff && saw_mp3);

		// Undo removes last imported sound layer
		const size_t before_undo = canvas->size();
		CHECK(instance->undo());
		CHECK(canvas->size() == before_undo - 1);
		CHECK(instance->redo());
		CHECK(canvas->size() == before_undo);

		sm.clear_registry();
	}

	std::remove(tmp_wav.c_str());
	std::remove(tmp_aiff.c_str());
	std::remove(tmp_mp3.c_str());

	std::cout << "ALL T8.10 SOUND & LIP-SYNC TESTS PASSED" << std::endl;
	return 0;
}
