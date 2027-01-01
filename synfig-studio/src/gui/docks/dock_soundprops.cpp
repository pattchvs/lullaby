/* === S Y N F I G ========================================================= */
/*!	\file docks/dock_soundprops.cpp
**	\brief The Pérola Sound screen's panel of a speech line: volume, fades, mouth detection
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

#include <gui/docks/dock_soundprops.h>

#include <algorithm>
#include <cmath>
#include <sstream>
#include <thread>

#include <gdkmm/general.h>
#include <glibmm/convert.h>
#include <glibmm/fileutils.h>
#include <glibmm/main.h>
#include <glibmm/miscutils.h>
#include <glibmm/spawn.h>
#include <gtkmm/drawingarea.h>

#include <gui/canvasview.h>
#include <gui/docks/dock_mouths.h>
#include <gui/localization.h>
#include <gui/lullaby_icons.h>
#include <gui/lullaby_slider.h>
#include <gui/resourcehelper.h>
#include <synfig/canvas.h>
#include <synfig/canvasfilenaming.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/main.h>
#include <synfigapp/selectionmanager.h>
#include <synfigapp/soundmanager.h>
#include <synfigapp/value_desc.h>

#endif

using namespace synfig;
using namespace studio;

namespace {

const char* kBadge = "M28.0 1.0L29.7 1.3L31.4 2.3L32.8 3.6L34.1 5.0L35.4 6.2L36.7 7.0L38.2 7.4L39.9 7.4L41.8 7.3L43.8 7.4L45.6 7.9L47.1 8.9L48.1 10.4L48.6 12.2L48.7 14.2L48.6 16.1L48.6 17.8L49.0 19.3L49.8 20.6L51.0 21.9L52.4 23.2L53.7 24.6L54.7 26.3L55.0 28.0L54.7 29.7L53.7 31.4L52.4 32.8L51.0 34.1L49.8 35.4L49.0 36.7L48.6 38.2L48.6 39.9L48.7 41.8L48.6 43.8L48.1 45.6L47.1 47.1L45.6 48.1L43.8 48.6L41.8 48.7L39.9 48.6L38.2 48.6L36.7 49.0L35.4 49.8L34.1 51.0L32.8 52.4L31.4 53.7L29.7 54.7L28.0 55.0L26.3 54.7L24.6 53.7L23.2 52.4L21.9 51.0L20.6 49.8L19.3 49.0L17.8 48.6L16.1 48.6L14.2 48.7L12.2 48.6L10.4 48.1L8.9 47.1L7.9 45.6L7.4 43.8L7.3 41.8L7.4 39.9L7.4 38.2L7.0 36.7L6.2 35.4L5.0 34.1L3.6 32.8L2.3 31.4L1.3 29.7L1.0 28.0L1.3 26.3L2.3 24.6L3.6 23.2L5.0 21.9L6.2 20.6L7.0 19.3L7.4 17.8L7.4 16.1L7.3 14.2L7.4 12.2L7.9 10.4L8.9 8.9L10.4 7.9L12.2 7.4L14.2 7.3L16.1 7.4L17.8 7.4L19.3 7.0L20.6 6.2L21.9 5.0L23.2 3.6L24.6 2.3L26.3 1.3Z";
const char* kGlyph = "M4 10v4M8 6v12M12 3v18M16 7v10M20 10v4";

void add_class(Gtk::Widget& w, const char* c) { w.get_style_context()->add_class(c); }

ValueNode_Animated::Handle animated(const Layer::Handle& l, const char* param)
{
	auto found = l->dynamic_param_list().find(param);
	if (found == l->dynamic_param_list().end()) return ValueNode_Animated::Handle();
	return ValueNode_Animated::Handle::cast_dynamic(ValueNode::Handle(found->second));
}

Layer::Handle find_sound(const Canvas::Handle& canvas, int depth = 0)
{
	if (!canvas || depth > 12) return Layer::Handle();
	for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it) {
		if ((*it)->get_name() == "sound") return *it;
		if ((*it)->get_param("canvas").is_valid())
			if (Layer::Handle in = find_sound((*it)->get_param("canvas").get(Canvas::Handle()), depth + 1)) return in;
	}
	return Layer::Handle();
}

String sound_path(const Layer::Handle& l)
{
	if (!l || !l->get_canvas()) return String();
	String f = l->get_param("filename").get(String());
	return CanvasFileNaming::make_full_filename(l->get_canvas()->get_file_name(), f);
}

//! Rhubarb Lip Sync, looked for in the same places as the lip sync plugin
std::string find_rhubarb()
{
#ifdef _WIN32
	const std::vector<std::string> names = { "rhubarb.exe" }, os_dirs = { "windows", "win64", "win32" };
#elif defined(__APPLE__)
	const std::vector<std::string> names = { "rhubarb" }, os_dirs = { "macos", "darwin", "osx" };
#else
	const std::vector<std::string> names = { "rhubarb" }, os_dirs = { "linux" };
#endif
	for (const char* key : { "LULLABY_RHUBARB", "RHUBARB_BIN" }) {
		const std::string v = Glib::getenv(key);
		if (!v.empty() && Glib::file_test(v, Glib::FILE_TEST_IS_REGULAR)) return v;
	}
	std::vector<std::string> roots;
	const std::string plugin = Glib::build_filename(ResourceHelper::get_plugin_path(), "lipsync-audio", "bin");
	for (const std::string& d : os_dirs) roots.push_back(Glib::build_filename(plugin, d));
	roots.push_back(plugin);
	roots.push_back((synfigapp::Main::get_user_app_directory() / filesystem::Path("tools")).u8string());
	for (const std::string& root : roots) {
		for (const std::string& n : names) {
			const std::string p = Glib::build_filename(root, n);
			if (Glib::file_test(p, Glib::FILE_TEST_IS_REGULAR)) return p;
		}
		if (!Glib::file_test(root, Glib::FILE_TEST_IS_DIR)) continue;
		try {
			Glib::Dir dir(root);
			std::vector<std::string> kids(dir.begin(), dir.end());
			std::sort(kids.begin(), kids.end());
			for (const std::string& k : kids)
				for (const std::string& n : names) {
					const std::string p = Glib::build_filename(root, k, n);
					if (Glib::file_test(p, Glib::FILE_TEST_IS_REGULAR)) return p;
				}
		} catch (...) {}
	}
	return Glib::find_program_in_path("rhubarb");
}

} // namespace

Layer::Handle
Dock_SoundProps::scene_sound(etl::loose_handle<CanvasView> cv)
{
	if (!cv) return Layer::Handle();
	if (Layer::Handle sel = cv->get_selection_manager()->get_selected_layer())
		if (sel->get_name() == "sound") return sel;
	// The speech of the lip sync: next to its switch, in the same group
	if (Layer::Handle sw = Dock_Mouths::lip_sync_switch(cv))
		for (Canvas::Handle c = sw->get_canvas(); c; c = c->parent()) {
			for (Canvas::const_iterator it = c->begin(); it != c->end(); ++it)
				if ((*it)->get_name() == "sound") return *it;
			if (c->is_root()) break;
		}
	return find_sound(cv->get_canvas());
}

double
Dock_SoundProps::sound_length(const Layer::Handle& l)
{
	if (!l || !l->get_canvas()) return 0;
	double length = synfigapp::SoundManager::inspect_audio_file(sound_path(l)).duration_sec;
	if (length > 0) return length;
	const ValueBase d = l->get_param("delay");
	const double start = d.get_type() == type_time ? double(d.get(Time())) : 0.0;
	return std::max(1.0, double(l->get_canvas()->rend_desc().get_time_end()) - start);
}

Dock_SoundProps::Shape
Dock_SoundProps::read_shape(const Layer::Handle& l)
{
	Shape s;
	if (!l) return s;
	const ValueBase d = l->get_param("delay");
	s.from = d.get_type() == type_time ? double(d.get(Time())) : 0.0;
	s.to = s.from + sound_length(l);
	s.volume = l->get_param("volume").get(Real());
	if (ValueNode_Animated::Handle anim = animated(l, "volume")) {
		std::vector<std::pair<Time, Real>> p;
		for (const Waypoint& w : anim->waypoint_list()) p.push_back({ w.get_time(), w.get_value(w.get_time()).get(Real()) });
		std::sort(p.begin(), p.end());
		if (p.empty()) return s;
		s.volume = 0;
		for (const auto& q : p) s.volume = std::max(s.volume, double(q.second));
		const size_t n = p.size();
		if (n >= 2 && p[0].second <= 1e-6 && p[1].second > 1e-6) { s.fade_in = p[1].first - p[0].first; s.from = p[0].first; }
		if (n >= 2 && p[n-1].second <= 1e-6 && p[n-2].second > 1e-6) { s.fade_out = p[n-1].first - p[n-2].first; s.to = p[n-1].first; }
	}
	return s;
}

void
Dock_SoundProps::set_shape(etl::loose_handle<CanvasView> cv, const Layer::Handle& l, Shape s)
{
	if (!cv || !l) return;
	etl::loose_handle<synfigapp::CanvasInterface> ci = cv->canvas_interface();
	const synfigapp::ValueDesc desc(l, "volume");
	const double fps = std::max(1.0, double(l->get_canvas()->rend_desc().get_frame_rate()));
	const ValueBase d = l->get_param("delay");
	const double start = d.get_type() == type_time ? double(d.get(Time())) : 0.0, end = start + sound_length(l);
	const double frame = 1.0 / fps;
	s.from = std::max(start, std::min(s.from, end - frame));
	s.to = std::max(s.from + frame, std::min(s.to, end));
	const bool cut_start = s.from > start + frame * 0.5, cut_end = s.to < end - frame * 0.5;
	const double span = s.to - s.from;
	s.fade_in = std::max(0.0, std::min(s.fade_in, span / 2));
	s.fade_out = std::max(0.0, std::min(s.fade_out, span / 2));
	// A cut edge rises or falls in a frame, so the sound does not click
	if (cut_start && s.fade_in < frame) s.fade_in = frame;
	if (cut_end && s.fade_out < frame) s.fade_out = frame;
	if (s.fade_in <= 1e-6 && s.fade_out <= 1e-6) {
		// The whole sound at one volume, as Synfig writes it
		if (animated(l, "volume"))
			if (synfigapp::Action::Handle a = synfigapp::Action::create("ValueDescDisconnect")) {
				a->set_param("canvas", l->get_canvas());
				a->set_param("canvas_interface", ci);
				a->set_param("value_desc", desc);
				ci->get_instance()->perform_action(a);
			}
		ci->change_value(desc, ValueBase(Real(s.volume)), false);
		return;
	}
	// Silence, a rise, the volume, a fall, silence: on the sound's own time
	ValueNode_Animated::Handle anim = ValueNode_Animated::create(type_real);
	double last = -1e9;
	auto add = [&](double t, double v) {
		t = std::round(t * fps) / fps;
		if (t <= last + 1e-9) t = last + frame;
		Waypoint& w = *anim->new_waypoint(Time(t), ValueBase(Real(v)));
		w.set_before(INTERPOLATION_LINEAR);
		w.set_after(INTERPOLATION_LINEAR);
		last = t;
	};
	if (s.fade_in > 1e-6) { add(s.from, 0); add(s.from + s.fade_in, s.volume); } else add(s.from, s.volume);
	if (s.fade_out > 1e-6) { add(s.to - s.fade_out, s.volume); add(s.to, 0); } else add(s.to, s.volume);
	if (synfigapp::Action::Handle a = synfigapp::Action::create("ValueDescConnect")) {
		a->set_param("canvas", l->get_canvas());
		a->set_param("canvas_interface", ci);
		a->set_param("dest", desc);
		a->set_param("src", ValueNode::Handle(anim));
		ci->get_instance()->perform_action(a);
	}
}

Layer::Handle
Dock_SoundProps::split(etl::loose_handle<CanvasView> cv, const Layer::Handle& l, Time at)
{
	if (!cv || !l) return Layer::Handle();
	const double t = Dock_Mouths::local_time(l, at);
	const Shape s = read_shape(l);
	const double frame = 1.0 / std::max(1.0, double(l->get_canvas()->rend_desc().get_frame_rate()));
	if (t <= s.from + frame || t >= s.to - frame) return Layer::Handle();
	etl::loose_handle<synfigapp::CanvasInterface> ci = cv->canvas_interface();
	synfigapp::Action::PassiveGrouper group(ci->get_instance().get(), _("Cut Sound"));
	// The second half: the same file, heard from the cut on
	Layer::Handle second = ci->add_layer_to("sound", l->get_canvas(), std::max(0, l->get_depth()));
	if (!second) return Layer::Handle();
	ci->change_value(synfigapp::ValueDesc(second, "filename"), l->get_param("filename"), false);
	ci->change_value(synfigapp::ValueDesc(second, "delay"), l->get_param("delay"), false);
	if (synfigapp::Action::Handle a = synfigapp::Action::create("LayerSetDesc")) {
		a->set_param("canvas", l->get_canvas());
		a->set_param("canvas_interface", ci);
		a->set_param("layer", second);
		a->set_param("new_description", synfig::String(l->get_non_empty_description() + " 2"));
		ci->get_instance()->perform_action(a);
	}
	Shape first = s, rest = s;
	first.to = t;
	first.fade_out = 0;
	rest.from = t;
	rest.fade_in = 0;
	set_shape(cv, l, first);
	set_shape(cv, second, rest);
	return second;
}

bool
Dock_SoundProps::trim_end(etl::loose_handle<CanvasView> cv, const Layer::Handle& l, Time at)
{
	if (!cv || !l) return false;
	const double t = Dock_Mouths::local_time(l, at);
	Shape s = read_shape(l);
	const double frame = 1.0 / std::max(1.0, double(l->get_canvas()->rend_desc().get_frame_rate()));
	if (t <= s.from + frame || t >= s.to - frame * 0.5) return false;
	etl::loose_handle<synfigapp::CanvasInterface> ci = cv->canvas_interface();
	synfigapp::Action::PassiveGrouper group(ci->get_instance().get(), _("Trim Sound"));
	s.to = t;
	s.fade_out = std::min(s.fade_out, (s.to - s.from) / 2);
	set_shape(cv, l, s);
	return true;
}

std::vector<std::pair<double, String>>
Dock_SoundProps::cues_to_mouths(const std::string& tsv, const std::vector<String>& names)
{
	// Rhubarb's letters and the names a chart of the design uses for them
	const std::map<char, std::vector<String>> friendly = {
		{ 'X', { "Repouso", "Rest", "Descanso" } }, { 'A', { "M B P", "MBP" } }, { 'B', { "E" } },
		{ 'C', { "E" } }, { 'D', { "A" } }, { 'E', { "O" } }, { 'F', { "U" } },
		{ 'G', { "F V", "FV" } }, { 'H', { "L" } } };
	const std::map<char, char> fallback = { { 'G', 'B' }, { 'H', 'C' }, { 'C', 'B' }, { 'D', 'C' }, { 'B', 'C' } };
	auto lower = [](String s) { for (char& c : s) c = char(std::tolower((unsigned char)c)); return s; };
	// A chart named after Rhubarb's letters (it has X, B, C, D, G or H) takes them as they are;
	// otherwise "A" is the vowel of the design's chart, not Rhubarb's closed mouth
	bool letters = false;
	for (const String& n : names)
		for (const char* l : { "x", "b", "c", "d", "g", "h" }) if (lower(n) == l) letters = true;
	auto name_for = [&](char letter) -> String {
		for (int hop = 0; hop < 3; ++hop) {
			if (letters)
				for (const String& n : names) if (lower(n) == lower(String(1, letter))) return n;
			auto f = friendly.find(letter);
			if (f != friendly.end())
				for (const String& want : f->second)
					for (const String& n : names) if (lower(n) == lower(want)) return n;
			auto next = fallback.find(letter);
			if (next == fallback.end()) break;
			letter = next->second;
		}
		return String();
	};
	std::vector<std::pair<double, String>> out;
	std::istringstream in(tsv);
	std::string line;
	while (std::getline(in, line)) {
		const size_t tab = line.find('\t');
		if (tab == std::string::npos || tab + 1 >= line.size()) continue;
		// Seconds with a dot, whatever the locale
		double t = 0, scale = 1;
		bool frac = false, ok = false;
		for (char c : line.substr(0, tab)) {
			if (c == '.') { frac = true; continue; }
			if (c < '0' || c > '9') { ok = false; break; }
			ok = true;
			if (frac) { scale /= 10; t += (c - '0') * scale; } else t = t * 10 + (c - '0');
		}
		if (!ok) continue;
		const String n = name_for(char(std::toupper((unsigned char)line[tab + 1])));
		if (n.empty()) continue;
		if (!out.empty() && out.back().second == n) continue;
		out.push_back({ t, n });
	}
	return out;
}

Dock_SoundProps::Dock_SoundProps():
	Dock_CanvasSpecific("sound_props", _("Speech"), "layer_other_sound_icon"),
	box_(Gtk::ORIENTATION_VERTICAL, 8)
{
	add_class(box_, "lb-fala");
	// Head: pink scallop with a sound wave, the name and the file
	auto head = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 14));
	head->set_margin_bottom(4);
	auto badge = Gtk::manage(new Gtk::DrawingArea());
	badge->set_size_request(56, 56);
	badge->signal_draw().connect([badge](const Cairo::RefPtr<Cairo::Context>& cr) {
		lullaby_icons::append_svg_path(cr, kBadge);
		Gdk::Cairo::set_source_rgba(cr, lullaby_icons::theme_color(*badge, "lb_rosa", "#E596C4"));
		cr->fill();
		cr->translate(14, 14);
		cr->scale(1.17, 1.17);
		lullaby_icons::append_svg_path(cr, kGlyph);
		Gdk::Cairo::set_source_rgba(cr, lullaby_icons::theme_color(*badge, "lb_sobre_azul", "#10242A"));
		cr->set_line_width(2.2);
		cr->set_line_cap(Cairo::LINE_CAP_ROUND);
		cr->stroke();
		return true;
	});
	head->pack_start(*badge, false, false, 0);
	auto names = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 0));
	names->set_valign(Gtk::ALIGN_CENTER);
	title_ = Gtk::manage(new Gtk::Label(_("Speech")));
	add_class(*title_, "lb-painel-titulo");
	add_class(*title_, "lb-fala-nome");
	title_->set_halign(Gtk::ALIGN_START);
	title_->set_ellipsize(Pango::ELLIPSIZE_END);
	file_ = Gtk::manage(new Gtk::Label());
	add_class(*file_, "lb-efeitos-escopo");
	file_->set_halign(Gtk::ALIGN_START);
	file_->set_ellipsize(Pango::ELLIPSIZE_MIDDLE);
	names->pack_start(*title_, false, false, 0);
	names->pack_start(*file_, false, false, 0);
	head->pack_start(*names, true, true, 0);
	box_.pack_start(*head, false, false, 0);

	empty_ = Gtk::manage(new Gtk::Label(_("No sound in this scene yet. Import Sound on the mesa adds a speech line.")));
	add_class(*empty_, "lb-efeitos-vazio");
	empty_->set_line_wrap(true);
	empty_->set_max_width_chars(36);
	empty_->set_xalign(0);
	empty_->set_no_show_all(true);
	box_.pack_start(*empty_, false, false, 0);

	body_ = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 8));
	auto percent = [](double v) { return lullaby::design_number(v * 100, 0) + "%"; };
	auto seconds = [](double v) { return lullaby::design_number(v, 1) + " s"; };
	volume_ = Gtk::manage(new lullaby::SliderRow(_("Volume"), 0, 1, percent));
	fade_in_ = Gtk::manage(new lullaby::SliderRow(_("Fade in"), 0, 1, seconds));
	fade_out_ = Gtk::manage(new lullaby::SliderRow(_("Fade out"), 0, 1, seconds));
	for (lullaby::SliderRow* row : { volume_, fade_in_, fade_out_ }) {
		body_->pack_start(*row, false, false, 0);
		row->signal_changed().connect([this](double, bool done) {
			if (syncing_) return;
			Shape s;
			s.volume = volume_->get_value();
			s.fade_in = std::round(fade_in_->get_value() * 10) / 10;
			s.fade_out = std::round(fade_out_->get_value() * 10) / 10;
			apply_shape(s, done);
		});
	}
	auto scrub_row = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 8));
	scrub_row->set_size_request(-1, 44);
	auto scrub_label = Gtk::manage(new Gtk::Label(_("Hear it when dragging the ruler")));
	scrub_label->set_halign(Gtk::ALIGN_START);
	scrub_label->set_xalign(0);
	scrub_label->set_line_wrap(true);
	scrub_label->set_max_width_chars(30);
	add_class(*scrub_label, "lb-fala-rotulo");
	scrub_row->pack_start(*scrub_label, true, true, 0);
	scrub_ = Gtk::manage(new Gtk::Switch());
	add_class(*scrub_, "lb-interruptor");
	scrub_->set_valign(Gtk::ALIGN_CENTER);
	scrub_->set_active(synfigapp::SoundManager::instance().is_sound_scrubbing_enabled());
	scrub_->property_active().signal_changed().connect([this]() {
		synfigapp::SoundManager::instance().set_sound_scrubbing_enabled(scrub_->get_active());
	});
	scrub_row->pack_end(*scrub_, false, false, 0);
	body_->pack_start(*scrub_row, false, false, 0);
	box_.pack_start(*body_, false, false, 0);

	// Bottom: the language of the speech and Detect Mouths
	auto bottom = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 10));
	bottom->set_valign(Gtk::ALIGN_END);
	auto lang_label = Gtk::manage(new Gtk::Label(_("Language of the speech")));
	lang_label->set_halign(Gtk::ALIGN_START);
	add_class(*lang_label, "lb-efeitos-escopo");
	bottom->pack_start(*lang_label, false, false, 0);
	auto langs = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 3));
	langs->set_homogeneous(true);
	const char* lang_names[] = { N_("Portuguese"), N_("English"), N_("Spanish") };
	const char* codes[] = { "pt", "en", "es" };
	for (int i = 0; i < 3; ++i) {
		auto b = Gtk::manage(new Gtk::Button(_(lang_names[i])));
		if (auto l = dynamic_cast<Gtk::Label*>(b->get_child())) l->set_ellipsize(Pango::ELLIPSIZE_END);
		b->set_relief(Gtk::RELIEF_NONE);
		b->set_focus_on_click(false);
		add_class(*b, "lb-segmento");
		add_class(*b, i == 0 ? "primeiro" : i == 2 ? "ultimo" : "meio");
		const std::string code = codes[i];
		b->signal_clicked().connect([this, code]() { set_language(code); });
		languages_.push_back(b);
		langs->pack_start(*b, true, true, 0);
	}
	bottom->pack_start(*langs, false, false, 0);
	detect_ = Gtk::manage(new Gtk::Button(_("Detect Mouths")));
	detect_->set_relief(Gtk::RELIEF_NONE);
	add_class(*detect_, "lb-fala-detectar");
	detect_->signal_clicked().connect(sigc::mem_fun(*this, &Dock_SoundProps::detect));
	bottom->pack_start(*detect_, false, false, 0);
	status_ = Gtk::manage(new Gtk::Label());
	add_class(*status_, "lb-efeitos-escopo");
	status_->set_line_wrap(true);
	status_->set_max_width_chars(40);
	status_->set_xalign(0);
	status_->set_selectable(true);
	status_->set_no_show_all(true);
	bottom->pack_start(*status_, false, false, 0);
	box_.pack_end(*bottom, false, false, 0);

	add(box_);
	box_.show_all();
	String lang = synfigapp::Main::settings().get_value("lullaby.lipsync.language", "pt");
	set_language(lang);
}

Dock_SoundProps::~Dock_SoundProps()
{
	for (sigc::connection& c : connections_) c.disconnect();
}

void
Dock_SoundProps::changed_canvas_view_vfunc(etl::loose_handle<CanvasView> cv)
{
	for (sigc::connection& c : connections_) c.disconnect();
	connections_.clear();
	group_.reset();
	if (cv) {
		etl::loose_handle<synfigapp::CanvasInterface> ci = cv->canvas_interface();
		auto again = [this]() { queue_refresh(); };
		connections_.push_back(ci->signal_layer_inserted().connect(sigc::hide(sigc::hide(again))));
		connections_.push_back(ci->signal_layer_removed().connect(sigc::hide(again)));
		connections_.push_back(ci->signal_layer_new_description().connect(sigc::hide(sigc::hide(again))));
		connections_.push_back(ci->signal_layer_param_changed().connect(sigc::hide(sigc::hide(again))));
		connections_.push_back(ci->signal_value_node_changed().connect(sigc::hide(again)));
		connections_.push_back(cv->signal_layer_selection_changed().connect(again));
	}
	queue_refresh();
}

void
Dock_SoundProps::queue_refresh()
{
	if (queued_) return;
	queued_ = true;
	Glib::signal_idle().connect_once([this]() { queued_ = false; refresh(); });
}

void
Dock_SoundProps::refresh()
{
	if (group_) return; // a drag is on: the sliders lead
	Layer::Handle sound = scene_sound(get_canvas_view());
	sound_ = sound;
	empty_->set_visible(!sound);
	body_->set_visible(bool(sound));
	if (!sound) { title_->set_text(_("Speech")); file_->set_text(""); return; }
	String name = sound->get_non_empty_description();
	std::replace(name.begin(), name.end(), '_', ' ');
	title_->set_text(name);
	file_->set_text(Glib::path_get_basename(sound->get_param("filename").get(String())));
	const Shape s = read_shape(sound);
	syncing_ = true;
	volume_->set_value(std::min(1.0, s.volume));
	fade_in_->set_value(s.fade_in);
	fade_out_->set_value(s.fade_out);
	syncing_ = false;
}

void
Dock_SoundProps::set_language(const std::string& code)
{
	const char* codes[] = { "pt", "en", "es" };
	for (int i = 0; i < 3 && i < int(languages_.size()); ++i) {
		auto ctx = languages_[i]->get_style_context();
		if (code == codes[i]) ctx->add_class("ativo"); else ctx->remove_class("ativo");
	}
	synfigapp::Main::settings().set_value("lullaby.lipsync.language", code);
}

void
Dock_SoundProps::apply_shape(Shape s, bool done)
{
	etl::loose_handle<CanvasView> cv = get_canvas_view();
	Layer::Handle l(sound_);
	if (!cv || !l) return;
	if (!group_) group_.reset(new synfigapp::Action::PassiveGrouper(cv->canvas_interface()->get_instance().get(), _("Change Sound")));
	// The sliders change the volume and the fades; where it starts and stops stays
	const Shape now = read_shape(l);
	s.from = now.from;
	s.to = now.to;
	set_shape(cv, l, s);
	if (done) { group_.reset(); queue_refresh(); }
}

void
Dock_SoundProps::detect()
{
	if (detecting_) return;
	etl::loose_handle<CanvasView> cv = get_canvas_view();
	Layer::Handle l(sound_);
	if (!cv || !l) return;
	const std::string rhubarb = find_rhubarb();
	if (rhubarb.empty()) {
		status_->set_text(_("Rhubarb Lip Sync was not found. Put it in plugins/lipsync-audio/bin/<system>/, on the PATH, or set LULLABY_RHUBARB."));
		status_->show();
		return;
	}
	const std::string lang = synfigapp::Main::settings().get_value("lullaby.lipsync.language", "pt");
	// Rhubarb's phonetic recognizer works for any language; PocketSphinx knows English words
	std::vector<std::string> argv = { rhubarb, "-r", lang == "en" ? "pocketSphinx" : "phonetic", "-f", "tsv",
	                                  "--extendedShapes", "GHX", "-q", Glib::filename_from_utf8(sound_path(l)) };
	detecting_ = true;
	detect_->set_label(_("Detecting mouths…"));
	status_->hide();
	std::thread([this, argv]() {
		std::string out, err;
		int code = -1;
		try { Glib::spawn_sync("", argv, Glib::SPAWN_DEFAULT, Glib::SlotSpawnChildSetup(), &out, &err, &code); }
		catch (const Glib::Error& e) { err = e.what(); }
		Glib::signal_idle().connect_once([this, out, err, code]() {
			detecting_ = false;
			detect_->set_label(_("Detect Mouths"));
			if (code != 0 || out.empty()) {
				status_->set_text(err.empty() ? std::string(_("Rhubarb found no speech in this sound.")) : err);
				status_->show();
				return;
			}
			apply_cues(out);
		});
	}).detach();
}

void
Dock_SoundProps::apply_cues(const std::string& tsv)
{
	etl::loose_handle<CanvasView> cv = get_canvas_view();
	Layer::Handle l(sound_);
	Layer::Handle sw = Dock_Mouths::lip_sync_switch(cv);
	if (!cv || !l) return;
	if (!sw) {
		status_->set_text(_("This scene has no mouth switch: make a Switch group with one mouth for each shape."));
		status_->show();
		return;
	}
	std::vector<String> names;
	for (const Layer::Handle& m : Dock_Mouths::mouths(sw))
		names.push_back(m->get_description().empty() ? m->get_local_name() : m->get_description());
	const auto cues = cues_to_mouths(tsv, names);
	if (cues.empty()) {
		status_->set_text(_("The mouths of the switch have names Rhubarb does not know (A to H and X, or Rest, A, E, O, U, F V, L, M B P)."));
		status_->show();
		return;
	}
	// The cues are seconds of the sound: on the switch they start where the sound starts
	const double fps = std::max(1.0, double(sw->get_canvas()->rend_desc().get_frame_rate()));
	const double start = l->get_param("delay").get(Time());
	ValueNode_Animated::Handle anim = ValueNode_Animated::create(type_string);
	double last = -1;
	for (const auto& c : cues) {
		const double t = std::round((start + c.first) * fps) / fps;
		if (t <= last + 1e-9) continue; // one mouth a frame
		Waypoint& w = *anim->new_waypoint(Time(t), ValueBase(c.second));
		w.set_before(INTERPOLATION_CONSTANT);
		w.set_after(INTERPOLATION_CONSTANT);
		last = t;
	}
	etl::loose_handle<synfigapp::CanvasInterface> ci = cv->canvas_interface();
	synfigapp::Action::PassiveGrouper group(ci->get_instance().get(), _("Detect Mouths"));
	if (synfigapp::Action::Handle a = synfigapp::Action::create("ValueDescConnect")) {
		a->set_param("canvas", sw->get_canvas());
		a->set_param("canvas_interface", ci);
		a->set_param("dest", synfigapp::ValueDesc(sw, "layer_name"));
		a->set_param("src", ValueNode::Handle(anim));
		ci->get_instance()->perform_action(a);
	}
	status_->set_text(Glib::ustring::compose(_("%1 mouths placed."), int(anim->waypoint_list().size())));
	status_->show();
}
