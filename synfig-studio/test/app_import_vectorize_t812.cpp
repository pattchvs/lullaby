/* === L U L L A B Y ======================================================= */
/*! \file test/app_import_vectorize_t812.cpp
**  \brief Integration tests for T8.12 Harmony-style Import & Vectorize
**         (all 30 items: Vectorize presets & .vof, Pix2vec threshold/gaps/
**          dirt/holes/hair, Bitmap Resolution %, Deferred Bitmap Transform,
**          TGA/BMP/SGI/PSD/PNG16/SVG/PDF/AI/MOV formats, 6 Alignment Rules,
**          Import Bitmap/Vector/Symbol/Sequence, Distribute to Layers,
**          External Timing Columns, utransform & Preferences import/export).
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
#include <synfig/color.h>
#include <synfig/filesystem_path.h>
#include <synfig/general.h>
#include <synfig/layer.h>
#include <synfig/main.h>
#include <synfig/surface.h>

#include <synfigapp/canvasinterface.h>
#include <synfigapp/importvectorizer.h>
#include <synfigapp/instance.h>
#include <synfigapp/librarymanager.h>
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

static String temp_path(const char* name)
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

static bool write_bytes(const String& path, const std::vector<unsigned char>& data)
{
	std::ofstream ofs(path.c_str(), std::ios::binary);
	if (!ofs.is_open()) return false;
	ofs.write(reinterpret_cast<const char*>(&data[0]), static_cast<std::streamsize>(data.size()));
	return ofs.good();
}

//! Minimal valid 16-bit RGBA PNG header (for PNG 16-bit inspection)
static bool make_test_png16(const String& path)
{
	const unsigned char hdr[33] = {
		0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A,
		0, 0, 0, 13, 'I', 'H', 'D', 'R',
		0, 0, 0, 64, // width = 64
		0, 0, 0, 32, // height = 32
		16,          // 16-bit per channel
		6,           // RGBA
		0, 0, 0,
		0, 0, 0, 0
	};
	return write_bytes(path, std::vector<unsigned char>(hdr, hdr + sizeof(hdr)));
}

//! Minimal valid multi-layer 8-bit RGB PSD (16x16, 2 layers + raw flattened composite)
static bool make_test_psd(const String& path)
{
	std::vector<unsigned char> b;
	auto push_be16 = [&](uint16_t v) { b.push_back((v >> 8) & 0xFF); b.push_back(v & 0xFF); };
	auto push_be32 = [&](uint32_t v) {
		b.push_back((v >> 24) & 0xFF); b.push_back((v >> 16) & 0xFF);
		b.push_back((v >> 8) & 0xFF); b.push_back(v & 0xFF);
	};
	b.push_back('8'); b.push_back('B'); b.push_back('P'); b.push_back('S');
	push_be16(1); // version
	for (int i = 0; i < 6; ++i) b.push_back(0);
	push_be16(3);  // 3 channels RGB
	push_be32(16); // height
	push_be32(16); // width
	push_be16(8);  // 8-bit depth
	push_be16(3);  // RGB color mode
	push_be32(0);  // Color Mode Data len
	push_be32(0);  // Image Resources len
	// Layer & Mask section (len = 8: layer_info_len=4, layer_count=2, pad=2)
	push_be32(8);
	push_be32(4);
	push_be16(2);
	push_be16(0);
	// Image Data: raw planar (comp=0), 3 * 256 bytes
	push_be16(0);
	for (int c = 0; c < 3; ++c)
		for (int i = 0; i < 16 * 16; ++i)
			b.push_back(c == 0 ? 200 : 40);
	return write_bytes(path, b);
}

//! Minimal valid uncompressed 8x8 RGBA SGI file
static bool make_test_sgi(const String& path)
{
	std::vector<unsigned char> b(512 + 8 * 8 * 4, 0);
	b[0] = 0x01; b[1] = 0xDA; // magic
	b[2] = 0; // verbatim
	b[3] = 1; // 1 byte per channel
	b[5] = 3; // 3D
	b[7] = 8; // width = 8
	b[9] = 8; // height = 8
	b[11] = 4; // 4 channels RGBA
	for (int i = 0; i < 64; ++i) {
		b[512 + i] = 0;          // R
		b[512 + 64 + i] = 255;   // G
		b[512 + 128 + i] = 0;    // B
		b[512 + 192 + i] = 255;  // A
	}
	return write_bytes(path, b);
}

int main(int argc, char* argv[])
{
	synfigapp::Main synfig_app_main(root_path_from_argv0(argc > 0 ? argv[0] : ""));
	(void)synfig_app_main;

	ImportVectorizer& iv = ImportVectorizer::instance();
	iv.reset_all();
	LibraryManager::instance().clear_all();

	// 1. Vectorize Presets (B&W, Grey, Color, Custom) & .vof Save / Load / Defaults
	{
		CHECK(iv.find_preset("Black and White") != nullptr);
		CHECK(iv.find_preset("Grey") != nullptr);
		VectorizePreset custom = *iv.find_preset("Black and White");
		custom.name = "CleanInk";
		custom.threshold = 0.62;
		custom.close_gaps_px = 2;
		custom.remove_dirt_area = 6;
		custom.remove_holes_area = 5;
		custom.remove_hair_length = 2;
		custom.expand_to_under_art = true;
		iv.add_or_update_preset(custom);

		const String vof_path = temp_path("lullaby_t812_clean.vof");
		CHECK(ImportVectorizer::save_vof(custom, vof_path));
		VectorizePreset loaded;
		CHECK(ImportVectorizer::load_vof(vof_path, loaded));
		CHECK(loaded.name == "CleanInk" && std::fabs(loaded.threshold - 0.62) < 1e-4);
		CHECK(loaded.close_gaps_px == 2 && loaded.remove_dirt_area == 6 && loaded.expand_to_under_art);
		std::remove(vof_path.c_str());

		const String cli = ImportVectorizer::build_pix2vec_cli_command("in.tga", "out.tvg", custom);
		CHECK(cli.find("pix2vec") != String::npos && cli.find("-removedirt 6") != String::npos);
	}

	// 2. Pix2vec line-art vectorization (dirt removal, hole filling, hair pruning, contour tracing)
	{
		Surface s(48, 48);
		for (int y = 0; y < 48; ++y)
			for (int x = 0; x < 48; ++x)
				s[y][x] = Color(1, 1, 1, 1); // white paper

		// Main black square (10..26, 10..26) with a 1px white interior hole at (18, 18)
		for (int y = 10; y <= 26; ++y)
			for (int x = 10; x <= 26; ++x)
				s[y][x] = Color(0, 0, 0, 1);
		s[18][18] = Color(1, 1, 1, 1); // tiny hole

		// Tiny 2px dirt speck at (40, 40)
		s[40][40] = Color(0, 0, 0, 1);
		s[40][41] = Color(0, 0, 0, 1);

		// Stray 1px hair protruding from main square at (27, 18), (28, 18)
		s[18][27] = Color(0, 0, 0, 1);
		s[18][28] = Color(0, 0, 0, 1);

		VectorizePreset vp;
		vp.threshold = 0.5;
		vp.close_gaps_px = 0;
		vp.remove_dirt_area = 4;
		vp.remove_holes_area = 4;
		vp.remove_hair_length = 2;

		const VectorizeResult vr = ImportVectorizer::run_pix2vec(s, vp);
		CHECK(vr.dirt_removed >= 1);
		CHECK(vr.holes_filled >= 1);
		CHECK(vr.hairs_pruned >= 1);
		CHECK(vr.contour_count == 1);
		CHECK(vr.preview.get_w() == 48 && vr.preview.get_h() == 48);
	}

	// 3. Bitmap Resolution (%) & Deferred Bitmap Transform (resampled on next stroke)
	{
		iv.bitmap_resolution().scene_width = 1920;
		iv.bitmap_resolution().scene_height = 1080;
		iv.bitmap_resolution().pixel_density_percent = 200.0;
		CHECK(iv.bitmap_resolution().effective_width() == 3840);
		CHECK(iv.bitmap_resolution().effective_height() == 2160);

		Surface bmp(32, 32);
		bmp.clear();
		for (int y = 12; y <= 19; ++y)
			for (int x = 12; x <= 19; ++x)
				bmp[y][x] = Color(1, 0, 0, 1);

		DeferredBitmapTransform xform;
		xform.accumulate_transform(Vector(4.0, 0.0), 1.0, 1.0, 0.0);
		CHECK(xform.pending_resample);
		CHECK(bmp[15][15].get_r() > 0.9f); // unchanged until next stroke
		CHECK(xform.commit_resample_on_next_stroke(bmp));
		CHECK(!xform.pending_resample);
		CHECK(bmp[15][20].get_r() > 0.8f); // shifted right by +4px
	}

	// 4. All 6 Alignment Rules mathematically verified
	{
		const Point tl(-4.0, 2.0), br(4.0, -2.0); // 8 x 4 scene (aspect 2.0), 800 x 400 px
		const Rect r_fit  = ImportVectorizer::compute_aligned_bounds(400, 400, 800, 400, tl, br, ALIGN_FIT);
		const Rect r_pan  = ImportVectorizer::compute_aligned_bounds(400, 400, 800, 400, tl, br, ALIGN_PAN);
		const Rect r_proj = ImportVectorizer::compute_aligned_bounds(400, 400, 800, 400, tl, br, ALIGN_PROJECT_RESOLUTION);
		const Rect r_vfit = ImportVectorizer::compute_aligned_bounds(400, 400, 800, 400, tl, br, ALIGN_VERTICAL_FIT);
		const Rect r_hfit = ImportVectorizer::compute_aligned_bounds(400, 400, 800, 400, tl, br, ALIGN_HORIZONTAL_FIT);
		const Rect r_act  = ImportVectorizer::compute_aligned_bounds(200, 200, 800, 400, tl, br, ALIGN_ACTUAL_SIZE);

		CHECK(std::fabs((r_fit.maxx - r_fit.minx) - 4.0) < 1e-4 && std::fabs((r_fit.maxy - r_fit.miny) - 4.0) < 1e-4);
		CHECK(std::fabs((r_pan.maxx - r_pan.minx) - 8.0) < 1e-4 && std::fabs((r_pan.maxy - r_pan.miny) - 8.0) < 1e-4);
		CHECK(std::fabs((r_proj.maxx - r_proj.minx) - 8.0) < 1e-4 && std::fabs((r_proj.maxy - r_proj.miny) - 4.0) < 1e-4);
		CHECK(std::fabs((r_vfit.maxy - r_vfit.miny) - 4.0) < 1e-4);
		CHECK(std::fabs((r_hfit.maxx - r_hfit.minx) - 8.0) < 1e-4);
		CHECK(std::fabs((r_act.maxx - r_act.minx) - 2.0) < 1e-4 && std::fabs((r_act.maxy - r_act.miny) - 2.0) < 1e-4);
	}

	// 5. Multi-format readers (TGA, BMP, SGI, PSD multi-layer, PNG 16-bit) & utransform
	const String f_tga   = temp_path("lullaby_t812.tga");
	const String f_bmp   = temp_path("lullaby_t812.bmp");
	const String f_sgi   = temp_path("lullaby_t812.sgi");
	const String f_psd   = temp_path("lullaby_t812.psd");
	const String f_png16 = temp_path("lullaby_t812_16.png");
	const String f_pdf   = temp_path("lullaby_t812.pdf");
	const String f_ai    = temp_path("lullaby_t812.ai");
	const String f_svg   = temp_path("lullaby_t812.svg");
	const String f_prefs = temp_path("lullaby_t812_prefs.cfg");

	{
		Surface art(24, 24);
		for (int y = 0; y < 24; ++y)
			for (int x = 0; x < 24; ++x)
				art[y][x] = (x >= 6 && x <= 17 && y >= 6 && y <= 17) ? Color(0, 0, 0, 1) : Color(1, 1, 1, 1);

		CHECK(ImportVectorizer::write_surface_tga(art, f_tga));
		CHECK(ImportVectorizer::write_surface_bmp(art, f_bmp));
		CHECK(make_test_sgi(f_sgi));
		CHECK(make_test_psd(f_psd));
		CHECK(make_test_png16(f_png16));
		{ std::ofstream o(f_pdf.c_str()); o << "%PDF-1.7\n"; }
		{ std::ofstream o(f_ai.c_str());  o << "%PDF-1.6\n"; }
		{ std::ofstream o(f_svg.c_str()); o << "<svg xmlns=\"http://www.w3.org/2000/svg\"/>"; }

		CHECK(ImportVectorizer::supported_bitmap_formats().size() >= 12);

		Surface dec_tga, dec_bmp, dec_sgi, dec_psd;
		const MediaFileInfo itga = ImportVectorizer::inspect_media_file(f_tga, &dec_tga);
		CHECK(itga.valid && itga.format == MEDIA_FMT_TGA && itga.width == 24 && dec_tga.get_w() == 24);

		const MediaFileInfo ibmp = ImportVectorizer::inspect_media_file(f_bmp, &dec_bmp);
		CHECK(ibmp.valid && ibmp.format == MEDIA_FMT_BMP && ibmp.width == 24 && dec_bmp.get_w() == 24);

		const MediaFileInfo isgi = ImportVectorizer::inspect_media_file(f_sgi, &dec_sgi);
		CHECK(isgi.valid && isgi.format == MEDIA_FMT_SGI && isgi.width == 8 && dec_sgi[0][0].get_g() > 0.9f);

		const MediaFileInfo ipsd = ImportVectorizer::inspect_media_file(f_psd, &dec_psd);
		CHECK(ipsd.valid && ipsd.format == MEDIA_FMT_PSD && ipsd.is_multilayer && ipsd.layer_names.size() == 2 && dec_psd.get_w() == 16);

		const MediaFileInfo ipng = ImportVectorizer::inspect_media_file(f_png16, nullptr);
		CHECK(ipng.valid && ipng.format == MEDIA_FMT_PNG && ipng.is_16bit && ipng.width == 64);

		// utransform crop + resize + antialiasing + show_strokes
		UTransformOptions uo;
		uo.crop_enabled = true;
		uo.crop_rect = RectInt(4, 4, 20, 20);
		uo.target_width = 32;
		uo.target_height = 32;
		uo.antialiasing = true;
		uo.show_strokes = true;
		const Surface ut = ImportVectorizer::run_utransform(art, uo);
		CHECK(ut.get_w() == 32 && ut.get_h() == 32);
		CHECK(ut[0][0].get_b() > 0.9f); // show_strokes blue border highlight
	}

	// 6. Canvas integration: Import as Vector, Import as Bitmap, Create Symbol, Vector AI/PDF/SVG, Movie -> Sequence+Audio, Distribute to Layers, External Timing Column, Preferences file
	{
		Canvas::Handle canvas = Canvas::create();
		canvas->rend_desc().set_w(800);
		canvas->rend_desc().set_h(400);
		canvas->rend_desc().set_tl(Point(-4.0, 2.0));
		canvas->rend_desc().set_br(Point(4.0, -2.0));
		canvas->rend_desc().set_frame_rate(24.0f);
		etl::handle<synfigapp::Instance> instance = synfigapp::Instance::create(canvas, FileSystem::Handle());
		etl::handle<synfigapp::CanvasInterface> ci = instance->find_canvas_interface(canvas);
		CHECK(bool(ci));

		// Import TGA vectorized on import!
		ImportSettings s_vec;
		s_vec.target_kind = IMPORT_AS_TOONBOOM_VECTOR;
		s_vec.alignment = ALIGN_FIT;
		s_vec.vectorize_preset_name = "Black and White";
		std::vector<String> files1(1, f_tga);
		const std::vector<Layer::Handle> vec_layers = iv.import_images(*ci, files1, s_vec);
		CHECK(!vec_layers.empty() && vec_layers[0]->get_name() == "outline");
		CHECK(iv.remembered_import_settings().target_kind == IMPORT_AS_TOONBOOM_VECTOR);

		// Import as Toon Boom Bitmap Drawing (lullaby_raster_anim) wrapped in a Symbol
		ImportSettings s_bmp;
		s_bmp.target_kind = IMPORT_AS_TOONBOOM_BITMAP;
		s_bmp.create_symbol = true;
		const std::vector<Layer::Handle> sym_layers = iv.import_images(*ci, files1, s_bmp);
		CHECK(sym_layers.size() == 1 && sym_layers[0]->get_name() == "group");

		// Import vector files (SVG, PDF, AI)
		CHECK(bool(iv.import_vector_file(*ci, f_svg, ALIGN_FIT)));
		CHECK(bool(iv.import_vector_file(*ci, f_pdf, ALIGN_VERTICAL_FIT)));
		CHECK(bool(iv.import_vector_file(*ci, f_ai, ALIGN_HORIZONTAL_FIT)));

		// Import Movie -> image sequence + audio track
		MovieImportOptions mo;
		mo.start_frame = 0; mo.end_frame = 5; mo.fps = 24.0;
		const MovieImportResult mr = iv.import_movie(*ci, "clip.mov", mo);
		CHECK(mr.success && bool(mr.video_group_layer) && bool(mr.audio_layer) && mr.frame_filenames.size() == 6);

		// Distribute to Layers unpacks a Group's children to top-level layers
		Layer::Handle grp = ci->layer_create("group", canvas);
		Canvas::Handle inner = grp->get_param("canvas").get(Canvas::Handle());
		inner->push_back(Layer::create("circle"));
		inner->push_back(Layer::create("circle"));
		ci->layer_add_action(grp);
		const std::vector<Layer::Handle> dist = iv.distribute_to_layers(*ci, grp);
		CHECK(dist.size() == 2);

		// Timing column linked to external files (with hold semantics)
		std::map<int, String> col_map;
		col_map[0] = "shot_0001.tga";
		col_map[4] = "shot_0002.tga";
		CHECK(iv.link_timing_column(*ci, "BG_Seq", "/assets", col_map));
		CHECK(iv.resolve_external_file_at_frame("BG_Seq", 2) == "/assets/shot_0001.tga");
		CHECK(iv.resolve_external_file_at_frame("BG_Seq", 6) == "/assets/shot_0002.tga");

		// Export & Import preferences from file
		iv.set_default_element_alignment(ALIGN_PAN);
		iv.bitmap_resolution().pixel_density_percent = 150.0;
		CHECK(iv.export_preferences_to_file(f_prefs));
		iv.reset_all();
		CHECK(iv.default_element_alignment() == ALIGN_FIT);
		CHECK(iv.import_preferences_from_file(f_prefs));
		CHECK(iv.default_element_alignment() == ALIGN_PAN);
		CHECK(std::fabs(iv.bitmap_resolution().pixel_density_percent - 150.0) < 1e-4);
	}

	std::remove(f_tga.c_str());
	std::remove(f_bmp.c_str());
	std::remove(f_sgi.c_str());
	std::remove(f_psd.c_str());
	std::remove(f_png16.c_str());
	std::remove(f_pdf.c_str());
	std::remove(f_ai.c_str());
	std::remove(f_svg.c_str());
	std::remove(f_prefs.c_str());
	iv.reset_all();
	LibraryManager::instance().clear_all();

	std::cout << "ALL T8.12 IMPORT & VECTORIZE TESTS PASSED" << std::endl;
	return 0;
}
