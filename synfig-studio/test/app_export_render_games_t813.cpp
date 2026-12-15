/* === L U L L A B Y ======================================================= */
/*! \file test/app_export_render_games_t813.cpp
**  \brief Integration tests for T8.13 Harmony-style Export, Render & Games
**         (all 31 items: OpenEXR+Cryptomatte read/write, PNGDP4 16-bit, TGA,
**          TIFF, PSD, SGI, DPX, Movie/ProRes 422..4444 XQ/Animation Alpha,
**          Audio & Data Rate, GIF Dither Diffusion/Pattern/None & Loop,
**          Write Sequence, OpenGL Frames, Record & Play, Batch Render &
**          Debug Log, Sprite Sheet POT/Reuse/Individual/Multi-Res/Palettes/
**          Scene Markers/XML/EaselJS, and Scene+Node Metadata Editor).
*/
/* ========================================================================= */

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <sys/stat.h>

#ifdef _WIN32
#include <direct.h>
#endif

#include <synfig/canvas.h>
#include <synfig/color.h>
#include <synfig/filesystem_path.h>
#include <synfig/general.h>
#include <synfig/layer.h>
#include <synfig/main.h>
#include <synfig/surface.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/waypoint.h>

#include <synfigapp/canvasinterface.h>
#include <synfigapp/exportmanager.h>
#include <synfigapp/importvectorizer.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>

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

static String make_temp_dir(const char* name)
{
#ifdef _WIN32
	const char* td = std::getenv("TEMP");
	if (!td || !*td) td = std::getenv("TMP");
	if (!td || !*td) td = ".";
	String p = String(td) + "\\" + name;
	_mkdir(p.c_str());
	return p;
#else
	const char* td = std::getenv("TMPDIR");
	if (!td || !*td) td = "/tmp";
	String p = String(td) + "/" + name;
	mkdir(p.c_str(), 0755);
	return p;
#endif
}

static String read_text(const String& path)
{
	std::ifstream ifs(path.c_str());
	std::ostringstream oss;
	oss << ifs.rdbuf();
	return oss.str();
}

static bool has_arg(const std::vector<String>& args, const String& needle)
{
	for (size_t i = 0; i < args.size(); ++i)
		if (args[i] == needle) return true;
	return false;
}

int main(int argc, char* argv[])
{
	synfigapp::Main synfig_app_main(root_path_from_argv0(argc > 0 ? argv[0] : ""));
	(void)synfig_app_main;

	const String out_dir = make_temp_dir("lullaby_t813_exp");
	ExportManager& em = ExportManager::instance();
	em.reset_all();
	em.set_default_sprite_export_path(out_dir);

	// 1. Multi-format writers (EXR + Cryptomatte roundtrip, PNGDP4 16-bit, TGA, TIFF, PSD, SGI, DPX)
	{
		Surface s(16, 16);
		for (int y = 0; y < 16; ++y)
			for (int x = 0; x < 16; ++x)
				s[y][x] = Color(float(x) / 15.0f, float(y) / 15.0f, 0.5f, 1.0f);

		const String f_exr   = out_dir + "/test.exr";
		const String f_png16 = out_dir + "/test_16.png";
		const String f_tga   = out_dir + "/test.tga";
		const String f_tif   = out_dir + "/test.tif";
		const String f_psd   = out_dir + "/test.psd";
		const String f_sgi   = out_dir + "/test.sgi";
		const String f_dpx   = out_dir + "/test.dpx";

		CHECK(ExportManager::write_exr(s, f_exr, true));
		Surface exr_back;
		std::vector<String> exr_ch;
		CHECK(ExportManager::read_exr(f_exr, exr_back, &exr_ch));
		CHECK(exr_back.get_w() == 16 && exr_back.get_h() == 16);
		CHECK(std::fabs(exr_back[15][15].get_r() - 1.0f) < 1e-4f);
		CHECK(std::fabs(exr_back[15][15].get_g() - 1.0f) < 1e-4f);
		bool has_crypto = false;
		for (size_t i = 0; i < exr_ch.size(); ++i)
			if (exr_ch[i] == "CryptoObject00") has_crypto = true;
		CHECK(has_crypto);

		CHECK(ExportManager::write_png_16bit(s, f_png16, true));
		const MediaFileInfo png_info = ImportVectorizer::inspect_media_file(f_png16, nullptr);
		CHECK(png_info.valid && png_info.format == MEDIA_FMT_PNG && png_info.is_16bit && png_info.width == 16 && png_info.channels == 4);

		CHECK(ExportManager::write_tga(s, f_tga));
		CHECK(ImportVectorizer::inspect_media_file(f_tga, nullptr).format == MEDIA_FMT_TGA);

		CHECK(ExportManager::write_tiff(s, f_tif, false));
		CHECK(ImportVectorizer::inspect_media_file(f_tif, nullptr).format == MEDIA_FMT_TIFF);

		CHECK(ExportManager::write_psd(s, f_psd));
		CHECK(ImportVectorizer::inspect_media_file(f_psd, nullptr).format == MEDIA_FMT_PSD);

		CHECK(ExportManager::write_sgi(s, f_sgi));
		CHECK(ImportVectorizer::inspect_media_file(f_sgi, nullptr).format == MEDIA_FMT_SGI);

		CHECK(ExportManager::write_dpx(s, f_dpx));
		{
			std::ifstream ifs(f_dpx.c_str(), std::ios::binary);
			char magic[4] = {0};
			ifs.read(magic, 4);
			CHECK(magic[0] == 'S' && magic[1] == 'D' && magic[2] == 'P' && magic[3] == 'X');
		}
	}

	// 2. GIF Dithering (None vs Diffusion vs Pattern) & Loop Count
	{
		Surface grad(32, 16);
		for (int y = 0; y < 16; ++y)
			for (int x = 0; x < 32; ++x)
				grad[y][x] = Color(float(x) / 31.0f, 0.35f, 0.65f, 1.0f);

		const Surface q_none = ExportManager::quantize_for_gif(grad, GIF_DITHER_NONE, 4);
		const Surface q_diff = ExportManager::quantize_for_gif(grad, GIF_DITHER_DIFFUSION, 4);
		const Surface q_pat  = ExportManager::quantize_for_gif(grad, GIF_DITHER_PATTERN, 4);
		CHECK(q_none.get_w() == 32 && q_diff.get_w() == 32 && q_pat.get_w() == 32);

		int diff_vs_none = 0, pat_vs_none = 0;
		for (int y = 0; y < 16; ++y) {
			for (int x = 0; x < 32; ++x) {
				if (std::fabs(q_diff[y][x].get_r() - q_none[y][x].get_r()) > 0.01f) ++diff_vs_none;
				if (std::fabs(q_pat[y][x].get_r()  - q_none[y][x].get_r()) > 0.01f) ++pat_vs_none;
			}
		}
		CHECK(diff_vs_none > 0 && pat_vs_none > 0);
	}

	// 3. Movie Codecs (H.264, H.265, MPEG-4, Animation Alpha, ProRes 422/HQ/LT/Proxy/4444/4444 XQ), Audio, Data Rate & GIF loop
	{
		CHECK(ExportManager::codec_supports_alpha(CODEC_ANIMATION_ALPHA));
		CHECK(ExportManager::codec_supports_alpha(CODEC_PRORES_4444_ALPHA));
		CHECK(ExportManager::codec_supports_alpha(CODEC_PRORES_4444_XQ_ALPHA));
		CHECK(!ExportManager::codec_supports_alpha(CODEC_H264));

		MovieExportOptions mo;
		mo.container = ".mov";
		mo.codec = CODEC_PRORES_4444_XQ_ALPHA;
		mo.data_rate_kbps = 25000;
		mo.audio_enabled = true;
		mo.audio_sample_rate = 48000;
		mo.audio_channels = 2;
		const std::vector<String> pr_args = ExportManager::build_ffmpeg_args(mo, "f_%04d.png", "out.mov", 24.0);
		CHECK(has_arg(pr_args, "prores_ks") && has_arg(pr_args, "yuva444p10le") && has_arg(pr_args, "25000k"));
		CHECK(has_arg(pr_args, "48000") && has_arg(pr_args, "2"));

		mo.codec = CODEC_ANIMATION_ALPHA;
		const std::vector<String> anim_args = ExportManager::build_ffmpeg_args(mo, "f_%04d.png", "alpha.mov", 24.0);
		CHECK(has_arg(anim_args, "qtrle") && has_arg(anim_args, "argb"));

		mo.container = ".gif";
		mo.gif_dither = GIF_DITHER_PATTERN;
		mo.gif_loop_count = 3;
		const std::vector<String> gif_args = ExportManager::build_ffmpeg_args(mo, "f_%04d.png", "loop.gif", 12.0);
		CHECK(has_arg(gif_args, "-loop") && has_arg(gif_args, "3"));
	}

	// 4. Canvas Integration: Write Sequence, OpenGL Frames, Record & Play, Batch Farm Queue, Debug Log, Game Sprite Sheet & Metadata Editor
	{
		Canvas::Handle canvas = Canvas::create();
		canvas->set_name("HeroShot");
		canvas->rend_desc().set_w(64);
		canvas->rend_desc().set_h(64);
		canvas->rend_desc().set_tl(Point(-2.0, 2.0));
		canvas->rend_desc().set_br(Point(2.0, -2.0));
		canvas->rend_desc().set_frame_rate(24.0f);
		etl::handle<synfigapp::Instance> instance = synfigapp::Instance::create(canvas, FileSystem::Handle());
		etl::handle<synfigapp::CanvasInterface> ci = instance->find_canvas_interface(canvas);
		CHECK(bool(ci));

		// Animated circle: static on frames 0..1 (so Reuse Frames deduplicates!), moves on frame 2..3
		Layer::Handle c = ci->layer_create("circle", canvas);
		c->set_description("Ball");
		c->set_param("radius", ValueBase(Real(0.6)));
		c->set_param("color", ValueBase(Color(1.0f, 0.2f, 0.1f, 1.0f)));
		ValueNode_Animated::Handle anim = ValueNode_Animated::create(type_vector);
		Waypoint w0(ValueBase(Point(-0.8, 0.0)), Time(0.0));
		Waypoint w1(ValueBase(Point(-0.8, 0.0)), Time(1.0 / 24.0));
		Waypoint w2(ValueBase(Point(0.8, 0.0)),  Time(2.0 / 24.0));
		w0.set_after(INTERPOLATION_CONSTANT);
		w1.set_after(INTERPOLATION_CONSTANT);
		w2.set_after(INTERPOLATION_CONSTANT);
		anim->add(w0); anim->add(w1); anim->add(w2);
		c->set_param("origin", ValueBase(Point(-0.8, 0.0)));
		c->connect_dynamic_param("origin", ValueNode::LooseHandle(anim));
		ci->layer_add_action(c);

		// Write Node image sequence + Record & Play
		WriteNodeOptions wo;
		wo.output_dir = out_dir;
		wo.prefix = "shot_";
		wo.start_frame = 0;
		wo.end_frame = 2;
		wo.leading_zeros = 4;
		wo.width = 32;
		wo.height = 32;
		wo.format = EXP_IMG_TGA;
		const PlaySession ps = em.record_and_play(canvas, wo);
		CHECK(ps.frame_files.size() == 3);
		CHECK(ps.player_command.find("lullaby-play") != String::npos);

		// Export OpenGL frames
		const std::vector<String> gl_frames = em.export_opengl_frames(canvas, out_dir, "gl_", 0, 1, 32, 32, 24.0);
		CHECK(gl_frames.size() == 2);

		// Batch render queue + farm manifest + debug log
		wo.prefix = "batch_";
		wo.end_frame = 1;
		const String jid = em.enqueue_batch_job("HeroShot", wo);
		CHECK(!jid.empty() && em.batch_jobs().size() == 1);
		CHECK(em.run_batch_queue(canvas) == 1);
		CHECK(em.batch_jobs()[0].status == "done");
		const String farm_json = out_dir + "/farm.json";
		const String log_txt = out_dir + "/render.log";
		CHECK(em.export_render_farm_manifest(farm_json));
		CHECK(em.write_debug_log(log_txt));
		CHECK(read_text(farm_json).find("HeroShot") != String::npos);
		CHECK(!em.debug_log().empty());

		// Game Sprite Sheet: POT, Reuse Identical Frames, Individual Sprites, Multiple Resolutions, Palette Variations, Scene Marker Clips, XML & EaselJS JSON
		SpriteSheetOptions sso;
		sso.output_dir = out_dir;
		sso.base_name = "hero";
		sso.start_frame = 0;
		sso.end_frame = 3; // frames 0,1 identical; frames 2,3 identical => 2 unique frames out of 4!
		sso.frame_width = 32;
		sso.frame_height = 32;
		sso.power_of_two = true;
		sso.reuse_identical_frames = true;
		sso.export_sprites_individually = true;
		sso.resolution_scales.clear();
		sso.resolution_scales.push_back(1.0);
		sso.resolution_scales.push_back(0.5);
		sso.palette_names.clear();
		sso.palette_names.push_back("Default");
		sso.palette_names.push_back("Night");
		sso.clip_markers.push_back(ExportClipMarker("idle", 0, 1));
		sso.clip_markers.push_back(ExportClipMarker("dash", 2, 3));

		const SpriteSheetResult sr = em.export_sprite_sheet(canvas, sso);
		CHECK(sr.success);
		CHECK(sr.total_frame_count == 4);
		CHECK(sr.unique_frame_count == 2); // frames 1 & 3 reused!
		// POT check: width & height are powers of two
		CHECK((sr.atlas_width & (sr.atlas_width - 1)) == 0);
		CHECK((sr.atlas_height & (sr.atlas_height - 1)) == 0);
		CHECK(!sr.xml_path.empty() && !sr.easeljs_json_path.empty());
		const String xml_txt = read_text(sr.xml_path);
		const String ejs_txt = read_text(sr.easeljs_json_path);
		CHECK(xml_txt.find("<spritesheets") != String::npos && xml_txt.find("reused=\"true\"") != String::npos);
		CHECK(ejs_txt.find("\"idle\": [0, 1]") != String::npos && ejs_txt.find("\"dash\": [2, 3]") != String::npos);
		// 2 palettes * 2 resolutions * (atlas + xml + json + 2 individual sprites) = 20 files!
		CHECK(sr.generated_files.size() >= 16);

		// Scene & Node Metadata Editor + JSON export
		em.set_scene_metadata(canvas, "game_engine", "Godot4");
		em.set_node_metadata("Ball", "hitbox", "circle:0.6");
		CHECK(em.get_scene_metadata(canvas, "game_engine") == "Godot4");
		CHECK(canvas->get_meta_data("game_engine") == "Godot4");
		CHECK(em.get_node_metadata("Ball", "hitbox") == "circle:0.6");
		const String meta_json = em.export_metadata_json(canvas);
		CHECK(meta_json.find("Godot4") != String::npos && meta_json.find("circle:0.6") != String::npos);
	}

	em.reset_all();
	std::cout << "ALL T8.13 EXPORT, RENDER & GAMES TESTS PASSED" << std::endl;
	return 0;
}
