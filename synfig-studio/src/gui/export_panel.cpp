/* === S Y N F I G ========================================================= */
/*!	\file export_panel.cpp
**	\brief The Export panel (Pérola screen 07): kind, format, size, range, file, progress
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

#include <gui/export_panel.h>

#include <cmath>

#include <gdkmm/general.h>
#include <glibmm/fileutils.h>
#include <glibmm/main.h>
#include <glibmm/miscutils.h>
#include <gtkmm/entry.h>
#include <gtkmm/grid.h>
#include <gtkmm/popover.h>

#include <gui/app.h>
#include <gui/asyncrenderer.h>
#include <gui/canvasview.h>
#include <gui/docks/dock_info.h>
#include <gui/instance.h>
#include <gui/localization.h>
#include <gui/lullaby_icons.h>
#include <gui/timemodel.h>
#include <synfig/canvas.h>
#include <synfig/general.h>
#include <synfig/layer.h>
#include <synfig/os.h>
#include <synfig/target.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/exportpresets.h>
#include <synfigapp/main.h>

#endif

using namespace synfig;
using namespace studio;

namespace {

void add_class(Gtk::Widget& w, const char* name) { w.get_style_context()->add_class(name); }

struct Kind { const char* name; const char* note; const char* icon; };
const Kind kKinds[] = {
	{ N_("Video"),        N_("MP4, MOV, WebM"),           "export-video"    },
	{ N_("GIF"),          N_("Animated, in a loop"),      "export-gif"      },
	{ N_("Sequence"),     N_("PNG, EXR, TGA, TIFF, PSD"), "export-sequence" },
	{ N_("Sprite sheet"), N_("All frames in one PNG"),    "export-sheet"    },
};

struct Size { int w, h; };
const Size kSizes[] = { { 1920, 1080 }, { 1280, 720 }, { 3840, 2160 } };

//! The 52 px scalloped badge of the "File ready" card
const char* kReadyBadge =
	"M26.0 1.0L27.4 1.3L28.8 2.2L30.0 3.3L31.1 4.6L32.1 5.6L33.2 6.3L34.4 6.5L35.9 6.3L37.5 6.1L39.2 5.9L40.8 6.2"
	"L42.1 6.8L43.0 8.0L43.5 9.5L43.6 11.2L43.6 12.9L43.8 14.3L44.2 15.5L45.0 16.5L46.2 17.3L47.6 18.1L49.0 19.1"
	"L50.1 20.3L50.6 21.7L50.6 23.1L50.0 24.6L49.0 26.0L48.0 27.3L47.1 28.5L46.7 29.6L46.7 30.9L47.1 32.3L47.6 33.9"
	"L48.0 35.5L48.1 37.1L47.7 38.5L46.7 39.6L45.3 40.3L43.6 40.8L42.0 41.1L40.6 41.5L39.5 42.1L38.7 43.1L38.1 44.4"
	"L37.5 45.9L36.8 47.4L35.8 48.7L34.6 49.5L33.1 49.7L31.5 49.4L30.0 48.7L28.6 47.9L27.2 47.2L26.0 47.0L24.8 47.2"
	"L23.4 47.9L22.0 48.7L20.5 49.4L18.9 49.7L17.4 49.5L16.2 48.7L15.2 47.4L14.5 45.9L13.9 44.4L13.3 43.1L12.5 42.1"
	"L11.4 41.5L10.0 41.1L8.4 40.8L6.7 40.3L5.3 39.6L4.3 38.5L3.9 37.1L4.0 35.5L4.4 33.9L4.9 32.3L5.3 30.9L5.3 29.6"
	"L4.9 28.5L4.0 27.3L3.0 26.0L2.0 24.6L1.4 23.1L1.4 21.7L1.9 20.3L3.0 19.1L4.4 18.1L5.8 17.3L7.0 16.5L7.8 15.5"
	"L8.2 14.3L8.4 12.9L8.4 11.2L8.5 9.5L9.0 8.0L9.9 6.8L11.2 6.2L12.8 5.9L14.5 6.1L16.1 6.3L17.6 6.5L18.8 6.3"
	"L19.9 5.6L20.9 4.6L22.0 3.3L23.2 2.2L24.6 1.3Z";

//! "2,5" in Portuguese, "2.5" in English: the decimal mark of the UI language
std::string decimal(double v, int places)
{
	std::string s = strprintf("%.*f", places, v);
	const std::string mark = _(".");
	if (mark != ".") for (char& c : s) if (c == '.') c = mark[0];
	return s;
}

int frame_of(const Time& t, double fps) { return int(std::round(double(t)*fps)); }

etl::loose_handle<CanvasView> view() { return App::get_selected_canvas_view(); }

//! "~/Vídeos/x.mp4": the home folder is shortened
std::string shown_path(const std::string& path)
{
	const std::string home = Glib::get_home_dir();
	if (!home.empty() && path.compare(0, home.size(), home) == 0) return "~" + path.substr(home.size());
	return path;
}

Gtk::Button* segment(const Glib::ustring& text)
{
	auto b = Gtk::manage(new Gtk::Button(text));
	b->set_relief(Gtk::RELIEF_NONE);
	b->set_focus_on_click(false);
	add_class(*b, "lb-segmento");
	add_class(*b, "lb-exportar-seg");
	// The panel narrows on small windows: a long name shortens, it never widens the window
	if (auto label = dynamic_cast<Gtk::Label*>(b->get_child())) label->set_ellipsize(Pango::ELLIPSIZE_END);
	return b;
}

} // namespace

const std::vector<ExportPanel::Format>&
ExportPanel::formats(int kind)
{
	static const std::vector<Format> kVideo = {
		{ "MP4", "mp4_h264", ".mp4", false, true }, { "MOV", "mov_prores", ".mov", true, true }, { "WebM", "webm_alpha", ".webm", true, true } };
	static const std::vector<Format> kGif = { { "GIF", "gif", ".gif", true, false } };
	static const std::vector<Format> kSequence = {
		{ "PNG", "png_seq", ".png", true, false }, { "EXR", "exr_seq", ".exr", true, false }, { "TGA", "tga_seq", ".tga", true, false },
		{ "TIFF", "tiff_seq", ".tif", true, false }, { "PSD", "psd_seq", ".psd", true, false } };
	static const std::vector<Format> kSheet = { { "PNG", "spritesheet", ".png", true, false } };
	switch (kind) {
	case 1: return kGif;
	case 2: return kSequence;
	case 3: return kSheet;
	default: return kVideo;
	}
}

std::string
ExportPanel::file_stem(const std::string& scene_file)
{
	std::string base = Glib::path_get_basename(scene_file);
	for (const char* ext : { ".sifz", ".sif", ".sfg" })
		if (base.size() > std::string(ext).size() && base.compare(base.size() - std::string(ext).size(), std::string::npos, ext) == 0) {
			base.erase(base.size() - std::string(ext).size());
			break;
		}
	// Lower case with dashes for spaces; letters beyond ASCII stay as they are
	std::string out;
	for (char c : base) {
		if (c == ' ' || c == '_') { if (!out.empty() && out.back() != '-') out += '-'; }
		else if (c >= 'A' && c <= 'Z') out += char(c - 'A' + 'a');
		else if (c != '/' && c != '\\' && c != ':') out += c;
	}
	while (!out.empty() && out.back() == '-') out.pop_back();
	return out.empty() ? std::string("cena") : out;
}

ExportPanel::ExportPanel():
	Gtk::Box(Gtk::ORIENTATION_VERTICAL, 22)
{
	add_class(*this, "lb-exportar");
	set_size_request(600, -1); // 480 on windows narrower than 1700, see set_window_width()
	set_hexpand(false);
	folder_ = synfigapp::Main::settings().get_value("lullaby.export.folder", "");
	build();
}

ExportPanel::~ExportPanel()
{
	progress_connection_.disconnect();
	if (renderer_) renderer_->stop();
}

void
ExportPanel::build()
{
	// Title and close
	auto head = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 0));
	auto title = Gtk::manage(new Gtk::Label(_("Export")));
	add_class(*title, "lb-exportar-titulo");
	title->set_halign(Gtk::ALIGN_START);
	head->pack_start(*title, true, true, 0);
	auto close = Gtk::manage(new Gtk::Button());
	close->set_relief(Gtk::RELIEF_NONE);
	close->set_focus_on_click(false);
	close->set_valign(Gtk::ALIGN_CENTER);
	add_class(*close, "lb-exportar-fechar");
	close->set_tooltip_text(_("Close"));
	close->add(*lullaby_icons::make_icon("close", 18));
	close->signal_clicked().connect([this]() { signal_close_(); });
	head->pack_end(*close, false, false, 0);
	pack_start(*head, false, false, 0);

	// Kind: four cards, then its formats
	auto kinds = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 10));
	auto grid = Gtk::manage(new Gtk::Grid());
	grid->set_row_spacing(8);
	grid->set_column_spacing(8);
	grid->set_column_homogeneous(true);
	for (int i = 0; i < 4; ++i) {
		auto b = Gtk::manage(new Gtk::Button());
		b->set_relief(Gtk::RELIEF_NONE);
		b->set_focus_on_click(false);
		add_class(*b, "lb-exportar-tipo");
		b->set_size_request(-1, 92);
		auto row = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 14));
		row->pack_start(*lullaby_icons::make_icon(kKinds[i].icon, 30), false, false, 0);
		auto names = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 0));
		names->set_valign(Gtk::ALIGN_CENTER);
		auto name = Gtk::manage(new Gtk::Label(_(kKinds[i].name)));
		add_class(*name, "lb-exportar-tipo-nome");
		name->set_halign(Gtk::ALIGN_START);
		name->set_ellipsize(Pango::ELLIPSIZE_END);
		auto note = Gtk::manage(new Gtk::Label(_(kKinds[i].note)));
		add_class(*note, "lb-exportar-tipo-nota");
		note->set_halign(Gtk::ALIGN_START);
		note->set_xalign(0);
		note->set_line_wrap(true);
		note->set_max_width_chars(26);
		names->pack_start(*name, false, false, 0);
		names->pack_start(*note, false, false, 0);
		row->pack_start(*names, true, true, 0);
		b->add(*row);
		b->signal_clicked().connect([this, i]() { pick_kind(i); });
		grid->attach(*b, i % 2, i / 2, 1, 1);
		kind_buttons_.push_back(b);
	}
	kinds->pack_start(*grid, false, false, 0);
	format_row_ = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 3));
	format_row_->set_homogeneous(true);
	kinds->pack_start(*format_row_, false, false, 0);
	pack_start(*kinds, false, false, 0);

	auto section = [this](const char* name, Gtk::Label** info) {
		auto box = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 10));
		auto head = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 0));
		auto l = Gtk::manage(new Gtk::Label(_(name)));
		add_class(*l, "lb-exportar-secao");
		l->set_halign(Gtk::ALIGN_START);
		head->pack_start(*l, true, true, 0);
		if (info) {
			*info = Gtk::manage(new Gtk::Label());
			add_class(**info, "lb-exportar-info");
			head->pack_end(**info, false, false, 0);
		}
		box->pack_start(*head, false, false, 0);
		pack_start(*box, false, false, 0);
		return box;
	};
	auto segments = [](Gtk::Box* into, std::vector<Gtk::Button*>& list, const std::vector<Glib::ustring>& names) {
		auto row = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 3));
		row->set_homogeneous(true);
		for (const Glib::ustring& n : names) {
			Gtk::Button* b = segment(n);
			row->pack_start(*b, true, true, 0);
			list.push_back(b);
		}
		into->pack_start(*row, false, false, 0);
	};

	// Size
	Gtk::Box* size = section(N_("Size"), nullptr);
	segments(size, size_buttons_, { "1920 \xC3\x97 1080", "1280 \xC3\x97 720", "3840 \xC3\x97 2160", _("Other") });
	for (int i = 0; i < 3; ++i)
		size_buttons_[i]->signal_clicked().connect([this, i]() { size_ = i; update_texts(); });
	size_buttons_[3]->signal_clicked().connect([this]() {
		// Width and height of one's own
		Gtk::Button* other = size_buttons_[3];
		// gtkmm's Popover(Widget&) keeps no reference of its own: related after construction
		auto pop = Gtk::manage(new Gtk::Popover());
		pop->set_relative_to(*other);
		auto row = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 8));
		row->set_border_width(12);
		auto w = Gtk::manage(new Gtk::Entry()), h = Gtk::manage(new Gtk::Entry());
		for (Gtk::Entry* e : { w, h }) { e->set_width_chars(6); add_class(*e, "lb-mesa-campo"); }
		w->set_text(std::to_string(custom_w_));
		h->set_text(std::to_string(custom_h_));
		row->pack_start(*w, false, false, 0);
		row->pack_start(*Gtk::manage(new Gtk::Label("\xC3\x97")), false, false, 0);
		row->pack_start(*h, false, false, 0);
		auto apply = [this, w, h]() {
			auto number = [](const Glib::ustring& t) { int v = 0; for (char c : t.raw()) if (c >= '0' && c <= '9') v = v*10 + (c - '0'); return v; };
			const int nw = number(w->get_text()), nh = number(h->get_text());
			if (nw >= 16 && nh >= 16 && nw <= 16384 && nh <= 16384) { custom_w_ = nw; custom_h_ = nh; }
			size_ = 3;
			update_texts();
		};
		w->signal_activate().connect(apply);
		h->signal_activate().connect(apply);
		pop->signal_closed().connect([pop, apply]() { apply(); Glib::signal_idle().connect_once([pop]() { delete pop; }); });
		pop->add(*row);
		pop->show_all_children();
		pop->popup();
	});

	// Range
	Gtk::Box* range = section(N_("Range"), &range_info_);
	segments(range, range_buttons_, { _("Whole scene"), _("Loop"), _("Frame") });
	for (int i = 0; i < 3; ++i)
		range_buttons_[i]->signal_clicked().connect([this, i]() { range_ = i; update_texts(); });

	// Destination
	Gtk::Box* dest = section(N_("Destination"), nullptr);
	auto dest_row = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 3));
	auto file_box = Gtk::manage(new Gtk::Box());
	add_class(*file_box, "lb-exportar-arquivo");
	file_label_ = Gtk::manage(new Gtk::Label());
	file_label_->set_halign(Gtk::ALIGN_START);
	file_label_->set_ellipsize(Pango::ELLIPSIZE_START);
	file_box->pack_start(*file_label_, true, true, 0);
	dest_row->pack_start(*file_box, true, true, 0);
	auto choose = Gtk::manage(new Gtk::Button(_("Choose Folder")));
	choose->set_relief(Gtk::RELIEF_NONE);
	choose->set_focus_on_click(false);
	add_class(*choose, "lb-segmento");
	add_class(*choose, "lb-exportar-seg");
	add_class(*choose, "ultimo");
	choose->signal_clicked().connect(sigc::mem_fun(*this, &ExportPanel::choose_folder));
	dest_row->pack_start(*choose, false, false, 0);
	dest->pack_start(*dest_row, false, false, 0);

	// Sound and transparency
	auto switches = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 14));
	auto toggle = [switches](const char* name, Gtk::Label*& info, Gtk::Switch*& sw) {
		auto row = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 12));
		auto text = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 0));
		auto l = Gtk::manage(new Gtk::Label(_(name)));
		add_class(*l, "lb-exportar-chave");
		l->set_halign(Gtk::ALIGN_START);
		info = Gtk::manage(new Gtk::Label());
		add_class(*info, "lb-exportar-chave-nota");
		info->set_halign(Gtk::ALIGN_START);
		info->set_ellipsize(Pango::ELLIPSIZE_END);
		text->pack_start(*l, false, false, 0);
		text->pack_start(*info, false, false, 0);
		row->pack_start(*text, true, true, 0);
		sw = Gtk::manage(new Gtk::Switch());
		add_class(*sw, "lb-interruptor");
		add_class(*sw, "lb-exportar-interruptor");
		sw->set_valign(Gtk::ALIGN_CENTER);
		row->pack_end(*sw, false, false, 0);
		switches->pack_start(*row, false, false, 0);
	};
	toggle(N_("Include sound"), sound_info_, sound_switch_);
	toggle(N_("Transparent background"), alpha_info_, alpha_switch_);
	sound_switch_->set_active(true);
	sound_switch_->property_active().signal_changed().connect([this]() { if (!syncing_) update_texts(); });
	alpha_switch_->property_active().signal_changed().connect([this]() {
		if (syncing_) return;
		// MP4 keeps no transparency: the switch stays off
		if (alpha_switch_->get_active() && !formats(kind_)[format_].alpha) {
			syncing_ = true; alpha_switch_->set_active(false); syncing_ = false;
		}
		update_texts();
	});
	pack_start(*switches, false, false, 0);

	// Bottom: the Export button, the progress card or the ready card
	bottom_ = Gtk::manage(new Gtk::Stack());
	bottom_->set_size_request(-1, 168);
	bottom_->set_valign(Gtk::ALIGN_END);
	bottom_->set_vhomogeneous(false);
	bottom_->set_transition_type(Gtk::STACK_TRANSITION_TYPE_CROSSFADE);

	start_button_ = Gtk::manage(new Gtk::Button());
	start_button_->set_relief(Gtk::RELIEF_NONE);
	start_button_->set_focus_on_click(false);
	start_button_->set_valign(Gtk::ALIGN_END);
	add_class(*start_button_, "lb-exportar-comecar");
	start_button_->signal_clicked().connect(sigc::mem_fun(*this, &ExportPanel::start));
	bottom_->add(*start_button_, "livre");

	auto running = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 12));
	running->set_valign(Gtk::ALIGN_END);
	add_class(*running, "lb-exportar-rodando");
	{
		auto top = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 10));
		top->set_margin_start(12);
		top->set_margin_end(8);
		count_ = Gtk::manage(new Gtk::Label("0"));
		add_class(*count_, "lb-exportar-conta");
		count_of_ = Gtk::manage(new Gtk::Label());
		add_class(*count_of_, "lb-exportar-conta-de");
		count_->set_valign(Gtk::ALIGN_BASELINE);
		count_of_->set_valign(Gtk::ALIGN_BASELINE);
		top->pack_start(*count_, false, false, 0);
		top->pack_start(*count_of_, false, false, 0);
		auto cancel = Gtk::manage(new Gtk::Button(_("Cancel")));
		cancel->set_relief(Gtk::RELIEF_NONE);
		cancel->set_focus_on_click(false);
		cancel->set_valign(Gtk::ALIGN_CENTER);
		add_class(*cancel, "lb-exportar-cancelar");
		cancel->signal_clicked().connect(sigc::mem_fun(*this, &ExportPanel::cancel));
		top->pack_end(*cancel, false, false, 0);
		running->pack_start(*top, false, false, 0);
		// The wave grows with the frames done; the rest is a faint line
		wave_ = Gtk::manage(new Gtk::DrawingArea());
		wave_->set_size_request(-1, 28);
		wave_->signal_draw().connect([this](const Cairo::RefPtr<Cairo::Context>& cr) {
			const double width = wave_->get_allocated_width();
			const double W = std::min(544.0, width) - 8.0;
			cr->translate((width - W - 8.0)/2, 0);
			const double w = W*std::max(0.0, std::min(1.0, progress_));
			cr->set_line_width(8);
			cr->set_line_cap(Cairo::LINE_CAP_ROUND);
			cr->set_line_join(Cairo::LINE_JOIN_ROUND);
			cr->move_to(std::min(W, w + 18), 14);
			cr->line_to(W + 4, 14);
			cr->set_source_rgba(1.0, 0xE1/255.0, 0xF0/255.0, 0.35);
			cr->stroke();
			cr->move_to(4, 14);
			for (double x = 0; x < w; x += 4) cr->line_to(4 + x, 14 - 6*std::sin(x/9));
			Gdk::Cairo::set_source_rgba(cr, lullaby_icons::theme_color(*wave_, "lb_rosa", "#E596C4"));
			cr->stroke();
			return true;
		});
		running->pack_start(*wave_, false, false, 0);
		auto note = Gtk::manage(new Gtk::Label(_("You can keep animating while it exports.")));
		add_class(*note, "lb-exportar-rodando-nota");
		running->pack_start(*note, false, false, 0);
	}
	bottom_->add(*running, "rodando");

	auto ready = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 16));
	ready->set_valign(Gtk::ALIGN_END);
	add_class(*ready, "lb-exportar-pronto");
	{
		auto top = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 14));
		auto badge = Gtk::manage(new Gtk::DrawingArea());
		badge->set_size_request(52, 52);
		badge->signal_draw().connect([badge](const Cairo::RefPtr<Cairo::Context>& cr) {
			lullaby_icons::append_svg_path(cr, kReadyBadge);
			Gdk::Cairo::set_source_rgba(cr, lullaby_icons::theme_color(*badge, "lb_sobre_azul_tom", "#E3F3F6"));
			cr->fill();
			lullaby_icons::append_svg_path(cr, "M16 27l7 7 13-15");
			Gdk::Cairo::set_source_rgba(cr, lullaby_icons::theme_color(*badge, "lb_azul_tom", "#2F5E6B"));
			cr->set_line_width(5);
			cr->set_line_cap(Cairo::LINE_CAP_ROUND);
			cr->set_line_join(Cairo::LINE_JOIN_ROUND);
			cr->stroke();
			return true;
		});
		top->pack_start(*badge, false, false, 0);
		auto names = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_VERTICAL, 0));
		names->set_valign(Gtk::ALIGN_CENTER);
		auto l = Gtk::manage(new Gtk::Label(_("File ready")));
		add_class(*l, "lb-exportar-pronto-titulo");
		l->set_halign(Gtk::ALIGN_START);
		done_file_ = Gtk::manage(new Gtk::Label());
		done_file_->set_halign(Gtk::ALIGN_START);
		done_file_->set_ellipsize(Pango::ELLIPSIZE_MIDDLE);
		names->pack_start(*l, false, false, 0);
		names->pack_start(*done_file_, false, false, 0);
		top->pack_start(*names, true, true, 0);
		ready->pack_start(*top, false, false, 0);
		auto buttons = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 6));
		buttons->set_homogeneous(true);
		auto open = Gtk::manage(new Gtk::Button(_("Open Folder")));
		auto again = Gtk::manage(new Gtk::Button(_("Export Another")));
		for (Gtk::Button* b : { open, again }) { b->set_relief(Gtk::RELIEF_NONE); b->set_focus_on_click(false); buttons->pack_start(*b, true, true, 0); }
		add_class(*open, "lb-exportar-abrir");
		add_class(*again, "lb-exportar-outro");
		open->signal_clicked().connect([this]() {
			if (!last_file_.empty()) OS::launch_file_async(filesystem::Path(Glib::path_get_dirname(last_file_)));
		});
		again->signal_clicked().connect([this]() { bottom_->set_visible_child("livre"); });
		ready->pack_start(*buttons, false, false, 0);
	}
	bottom_->add(*ready, "pronto");
	pack_end(*bottom_, false, false, 0);

	show_all_children();
	pick_kind(0);
}

void
ExportPanel::set_segment_states(const std::vector<Gtk::Button*>& row, int active)
{
	for (size_t i = 0; i < row.size(); ++i) {
		auto ctx = row[i]->get_style_context();
		const bool on = int(i) == active;
		if (on) ctx->add_class("ativo"); else ctx->remove_class("ativo");
		// The ends are rounded unless the one beside is the chosen one
		if (i == 0 && row.size() > 1) ctx->add_class("primeiro"); else ctx->remove_class("primeiro");
		if (i + 1 == row.size() && row.size() > 1) ctx->add_class("ultimo"); else ctx->remove_class("ultimo");
		if (row.size() == 1) ctx->add_class("ativo");
	}
}

void
ExportPanel::pick_kind(int kind)
{
	if (renderer_) return;
	kind_ = kind;
	format_ = 0;
	for (int i = 0; i < 4; ++i) {
		auto ctx = kind_buttons_[i]->get_style_context();
		if (i == kind) ctx->add_class("ativo"); else ctx->remove_class("ativo");
	}
	rebuild_formats();
	if (bottom_->get_visible_child_name() == "pronto") bottom_->set_visible_child("livre");
	update_texts();
}

void
ExportPanel::rebuild_formats()
{
	for (Gtk::Button* b : format_buttons_) { format_row_->remove(*b); delete b; }
	format_buttons_.clear();
	const std::vector<Format>& list = formats(kind_);
	for (size_t i = 0; i < list.size(); ++i) {
		auto b = new Gtk::Button(list[i].name);
		b->set_relief(Gtk::RELIEF_NONE);
		b->set_focus_on_click(false);
		add_class(*b, "lb-segmento");
		add_class(*b, "lb-exportar-seg");
		add_class(*b, "lb-exportar-formato");
		const int index = int(i);
		b->signal_clicked().connect([this, index]() { pick_format(index); });
		format_row_->pack_start(*b, true, true, 0);
		b->show();
		format_buttons_.push_back(b);
	}
	set_segment_states(format_buttons_, format_);
}

void
ExportPanel::pick_format(int format)
{
	if (renderer_) return;
	format_ = format;
	set_segment_states(format_buttons_, format_);
	if (!formats(kind_)[format_].alpha && alpha_switch_->get_active()) {
		syncing_ = true; alpha_switch_->set_active(false); syncing_ = false;
	}
	if (bottom_->get_visible_child_name() == "pronto") bottom_->set_visible_child("livre");
	update_texts();
}

void
ExportPanel::refresh()
{
	etl::loose_handle<CanvasView> cv = view();
	if (cv) {
		const RendDesc& rd = cv->get_canvas()->rend_desc();
		custom_w_ = rd.get_w();
		custom_h_ = rd.get_h();
		// The scene's own size is chosen, a preset when it is one
		size_ = 3;
		for (int i = 0; i < 3; ++i) if (kSizes[i].w == custom_w_ && kSizes[i].h == custom_h_) size_ = i;
		const etl::handle<TimeModel> tm = cv->time_model();
		range_ = tm && tm->get_play_bounds_enabled() ? 1 : 0;
	}
	update_texts();
}

std::string
ExportPanel::output_file() const
{
	etl::loose_handle<CanvasView> cv = view();
	std::string folder = folder_;
	if (folder.empty() || !Glib::file_test(folder, Glib::FILE_TEST_IS_DIR)) {
		folder = Glib::get_user_special_dir(kind_ == 0 || kind_ == 1 ? G_USER_DIRECTORY_VIDEOS : G_USER_DIRECTORY_PICTURES);
		if (folder.empty() || !Glib::file_test(folder, Glib::FILE_TEST_IS_DIR)) folder = Glib::get_home_dir();
	}
	const std::string stem = file_stem(cv ? cv->get_canvas()->get_file_name() : std::string());
	return Glib::build_filename(folder, stem + formats(kind_)[format_].ext);
}

void
ExportPanel::update_texts()
{
	set_segment_states(size_buttons_, size_);
	set_segment_states(range_buttons_, range_);
	size_buttons_[3]->set_label(size_ == 3 && custom_w_ > 0
		? strprintf("%d \xC3\x97 %d", custom_w_, custom_h_) : std::string(_("Other")));

	etl::loose_handle<CanvasView> cv = view();
	const Format& f = formats(kind_)[format_];
	int frames = 1;
	double fps = 24;
	if (cv) {
		const RendDesc& rd = cv->get_canvas()->rend_desc();
		fps = std::max(1.0, double(rd.get_frame_rate()));
		const etl::handle<TimeModel> tm = cv->time_model();
		int lo = frame_of(rd.get_time_start(), fps), hi = frame_of(rd.get_time_end(), fps);
		if (tm) {
			const int a = frame_of(tm->get_play_bounds_lower(), fps), b = frame_of(tm->get_play_bounds_upper(), fps);
			range_buttons_[1]->set_label(tm->get_play_bounds_enabled()
				? strprintf(_("Loop, %d to %d"), a, b) : std::string(_("Loop")));
			if (range_ == 1 && tm->get_play_bounds_enabled()) { lo = a; hi = b; }
		}
		const int now = frame_of(cv->get_time(), fps);
		range_buttons_[2]->set_label(strprintf(_("Frame %d"), now));
		frames = range_ == 2 ? 1 : std::max(1, hi - lo + 1);
	}
	frames_total_ = frames;
	range_info_->set_text(strprintf(frames == 1 ? _("%d frame, %s s at %s fps") : _("%d frames, %s s at %s fps"), frames,
		decimal(frames/fps, frames/fps < 1.0 ? 2 : 1).c_str(), decimal(fps, std::fabs(fps - std::round(fps)) < 1e-3 ? 0 : 2).c_str()));

	std::string shown = shown_path(output_file());
	if (kind_ == 2) {
		// A sequence numbers each frame
		const std::string ext = f.ext;
		shown = shown.substr(0, shown.size() - ext.size()) + "_####" + ext;
	}
	file_label_->set_text(shown);

	// Sound: the sound layers that will be heard
	std::vector<std::string> names;
	if (cv) {
		std::function<void(const Canvas::Handle&, int)> walk = [&](const Canvas::Handle& c, int depth) {
			if (!c || depth > 12) return;
			for (Canvas::const_iterator it = c->begin(); it != c->end(); ++it) {
				if ((*it)->get_name() == "sound" && (*it)->active()) {
					std::string n = (*it)->get_description();
					if (n.empty()) n = Glib::path_get_basename((*it)->get_param("filename").get(String()));
					if (std::find(names.begin(), names.end(), n) == names.end()) names.push_back(n);
				}
				if ((*it)->get_name() == "group" || (*it)->get_name() == "switch" || (*it)->get_name() == "filter_group") {
					const ValueBase v = (*it)->get_param("canvas");
					if (v.get_type() == type_canvas) {
						Canvas::LooseHandle sub = v.get(Canvas::LooseHandle());
						if (sub && sub->is_inline()) walk(Canvas::Handle(sub), depth + 1);
					}
				}
			}
		};
		walk(cv->get_canvas(), 0);
	}
	// With no sound to include, the switch cannot be used
	sound_switch_->set_sensitive(f.sound && !names.empty());
	if (!f.sound) sound_info_->set_text(_("Only videos keep sound."));
	else if (names.empty()) sound_info_->set_text(_("This scene has no sound."));
	else {
		std::string list;
		for (size_t i = 0; i < names.size(); ++i) {
			if (i > 0) list += i + 1 == names.size() ? std::string(" ") + _("and") + " " : std::string(", ");
			list += names[i];
		}
		sound_info_->set_text(list);
	}
	alpha_info_->set_text(f.alpha ? _("Exports the characters without the scene's background.")
		: _("MP4 does not keep transparency. Use MOV or WebM."));

	static const char* kStart[] = { N_("Export video %s"), N_("Export GIF"), N_("Export sequence %s"), N_("Export sprite sheet") };
	start_button_->set_label(strprintf(_(kStart[kind_]), f.name));
	count_of_->set_text(strprintf(frames_total_ == 1 ? _("of %d frame") : _("of %d frames"), frames_total_));
}

void
ExportPanel::choose_folder()
{
	chooser_ = Gtk::FileChooserNative::create(_("Choose Folder"), Gtk::FILE_CHOOSER_ACTION_SELECT_FOLDER, _("Choose"), _("Cancel"));
	chooser_->set_modal(true);
	if (Gtk::Window* top = dynamic_cast<Gtk::Window*>(get_toplevel())) chooser_->set_transient_for(*top);
	chooser_->set_current_folder(Glib::path_get_dirname(output_file()));
	chooser_->signal_response().connect([this](int response) {
		if (response != Gtk::RESPONSE_ACCEPT) return;
		folder_ = chooser_->get_filename();
		synfigapp::Main::settings().set_value("lullaby.export.folder", folder_);
		update_texts();
	});
	chooser_->show();
}

void
ExportPanel::start()
{
	etl::loose_handle<CanvasView> cv = view();
	if (!cv || renderer_) return;
	update_texts();
	const Format& f = formats(kind_)[format_];
	const synfigapp::ExportPreset* preset = synfigapp::find_export_preset(f.preset);
	if (!preset) return;
	const std::string file = output_file();
	Canvas::Handle canvas = cv->get_canvas();
	const bool alpha = alpha_switch_->get_active() && f.alpha;

	TargetParam params(preset->video_codec, preset->bitrate_kbps);
	if (std::string(f.name) == "MOV" && alpha) params.video_codec = "prores_4444";
	params.sequence_separator = "_";
	params.with_sound = sound_switch_->get_active() && f.sound;

	RendDesc rd = canvas->rend_desc();
	const double fps = std::max(1.0, double(rd.get_frame_rate()));
	const int w = size_ < 3 ? kSizes[size_].w : custom_w_, h = size_ < 3 ? kSizes[size_].h : custom_h_;
	rd.set_flags(RendDesc::PX_ASPECT | RendDesc::IM_SPAN);
	if (w > 0 && h > 0) { rd.set_w(w); rd.set_h(h); }
	const etl::handle<TimeModel> tm = cv->time_model();
	if (range_ == 2) rd.set_time(cv->get_time());
	else if (range_ == 1 && tm && tm->get_play_bounds_enabled()) {
		rd.set_time_start(tm->get_play_bounds_lower());
		rd.set_time_end(tm->get_play_bounds_upper());
	}
	rd.set_render_excluded_contexts(false);
	if (kind_ == 3) {
		const int n = std::max(1, frame_of(rd.get_time_end(), fps) - frame_of(rd.get_time_start(), fps) + 1);
		params.columns = std::max(1, int(std::ceil(std::sqrt(double(n)))));
		params.rows = (n + params.columns - 1)/params.columns;
		params.append = false;
		params.dir = TargetParam::HR;
		// The sheet holds up to 10 million pixels (the PNG sheet target keeps it all in memory)
		const double pixels = double(params.columns)*params.rows*rd.get_w()*rd.get_h();
		if (pixels > 10000000.0) {
			App::dialog_message_1b("WARNING", _("The sprite sheet would be too large"),
				strprintf(_("%d frames at %d \xC3\x97 %d make %s million pixels; a sprite sheet holds up to 10 million. "
				            "Choose a smaller size, or the loop or one frame."),
					n, rd.get_w(), rd.get_h(), decimal(pixels/1e6, 1).c_str()),
				_("Close"));
			return;
		}
	}

	Target::Handle target = Target::create(preset->target, filesystem::Path(file), params);
	if (!target) { App::dialog_message_1b("ERROR", _("Could not export"), strprintf(_("Unable to create target for %s"), file.c_str()), _("Close")); return; }
	target->set_canvas(canvas);
	target->set_rend_desc(&rd);
	target->set_quality(3);
	if (!target->init(cv->canvas_interface()->get_ui_interface().get())) {
		App::dialog_message_1b("ERROR", _("Could not export"), _("Target initialization failure"), _("Close"));
		return;
	}
	// Off: the scene's background colour fills the transparent parts
	target->set_alpha_mode(alpha ? TARGET_ALPHA_MODE_KEEP : TARGET_ALPHA_MODE_FILL);

	last_file_ = file;
	cancelled_ = false;
	progress_ = 0;
	count_->set_text("0");
	App::dock_info_->set_n_passes_requested(1);
	App::dock_info_->set_n_passes_pending(0);
	progress_connection_.disconnect();
	progress_connection_ = App::dock_info_->signal_render_progress().connect([this](float r) {
		progress_ = r;
		count_->set_text(std::to_string(std::min(frames_total_, int(std::round(r*frames_total_)))));
		wave_->queue_draw();
	});
	renderer_ = new AsyncRenderer(target, nullptr);
	renderer_->signal_finished().connect(sigc::mem_fun(*this, &ExportPanel::finished));
	bottom_->set_visible_child("rodando");
	renderer_->start();
}

void
ExportPanel::cancel()
{
	if (renderer_) { cancelled_ = true; renderer_->stop(AsyncRenderer::INTERACTION_BY_USER); }
}

void
ExportPanel::finished(const std::string& error)
{
	progress_connection_.disconnect();
	const bool stopped = cancelled_;
	cancelled_ = false;
	// The renderer goes once its own signal handler has returned
	etl::handle<AsyncRenderer> done = renderer_;
	renderer_.reset();
	Glib::signal_idle().connect_once([done]() {});
	if (!error.empty()) {
		bottom_->set_visible_child("livre");
		App::dialog_message_1b("ERROR", _("Could not export"), error, _("Close"));
		return;
	}
	if (stopped) { bottom_->set_visible_child("livre"); return; }
	progress_ = 1;
	std::string name = Glib::path_get_basename(last_file_);
	if (kind_ == 2) name = name.substr(0, name.size() - std::string(formats(kind_)[format_].ext).size()) + "_####" + formats(kind_)[format_].ext;
	done_file_->set_text(name);
	bottom_->set_visible_child("pronto");
}

void
ExportPanel::set_window_width(int width)
{
	// 600 px beside the 1296 px stage of the design; on a 1440 px window the stage keeps 940
	const bool narrow = width < 1700;
	set_size_request(narrow ? 480 : 600, -1);
	if (narrow) add_class(*this, "estreito");
	else get_style_context()->remove_class("estreito");
}
