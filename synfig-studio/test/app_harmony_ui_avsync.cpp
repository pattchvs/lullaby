/* === L U L L A B Y ======================================================= */
/*! \file test/app_harmony_ui_avsync.cpp
**  \brief Integration tests for Harmony UI replica & MLT-7 A/V Timeline sync
**         (MLT-7 audio consumer auto-discovery, exact scene FPS profile lock,
**          addSound with crop/fade, glitch-free seek & precision get_position,
**          scrub_slice, Canvas::fill_sound_processor FPS sync, and Harmony
**          theme/CSS tokens).
*/
/* ========================================================================= */

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>
#include <vector>

#include <synfig/canvas.h>
#include <synfig/filesystem_path.h>
#include <synfig/general.h>
#include <synfig/layer.h>
#include <synfig/main.h>
#include <synfig/soundprocessor.h>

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

static void push_str(std::vector<unsigned char>& b, const char* s)
{
	while (*s) b.push_back(static_cast<unsigned char>(*s++));
}

//! Write a synthetic 2.0-second 16-bit mono PCM WAV file (440 Hz tone)
static bool make_sync_wav(const String& path, double duration_sec = 2.0)
{
	const uint32_t sr = 16000;
	const uint32_t n = static_cast<uint32_t>(sr * duration_sec);
	const uint32_t data_bytes = n * 2;
	std::vector<unsigned char> b;
	b.reserve(44 + data_bytes);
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
		const double t = double(i) / double(sr);
		const double amp = 0.5 * std::sin(2.0 * 3.14159265 * 440.0 * t);
		const int16_t s = static_cast<int16_t>(amp * 32767.0);
		push_u16_le(b, static_cast<uint16_t>(s));
	}
	std::ofstream ofs(path.c_str(), std::ios::binary);
	if (!ofs.is_open()) return false;
	ofs.write(reinterpret_cast<const char*>(&b[0]), static_cast<std::streamsize>(b.size()));
	return ofs.good();
}

static bool read_text_file(const String& path, String& out)
{
	std::ifstream ifs(path.c_str());
	if (!ifs.is_open()) return false;
	std::ostringstream oss;
	oss << ifs.rdbuf();
	out = oss.str();
	return !out.empty();
}

static String temp_test_path(const char* name)
{
	const char* td = std::getenv("TMPDIR");
	if (!td || !*td) td = std::getenv("TEMP");
	if (!td || !*td) td = std::getenv("TMP");
	if (!td || !*td) td = "/tmp";
	String out(td);
	if (!out.empty() && out.back() != '/' && out.back() != '\\')
		out += "/";
	out += name;
	return out;
}

int main(int argc, char** argv)
{
	const String root = root_path_from_argv0(argc > 0 ? argv[0] : "");
	synfigapp::Main synfig_app(root);

	// 1. Verify MLT-7 audio subsystem init and consumer auto-discovery
	CHECK(SoundProcessor::subsys_init());
	const String consumer = SoundProcessor::preferred_audio_consumer();
#if !defined(WITHOUT_MLT)
	if (!consumer.empty()) {
		CHECK(consumer == "sdl2_audio" || consumer == "rtaudio" || consumer == "sdl_audio");
	}
#if defined(__linux__)
	// Linux CI always installs MLT-7 with sdl2_audio/rtaudio
	CHECK(!consumer.empty());
#endif
#endif

	// 2. Verify SoundProcessor exact scene FPS alignment & A/V sync seek precision
	const String tmp_wav = temp_test_path("lullaby_avsync_test.wav");
	CHECK(make_sync_wav(tmp_wav, 2.0));

	{
		SoundProcessor sp;
		CHECK(!sp.has_audio());

		sp.set_frame_rate(24.0);
		CHECK(std::fabs(sp.get_frame_rate() - 24.0) < 0.001);

		SoundProcessor::PlayOptions opts;
		opts.delay = Time(0.0);
		opts.volume = 0.85;
		opts.crop_start = 0.1;
		opts.crop_end = 1.8;
		opts.fade_in = 0.05;
		opts.fade_out = 0.05;
		sp.addSound(opts, SoundProcessor::Sound(tmp_wav));
#if !defined(WITHOUT_MLT) && defined(__linux__)
		CHECK(sp.has_audio());
#endif

		// Seek to exact frame 12 (0.500s at 24fps) and verify < 1 frame precision
		sp.set_position(Time(0.5));
		const double pos_half = double(sp.get_position());
		CHECK(std::fabs(pos_half - 0.5) < (1.0 / 24.0 + 0.01));

		// Seek to frame 24 (1.000s at 24fps)
		sp.set_position(Time(1.0));
		const double pos_one = double(sp.get_position());
		CHECK(std::fabs(pos_one - 1.0) < (1.0 / 24.0 + 0.01));

		// Audio scrubbing slice must be safe without hanging or crashing even headless
		sp.scrub_slice(Time(0.25), 1.0 / 24.0);
		sp.set_playing(false);

		sp.clear();
		CHECK(!sp.has_audio());
	}

	// 3. Verify Canvas::fill_sound_processor aligns SoundProcessor FPS to scene FPS
	{
		Canvas::Handle canvas = Canvas::create();
		RendDesc desc = canvas->rend_desc();
		desc.set_frame_rate(30.0f);
		desc.set_time_start(Time(0.0));
		desc.set_time_end(Time(2.0));
		canvas->rend_desc() = desc;

		Layer::Handle snd_layer = Layer::create("sound");
		CHECK(snd_layer);
		snd_layer->set_param("filename", ValueBase(tmp_wav));
		canvas->push_back(snd_layer);

		SoundProcessor sp;
		CHECK(std::fabs(sp.get_frame_rate() - 24.0) < 0.001); // default 24fps
		canvas->fill_sound_processor(sp);
		CHECK(std::fabs(sp.get_frame_rate() - 30.0) < 0.001); // synced to 30fps
#if !defined(WITHOUT_MLT) && defined(__linux__)
		CHECK(sp.has_audio());
#endif
	}

	// 4. Verify SoundManager playback & scrubbing toggles + native WAV waveform inspection
	{
		SoundManager& sm = SoundManager::instance();
		sm.set_playback_sound_enabled(true);
		CHECK(sm.is_playback_sound_enabled());
		sm.set_sound_scrubbing_enabled(true);
		CHECK(sm.is_sound_scrubbing_enabled());

		std::vector<float> mono;
		AudioFileInfo info = SoundManager::inspect_audio_file(tmp_wav, &mono);
		CHECK(info.valid);
		CHECK(info.duration_sec > 1.8 && info.duration_sec < 2.2);
		CHECK(mono.size() >= 30000);
	}

	// 5. Verify Harmony CSS replica files contain key Harmony palette & chrome classes
	{
		// Locate source tree relative to CMake source dir or fallback relative path
		const char* candidates[] = {
			SYNFIG_STUDIO_SOURCE_DIR "/src/gui/resources/css/lullaby-dark.css",
			SYNFIG_STUDIO_SOURCE_DIR "/src/gui/resources/css/lullaby-light.css",
			SYNFIG_STUDIO_SOURCE_DIR "/src/gui/resources/css/lullaby.css"
		};
		String dark_css, light_css, main_css;
		CHECK(read_text_file(candidates[0], dark_css));
		CHECK(read_text_file(candidates[1], light_css));
		CHECK(read_text_file(candidates[2], main_css));

		// Neutral Harmony dark grey palette (#383838 / #2B2B2B / #4A90E2)
		CHECK(dark_css.find("#383838") != String::npos);
		CHECK(dark_css.find("#2B2B2B") != String::npos);
		CHECK(dark_css.find("#4A90E2") != String::npos);

		// Neutral Harmony light grey palette
		CHECK(light_css.find("#DCDCDC") != String::npos);

		// Harmony UI chrome classes (topbar, workspace switcher, camera bar, O/L/C/U art buttons, Phase 2 & 3 sidebars)
		CHECK(main_css.find(".harmony-topbar") != String::npos);
		CHECK(main_css.find(".harmony-workspace-combo") != String::npos);
		CHECK(main_css.find(".harmony-camera-bar") != String::npos);
		CHECK(main_css.find(".harmony-art-bar") != String::npos);
		CHECK(main_css.find(".harmony-art-btn") != String::npos);
		CHECK(main_css.find(".harmony-add-view-btn") != String::npos);
		CHECK(main_css.find(".harmony-view-menu-btn") != String::npos);
		CHECK(main_css.find(".harmony-left-sidebar") != String::npos);
		CHECK(main_css.find(".harmony-right-sidebar") != String::npos);
		CHECK(main_css.find(".harmony-sidebar-btn") != String::npos);
		CHECK(main_css.find(".harmony-toolbox") != String::npos);
		CHECK(main_css.find(".harmony-view-toolbar") != String::npos);

		// Verify Harmony Phase 2 & 3 menubar & procedural vector icon header
		String menubar_xml, icons_hdr;
		CHECK(read_text_file(SYNFIG_STUDIO_SOURCE_DIR "/src/gui/resources/ui/studio_menubar.xml", menubar_xml));
		CHECK(read_text_file(SYNFIG_STUDIO_SOURCE_DIR "/src/gui/harmony_icons.h", icons_hdr));
		CHECK(menubar_xml.find(">_Scene<") != String::npos);
		CHECK(menubar_xml.find(">_Drawing<") != String::npos);
		CHECK(menubar_xml.find(">_Insert<") != String::npos);
		CHECK(menubar_xml.find(">_Scripts<") != String::npos);
		CHECK(menubar_xml.find(">_Windows<") != String::npos);
		CHECK(icons_hdr.find("render_tool_pixbuf") != String::npos);
		CHECK(icons_hdr.find("render_view_pixbuf") != String::npos);
	}

	std::remove(tmp_wav.c_str());
	std::cout << "PASS: test_app_harmony_ui_avsync (consumer=" << consumer << ")" << std::endl;
	return 0;
}
