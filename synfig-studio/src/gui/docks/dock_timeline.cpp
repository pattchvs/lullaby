/* === L U L L A B Y ======================================================= */
/*!	\file docks/dock_timeline.cpp
**	\brief Timeline panel: layers, exposures and keyframes
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**
**	This file is part of Lullaby (a fork of Synfig).
**
**	Lullaby is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 2 of the License, or
**	(at your option) any later version.
**
**	Lullaby is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with Lullaby.  If not, see <https://www.gnu.org/licenses/>.
**	\endlegal
*/
/* ========================================================================= */

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "dock_timeline.h"
#include "pastespecial_popover.h"
#include <synfigapp/pastespecial.h>

#include <algorithm>
#include <climits>
#include <functional>
#include <cmath>
#include <map>
#include <memory>
#include <set>
#include <vector>

#include <glibmm/convert.h>
#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/checkbutton.h>
#include <gtkmm/colorchooserdialog.h>
#include <gtkmm/dialog.h>
#include <gtkmm/drawingarea.h>
#include <gtkmm/gesturezoom.h>
#include <gtkmm/grid.h>
#include <gtkmm/label.h>
#include <gtkmm/menu.h>
#include <gtkmm/menubutton.h>
#include <gtkmm/checkmenuitem.h>
#include <gtkmm/menuitem.h>
#include <gtkmm/popover.h>
#include <gtkmm/scale.h>
#include <gtkmm/scrollbar.h>
#include <gtkmm/scrolledwindow.h>
#include <gtkmm/separatormenuitem.h>
#include <gtkmm/spinbutton.h>
#include <gtkmm/togglebutton.h>

#include <gui/app.h>
#include <gui/canvasview.h>
#include <gui/dialogs/dialog_frames.h>
#include <gui/layerthumbnail.h>
#include <gui/localization.h>
#include <gui/docks/dock_mouths.h>
#include <gui/docks/dock_soundprops.h>
#include <gui/lullaby_icons.h>
#include <gui/lullaby_render.h>
#include <gui/mainwindow.h>
#include <gui/macos_pinch.h>
#include <gui/smoothscroll.h>
#include <gui/timemodel.h>

#ifndef WITHOUT_MLT
#include <Mlt.h>
#endif

#include <synfig/canvasfilenaming.h>
#include <synfig/layers/layer_pastecanvas.h>
#include <synfigapp/layerkeys.h>
#include <synfig/layers/layer_switch.h>

#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/transformation.h>
#include <synfigapp/action.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/rigparts.h>
#include <synfigapp/main.h>
#include <synfigapp/nodeviewmodel.h>
#include <synfigapp/selectionmanager.h>
#include <synfigapp/settings.h>
#include <synfigapp/soundmanager.h>
#include <synfigapp/xsheetmodel.h>

#endif

using namespace synfig;
using namespace synfigapp;
using namespace studio;

namespace {

const int kIndent = 12;
const double kTrackOrigin = 16.0; // the first frame's centre, from the left of the tracks
const int kRowH = 30, kSelRowH = 48, kThumbRowH = 52; // Pérola: 36 and 60 on wide windows
const int kLayerThumb = 24, kSelLayerThumb = 40;
const int kThumbW = 64, kThumbH = 42;
const int kEdge = 5;              // pixels at each side of the end of an exposure
const double kMinEdgeZoom = 8.0;  // pixels of a frame; under it the ends are too close to grab
const size_t kMaxThumbs = 300;    // 4 bytes a pixel, so about 3 MB
const char* const kDefaultColor = "#5A6572";

const int kWaveRate = 100;            // peaks of a second of sound
const int kMaxWaveSeconds = 3600;     // so one sound takes at most 360 kB

//! The loudness of a sound file along the time, read little by little so the window does not stop.
class Waveform
{
	std::vector<unsigned char> peaks_;
	int loudest_ = 12; // quiet files are drawn taller, but not plain noise
#ifndef WITHOUT_MLT
	Mlt::Profile profile_;
	std::unique_ptr<Mlt::Producer> producer_;
	int frame_ = 0;
	int length_ = 0;

	bool open(const std::string& uri)
	{
		producer_.reset(new Mlt::Producer(profile_, uri.c_str()));
		length_ = producer_->is_valid() ? producer_->get_length() : 0;
		// INT_MAX is what MLT says of a file it cannot measure
		if (length_ <= 0 || length_ == INT_MAX)
			producer_.reset();
		return bool(producer_);
	}
#endif

public:
	explicit Waveform(const String& filename)
	{
		// Native cross-platform WAV/AIFF/MP3 peak loader via SoundManager first (fast, no MLT lag)
		std::vector<float> mono;
		const synfigapp::AudioFileInfo ainfo = synfigapp::SoundManager::inspect_audio_file(filename, &mono);
		if (ainfo.valid && !mono.empty() && ainfo.duration_sec > 0.0) {
			const double sr = double(mono.size()) / ainfo.duration_sec;
			const size_t n_buckets = std::min<size_t>(kMaxWaveSeconds * kWaveRate,
				static_cast<size_t>(std::ceil(ainfo.duration_sec * kWaveRate)) + 1);
			peaks_.assign(n_buckets, 0);
			for (size_t i = 0; i < mono.size(); ++i) {
				const size_t place = static_cast<size_t>((double(i) / sr) * kWaveRate);
				if (place < peaks_.size()) {
					const int v = std::min(255, static_cast<int>(std::fabs(mono[i]) * 255.0));
					if (v > peaks_[place]) peaks_[place] = static_cast<unsigned char>(v);
					if (v > loudest_) loudest_ = v;
				}
			}
			return;
		}
#ifndef WITHOUT_MLT
		const std::string name = Glib::filename_from_utf8(filename);
		if (open("avformat:" + name) || open("vorbis:" + name))
			length_ = std::min<int>(length_, kMaxWaveSeconds*profile_.fps());
#endif
	}

	//! Read for some milliseconds. Returns false when there is nothing left to read.
	bool read_more()
	{
#ifndef WITHOUT_MLT
		const gint64 limit = g_get_monotonic_time() + 8000;
		while (producer_ && g_get_monotonic_time() < limit) {
			std::unique_ptr<Mlt::Frame> frame(frame_ < length_ ? producer_->get_frame() : nullptr);
			if (!frame || !frame->is_valid()) {
				producer_.reset();
				break;
			}
			mlt_audio_format format = mlt_audio_s16;
			int frequency = 48000, channels = 2;
			int samples = int(std::round(frequency/profile_.fps()));
			const void* data = frame->get_audio(format, frequency, channels, samples);
			const double start = frame_/profile_.fps();
			++frame_;
			if (!data || format != mlt_audio_s16 || frequency <= 0 || channels <= 0)
				continue;
			const int16_t* sample = static_cast<const int16_t*>(data);
			for (int i = 0; i < samples; ++i) {
				int loudest = 0;
				for (int c = 0; c < channels; ++c)
					loudest = std::max(loudest, std::abs(int(*sample++)));
				const size_t place = size_t((start + double(i)/frequency)*kWaveRate);
				if (place >= peaks_.size())
					peaks_.resize(place + 1, 0);
				peaks_[place] = std::max<int>(peaks_[place], std::min(255, loudest >> 7));
				loudest_ = std::max<int>(loudest_, peaks_[place]);
			}
		}
		return bool(producer_);
#else
		return false;
#endif
	}

	//! Seconds read so far: the whole file once it is read
	double seconds() const { return peaks_.size()/double(kWaveRate); }

	//! The loudest point between two times in seconds; 1 is the loudest of the file
	double peak(double from, double to) const
	{
		const int first = std::max(0, int(std::floor(from*kWaveRate)));
		const int last = std::min(int(peaks_.size()) - 1, int(std::floor(to*kWaveRate)));
		int loudest = 0;
		for (int i = first; i <= last; ++i)
			loudest = std::max<int>(loudest, peaks_[i]);
		return loudest/double(loudest_);
	}
};

class TimelinePanel : public Gtk::Box
{
	//! What the panel leaves out
	enum Hidden {
		HIDE_GROUPS      = 1 << 0,
		HIDE_EFFECTS     = 1 << 1,
		HIDE_SOUND       = 1 << 2,
		HIDE_WAVEFORMS   = 1 << 3,
		HIDE_UNCONNECTED = 1 << 4
	};

	struct Row {
		Layer::Handle layer;
		int depth;
		bool is_group;
		bool is_open;
		int column; //!< in the model, or -1
		int kind = 0; //!< Sound screen: 1 the speech, 2 its mouths, 3 another sound
		std::vector<Layer::Handle> parts; //!< the sound layers of one track: a sound cut in pieces
	};

	struct Thumb {
		Cairo::RefPtr<Cairo::ImageSurface> image;
		bool dirty;
	};

	struct Edge {
		int row = -1;
		int start = 0;
		int end = 0;
		bool ripple = false;
	};

	etl::loose_handle<CanvasView> canvas_view_;
	XsheetModel model_;
	std::vector<Row> rows_;
	std::map<GUID, bool> open_;      //!< groups that were opened or closed here
	std::set<GUID> with_thumbs_;
	std::set<Layer::Handle> selected_cache_;  //!< selected layers, for the row heights
	std::map<GUID, Thumb> layer_thumbs_;      //!< small picture of each layer, beside its name
	std::map<Layer::Handle, String> colors_;
	std::map<std::pair<GUID, String>, Thumb> thumbs_;
	std::set<Layer::Handle> unconnected_; //!< used only by loose nodes
	std::map<String, std::unique_ptr<Waveform> > waves_; //!< by file name
	int hidden_ = synfigapp::Main::settings().get_value("timeline.hidden", 0);

	double zoom_ = synfigapp::Main::settings().get_value("timeline.zoom", 12.0); //!< pixels of a frame
	//! Width of the names; until the user drags it, the design's: 292 px, 384 px on wide windows
	int names_w_user_ = synfigapp::Main::settings().get_value("timeline.names_width", -1);
	int names_w_ = names_w_user_ > 0 ? names_w_user_ : 292;
	bool resizing_names_ = false, resize_cursor_ = false;
	Edge edge_;          //!< under the pointer, or being dragged
	int drag_end_ = -1;  //!< new last frame while an edge is dragged
	bool scrubbing_ = false;
	bool rescan_ = true;

	Gtk::Box toolbar_;
	Gtk::Button open_all_, close_all_, unused_;
	Gtk::ToggleButton all_thumbs_;
	Gtk::MenuButton show_;
	Gtk::Popover show_popover_;
	Gtk::Box show_box_;
	Gtk::DrawingArea area_;
	Glib::RefPtr<Gtk::GestureZoom> zoom_gesture_;
	double pinch_start_zoom_ = 12.0;
	Gtk::Grid grid_;
	Glib::RefPtr<Gtk::Adjustment> hadj_, vadj_;
	Gtk::Scrollbar hscroll_, vscroll_;
	Gtk::Menu menu_;
	Gtk::Menu header_menu_;
	Gtk::Popover opacity_popover_;
	Gtk::SpinButton opacity_spin_;
	Layer::Handle opacity_layer_;
	studio::PasteSpecialPopover paste_special_popover_;
	studio::CyclePopover cycle_popover_;

	sigc::connection conn_refresh_, conn_thumbs_, conn_waves_, conn_layer_thumbs_;
	std::vector<sigc::connection> connections_;
	bool sound_mode_ = false;

	CanvasInterface& ci() const { return *canvas_view_->canvas_interface(); }
	int frame_now() const { return model_.frame_of_time(ci().get_time()); }
	bool has_thumbs(const Row& row) const { return row.column >= 0 && with_thumbs_.count(row.layer->get_guid()); }
	bool wide() const { return area_.get_allocated_width() >= 1500; }
	int header_h() const { return wide() ? 28 : 24; }
	bool is_selected(const Row& row) const { return selected_cache_.count(row.layer) > 0; }
	int height_of(const Row& row) const
	{
		if (row.kind == 1) return wide() ? 104 : 78;
		if (row.kind == 2) return wide() ? 74 : 56;
		if (row.kind == 3) return wide() ? 44 : 34;
		if (has_thumbs(row)) return kThumbRowH;
		if (is_selected(row)) return wide() ? 60 : kSelRowH;
		return wide() ? 36 : kRowH;
	}
	double x_of(int frame) const { return names_w_ + kTrackOrigin - zoom_*0.5 + (frame - model_.first_frame())*zoom_ - hadj_->get_value(); }
	double cx_of(int frame) const { return x_of(frame) + zoom_*0.5; }
	int frame_at(double x) const
	{
		const int frame = model_.first_frame() + int(std::floor((x - names_w_ - kTrackOrigin + zoom_*0.5 + hadj_->get_value())/zoom_));
		return std::max(model_.first_frame(), std::min(model_.last_frame(), frame));
	}

	int row_at(double y, double* top = nullptr) const
	{
		double row_y = header_h() - vadj_->get_value();
		for (int i = 0; y >= header_h() && i < int(rows_.size()); ++i) {
			const int h = height_of(rows_[i]);
			if (y >= row_y && y < row_y + h) {
				if (top)
					*top = row_y;
				return i;
			}
			row_y += h;
		}
		return -1;
	}

	//! Selected rows are taller: keep their set and the scroll range up to date
	void sync_selected()
	{
		const std::vector<Layer::Handle> sel = selected_layers();
		std::set<Layer::Handle> now(sel.begin(), sel.end());
		if (now != selected_cache_) {
			selected_cache_.swap(now);
			update_scroll();
		}
		area_.queue_draw();
	}

	void queue_refresh(bool rescan)
	{
		rescan_ = rescan_ || rescan;
		if (!get_mapped() || conn_refresh_.connected())
			return;
		conn_refresh_ = Glib::signal_idle().connect([this]() { refresh(); return false; });
	}

	void refresh()
	{
		{
			const std::vector<Layer::Handle> sel = selected_layers();
			selected_cache_ = std::set<Layer::Handle>(sel.begin(), sel.end());
		}
		if (rescan_) {
			rescan_ = false;
			model_.refresh();
			colors_.clear();
			unconnected_.clear();
			NodeViewModel nodes(canvas_view_->canvas_interface());
			for (const Layer::Handle& graph : nodes.find_node_graph_layers()) {
				nodes.set_active_layer(graph);
				const std::map<Layer::Handle, String> colors = nodes.get_layer_colors();
				colors_.insert(colors.begin(), colors.end());
				const std::vector<Layer::Handle> loose = nodes.get_unconnected_layers();
				unconnected_.insert(loose.begin(), loose.end());
			}
			update_rows();
		}
		queue_thumbs();
		area_.queue_draw();
	}

	void update_rows()
	{
		std::map<Layer::Handle, int> columns;
		std::set<Layer::Handle> around; // groups with drawing layers inside start open
		for (int i = 0; i < model_.column_count(); ++i) {
			const Layer::Handle layer = model_.columns()[i].layer;
			if (!layer)
				continue; // notes of the Xsheet
			columns[layer] = i;
			for (Layer::Handle l(layer->get_parent_paste_canvas_layer()); l && around.insert(l).second;)
				l = Layer::Handle(l->get_parent_paste_canvas_layer());
		}
		rows_.clear();
		if (sound_mode_) add_sound_rows(); else
		add_rows(ci().get_canvas(), 0, columns, around);
		if (drag_end_ < 0)
			edge_ = Edge();
		update_scroll();
		update_waves();
	}

	void set_hidden(Hidden what, bool hide)
	{
		hidden_ = hide ? hidden_ | what : hidden_ & ~what;
		synfigapp::Main::settings().set_value("timeline.hidden", hidden_);
		update_rows();
		queue_thumbs();
	}

	bool is_hidden(const Layer::Handle& layer) const
	{
		return ((hidden_ & HIDE_SOUND) && layer->get_name() == "sound")
		    || ((hidden_ & HIDE_EFFECTS) && NodeViewModel::is_effect_layer(layer))
		    || ((hidden_ & HIDE_UNCONNECTED) && unconnected_.count(layer));
	}

	// Sound

	static String sound_file(const Layer::Handle& layer)
	{
		if (layer->get_name() != "sound" || !layer->get_canvas())
			return String();
		const String name = layer->get_param("filename").get(String());
		return name.empty() ? name : CanvasFileNaming::make_full_filename(layer->get_canvas()->get_file_name(), name);
	}

	//! Keep the sounds of the rows, and start to read the new ones.
	void update_waves()
	{
		std::map<String, std::unique_ptr<Waveform> > old;
		old.swap(waves_);
		if (hidden_ & HIDE_WAVEFORMS)
			return;
		for (const Row& row : rows_) {
			const String file = sound_file(row.layer);
			if (file.empty() || waves_.count(file))
				continue;
			const auto found = old.find(file);
			waves_[file] = found != old.end() ? std::move(found->second) : std::unique_ptr<Waveform>(new Waveform(file));
		}
		if (!waves_.empty() && !conn_waves_.connected())
			conn_waves_ = Glib::signal_timeout().connect([this]() { return read_waves(); }, 20, Glib::PRIORITY_LOW);
	}

	bool read_waves()
	{
		if (!get_mapped())
			return false; // starts again when the panel shows up
		if (canvas_view_->is_playing())
			return true;
		for (auto& wave : waves_)
			if (wave.second->read_more()) {
				area_.queue_draw();
				return true;
			}
		area_.queue_draw();
		return false;
	}

	void draw_wave(const Cairo::RefPtr<Cairo::Context>& cr, const Row& row, double y, int h, const Gdk::RGBA& /*color*/, double width)
	{
		const String sfile = sound_file(row.layer);
		const auto found = waves_.find(sfile);
		if (found == waves_.end())
			return;
		const double fps = std::max(1.0, double(ci().get_canvas()->rend_desc().get_frame_rate()));
		const double delay = row.layer->get_param("delay").get(Time());
		const double second = 1.0/(zoom_*fps); // of a pixel
		const double start = double(model_.time_of_frame(model_.first_frame())) + (hadj_->get_value() - names_w_)*second - delay;

		// Harmony-style sound track backdrop & mint-green waveform
		cr->set_source_rgba(0.16, 0.25, 0.20, 0.55);
		cr->rectangle(names_w_, y + 1.0, width - names_w_, h - 2.0);
		cr->fill();

		const synfigapp::SoundManager& sm = synfigapp::SoundManager::instance();
		if (sm.has_display_flag(synfigapp::SOUND_DISPLAY_WAVEFORM) && sm.show_waveforms_in_timeline()) {
			cr->set_source_rgba(0.31, 0.79, 0.47, 0.90); // Harmony mint-green waveform
			for (int x = names_w_; x < width; ++x) {
				const double peak = found->second->peak(start + x*second, start + (x + 1)*second);
				const double size = peak*(h - 4.0);
				if (size > 0.0)
					cr->rectangle(x, y + (h - size)*0.5, 1.0, size);
			}
			cr->fill();
		}

		// Overlay Lip-Sync mouth shapes (A..G, X) on sound track when present
		if (sm.has_display_flag(synfigapp::SOUND_DISPLAY_MOUTH_SHAPES) && zoom_ >= 10.0) {
			const synfigapp::SoundClip* match = nullptr;
			const std::vector<synfigapp::SoundClip>& clips = sm.clips();
			for (size_t i = 0; i < clips.size(); ++i) {
				if (clips[i].sound_layer == row.layer || clips[i].filepath == sfile) {
					match = &clips[i];
					break;
				}
			}
			if (match && !match->lipsync_map.empty()) {
				cr->set_source_rgba(0.98, 0.94, 0.70, 0.95);
				for (int f = frame_at(names_w_); f <= frame_at(width); ++f) {
					std::map<int, synfigapp::MouthShape>::const_iterator mit = match->lipsync_map.find(f);
					if (mit != match->lipsync_map.end()) {
						draw_text(cr, synfigapp::SoundManager::mouth_shape_name(mit->second), x_of(f) + 1.0, y, zoom_ - 1.0, h);
					}
				}
			}
		}
	}

	void add_rows(const Canvas::Handle& canvas, int depth, const std::map<Layer::Handle, int>& columns, const std::set<Layer::Handle>& around)
	{
		for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it) {
			const Layer::Handle layer = *it;
			if (is_hidden(layer))
				continue;
			const std::map<Layer::Handle, int>::const_iterator column = columns.find(layer);
			const Layer_PasteCanvas::Handle group = Layer_PasteCanvas::Handle::cast_dynamic(layer);
			Row row;
			row.layer = layer;
			row.depth = depth;
			row.column = column == columns.end() ? -1 : column->second;
			row.is_group = row.column < 0 && group && group->get_sub_canvas() && group->get_sub_canvas()->is_inline() && !group->get_sub_canvas()->empty();
			if (row.is_group && (hidden_ & HIDE_GROUPS)) {
				// Only what is inside
				add_rows(group->get_sub_canvas(), depth, columns, around);
				continue;
			}
			const std::map<GUID, bool>::const_iterator open = open_.find(layer->get_guid());
			row.is_open = row.is_group && (open == open_.end() ? around.count(layer) > 0 : open->second);
			rows_.push_back(row);
			if (row.is_open)
				add_rows(group->get_sub_canvas(), depth + 1, columns, around);
		}
	}

	//! Sound screen (11): the speech, its mouths, then the other sounds of the scene
	void add_sound_rows()
	{
		const Layer::Handle speech = Dock_SoundProps::scene_sound(canvas_view_);
		const Layer::Handle sw = Dock_Mouths::lip_sync_switch(canvas_view_);
		// The pieces of one sound (same file, same group) are one track
		typedef std::pair<std::pair<Canvas*, String>, std::vector<Layer::Handle>> Track;
		std::vector<Track> tracks;
		std::function<void(const Canvas::Handle&, int)> walk = [&](const Canvas::Handle& c, int depth) {
			if (!c || depth > 12) return;
			for (Canvas::const_iterator it = c->begin(); it != c->end(); ++it) {
				if ((*it)->get_name() == "sound") {
					const std::pair<Canvas*, String> key((*it)->get_canvas().get(), (*it)->get_param("filename").get(String()));
					auto found = std::find_if(tracks.begin(), tracks.end(), [&key](const Track& t) { return t.first == key; });
					if (found == tracks.end()) tracks.push_back({ key, { *it } }); else found->second.push_back(*it);
					continue;
				}
				const Layer_PasteCanvas::Handle g = Layer_PasteCanvas::Handle::cast_dynamic(*it);
				if (g && g->get_sub_canvas() && g->get_sub_canvas()->is_inline()) walk(g->get_sub_canvas(), depth + 1);
			}
		};
		walk(ci().get_canvas(), 0);
		auto push = [this](const std::vector<Layer::Handle>& parts, const Layer::Handle& l, int kind) {
			Row r;
			r.layer = l; r.depth = 0; r.is_group = false; r.is_open = false; r.column = -1; r.kind = kind; r.parts = parts;
			if (r.parts.empty()) r.parts.push_back(l);
			rows_.push_back(r);
		};
		auto has = [](const std::vector<Layer::Handle>& v, const Layer::Handle& l) { return std::find(v.begin(), v.end(), l) != v.end(); };
		for (const auto& t : tracks) if (speech && has(t.second, speech)) push(t.second, speech, 1);
		if (sw) push({}, sw, 2);
		for (const auto& t : tracks) if (!(speech && has(t.second, speech))) push(t.second, t.second.front(), 3);
	}

	//! Scene time of a time inside the groups around a layer
	static double scene_time(const Layer::Handle& layer, double t)
	{
		for (Layer::Handle up = layer ? Layer::Handle(layer->get_parent_paste_canvas_layer()) : Layer::Handle(); up;
		     up = Layer::Handle(up->get_parent_paste_canvas_layer())) {
			const ValueBase d = up->get_param("time_dilation"), o = up->get_param("time_offset");
			const double dilation = d.get_type() == type_real ? double(d.get(Real())) : 1.0;
			const double offset = o.get_type() == type_time ? double(o.get(Time())) : 0.0;
			t = (t - offset) / (dilation == 0 ? 1.0 : dilation);
		}
		return t;
	}

	struct SoundColors { Gdk::RGBA text, text2, azul, sobre_azul, azul_tom, rosa, controle; };
	std::map<Layer*, Cairo::RefPtr<Cairo::ImageSurface>> mouth_thumbs_; //!< at most 32

	double sound_x(double seconds) const
	{
		const double fps = std::max(1.0, double(ci().get_canvas()->rend_desc().get_frame_rate()));
		return x_of(model_.first_frame()) + zoom_*0.5 + (seconds*fps - model_.first_frame())*zoom_;
	}

	static bool heard(const Row& row)
	{
		for (const Layer::Handle& l : row.parts) if (l->active()) return true;
		return false;
	}

	bool is_solo(const Row& row) const
	{
		if (!heard(row)) return false;
		bool others = false;
		for (const Row& r : rows_)
			if ((r.kind == 1 || r.kind == 3) && r.layer != row.layer) { if (heard(r)) return false; others = true; }
		return others;
	}

	//! M and S of a sound row: their centres
	void sound_buttons(int h, double y, double& mx, double& sx, double& cy) const
	{
		const double r = wide() ? 16.0 : 13.0;
		sx = names_w_ - 14.0 - r;
		mx = sx - 2*r - 8.0;
		cy = y + h*0.5;
	}

	void draw_sound_row(const Cairo::RefPtr<Cairo::Context>& cr, const Row& row, int index, double y, int h, double width, const SoundColors& c)
	{
		const double fps = std::max(1.0, double(ci().get_canvas()->rend_desc().get_frame_rate()));
		const int now = frame_now();
		static const char* palette[] = { "#EE9A8D", "#7FB6DC", "#E8C173" };
		int nth = 0;
		for (int i = 0; i < index; ++i) if (rows_[i].kind == 3) ++nth;
		const Gdk::RGBA tint(palette[nth % 3]);
		const double alpha = heard(row) ? 1.0 : 0.4;

		// Track: each piece of the sound where it is heard, its loudness as bars
		cr->save();
		cr->rectangle(names_w_, y, width - names_w_, h);
		cr->clip();
		struct Piece { double from, to, delay; const Waveform* wave; bool on; };
		std::vector<Piece> pieces;
		if (row.kind != 2)
			for (const Layer::Handle& l : row.parts) {
				const auto wave = waves_.find(sound_file(l));
				const Dock_SoundProps::Shape shape = Dock_SoundProps::read_shape(l);
				const ValueBase dv = l->get_param("delay");
				const double delay = scene_time(l, dv.get_type() == type_time ? double(dv.get(Time())) : 0.0);
				pieces.push_back({ scene_time(l, shape.from), scene_time(l, shape.to), delay,
					wave != waves_.end() ? wave->second.get() : nullptr, l->active() });
			}
		auto blocks = [&](const Gdk::RGBA& color, double a) {
			for (const Piece& p : pieces) {
				rounded_rect(cr, sound_x(p.from) + 1.5, y + 3, std::max(4.0, sound_x(p.to) - sound_x(p.from) - 3.0), h - 6, 18, 18);
				set_color(cr, color, a*(p.on ? 1.0 : 0.4));
				cr->fill();
			}
		};
		auto bars = [&](const Gdk::RGBA& color, double cy, double half) {
			cr->set_line_width(3.0);
			cr->set_line_cap(Cairo::LINE_CAP_ROUND);
			const double second = 1.0/(zoom_*fps);
			for (const Piece& p : pieces) {
				if (!p.wave) continue;
				set_color(cr, color, p.on ? 1.0 : 0.4);
				const double x0 = std::max<double>(names_w_, sound_x(p.from)), x1 = std::min(width, sound_x(p.to));
				for (double x = x0 + 8.0; x < x1 - 4.0; x += 5.0) {
					const double t = p.from + (x - sound_x(p.from))*second - p.delay; // seconds of the file
					const double size = std::max(1.2, p.wave->peak(t - 2.5*second, t + 2.5*second)*half);
					cr->move_to(x, cy - size);
					cr->line_to(x, cy + size);
				}
				cr->stroke();
			}
		};
		if (row.kind == 1) {
			set_color(cr, c.azul_tom, 1.0);
			cr->paint();
			Gdk::RGBA block = c.azul_tom;
			block.set_red(block.get_red()*0.7 + c.azul.get_red()*0.3);
			block.set_green(block.get_green()*0.7 + c.azul.get_green()*0.3);
			block.set_blue(block.get_blue()*0.7 + c.azul.get_blue()*0.3);
			blocks(block, 1.0);
			bars(c.text, y + h*0.5, (h - 24)*0.5);
		} else if (row.kind == 3) {
			blocks(tint, 0.16);
			bars(tint, y + h*0.5, (h - 8)*0.5);
		} else {
			// The mouths, one card for each stretch
			auto found = row.layer->dynamic_param_list().find("layer_name");
			ValueNode_Animated::Handle anim = found == row.layer->dynamic_param_list().end() ? ValueNode_Animated::Handle()
				: ValueNode_Animated::Handle::cast_dynamic(ValueNode::Handle(found->second));
			std::vector<std::pair<int, String>> stretches;
			if (anim)
				for (const Waypoint& w : anim->waypoint_list())
					stretches.push_back({ int(std::round(scene_time(row.layer, w.get_time())*fps)), w.get_value(w.get_time()).get(String()) });
			std::sort(stretches.begin(), stretches.end());
			std::map<String, Layer::Handle> by_name;
			for (const Layer::Handle& m : Dock_Mouths::mouths(row.layer))
				by_name[m->get_description().empty() ? m->get_local_name() : m->get_description()] = m;
			for (size_t i = 0; i < stretches.size(); ++i) {
				const int f0 = stretches[i].first, f1 = i + 1 < stretches.size() ? stretches[i + 1].first : model_.last_frame() + 1;
				const double x = x_of(f0) + 2, w = (f1 - f0)*zoom_ - 4;
				if (w < 2 || x > width || x + w < names_w_) continue;
				const bool on = now >= f0 && now < f1;
				rounded_rect(cr, x, y + 5, w, h - 10, 16, 16);
				set_color(cr, on ? c.rosa : c.controle, alpha);
				cr->fill();
				const Gdk::RGBA fg = on ? c.sobre_azul : c.text;
				const double label_h = 16, pic_h = std::max(0.0, std::min(38.0, h - 10 - label_h - 8));
				const double pic_w = std::min(w - 8, 52.0);
				const double top = y + 5 + (h - 10 - pic_h - label_h - 2)*0.5;
				auto m = by_name.find(stretches[i].second);
				if (pic_w > 12 && pic_h > 12 && m != by_name.end()) {
					Cairo::RefPtr<Cairo::ImageSurface>& img = mouth_thumbs_[m->second.get()];
					if (!img && mouth_thumbs_.size() <= 32) {
						Canvas::Handle canvas = ci().get_canvas();
						CanvasBase single;
						single.push_back(m->second);
						single.push_back(Layer::Handle());
						ContextParams params;
						Rect b = Context(single.begin(), params).get_full_bounding_rect();
						const RendDesc& rd = canvas->rend_desc();
						Rect frame(rd.get_tl(), rd.get_br());
						if (!b.is_valid() || b.area() > 1e12) b = frame;
						b &= frame;
						if (b.is_valid() && b.area() > 1e-9) {
							const double side = std::max(b.maxx - b.minx, b.maxy - b.miny)*1.2;
							const Point cc((b.minx + b.maxx)/2, (b.miny + b.maxy)/2);
							img = ::lullaby::render_layers(canvas, { m->second }, ci().get_time(),
								Rect(cc[0] - side*0.69, cc[1] - side*0.5, cc[0] + side*0.69, cc[1] + side*0.5), 58, 42);
						}
					}
					cr->save();
					rounded_rect(cr, x + (w - pic_w)*0.5, top, pic_w, pic_h, 10, 10);
					cr->set_source_rgba(0xE6/255.0, 0xEA/255.0, 0xE8/255.0, alpha);
					cr->fill_preserve();
					cr->clip();
					if (img) {
						const double sc = std::max(pic_w/img->get_width(), pic_h/img->get_height());
						cr->translate(x + w*0.5 - img->get_width()*sc*0.5, top + pic_h*0.5 - img->get_height()*sc*0.5);
						cr->scale(sc, sc);
						cr->set_source(img, 0, 0);
						cr->paint_with_alpha(alpha);
					}
					cr->restore();
				}
				Glib::RefPtr<Pango::Layout> layout = area_.create_pango_layout(stretches[i].second);
				Pango::FontDescription font = layout->get_context()->get_font_description();
				font.set_weight(Pango::WEIGHT_BOLD);
				font.set_absolute_size(12*Pango::SCALE);
				layout->set_font_description(font);
				layout->set_width(int(std::max(4.0, w - 4)*Pango::SCALE));
				layout->set_ellipsize(Pango::ELLIPSIZE_END);
				layout->set_alignment(Pango::ALIGN_CENTER);
				int tw, th;
				layout->get_pixel_size(tw, th);
				set_color(cr, fg, alpha);
				cr->move_to(x + 2, pic_h > 12 ? top + pic_h + 2 : y + (h - th)*0.5);
				layout->show_in_cairo_context(cr);
			}
		}
		cr->restore();

		// Name: the speech on a blue pill with a microphone; the others plain
		const bool speech = row.kind == 1;
		if (speech) {
			set_color(cr, c.azul, 1.0);
			rounded_rect(cr, 8.0, y, names_w_ - 8.0, h, 30.0, 0.0);
			cr->fill();
		}
		const Gdk::RGBA fg = speech ? c.sobre_azul : c.text;
		String name = row.kind == 2 ? String(_("Mouths")) : row.layer->get_non_empty_description();
		// A sound goes by a name people read: "Fala_Combinho" shows as "Fala Combinho"
		std::replace(name.begin(), name.end(), '_', ' ');
		String icon = "M9 18V6l10-2v12M9 18a2.500 2.500 0 1 1-5 0a2.500 2.500 0 1 1 5 0M19 16a2.500 2.500 0 1 1-5 0a2.500 2.500 0 1 1 5 0";
		if (speech) icon = "M12 4a3 3 0 0 1 3 3v4a3 3 0 0 1-6 0V7a3 3 0 0 1 3-3zM6 11a6 6 0 0 0 12 0M12 17v4";
		else if (row.kind == 2) icon = "M4 10c3-3 6-3 8-1c2-2 5-2 8 1c-2 6-14 6-16 0zM4 10h16";
		else {
			String low = name;
			for (char& ch : low) ch = char(std::tolower((unsigned char)ch));
			if (low.find("passo") != String::npos || low.find("step") != String::npos) icon = "M4 5h6v9h5c3 0 5 2 5 5H4z";
			else if (low.find("chuva") != String::npos || low.find("rain") != String::npos || low.find("agua") != String::npos
			         || low.find("Ã¡gua") != String::npos || low.find("water") != String::npos) icon = "M12 3c4 5 6 8 6 11a6 6 0 0 1-12 0c0-3 2-6 6-11z";
		}
		const double cy = y + h*0.5, size = speech ? 26.0 : 22.0, ix = speech ? 28.0 : 18.0;
		cr->save();
		cr->translate(ix, cy - size*0.5);
		cr->scale(size/24.0, size/24.0);
		lullaby_icons::append_svg_path(cr, icon);
		set_color(cr, fg, alpha);
		cr->set_line_width(1.9);
		cr->set_line_cap(Cairo::LINE_CAP_ROUND);
		cr->set_line_join(Cairo::LINE_JOIN_ROUND);
		cr->stroke();
		cr->restore();
		double mx = 0, sx = 0, by = 0;
		sound_buttons(h, y, mx, sx, by);
		const double name_x = ix + size + 12.0, name_w = (row.kind == 2 ? names_w_ - 14.0 : mx - 22.0) - name_x;
		{
			Glib::RefPtr<Pango::Layout> layout = area_.create_pango_layout(name);
			Pango::FontDescription font = layout->get_context()->get_font_description();
			font.set_weight(speech ? Pango::WEIGHT_BOLD : Pango::WEIGHT_SEMIBOLD);
			font.set_absolute_size((speech && wide() ? 17 : 14)*Pango::SCALE);
			layout->set_font_description(font);
			layout->set_width(int(std::max(10.0, name_w)*Pango::SCALE));
			layout->set_ellipsize(Pango::ELLIPSIZE_END);
			int tw, th;
			layout->get_pixel_size(tw, th);
			set_color(cr, fg, alpha);
			cr->move_to(name_x, cy - th*0.5);
			layout->show_in_cairo_context(cr);
		}
		if (row.kind == 2) return;
		const double r = wide() ? 16.0 : 13.0;
		auto button = [&](double bx, const char* letter, bool on) {
			cr->arc(bx, by, r, 0, 2*M_PI);
			if (on) set_color(cr, c.sobre_azul, 1.0);
			else set_color(cr, speech ? c.azul : c.controle, 1.0);
			cr->fill();
			if (!on && speech) {
				cr->arc(bx, by, r - 1.0, 0, 2*M_PI);
				set_color(cr, c.sobre_azul, 1.0);
				cr->set_line_width(2.0);
				cr->stroke();
			}
			Glib::RefPtr<Pango::Layout> layout = area_.create_pango_layout(letter);
			Pango::FontDescription font = layout->get_context()->get_font_description();
			font.set_weight(Pango::WEIGHT_BOLD);
			font.set_absolute_size(14*Pango::SCALE);
			layout->set_font_description(font);
			int tw, th;
			layout->get_pixel_size(tw, th);
			set_color(cr, on ? c.text : (speech ? c.sobre_azul : c.text), 1.0);
			cr->move_to(bx - tw*0.5, by - th*0.5);
			layout->show_in_cairo_context(cr);
		};
		button(mx, "M", !heard(row));
		button(sx, "S", is_solo(row));
	}

	//! M mutes a sound (turns its layer off); S plays it alone (turns the other sounds off)
	bool press_sound_button(const Row& row, double x, double y, double top)
	{
		if (row.kind != 1 && row.kind != 3) return false;
		double mx = 0, sx = 0, cy = 0;
		sound_buttons(height_of(row), top, mx, sx, cy);
		const double r = wide() ? 16.0 : 13.0;
		const bool on_m = std::hypot(x - mx, y - cy) <= r + 2, on_s = std::hypot(x - sx, y - cy) <= r + 2;
		if (!on_m && !on_s) return false;
		etl::loose_handle<synfigapp::CanvasInterface> iface = canvas_view_->canvas_interface();
		synfigapp::Action::PassiveGrouper group(iface->get_instance().get(), on_m ? _("Mute Sound") : _("Solo Sound"));
		auto set_active = [&](const Layer::Handle& l, bool active) {
			if (l->active() == active) return;
			synfigapp::Action::Handle a = synfigapp::Action::create("LayerActivate");
			if (!a) return;
			a->set_param("canvas", l->get_canvas());
			a->set_param("canvas_interface", iface);
			a->set_param("layer", l);
			a->set_param("new_status", active);
			iface->get_instance()->perform_action(a);
		};
		if (on_m) { const bool on = !heard(row); for (const Layer::Handle& l : row.parts) set_active(l, on); }
		else {
			const bool solo = is_solo(row);
			for (const Row& r2 : rows_)
				if (r2.kind == 1 || r2.kind == 3)
					for (const Layer::Handle& l : r2.parts) set_active(l, solo ? true : r2.layer == row.layer);
		}
		area_.queue_draw();
		return true;
	}

	void update_scroll()
	{
		if (names_w_user_ <= 0)
			// The Sound screen's tracks column is 300 wide in the design, the layers column 384
			names_w_ = sound_mode_ ? (wide() ? 292 : 240) : (wide() ? 384 : 292);
		double height = 0.0;
		for (const Row& row : rows_)
			height += height_of(row);
		const double page_w = std::max(1, area_.get_allocated_width() - names_w_), page_h = std::max(1, area_.get_allocated_height() - header_h());
		const double width = (model_.frame_count() + 1)*zoom_;
		hadj_->configure(std::min(hadj_->get_value(), std::max(0.0, width - page_w)), 0.0, std::max(width, page_w), zoom_*4, page_w*0.9, page_w);
		vadj_->configure(std::min(vadj_->get_value(), std::max(0.0, height - page_h)), 0.0, std::max(height, page_h), kRowH, page_h*0.9, page_h);
		area_.queue_draw();
	}

	//! Open or close a group. Null for all of them.
	void set_open(const Layer::Handle& layer, bool open, bool inside)
	{
		std::vector<Canvas::Handle> queue;
		auto add = [&](const Layer::Handle& l) {
			const Layer_PasteCanvas::Handle group = Layer_PasteCanvas::Handle::cast_dynamic(l);
			if (!group || etl::handle<Layer_Switch>::cast_dynamic(l))
				return;
			open_[l->get_guid()] = open;
			if (inside && group->get_sub_canvas() && group->get_sub_canvas()->is_inline())
				queue.push_back(group->get_sub_canvas());
		};
		if (layer)
			add(layer);
		else
			queue.push_back(ci().get_canvas());
		while (!queue.empty()) {
			const Canvas::Handle canvas = queue.back();
			queue.pop_back();
			for (Canvas::const_iterator it = canvas->begin(); it != canvas->end(); ++it)
				add(*it);
		}
		update_rows();
		queue_thumbs();
	}

	std::vector<Layer::Handle> selected_layers() const
	{
		const SelectionManager::LayerList list = canvas_view_->get_selection_manager()->get_selected_layers();
		return std::vector<Layer::Handle>(list.begin(), list.end());
	}

	void set_thumbs(const std::vector<Layer::Handle>& layers, bool show)
	{
		for (const Layer::Handle& layer : layers)
			if (show)
				with_thumbs_.insert(layer->get_guid());
			else
				with_thumbs_.erase(layer->get_guid());
		update_scroll();
		queue_thumbs();
	}

	void set_zoom(double zoom, double x)
	{
		zoom = std::max(2.0, std::min(80.0, zoom));
		const double frame = (x - names_w_ + hadj_->get_value())/zoom_;
		zoom_ = zoom;
		synfigapp::Main::settings().set_value("timeline.zoom", zoom_);
		update_scroll();
		hadj_->set_value(frame*zoom_ - (x - names_w_));
		queue_thumbs();
	}

	// Thumbnails

	//! Clones have the same drawings, so they share the images.
	std::pair<GUID, String> thumb_key(const Row& row, const String& drawing) const
	{
		const etl::handle<Layer_Switch> layer = etl::handle<Layer_Switch>::cast_dynamic(row.layer);
		return std::make_pair(layer && layer->get_sub_canvas() ? layer->get_sub_canvas()->get_guid() : row.layer->get_guid(), drawing);
	}

	void queue_thumbs()
	{
		if (get_mapped() && !with_thumbs_.empty() && !conn_thumbs_.connected())
			conn_thumbs_ = Glib::signal_timeout().connect([this]() { return draw_next_thumb(); }, 20, Glib::PRIORITY_LOW);
	}

	//! One at a time, and only those in view.
	bool draw_next_thumb()
	{
		if (!get_mapped() || canvas_view_->is_playing() || drag_end_ >= 0)
			return false;
		double y = header_h() - vadj_->get_value();
		for (const Row& row : rows_) {
			const int h = height_of(row);
			if (has_thumbs(row) && row.column < model_.column_count() && y + h > header_h() && y < area_.get_allocated_height()) {
				const XsheetCells cells = model_.read_cells(row.column);
				const int first = frame_at(names_w_) - model_.first_frame(), last = frame_at(area_.get_allocated_width()) - model_.first_frame();
				std::set<String> names;
				for (int i = first; i <= last && i < int(cells.size()); ++i)
					if (!cells[i].drawing.empty())
						names.insert(cells[i].drawing);
				for (const String& name : names) {
					const std::pair<GUID, String> key = thumb_key(row, name);
					const auto found = thumbs_.find(key);
					if (found != thumbs_.end() && !found->second.dirty)
						continue;
					if (found == thumbs_.end() && thumbs_.size() >= kMaxThumbs)
						thumbs_.clear();
					thumbs_[key] = { render_drawing_thumbnail(row.layer, name, ci().get_time(), kThumbW, kThumbH), false };
					area_.queue_draw();
					return true;
				}
			}
			y += h;
		}
		return false;
	}

	void on_layer_changed(const Layer::Handle& layer, const String& param)
	{
		for (Layer::Handle l = layer; l; l = Layer::Handle(l->get_parent_paste_canvas_layer())) {
			const auto found = layer_thumbs_.find(l->get_guid());
			if (found != layer_thumbs_.end()) found->second.dirty = true;
		}
		queue_refresh(param == "graph_xml" || (param == "filename" && layer && layer->get_name() == "sound"));
		if (thumbs_.empty() || param == "layer_name" || param == "drawing")
			return;
		for (auto& thumb : thumbs_) {
			if (thumb.second.dirty)
				continue;
			for (Layer::Handle l = layer; l; l = Layer::Handle(l->get_parent_paste_canvas_layer()))
				if (thumb.first.first == l->get_guid()
				 || (l->get_canvas() && thumb.first.first == l->get_canvas()->get_guid() && thumb.first.second == l->get_description())) {
					thumb.second.dirty = true;
					break;
				}
		}
		queue_thumbs();
	}

	// Drawing

	static void set_color(const Cairo::RefPtr<Cairo::Context>& cr, const Gdk::RGBA& c, double alpha)
	{
		cr->set_source_rgba(c.get_red(), c.get_green(), c.get_blue(), alpha);
	}

	void draw_text(const Cairo::RefPtr<Cairo::Context>& cr, const String& text, double x, double y, double w, double h, bool right = false)
	{
		if (w < 6.0 || text.empty())
			return;
		Glib::RefPtr<Pango::Layout> layout = area_.create_pango_layout(text);
		layout->set_width(int(w*Pango::SCALE));
		layout->set_ellipsize(Pango::ELLIPSIZE_END);
		if (right)
			layout->set_alignment(Pango::ALIGN_RIGHT);
		int text_w, text_h;
		layout->get_pixel_size(text_w, text_h);
		cr->move_to(x, y + (h - text_h)*0.5);
		layout->show_in_cairo_context(cr);
	}

	String color_of(const Row& row) const
	{
		if (row.column >= 0 && row.column < model_.column_count())
			return model_.columns()[row.column].color;
		const std::map<Layer::Handle, String>::const_iterator found = colors_.find(row.layer);
		return found == colors_.end() ? String() : found->second;
	}

	void draw_exposures(const Cairo::RefPtr<Cairo::Context>& cr, const Row& row, int index, double y, int h, const Gdk::RGBA& color, const Gdk::RGBA& text, double width)
	{
		const XsheetCells cells = model_.read_cells(row.column);
		const int first_frame = model_.first_frame();
		const int last = frame_at(width) - first_frame;
		int start = frame_at(names_w_) - first_frame;
		while (start > 0 && start < int(cells.size()) && !cells[start].is_key)
			--start;
		while (start <= last && start < int(cells.size())) {
			int end = start;
			while (end + 1 < int(cells.size()) && !cells[end + 1].is_key)
				++end;
			const String& drawing = cells[start].drawing;
			if (!drawing.empty()) {
				const double x = x_of(first_frame + start), w = (end - start + 1)*zoom_;
				set_color(cr, color, 0.45);
				cr->rectangle(x + 0.5, y + 2.0, std::max(1.0, w - 1.0), h - 4.0);
				cr->fill();
				set_color(cr, color, 1.0);
				cr->rectangle(x + 0.5, y + 2.0, 2.0, h - 4.0);
				cr->fill();
				double text_x = x + 5.0;
				if (has_thumbs(row)) {
					const auto found = thumbs_.find(thumb_key(row, drawing));
					if (found != thumbs_.end() && found->second.image) {
						cr->save();
						cr->rectangle(x + 3.0, y + 2.0, std::max(1.0, w - 4.0), h - 4.0);
						cr->clip();
						cr->set_source(found->second.image, x + 3.0, y + (h - kThumbH)*0.5);
						cr->paint();
						cr->restore();
						text_x += kThumbW;
					}
				}
				set_color(cr, text, 1.0);
				text_x = std::max(text_x, names_w_ + 3.0); // the start may be out of view
				draw_text(cr, drawing, text_x, y, x + w - text_x - 2.0, h);
			}
			if (edge_.row == index && edge_.start == first_frame + start) {
				// Yellow moves the next drawings, as in Harmony. Blue covers them.
				const double x = x_of((drag_end_ >= 0 ? drag_end_ : edge_.end) + 1);
				if (edge_.ripple)
					cr->set_source_rgb(1.0, 0.85, 0.2);
				else
					cr->set_source_rgb(0.3, 0.6, 1.0);
				cr->rectangle(edge_.ripple ? x - 3.0 : x, y + 1.0, 3.0, h - 2.0);
				cr->fill();
			}
			start = end + 1;
		}
	}

	//! A number to plot for a value: the curve of a layer shows how its animation moves
	static bool scalar_of(const ValueBase& v, double& out)
	{
		const Type& t = v.get_type();
		if (t == type_real) { out = v.get(Real()); return true; }
		if (t == type_angle) { out = Angle::deg(v.get(Angle())).get(); return true; }
		if (t == type_integer) { out = v.get(int()); return true; }
		if (t == type_bool) { out = v.get(bool()) ? 1.0 : 0.0; return true; }
		if (t == type_time) { out = double(v.get(Time())); return true; }
		if (t == type_vector) { out = v.get(Vector())[1]; return true; }
		if (t == type_transformation) {
			const Transformation tr = v.get(Transformation());
			out = tr.offset[1] + 0.01*Angle::deg(tr.angle).get() + tr.scale[0] - 1.0;
			return true;
		}
		if (t == type_color) { const Color c = v.get(Color()); out = c.get_r() + c.get_g() + c.get_b() + c.get_a(); return true; }
		return false;
	}

	//! The animated parameter whose curve the row shows: the one with most keys
	ValueNode::Handle curve_node(const Row& row, std::set<int>& frames) const
	{
		ValueNode::Handle best;
		size_t best_count = 0;
		for (const auto& param : row.layer->dynamic_param_list()) {
			if (param.first == "layer_name" || param.first == "drawing" || param.first == "canvas")
				continue;
			const auto& times = param.second->get_times();
			std::set<int> these;
			for (const TimePoint& point : times)
				these.insert(model_.frame_of_time(point.get_time()));
			frames.insert(these.begin(), these.end());
			double dummy;
			if (these.size() > best_count && scalar_of((*param.second)(Time(0)), dummy)) {
				best = param.second;
				best_count = these.size();
			}
		}
		return best;
	}

	//! Per-layer curve (Pérola): the value of the layer's animation through time, with
	//! its keys as dots and its eases as half moons, as the design draws them
	void draw_curve(const Cairo::RefPtr<Cairo::Context>& cr, const Row& row, double y, int h, const Gdk::RGBA& color, bool selected, double width)
	{
		std::set<int> frames;
		const ValueNode::Handle node = curve_node(row, frames);
		if (frames.empty())
			return;
		const float fps = canvas_view_->get_canvas()->rend_desc().get_frame_rate();
		const int f0 = *frames.begin(), f1 = *frames.rbegin();
		const double margin = h*(selected ? 0.2 : 0.3);
		const double top = y + margin, bottom = y + h - margin;

		// The value at each frame of the keyed range (or every few pixels)
		std::vector<std::pair<double, double> > pts; // x, value
		double lo = 1e300, hi = -1e300;
		if (node && f1 > f0) {
			const int step = std::max(1, int(std::floor(3.0/zoom_)));
			for (int f = f0; ; f += step) {
				if (f > f1) f = f1;
				double v = 0.0;
				scalar_of((*node)(Time(f/double(fps))), v);
				pts.emplace_back(cx_of(f), v);
				lo = std::min(lo, v); hi = std::max(hi, v);
				if (f == f1) break;
			}
		}
		const bool flat = pts.empty() || hi - lo < 1e-9;
		auto y_of = [&](double v) { return flat ? (top + bottom)*0.5 : bottom - (v - lo)/(hi - lo)*(bottom - top); };
		auto value_at = [&](double frame) { double v = 0.0; if (node) scalar_of((*node)(Time(frame/double(fps))), v); return v; };

		set_color(cr, color, 1.0);
		cr->set_line_width(selected ? 4.5 : 2.5);
		cr->set_line_cap(Cairo::LINE_CAP_ROUND);
		cr->set_line_join(Cairo::LINE_JOIN_ROUND);
		if (pts.size() >= 2) {
			cr->move_to(pts[0].first, y_of(pts[0].second));
			for (size_t i = 1; i < pts.size(); ++i)
				cr->line_to(pts[i].first, y_of(pts[i].second));
			cr->stroke();
		} else if (frames.size() >= 2) {
			cr->move_to(cx_of(f0), y_of(0));
			cr->line_to(cx_of(f1), y_of(0));
			cr->stroke();
		}

		const double r = selected ? 8.0 : 5.0;
		// Eases: a half moon halfway between two keys
		const ValueNode_Animated::Handle anim = ValueNode_Animated::Handle::cast_dynamic(node);
		if (anim) {
			const auto& list = anim->waypoint_list();
			for (auto it = list.begin(); it != list.end(); ++it) {
				auto next = std::next(it);
				if (next == list.end()) break;
				if (it->get_after() != INTERPOLATION_HALT && next->get_before() != INTERPOLATION_HALT) continue;
				const double fa = model_.frame_of_time(it->get_time()), fb = model_.frame_of_time(next->get_time());
				if (fb - fa < 2) continue;
				const double mf = (fa + fb)*0.5;
				const double mx = names_w_ + kTrackOrigin + (mf - model_.first_frame())*zoom_ - hadj_->get_value();
				const double my = y_of(value_at(mf));
				cr->set_source_rgb(1.0, 0.969, 0.933);
				cr->move_to(mx, my - r);
				cr->arc_negative(mx, my, r, -M_PI*0.5, M_PI*0.5);
				cr->close_path();
				cr->fill();
			}
		}

		// Keys: cream dots; on the selected layer the key under the playhead is pink
		const int now = frame_now();
		for (int f : frames) {
			const double kx = cx_of(f);
			if (kx < names_w_ - 12 || kx > width + 12)
				continue;
			const double ky = y_of(value_at(f));
			if (selected && f == now) {
				cr->arc(kx, ky, 11.0, 0.0, 2.0*M_PI);
				cr->set_source_rgb(0.898, 0.588, 0.769); // lb_rosa
				cr->fill_preserve();
				cr->set_source_rgb(0.063, 0.141, 0.165);   // lb_sobre_azul
				cr->set_line_width(2.5);
				cr->stroke();
			} else {
				cr->arc(kx, ky, r, 0.0, 2.0*M_PI);
				cr->set_source_rgb(1.0, 0.969, 0.933);   // lb_texto (cream)
				cr->fill();
			}
		}
		cr->set_line_width(1.0);
	}

	//! Colour of a row: its track colour, or one of the design's track colours by place
	Gdk::RGBA row_color(const Row& row, int index) const
	{
		static const char* const kTrackColors[] = { "#7FB6DC", "#F0B035", "#EE7565", "#F7CE72", "#D09A75", "#9BD3AE", "#B9A3E3" };
		const String name = color_of(row);
		if (!name.empty()) return Gdk::RGBA(name);
		return Gdk::RGBA(kTrackColors[index % (sizeof(kTrackColors)/sizeof(kTrackColors[0]))]);
	}

	//! The small picture beside a layer's name (rendered lazily, a few at a time)
	Cairo::RefPtr<Cairo::ImageSurface> layer_thumb(const Row& row)
	{
		const auto found = layer_thumbs_.find(row.layer->get_guid());
		if (found != layer_thumbs_.end() && !found->second.dirty)
			return found->second.image;
		if (!conn_layer_thumbs_.connected())
			conn_layer_thumbs_ = Glib::signal_timeout().connect([this]() { return draw_next_layer_thumb(); }, 30, Glib::PRIORITY_LOW);
		return found != layer_thumbs_.end() ? found->second.image : Cairo::RefPtr<Cairo::ImageSurface>();
	}

	bool draw_next_layer_thumb()
	{
		if (!get_mapped() || canvas_view_->is_playing())
			return false;
		// Only the rows in view: a big rig has more rows than the cache holds, and a group is
		// as slow to draw as all it holds
		std::set<GUID> shown;
		std::vector<const Row*> in_view;
		double y = header_h() - vadj_->get_value();
		const double bottom = area_.get_allocated_height();
		for (const Row& row : rows_) {
			const int h = height_of(row);
			if (y + h > header_h() && y < bottom) {
				shown.insert(row.layer->get_guid());
				in_view.push_back(&row);
			}
			y += h;
			if (y >= bottom)
				break;
		}
		for (const Row* in : in_view) {
			const Row& row = *in;
			const auto found = layer_thumbs_.find(row.layer->get_guid());
			if (found != layer_thumbs_.end() && !found->second.dirty)
				continue;
			if (found == layer_thumbs_.end() && layer_thumbs_.size() >= kMaxThumbs)
				for (auto it = layer_thumbs_.begin(); it != layer_thumbs_.end(); )
					it = shown.count(it->first) ? std::next(it) : layer_thumbs_.erase(it);
			const int size = 88; // sharp on HiDPI and for the tall row
			layer_thumbs_[row.layer->get_guid()] = { render_layer_thumbnail(row.layer, size, size), false };
			area_.queue_draw();
			return true;
		}
		return false;
	}

	static void rounded_rect(const Cairo::RefPtr<Cairo::Context>& cr, double x, double y, double w, double h, double rl, double rr)
	{
		cr->begin_new_sub_path();
		cr->arc(x + w - rr, y + rr, rr, -M_PI*0.5, 0.0);
		cr->arc(x + w - rr, y + h - rr, rr, 0.0, M_PI*0.5);
		cr->arc(x + rl, y + h - rl, rl, M_PI*0.5, M_PI);
		cr->arc(x + rl, y + rl, rl, M_PI, M_PI*1.5);
		cr->close_path();
	}

	//! The lane of a track: the design's shape, with 6 px corners bent to the middle
	static void lane_path(const Cairo::RefPtr<Cairo::Context>& cr, double x0, double y0, double x1, double y1)
	{
		const double mid = (y0 + y1)*0.5, k = 2.0/3.0;
		auto quad = [&](double px, double py, double cx, double cy, double ex, double ey) {
			cr->curve_to(px + k*(cx - px), py + k*(cy - py), ex + k*(cx - ex), ey + k*(cy - ey), ex, ey);
		};
		cr->begin_new_sub_path();
		cr->move_to(x0 + 6, y0);
		cr->line_to(x1 - 6, y0);
		quad(x1 - 6, y0, x1, y0, x1, mid);
		quad(x1, mid, x1, y1, x1 - 6, y1);
		cr->line_to(x0 + 6, y1);
		quad(x0 + 6, y1, x0, y1, x0, mid);
		quad(x0, mid, x0, y0, x0 + 6, y0);
		cr->close_path();
	}

	//! Layout of the name column of a row (Pérola: 16 px in, 22 px for each level; 12 and 14 when compact)
	struct NameGeom { double pill, dot, thumb, thumb_size, thumb_r, name, eye, lock, z_right; };
	NameGeom name_geom(const Row& row) const
	{
		const bool sel = is_selected(row), w = wide();
		const double left = (w ? 16.0 : 12.0) + row.depth*(w ? 22.0 : 14.0);
		NameGeom g;
		g.pill = 8.0;
		g.dot = left + 4.0;
		g.thumb = left + 8.0 + 10.0;
		g.thumb_size = sel ? (w ? 44.0 : 38.0) : 26.0;
		g.thumb_r = sel ? (w ? 14.0 : 12.0) : 8.0;
		g.name = g.thumb + g.thumb_size + 10.0;
		g.z_right = names_w_ - 14.0;
		g.lock = names_w_ - 14.0 - 32.0 - 10.0 - 16.0;
		g.eye = g.lock - 42.0;
		return g;
	}

	bool on_area_draw(const Cairo::RefPtr<Cairo::Context>& cr)
	{
		const double width = area_.get_allocated_width(), height = area_.get_allocated_height();
		const int head = header_h();
		const Glib::RefPtr<Gtk::StyleContext> style = area_.get_style_context();
		Gdk::RGBA text("#FFF7EE"), text2("#C2D2D6"), azul("#73A7B3"), sobre_azul("#10242A"), azul_tom("#2F5E6B"), sobre_azul_tom("#E3F3F6"),
			rosa("#E596C4"), mesa("#172B32"), faixa("#0F1E23");
		style->lookup_color("lb_texto", text);
		style->lookup_color("lb_texto_2", text2);
		style->lookup_color("lb_azul", azul);
		style->lookup_color("lb_sobre_azul", sobre_azul);
		style->lookup_color("lb_azul_tom", azul_tom);
		style->lookup_color("lb_sobre_azul_tom", sobre_azul_tom);
		style->lookup_color("lb_rosa", rosa);
		style->lookup_color("lb_mesa", mesa);
		style->lookup_color("lb_faixa", faixa);
		SoundColors sound_colors { text, text2, azul, sobre_azul, azul_tom, rosa, Gdk::RGBA("#29454E") };
		style->lookup_color("lb_controle", sound_colors.controle);
		// names on the mesa, tracks on the darker band
		set_color(cr, mesa, 1.0);
		cr->paint();
		set_color(cr, faixa, 1.0);
		cr->rectangle(names_w_, 0, width - names_w_, height);
		cr->fill();
		cr->set_line_width(1.0);

		cr->save();
		cr->rectangle(0, head, width, height - head);
		cr->clip();
		double y = head - vadj_->get_value();
		for (int i = 0; i < int(rows_.size()) && y < height; ++i) {
			const Row& row = rows_[i];
			const int h = height_of(row);
			if (y + h > head && (row.column < 0 || row.column < model_.column_count())) {
				if (row.kind) {
					draw_sound_row(cr, row, i, y, h, width, sound_colors);
					y += h;
					continue;
				}
				const bool sel = is_selected(row);
				const Gdk::RGBA color = row_color(row, i);
				const double alpha = row.layer->active() ? 1.0 : 0.4;

				// Track: a lane tinted by the layer colour; the selected row is blue
				cr->save();
				if (sel) {
					set_color(cr, azul_tom, 1.0);
					cr->rectangle(names_w_, y, width - names_w_, h);
					cr->fill();
					cr->rectangle(names_w_, y, width - names_w_, h);
				} else {
					lane_path(cr, names_w_ + 2.0, y + 4.0, width - 2.0, y + h - 4.0);
					set_color(cr, color, 0.16);
					cr->fill_preserve();
				}
				cr->clip();
				if (row.column >= 0)
					draw_exposures(cr, row, i, y, h, color, text, width);
				else if (!waves_.empty())
					draw_wave(cr, row, y, h, color, width);
				draw_curve(cr, row, y, h, sel ? Gdk::RGBA("#FFB3A5") : color, sel, width);
				cr->restore();

				// Name column
				const NameGeom g = name_geom(row);
				const Gdk::RGBA fg = sel ? sobre_azul : text;
				if (sel) {
					set_color(cr, azul, 1.0);
					rounded_rect(cr, g.pill, y, names_w_ - g.pill, h, h*0.5, 0.0);
					cr->fill();
				}
				const double cy = y + h*0.5;
				set_color(cr, sel ? sobre_azul : color, alpha);
				cr->arc(g.dot, cy, 4.0, 0.0, 2.0*M_PI);
				cr->fill();
				// picture of the layer on a light tile
				{
					const double ts = g.thumb_size, tx = g.thumb, ty = cy - ts*0.5;
					cr->save();
					rounded_rect(cr, tx, ty, ts, ts, g.thumb_r, g.thumb_r);
					cr->set_source_rgba(0xE6/255.0, 0xEA/255.0, 0xE8/255.0, alpha);
					cr->fill_preserve();
					cr->clip();
					const Cairo::RefPtr<Cairo::ImageSurface> img = layer_thumb(row);
					if (img && img->get_width() > 0) {
						const double sc = ts/double(std::max(img->get_width(), img->get_height()));
						cr->translate(tx, ty);
						cr->scale(sc, sc);
						cr->set_source(img, 0, 0);
						cr->paint_with_alpha(alpha);
					}
					cr->restore();
				}
				// name
				{
					Glib::RefPtr<Pango::Layout> layout = area_.create_pango_layout(row.layer->get_non_empty_description());
					Pango::FontDescription font = layout->get_context()->get_font_description();
					font.set_weight(sel ? Pango::WEIGHT_BOLD : Pango::WEIGHT_SEMIBOLD);
					font.set_absolute_size((sel && wide() ? 17 : 14)*Pango::SCALE);
					layout->set_font_description(font);
					const double w = g.eye - 16.0 - 10.0 - g.name;
					layout->set_width(int(std::max(10.0, w)*Pango::SCALE));
					layout->set_ellipsize(Pango::ELLIPSIZE_END);
					int tw, th;
					layout->get_pixel_size(tw, th);
					set_color(cr, fg, alpha);
					cr->move_to(g.name, cy - th*0.5);
					layout->show_in_cairo_context(cr);
				}
				// eye and lock, from the design's icons
				{
					cr->save();
					cr->translate(g.eye - 9.0, cy - 9.0);
					Gdk::RGBA c = fg; c.set_alpha(row.layer->active() ? 1.0 : 0.35);
					lullaby_icons::draw_line_icon(cr, "eye", 18, c);
					cr->restore();
					const bool locked = LayerKeys::is_effectively_locked(row.layer);
					cr->save();
					cr->translate(g.lock - 8.5, cy - 8.5);
					lullaby_icons::draw_line_icon(cr, locked ? "lock" : "unlock", 17, fg);
					cr->restore();
				}
				// Z depth
				{
					const ValueBase z = row.layer->get_param("z_depth");
					String zt = z.get_type() == type_real ? strprintf("%.1f", z.get(Real())) : String();
					const char* dp = localeconv()->decimal_point;
					if (dp && *dp == ',') for (char& ch : zt) if (ch == '.') ch = ',';
					Glib::RefPtr<Pango::Layout> layout = area_.create_pango_layout(zt);
					Pango::FontDescription font = layout->get_context()->get_font_description();
					font.set_absolute_size(13*Pango::SCALE);
					layout->set_font_description(font);
					int tw, th;
					layout->get_pixel_size(tw, th);
					set_color(cr, fg, alpha);
					cr->move_to(g.z_right - tw, cy - th*0.5);
					layout->show_in_cairo_context(cr);
				}
			}
			y += h;
		}
		cr->restore();

		// Header: "Layers" and "Z" over the names, the ruler over the tracks
		auto label = [&](const Glib::ustring& s, double x, double cy, double px, const Gdk::RGBA& c, double align, Pango::Weight wt = Pango::WEIGHT_NORMAL) {
			Glib::RefPtr<Pango::Layout> layout = area_.create_pango_layout(s);
			Pango::FontDescription font = layout->get_context()->get_font_description();
			font.set_absolute_size(px*Pango::SCALE);
			font.set_weight(wt);
			layout->set_font_description(font);
			int tw, th;
			layout->get_pixel_size(tw, th);
			set_color(cr, c, 1.0);
			cr->move_to(x - tw*align, cy - th*0.5);
			layout->show_in_cairo_context(cr);
		};
		label(sound_mode_ ? _("Tracks") : _("Layers"), sound_mode_ ? 18.0 : 16.0, head*0.5, 13, text2, 0.0);
		if (!sound_mode_) label("Z", names_w_ - 16.0, head*0.5, 13, text2, 1.0);

		cr->save();
		cr->rectangle(names_w_, 0, width - names_w_, height);
		cr->clip();
		const etl::handle<TimeModel> tm = canvas_view_->time_model();
		const bool range = tm->get_play_bounds_enabled();
		const int range_lo = range ? model_.frame_of_time(tm->get_play_bounds_lower()) : 0;
		const int range_hi = range ? model_.frame_of_time(tm->get_play_bounds_upper()) : -1;
		if (range) {
			const double x0 = cx_of(range_lo) - 14.0, x1 = cx_of(range_hi) + 14.0;
			set_color(cr, azul_tom, 1.0);
			rounded_rect(cr, x0, 1.0, x1 - x0, head - 2.0, (head - 2.0)*0.5, (head - 2.0)*0.5);
			cr->fill();
		}
		// numbers: steps that divide a second, about 75 px apart
		int step = 1;
		{
			const int fps = std::max(1, int(std::round(canvas_view_->get_canvas()->rend_desc().get_frame_rate())));
			std::vector<int> steps;
			for (int d = 1; d <= fps; ++d) if (fps % d == 0) steps.push_back(d);
			for (int m = 2; m <= 64; m *= 2) steps.push_back(fps*m);
			for (int s : steps) { step = s; if (s*zoom_ >= 56.0) break; }
		}
		const int now = frame_now();
		for (int frame = frame_at(names_w_) - 1; frame <= frame_at(width) + 1; ++frame) {
			const bool in_range = range && frame >= range_lo && frame <= range_hi;
			const bool edge = range && (frame == range_lo || frame == range_hi);
			if (frame % step != 0 && !edge)
				continue;
			if (std::abs(frame - now)*zoom_ < 34.0)
				continue;
			if (!edge && range && (std::abs(frame - range_lo)*zoom_ < 30.0 || std::abs(frame - range_hi)*zoom_ < 30.0))
				continue;
			label(std::to_string(frame), cx_of(frame), head*0.5, 12, in_range ? sobre_azul_tom : text2, 0.5);
		}
		// Playhead: a pink needle and a pill with the frame number
		{
			const double px = cx_of(now);
			set_color(cr, rosa, 1.0);
			cr->rectangle(px - 1.5, 14.0, 3.0, height - 14.0);
			cr->fill();
			rounded_rect(cr, px - 22.0, 0.0, 44.0, head, head*0.5, head*0.5);
			cr->fill();
			label(std::to_string(now), px, head*0.5, 15, sobre_azul, 0.5, Pango::WEIGHT_BOLD);
		}
		cr->restore();
		return true;
	}

	// Mouse

	Edge find_edge(double x, double y) const
	{
		Edge edge;
		const int index = x > names_w_ && zoom_ >= kMinEdgeZoom ? row_at(y) : -1;
		if (index < 0 || rows_[index].column < 0 || rows_[index].column >= model_.column_count())
			return edge;
		const XsheetCells cells = model_.read_cells(rows_[index].column);
		const double place = (x - names_w_ + hadj_->get_value())/zoom_;
		const int next = int(std::round(place)); // first frame after the end
		if (std::fabs(place - next)*zoom_ > std::min<double>(kEdge, zoom_*0.35) || next < 1 || next >= int(cells.size()) || !cells[next].is_key)
			return edge;
		int start = next - 1;
		while (start > 0 && !cells[start].is_key)
			--start;
		edge.row = index;
		edge.start = model_.first_frame() + start;
		edge.end = model_.first_frame() + next - 1;
		edge.ripple = place < next;
		return edge;
	}

	void go_to(double x) { canvas_view_->time_model()->set_time(model_.time_of_frame(frame_at(x))); }

	void select(const Layer::Handle& layer, bool add)
	{
		if (!add)
			canvas_view_->get_selection_manager()->clear_selected_layers();
		canvas_view_->get_selection_manager()->set_selected_layer(layer);
	}

	bool on_area_press(GdkEventButton* event)
	{
		area_.grab_focus();
		if (event->type != GDK_BUTTON_PRESS || canvas_view_->is_playing())
			return true;
		if (event->button == 1 && std::fabs(event->x - names_w_) < 4.0) {
			resizing_names_ = true;
			return true;
		}
		if (event->y < header_h() && event->button == 3) {
			show_header_menu(event);
			return true;
		}
		if (sound_mode_ && event->button == 1 && event->x < names_w_ && event->y >= header_h()) {
			double top = 0;
			const int index = row_at(event->y, &top);
			if (index >= 0 && press_sound_button(rows_[index], event->x, event->y, top))
				return true;
		}
		if (event->y < header_h()) {
			scrubbing_ = event->button == 1 && event->x > names_w_;
			if (scrubbing_)
				go_to(event->x);
			return true;
		}
		double top = 0.0;
		const int index = row_at(event->y, &top);
		if (index < 0)
			return true;
		const Row row = rows_[index];
		if (event->button == 3) {
			const std::vector<Layer::Handle> selected = selected_layers();
			if (std::find(selected.begin(), selected.end(), row.layer) == selected.end())
				select(row.layer, false);
			show_menu(row, event);
			return true;
		}
		if (event->button != 1)
			return true;
		if (event->x < names_w_) {
			const NameGeom g = name_geom(row);
			if (row.is_group && event->x < g.dot + 6.0) { // the dot of a group opens and closes it
				set_open(row.layer, !row.is_open, false);
			} else if (std::fabs(event->x - g.eye) < 14.0) {
				Action::Handle action = Action::create("LayerActivate");
				action->set_param("canvas", Canvas::Handle(row.layer->get_canvas()));
				action->set_param("canvas_interface", canvas_view_->canvas_interface());
				action->set_param("layer", row.layer);
				action->set_param("new_status", !row.layer->active());
				if (action->is_ready())
					ci().get_instance()->perform_action(action);
			} else if (std::fabs(event->x - g.lock) < 14.0) {
				LayerKeys::set_layers_locked(canvas_view_->canvas_interface(), { row.layer }, !row.layer->is_hit_locked());
			} else {
				select(row.layer, event->state & (GDK_SHIFT_MASK | GDK_CONTROL_MASK));
			}
			return true;
		}
		edge_ = find_edge(event->x, event->y);
		if (edge_.row >= 0) {
			if (LayerKeys::is_effectively_locked(rows_[edge_.row].layer)) {
				ci().get_ui_interface()->warning(_("The layer is locked. Unlock it before editing."));
				edge_ = Edge();
				return true;
			}
			drag_end_ = edge_.end;
		} else {
			select(row.layer, event->state & (GDK_SHIFT_MASK | GDK_CONTROL_MASK));
			go_to(event->x);
			scrubbing_ = true;
		}
		area_.queue_draw();
		return true;
	}

	bool on_area_motion(GdkEventMotion* event)
	{
		if (resizing_names_) {
			names_w_ = std::max(120, std::min(area_.get_allocated_width() - 80, int(event->x)));
			update_scroll();
		} else if (drag_end_ >= 0) {
			const int next = model_.first_frame() + int(std::round((event->x - names_w_ + hadj_->get_value())/zoom_));
			drag_end_ = std::max(edge_.start, std::min(model_.last_frame(), next - 1));
			area_.queue_draw();
		} else if (scrubbing_) {
			go_to(event->x);
		} else {
			const Edge edge = find_edge(event->x, event->y);
			const bool resize = edge.row >= 0 || std::fabs(event->x - names_w_) < 4.0;
			if (resize != resize_cursor_) {
				resize_cursor_ = resize;
				area_.get_window()->set_cursor(resize ? Gdk::Cursor::create(area_.get_display(), "ew-resize") : Glib::RefPtr<Gdk::Cursor>());
			}
			if (edge.row != edge_.row || edge.start != edge_.start || edge.ripple != edge_.ripple) {
				edge_ = edge;
				area_.queue_draw();
			}
		}
		return true;
	}

	bool on_area_release(GdkEventButton* event)
	{
		if (event->button != 1)
			return true;
		scrubbing_ = false;
		if (resizing_names_) {
			resizing_names_ = false;
			synfigapp::Main::settings().set_value("timeline.names_width", names_w_);
			names_w_user_ = names_w_;
		}
		if (drag_end_ >= 0) {
			const int end = drag_end_;
			const Edge edge = edge_;
			drag_end_ = -1;
			edge_ = Edge();
			if (end != edge.end && edge.row < int(rows_.size()) && rows_[edge.row].column >= 0)
				model_.move_exposure_end(rows_[edge.row].column, edge.start, end, edge.ripple);
			queue_refresh(false);
			area_.queue_draw();
		}
		return true;
	}

	bool on_area_scroll(GdkEventScroll* event)
	{
#ifdef __APPLE__
		const bool zoom_mod = (event->state & (GDK_CONTROL_MASK | GDK_META_MASK | GDK_MOD2_MASK)) != 0;
#else
		const bool zoom_mod = (event->state & GDK_CONTROL_MASK) != 0;
#endif
		auto clamp_adj = [](const Glib::RefPtr<Gtk::Adjustment>& adj, double v) {
			const double lo = adj->get_lower();
			const double hi = std::max(lo, adj->get_upper() - adj->get_page_size());
			adj->set_value(std::max(lo, std::min(hi, v)));
		};

		if (event->direction == GDK_SCROLL_SMOOTH) {
			double dx = event->delta_x;
			double dy = event->delta_y;
			if (std::fabs(dx) < 1e-6 && std::fabs(dy) < 1e-6)
				return true;
			if (zoom_mod) {
				const double steps = std::max(-3.0, std::min(3.0, smooth_scroll_steps(std::fabs(dy) >= 1e-6 ? dy : dx)));
				set_zoom(zoom_ * std::pow(1.15, -steps), std::max<double>(names_w_, event->x));
				return true;
			}
			if (event->state & GDK_SHIFT_MASK)
				std::swap(dx, dy);
			// Silky 1:1 Cocoa pixel scroll on macOS (identical feel to Camera View & Xsheet)
			clamp_adj(hadj_, hadj_->get_value() + smooth_scroll_pixels(dx, 48.0));
			clamp_adj(vadj_, vadj_->get_value() + smooth_scroll_pixels(dy, kRowH * 2.0));
			return true;
		}

		double dx = 0.0, dy = 0.0;
		switch (event->direction) {
		case GDK_SCROLL_UP:    dy = -1.0; break;
		case GDK_SCROLL_DOWN:  dy =  1.0; break;
		case GDK_SCROLL_LEFT:  dx = -1.0; break;
		case GDK_SCROLL_RIGHT: dx =  1.0; break;
		default: return false;
		}
		if (zoom_mod) {
			set_zoom(zoom_ * std::pow(1.15, -dy), std::max<double>(names_w_, event->x));
			return true;
		}
		if (event->state & GDK_SHIFT_MASK)
			std::swap(dx, dy);
		clamp_adj(hadj_, hadj_->get_value() + dx * 48.0);
		clamp_adj(vadj_, vadj_->get_value() + dy * kRowH * 2.0);
		return true;
	}

	//! Bring the selected layer and the current frame to the middle, opening the groups around the layer.
	void center_on_selection()
	{
		const std::vector<Layer::Handle> selected = selected_layers();
		if (!selected.empty()) {
			for (Layer::Handle l(selected.front()->get_parent_paste_canvas_layer()); l; l = Layer::Handle(l->get_parent_paste_canvas_layer()))
				open_[l->get_guid()] = true;
			update_rows();
			double top = 0.0;
			for (const Row& row : rows_) {
				const int h = height_of(row);
				if (row.layer == selected.front()) {
					vadj_->set_value(top + h*0.5 - vadj_->get_page_size()*0.5);
					break;
				}
				top += h;
			}
		}
		hadj_->set_value((frame_now() - model_.first_frame() + 0.5)*zoom_ - hadj_->get_page_size()*0.5);
		queue_thumbs();
	}

	//! Up and Down go to another layer, Left and Right to another frame, O centers the selection.
	bool on_area_key(GdkEventKey* event)
	{
		if (canvas_view_->is_playing())
			return false;
		if ((event->state & GDK_CONTROL_MASK) && !(event->state & GDK_MOD1_MASK)) {
			const guint key = gdk_keyval_to_lower(event->keyval);
			if (key == GDK_KEY_c) {
				copy_timeline_range();
				return true;
			}
			if (key == GDK_KEY_b) {
				open_paste_special();
				return true;
			}
		}
		if (event->state & (GDK_CONTROL_MASK | GDK_MOD1_MASK | GDK_SHIFT_MASK))
			return false;
		const int down = event->keyval == GDK_KEY_Down ? 1 : event->keyval == GDK_KEY_Up ? -1 : 0;
		const int right = event->keyval == GDK_KEY_Right ? 1 : event->keyval == GDK_KEY_Left ? -1 : 0;
		if (right) {
			const int frame = std::max(model_.first_frame(), std::min(model_.last_frame(), frame_now() + right));
			canvas_view_->time_model()->set_time(model_.time_of_frame(frame));
			return true;
		}
		if (event->keyval == GDK_KEY_o || event->keyval == GDK_KEY_O) {
			center_on_selection();
			return true;
		}
		if (event->keyval == GDK_KEY_t || event->keyval == GDK_KEY_T) {
			const std::vector<Layer::Handle> sel = selected_layers();
			if (sel.empty()) {
				ci().get_ui_interface()->warning(_("Select a layer first to set opacity."));
				return true;
			}
			Layer::Handle target = sel.front();
			if (LayerKeys::is_effectively_locked(target)) {
				ci().get_ui_interface()->warning(_("The layer is locked. Unlock it before editing."));
				return true;
			}
			if (target->get_param("amount").get_type() != type_real) {
				ci().get_ui_interface()->warning(_("The selected layer has no opacity parameter."));
				return true;
			}
			double row_y = header_h() - vadj_->get_value();
			int row_h = kRowH;
			for (const Row& r : rows_) {
				const int rh = height_of(r);
				if (r.layer == target) {
					row_h = rh;
					break;
				}
				row_y += rh;
			}
			opacity_layer_ = target;
			opacity_spin_.set_value(target->get_param("amount").get(Real())*100.0);
			opacity_popover_.set_pointing_to(Gdk::Rectangle(names_w_ - 44, std::max(header_h(), int(row_y)), 40, row_h));
			opacity_popover_.popup();
			opacity_spin_.grab_focus();
			return true;
		}
		if (!down || rows_.empty())
			return false;
		const std::vector<Layer::Handle> selected = selected_layers();
		int index = -1;
		for (int i = 0; i < int(rows_.size()) && index < 0; ++i)
			if (std::find(selected.begin(), selected.end(), rows_[i].layer) != selected.end())
				index = i;
		index = index < 0 ? 0 : std::max(0, std::min(int(rows_.size()) - 1, index + down));
		double top = 0.0;
		for (int i = 0; i < index; ++i)
			top += height_of(rows_[i]);
		vadj_->clamp_page(top, top + height_of(rows_[index]));
		select(rows_[index].layer, false);
		return true;
	}

	// Commands

	void set_track_color(const String& color)
	{
		const std::vector<Layer::Handle> layers = selected_layers();
		Action::PassiveGrouper group(ci().get_instance().get(), _("Change Track Color"));
		std::vector<int> columns;
		std::vector<Layer::Handle> others;
		for (const Layer::Handle& layer : layers) {
			int column = -1;
			for (int i = 0; i < model_.column_count(); ++i)
				if (model_.columns()[i].layer == layer)
					column = i;
			if (column >= 0)
				columns.push_back(column);
			else
				others.push_back(layer);
		}
		if (!columns.empty())
			model_.set_column_color(columns, color);
		NodeViewModel nodes(canvas_view_->canvas_interface());
		for (const Layer::Handle& graph : others.empty() ? std::vector<Layer::Handle>() : nodes.find_node_graph_layers()) {
			nodes.set_active_layer(graph);
			nodes.set_node_colors(nodes.nodes_using_layers(others), color);
		}
		queue_refresh(true);
	}

	void ask_color(const String& current)
	{
		Gtk::ColorChooserDialog dialog(_("Color"), *App::main_window);
		dialog.set_use_alpha(false);
		dialog.set_rgba(Gdk::RGBA(current.empty() ? kDefaultColor : current));
		if (dialog.run() != Gtk::RESPONSE_OK)
			return;
		const Gdk::RGBA c = dialog.get_rgba();
		set_track_color(strprintf("#%02X%02X%02X", int(std::round(c.get_red()*255)), int(std::round(c.get_green()*255)), int(std::round(c.get_blue()*255))));
	}

	void ask_unused()
	{
		model_.refresh();
		const std::vector<XsheetModel::Drawing> drawings = model_.find_unused_drawings();
		Gtk::Dialog dialog(_("Unused Drawings"), *App::main_window, true);
		dialog.add_button(_("_Cancel"), Gtk::RESPONSE_CANCEL);
		Gtk::Button* remove = dialog.add_button(_("Delete Selected"), Gtk::RESPONSE_OK);
		dialog.set_default_size(360, 420);
		dialog.get_content_area()->set_border_width(12);
		dialog.get_content_area()->set_spacing(8);
		Gtk::Label label(drawings.empty()
			? _("Every drawing is used in some frame.")
			: _("No frame shows these drawings. Rigs often keep them to use later, so choose only what can go."));
		label.set_line_wrap(true);
		label.set_xalign(0.0);
		dialog.get_content_area()->pack_start(label, Gtk::PACK_SHRINK);
		Gtk::CheckButton all(_("Select All"));
		Gtk::Box list(Gtk::ORIENTATION_VERTICAL, 2);
		Gtk::ScrolledWindow scroll;
		std::vector<Gtk::CheckButton*> checks;
		auto update = [&]() {
			bool any = false;
			for (Gtk::CheckButton* check : checks)
				any = any || check->get_active();
			remove->set_sensitive(any);
		};
		for (const XsheetModel::Drawing& drawing : drawings) {
			checks.push_back(Gtk::manage(new Gtk::CheckButton(drawing.first->get_non_empty_description() + ": " + drawing.second)));
			checks.back()->signal_toggled().connect(update);
			list.pack_start(*checks.back(), Gtk::PACK_SHRINK);
		}
		all.signal_toggled().connect([&]() {
			for (Gtk::CheckButton* check : checks)
				check->set_active(all.get_active());
		});
		if (!drawings.empty()) {
			dialog.get_content_area()->pack_start(all, Gtk::PACK_SHRINK);
			scroll.add(list);
			dialog.get_content_area()->pack_start(scroll, Gtk::PACK_EXPAND_WIDGET);
		}
		update();
		dialog.show_all_children();
		if (dialog.run() != Gtk::RESPONSE_OK)
			return;
		std::vector<XsheetModel::Drawing> chosen;
		for (size_t i = 0; i < checks.size(); ++i)
			if (checks[i]->get_active())
				chosen.push_back(drawings[i]);
		model_.delete_unused_drawings(chosen);
		queue_refresh(true);
	}

	Gdk::Rectangle timeline_anchor_rect() const
	{
		const int x = std::max(names_w_, int(x_of(frame_now())));
		return Gdk::Rectangle(x, header_h(), 24, kRowH);
	}

	void timeline_range(int& f0, int& f1) const
	{
		const auto tm = canvas_view_->time_model();
		if (tm && tm->get_play_bounds_enabled()) {
			f0 = model_.frame_of_time(tm->get_play_bounds_lower());
			f1 = model_.frame_of_time(tm->get_play_bounds_upper());
			if (f1 < f0)
				std::swap(f0, f1);
		} else {
			f0 = model_.first_frame();
			f1 = model_.last_frame();
		}
	}

	void copy_timeline_range()
	{
		const std::vector<Layer::Handle> sel = selected_layers();
		if (sel.empty()) {
			ci().get_ui_interface()->warning(_("Select one or more layers first."));
			return;
		}
		int f0 = 0, f1 = 0;
		timeline_range(f0, f1);
		synfigapp::PasteSpecial::shared_clipboard() =
			synfigapp::PasteSpecial::copy_range(canvas_view_->canvas_interface(), sel, f0, f1);
		if (synfigapp::PasteSpecial::shared_clipboard().empty())
			ci().get_ui_interface()->warning(_("No keyframes or exposures found in range to copy."));
		else
			ci().get_ui_interface()->task(synfig::strprintf(_("Copied keyframes/exposures (%df..%df)."), f0, f1));
	}

	void open_paste_special()
	{
		const std::vector<Layer::Handle> sel = selected_layers();
		if (sel.empty()) {
			ci().get_ui_interface()->warning(_("Select one or more layers first."));
			return;
		}
		const auto& clip = synfigapp::PasteSpecial::shared_clipboard();
		if (clip.empty()) {
			ci().get_ui_interface()->warning(_("There is nothing to paste. Copy keyframes or cells first."));
			return;
		}
		const int dest = frame_now();
		paste_special_popover_.open(timeline_anchor_rect(), [this, sel, dest](const synfigapp::PasteSpecial::Options& opt) {
			const int written = synfigapp::PasteSpecial::paste_special(
				canvas_view_->canvas_interface(), sel, dest, synfigapp::PasteSpecial::shared_clipboard(), opt);
			if (written > 0) {
				ci().get_ui_interface()->task(synfig::strprintf(_("Pasted %d keyframe(s)/exposure(s)."), written));
				queue_refresh(true);
			} else {
				ci().get_ui_interface()->warning(_("No matching channels found to paste."));
			}
		});
	}

	void open_create_cycle()
	{
		const std::vector<Layer::Handle> sel = selected_layers();
		if (sel.empty()) {
			ci().get_ui_interface()->warning(_("Select one or more layers first."));
			return;
		}
		int f0 = 0, f1 = 0;
		timeline_range(f0, f1);
		cycle_popover_.open(timeline_anchor_rect(), _("Create Cycle"),
			[this, sel, f0, f1](int num_cycles, synfigapp::PasteSpecial::CycleMode mode, bool additive) {
				const int written = synfigapp::PasteSpecial::create_cycle(
					canvas_view_->canvas_interface(), sel, f0, f1, num_cycles, mode, additive, true, true);
				if (written > 0) {
					ci().get_ui_interface()->task(synfig::strprintf(_("Created %d cycle(s) (%d keyframe(s))."), num_cycles, written));
					queue_refresh(true);
				} else {
					ci().get_ui_interface()->warning(_("No keyframes or exposures found in range to cycle."));
				}
			});
	}

	void open_paste_cycle()
	{
		const std::vector<Layer::Handle> sel = selected_layers();
		if (sel.empty()) {
			ci().get_ui_interface()->warning(_("Select one or more layers first."));
			return;
		}
		const auto& clip = synfigapp::PasteSpecial::shared_clipboard();
		if (clip.empty()) {
			ci().get_ui_interface()->warning(_("There is nothing to paste. Copy keyframes or cells first."));
			return;
		}
		const int dest = frame_now();
		cycle_popover_.open(timeline_anchor_rect(), _("Paste Cycle"),
			[this, sel, dest](int num_cycles, synfigapp::PasteSpecial::CycleMode mode, bool additive) {
				synfigapp::PasteSpecial::Options opt;
				opt.preset = synfigapp::PasteSpecial::PRESET_ALL_DRAWINGS_ATTR;
				opt.paste_additive = additive;
				opt.num_cycles = num_cycles;
				opt.cycle_mode = mode;
				const int written = synfigapp::PasteSpecial::paste_special(
					canvas_view_->canvas_interface(), sel, dest, synfigapp::PasteSpecial::shared_clipboard(), opt);
				if (written > 0) {
					ci().get_ui_interface()->task(synfig::strprintf(_("Pasted %d cycle(s) (%d keyframe(s))."), num_cycles, written));
					queue_refresh(true);
				} else {
					ci().get_ui_interface()->warning(_("No matching channels found to paste."));
				}
			});
	}

	void ask_opacity(const Row& row, double y)
	{
		if (LayerKeys::is_effectively_locked(row.layer)) {
			ci().get_ui_interface()->warning(_("The layer is locked. Unlock it before editing."));
			return;
		}
		double top = 0.0;
		row_at(y, &top);
		opacity_layer_ = row.layer;
		opacity_spin_.set_value(row.layer->get_param("amount").get(Real())*100.0);
		opacity_popover_.set_pointing_to(Gdk::Rectangle(names_w_ - 44, int(top), 40, height_of(row)));
		opacity_popover_.popup();
		opacity_spin_.grab_focus();
	}

	//! Right click on the header: what the classic toolbar held
	void show_header_menu(GdkEventButton* event)
	{
		for (Gtk::Widget* child : header_menu_.get_children())
			header_menu_.remove(*child);
		auto add = [this](const Glib::ustring& text, const std::function<void()>& run) {
			Gtk::MenuItem* item = Gtk::manage(new Gtk::MenuItem(text));
			item->signal_activate().connect(run);
			header_menu_.append(*item);
		};
		auto check = [this](const Glib::ustring& text, bool on, const std::function<void(bool)>& run) {
			Gtk::CheckMenuItem* item = Gtk::manage(new Gtk::CheckMenuItem(text));
			item->set_active(on);
			item->signal_toggled().connect([item, run]() { run(item->get_active()); });
			header_menu_.append(*item);
		};
		add(_("Centre on Selection"), [this]() { center_on_selection(); });
		header_menu_.append(*Gtk::manage(new Gtk::SeparatorMenuItem()));
		check(_("Sound in Playback"), synfigapp::SoundManager::instance().is_playback_sound_enabled(),
			[](bool on) { synfigapp::SoundManager::instance().set_playback_sound_enabled(on); });
		check(_("Scrub Sound"), synfigapp::SoundManager::instance().is_sound_scrubbing_enabled(),
			[](bool on) { synfigapp::SoundManager::instance().set_sound_scrubbing_enabled(on); });
		header_menu_.append(*Gtk::manage(new Gtk::SeparatorMenuItem()));
		add(_("Expand All"), [this]() { set_open(Layer::Handle(), true, true); });
		add(_("Collapse All"), [this]() { set_open(Layer::Handle(), false, true); });
		check(_("Thumbnails"), all_thumbs_.get_active(), [this](bool on) { all_thumbs_.set_active(on); });
		header_menu_.append(*Gtk::manage(new Gtk::SeparatorMenuItem()));
		const std::pair<Hidden, const char*> filters[] = {
			{ HIDE_GROUPS, N_("Groups") }, { HIDE_EFFECTS, N_("Effects") }, { HIDE_SOUND, N_("Sound") },
			{ HIDE_WAVEFORMS, N_("Waveforms") }, { HIDE_UNCONNECTED, N_("Unconnected Nodes") },
		};
		for (const auto& f : filters) {
			const Hidden what = f.first;
			check(synfig::strprintf(_("Show %s"), _(f.second)), !(hidden_ & what), [this, what](bool on) { set_hidden(what, !on); });
		}
		header_menu_.append(*Gtk::manage(new Gtk::SeparatorMenuItem()));
		add(_("Unused Drawings..."), [this]() { ask_unused(); });
		header_menu_.show_all();
		header_menu_.popup_at_pointer((GdkEvent*)event);
	}

	void show_menu(const Row& row, GdkEventButton* event)
	{
		for (Gtk::Widget* child : menu_.get_children())
			menu_.remove(*child);
		auto add = [this](const char* text, bool sensitive, const std::function<void()>& run) {
			Gtk::MenuItem* item = Gtk::manage(new Gtk::MenuItem(text));
			item->set_sensitive(sensitive);
			item->signal_activate().connect(run);
			menu_.append(*item);
		};
		const Layer::Handle layer = row.layer;
		const String color = color_of(row);
		const bool thumbs = has_thumbs(row);
		const bool colored = row.column >= 0 || colors_.count(layer) || NodeViewModel::find_graph_layer_of(layer);
		const double event_y = event ? event->y : 0.0;
		if (layer && layer->get_param("amount").get_type() == type_real)
			add(_("Opacity..."), true, [this, row, event_y]() { ask_opacity(row, event_y); });
		add(_("Change Track Color..."), colored, [this, color]() { ask_color(color); });
		add(_("Default Track Color"), colored, [this]() { set_track_color(String()); });
		if (layer && layer->get_name() == "lullaby_curve_deform") {
			add(_("Insert Kinematic Output"), true, [this, layer]() {
				NodeViewModel model(canvas_view_->canvas_interface());
				model.insert_kinematic_output_for_layer(layer, false);
			});
			add(_("Insert Point Kinematic Output"), true, [this, layer]() {
				NodeViewModel model(canvas_view_->canvas_interface());
				model.insert_kinematic_output_for_layer(layer, true);
			});
		}
		if (layer) {
			// The part of the rig this layer is: each screen uses it (Sound finds the mouths by it)
			const std::string current = synfigapp::RigParts::of(layer);
			const bool by_hand = !synfigapp::RigParts::marked(layer).empty();
			Gtk::MenuItem* mi_part = Gtk::manage(new Gtk::MenuItem(_("Mark as")));
			Gtk::Menu* psub = Gtk::manage(new Gtk::Menu());
			std::vector<Layer::Handle> targets = selected_layers();
			if (std::find(targets.begin(), targets.end(), layer) == targets.end()) targets = { layer };
			for (const synfigapp::RigParts::Part& part : synfigapp::RigParts::parts()) {
				Glib::ustring text = _(part.label);
				if (current == part.key) text = "✓ " + text + (by_hand ? "" : Glib::ustring(" ") + _("(from its name)"));
				Gtk::MenuItem* pi = Gtk::manage(new Gtk::MenuItem(text));
				const std::string key = part.key;
				pi->signal_activate().connect([this, targets, key]() {
					synfigapp::Action::PassiveGrouper group(canvas_view_->get_instance().get(), _("Mark as"));
					for (const Layer::Handle& l : targets)
						synfigapp::RigParts::mark(canvas_view_->canvas_interface(), l, key);
				});
				psub->append(*pi);
			}
			if (by_hand) {
				psub->append(*Gtk::manage(new Gtk::SeparatorMenuItem()));
				Gtk::MenuItem* clear = Gtk::manage(new Gtk::MenuItem(_("Clear Mark")));
				clear->signal_activate().connect([this, targets]() {
					synfigapp::Action::PassiveGrouper group(canvas_view_->get_instance().get(), _("Clear Mark"));
					for (const Layer::Handle& l : targets)
						synfigapp::RigParts::mark(canvas_view_->canvas_interface(), l, "");
				});
				psub->append(*clear);
			}
			mi_part->set_submenu(*psub);
			menu_.append(*mi_part);
		}
		if (layer && layer->get_name() == "lullaby_node_params" && layer->get_param("matte_layer").is_valid()) {
			Gtk::MenuItem* mi_matte = Gtk::manage(new Gtk::MenuItem(_("Matte Drawing")));
			Gtk::Menu* msub = Gtk::manage(new Gtk::Menu());
			Gtk::MenuItem* mi_clear = Gtk::manage(new Gtk::MenuItem(_("None")));
			mi_clear->signal_activate().connect([this, layer]() {
				canvas_view_->canvas_interface()->change_value(ValueDesc(layer, "matte_layer"), ValueBase(String()));
			});
			msub->append(*mi_clear);
			Gtk::MenuItem* mi_inv = Gtk::manage(new Gtk::MenuItem(_("Toggle Inverted Matte")));
			mi_inv->signal_activate().connect([this, layer]() {
				const ValueDesc desc(layer, "inverted");
				const bool cur = desc.get_value(canvas_view_->get_time()).get(bool());
				canvas_view_->canvas_interface()->change_value(desc, ValueBase(!cur));
			});
			msub->append(*mi_inv);
			msub->append(*Gtk::manage(new Gtk::SeparatorMenuItem()));
			for (size_t i = 0; i < rows_.size(); ++i) {
				if (rows_[i].column < 0 || !rows_[i].layer || rows_[i].layer == layer)
					continue;
				const String ldesc = rows_[i].layer->get_description();
				if (ldesc.empty())
					continue;
				Gtk::MenuItem* li = Gtk::manage(new Gtk::MenuItem(ldesc));
				li->signal_activate().connect([this, layer, ldesc]() {
					canvas_view_->canvas_interface()->change_value(ValueDesc(layer, "matte_layer"), ValueBase(ldesc));
				});
				msub->append(*li);
			}
			mi_matte->set_submenu(*msub);
			menu_.append(*mi_matte);
		}
		menu_.append(*Gtk::manage(new Gtk::SeparatorMenuItem()));
		add(thumbs ? _("Hide Thumbnails") : _("Show Thumbnails"), row.column >= 0, [this, thumbs]() { set_thumbs(selected_layers(), !thumbs); });
		menu_.append(*Gtk::manage(new Gtk::SeparatorMenuItem()));
		// Group the selected layers, or make a drawing swap of them (the rig is built this way)
		{
			const std::vector<Layer::Handle> sel = selected_layers();
			bool same_canvas = !sel.empty();
			for (const Layer::Handle& l : sel)
				same_canvas = same_canvas && l->get_canvas() == sel.front()->get_canvas();
			auto group_into = [this, sel](const char* action) {
				synfigapp::Action::ParamList params;
				params.add("canvas", Canvas::Handle(sel.front()->get_canvas()));
				params.add("canvas_interface", canvas_view_->canvas_interface());
				for (const Layer::Handle& l : sel)
					params.add("layer", l);
				canvas_view_->get_instance()->process_action(action, params);
			};
			add(_("Group Layers"), same_canvas, [group_into]() { group_into("LayerEncapsulate"); });
			add(_("Group Layers into Switch"), same_canvas, [group_into]() { group_into("LayerEncapsulateSwitch"); });
		}
		menu_.append(*Gtk::manage(new Gtk::SeparatorMenuItem()));
		add(_("Expand"), row.is_group, [this, layer]() { set_open(layer, true, true); });
		add(_("Collapse"), row.is_group, [this, layer]() { set_open(layer, false, true); });
		add(_("Expand All"), true, [this]() { set_open(Layer::Handle(), true, true); });
		add(_("Collapse All"), true, [this]() { set_open(Layer::Handle(), false, true); });
		add(_("Center on Selection"), true, [this]() { center_on_selection(); });
		menu_.append(*Gtk::manage(new Gtk::SeparatorMenuItem()));
		const bool is_locked = layer->is_hit_locked();
		add(is_locked ? _("Unlock Layer") : _("Lock Layer"), true, [this, is_locked]() {
			LayerKeys::set_layers_locked(canvas_view_->canvas_interface(), selected_layers(), !is_locked);
		});
		add(_("Lock All Layers"), true, [this]() { LayerKeys::set_all_layers_locked(canvas_view_->canvas_interface(), true); });
		add(_("Unlock All Layers"), true, [this]() { LayerKeys::set_all_layers_locked(canvas_view_->canvas_interface(), false); });
		add(_("Lock All Other Layers"), true, [this]() { LayerKeys::set_all_layers_locked(canvas_view_->canvas_interface(), true, selected_layers()); });
		add(_("Enable All Layers"), true, [this]() { LayerKeys::set_all_layers_enabled(canvas_view_->canvas_interface(), true); });
		add(_("Disable All Layers"), true, [this]() { LayerKeys::set_all_layers_enabled(canvas_view_->canvas_interface(), false); });
		menu_.append(*Gtk::manage(new Gtk::SeparatorMenuItem()));
		add(_("Copy Keyframes / Exposures (Ctrl+C)"), true, [this]() { copy_timeline_range(); });
		add(_("Paste Special... (Ctrl+B)"), !synfigapp::PasteSpecial::shared_clipboard().empty(), [this]() { open_paste_special(); });
		add(_("Create Cycle..."), true, [this]() { open_create_cycle(); });
		add(_("Paste Cycle..."), !synfigapp::PasteSpecial::shared_clipboard().empty(), [this]() { open_paste_cycle(); });
		menu_.append(*Gtk::manage(new Gtk::SeparatorMenuItem()));
		add(_("Insert Frames..."), true, [this]() { Dialog_Frames::open(*App::main_window, canvas_view_->canvas_interface(), Dialog_Frames::INSERT); });
		add(_("Remove Frames..."), true, [this]() { Dialog_Frames::open(*App::main_window, canvas_view_->canvas_interface(), Dialog_Frames::REMOVE); });
		menu_.show_all();
		menu_.popup(event->button, event->time);
	}

public:
	explicit TimelinePanel(etl::loose_handle<CanvasView> canvas_view):
		Gtk::Box(Gtk::ORIENTATION_VERTICAL, 2),
		canvas_view_(canvas_view),
		model_(etl::loose_handle<CanvasInterface>(canvas_view->canvas_interface())),
		toolbar_(Gtk::ORIENTATION_HORIZONTAL, 4),
		show_box_(Gtk::ORIENTATION_VERTICAL, 6),
		hadj_(Gtk::Adjustment::create(0, 0, 1)),
		vadj_(Gtk::Adjustment::create(0, 0, 1)),
		hscroll_(hadj_, Gtk::ORIENTATION_HORIZONTAL),
		vscroll_(vadj_, Gtk::ORIENTATION_VERTICAL),
		opacity_spin_(Gtk::Adjustment::create(100, 0, 100, 1, 10, 0)),
		paste_special_popover_(area_),
		cycle_popover_(area_)
	{
		// gtkmm 3.24's Popover(relative_to) leaves the C++ side without its own reference, so it
		// dangles once the widget leaves the window: relate it after construction instead
		opacity_popover_.set_relative_to(area_);
		open_all_.set_label(_("Expand All"));
		open_all_.signal_clicked().connect([this]() { set_open(Layer::Handle(), true, true); });
		close_all_.set_label(_("Collapse All"));
		close_all_.signal_clicked().connect([this]() { set_open(Layer::Handle(), false, true); });
		all_thumbs_.set_label(_("Thumbnails"));
		all_thumbs_.set_tooltip_text(_("Show thumbnails in all drawing layers. For one layer, use its menu."));
		all_thumbs_.signal_toggled().connect([this]() {
			std::vector<Layer::Handle> layers;
			for (const XsheetColumn& column : model_.columns())
				if (column.layer)
					layers.push_back(column.layer);
			set_thumbs(layers, all_thumbs_.get_active());
		});
		unused_.set_label(_("Unused Drawings..."));
		unused_.signal_clicked().connect([this]() { ask_unused(); });
		const std::pair<Hidden, const char*> filters[] = {
			{ HIDE_GROUPS,      N_("Groups") },
			{ HIDE_EFFECTS,     N_("Effects") },
			{ HIDE_SOUND,       N_("Sound") },
			{ HIDE_WAVEFORMS,   N_("Waveforms") },
			{ HIDE_UNCONNECTED, N_("Unconnected Nodes") },
		};
		for (const auto& filter : filters) {
			Gtk::CheckButton* check = Gtk::manage(new Gtk::CheckButton(_(filter.second)));
			check->set_active(!(hidden_ & filter.first));
			const Hidden what = filter.first;
			check->signal_toggled().connect([this, check, what]() { set_hidden(what, !check->get_active()); });
			show_box_.pack_start(*check, Gtk::PACK_SHRINK);
		}
		show_box_.set_border_width(12);
		show_box_.show_all();
		show_popover_.add(show_box_);
		show_.set_label(_("Show"));
		show_.set_tooltip_text(_("What the timeline shows"));
		show_.set_popover(show_popover_);
		toolbar_.set_margin_start(4);
		toolbar_.set_margin_top(2);

		// Harmony Timeline quick-action buttons (+ Key, Centre on Selection, Sound & Scrubbing)
		Gtk::Button* b_add_kf = Gtk::manage(new Gtk::Button(_("+ Key (F6)")));
		b_add_kf->set_tooltip_text(_("Add Keyframe on selected layers at current frame (F6)"));
		b_add_kf->signal_clicked().connect([this]() {
			const std::vector<Layer::Handle> sel = selected_layers();
			if (!sel.empty()) {
				LayerKeys::key_all(canvas_view_->canvas_interface(), sel, canvas_view_->get_time());
				queue_refresh(false);
			}
		});
		Gtk::Button* b_center = Gtk::manage(new Gtk::Button(_("Centre (O)")));
		b_center->set_tooltip_text(_("Centre Timeline on selected layer (O)"));
		b_center->signal_clicked().connect([this]() { center_on_selection(); });

		Gtk::ToggleButton* b_snd_play = Gtk::manage(new Gtk::ToggleButton(_("Sound")));
		b_snd_play->set_tooltip_text(_("Enable Sound in Playback"));
		b_snd_play->set_active(synfigapp::SoundManager::instance().is_playback_sound_enabled());
		b_snd_play->signal_toggled().connect([b_snd_play]() {
			synfigapp::SoundManager::instance().set_playback_sound_enabled(b_snd_play->get_active());
		});
		Gtk::ToggleButton* b_snd_scrub = Gtk::manage(new Gtk::ToggleButton(_("Scrub")));
		b_snd_scrub->set_tooltip_text(_("Enable Sound Scrubbing on Timeline"));
		b_snd_scrub->set_active(synfigapp::SoundManager::instance().is_sound_scrubbing_enabled());
		b_snd_scrub->signal_toggled().connect([b_snd_scrub]() {
			synfigapp::SoundManager::instance().set_sound_scrubbing_enabled(b_snd_scrub->get_active());
		});

		for (Gtk::Widget* widget : std::vector<Gtk::Widget*>{ b_add_kf, b_center, b_snd_play, b_snd_scrub, &open_all_, &close_all_, &all_thumbs_, &show_, &unused_ })
			toolbar_.pack_start(*widget, Gtk::PACK_SHRINK);
		pack_start(toolbar_, Gtk::PACK_SHRINK);
		// Pérola: no toolbar; its commands are on the header's right-click menu and in the mesa
		toolbar_.set_no_show_all(true);
		toolbar_.set_visible(App::enable_mainwin_toolbar);

		area_.set_can_focus();
		area_.set_hexpand();
		area_.set_vexpand();
		area_.add_events(Gdk::BUTTON_PRESS_MASK | Gdk::BUTTON_RELEASE_MASK | Gdk::POINTER_MOTION_MASK | Gdk::KEY_PRESS_MASK | Gdk::SCROLL_MASK | Gdk::SMOOTH_SCROLL_MASK);
		area_.signal_draw().connect(sigc::mem_fun(*this, &TimelinePanel::on_area_draw));
		area_.signal_button_press_event().connect(sigc::mem_fun(*this, &TimelinePanel::on_area_press));
		area_.signal_button_release_event().connect(sigc::mem_fun(*this, &TimelinePanel::on_area_release));
		area_.signal_motion_notify_event().connect(sigc::mem_fun(*this, &TimelinePanel::on_area_motion));
		area_.signal_key_press_event().connect(sigc::mem_fun(*this, &TimelinePanel::on_area_key), false);
		area_.signal_scroll_event().connect(sigc::mem_fun(*this, &TimelinePanel::on_area_scroll));
		zoom_gesture_ = Gtk::GestureZoom::create(area_);
		zoom_gesture_->set_propagation_phase(Gtk::PHASE_BUBBLE);
		zoom_gesture_->signal_begin().connect([this](GdkEventSequence*) {
			pinch_start_zoom_ = zoom_;
		});
		zoom_gesture_->signal_scale_changed().connect([this](double scale) {
			if (scale <= 0.0 || !std::isfinite(scale))
				return;
			double cx = area_.get_allocated_width() * 0.5, cy = 0.0;
			zoom_gesture_->get_bounding_box_center(cx, cy);
			set_zoom(pinch_start_zoom_ * scale, std::max<double>(names_w_, cx));
		});
#ifdef __APPLE__
		register_macos_pinch_target(&area_, [this](double factor, double sx, double /*sy*/) {
			set_zoom(zoom_ * factor, std::max<double>(names_w_, sx));
		});
#endif
		area_.signal_size_allocate().connect([this](Gtk::Allocation&) { update_scroll(); });
		auto scrolled = [this]() { area_.queue_draw(); queue_thumbs(); };
		hadj_->signal_value_changed().connect(scrolled);
		vadj_->signal_value_changed().connect(scrolled);
		grid_.attach(area_, 0, 0, 1, 1);
		grid_.attach(vscroll_, 1, 0, 1, 1);
		grid_.attach(hscroll_, 0, 1, 1, 1);
		if (!App::enable_mainwin_toolbar) {
			// Pérola: no scrollbars; the wheel scrolls (with Shift, through time)
			for (Gtk::Scrollbar* bar : { &hscroll_, &vscroll_ }) { bar->set_no_show_all(true); bar->hide(); }
		}
		pack_start(grid_, Gtk::PACK_EXPAND_WIDGET);

		opacity_spin_.show();
		opacity_spin_.signal_activate().connect([this]() { opacity_popover_.popdown(); });
		opacity_popover_.add(opacity_spin_);
		opacity_popover_.signal_closed().connect([this]() {
			const Layer::Handle layer = opacity_layer_;
			opacity_layer_.reset();
			opacity_spin_.update();
			const Real amount = opacity_spin_.get_value()/100.0;
			if (layer && std::fabs(layer->get_param("amount").get(Real()) - amount) > 0.004)
				ci().change_value(ValueDesc(layer, "amount"), ValueBase(amount));
		});

		signal_map().connect([this]() { queue_refresh(true); });
		const etl::handle<CanvasInterface> interface = canvas_view_->canvas_interface();
		auto full = [this]() { queue_refresh(true); };
		auto redraw = [this]() { queue_refresh(false); };
		connections_.push_back(canvas_view_->time_model()->signal_time_changed().connect([this]() { area_.queue_draw(); }));
		connections_.push_back(canvas_view_->signal_layer_selection_changed().connect([this]() {
			sync_selected();
			if (sound_mode_) queue_refresh(true); // the speech and its mouths follow the selection
		}));
		// Sound screen (11): the sound tracks only
		if (App::main_window) {
			sound_mode_ = App::main_window->mode_ == "sound";
			connections_.push_back(App::main_window->signal_mode_changed().connect([this](const std::string& mode) {
				if ((mode == "sound") == sound_mode_) return;
				sound_mode_ = mode == "sound";
				queue_refresh(true);
			}));
		}
		connections_.push_back(interface->signal_layer_inserted().connect(sigc::hide(sigc::hide(full))));
		connections_.push_back(interface->signal_layer_removed().connect(sigc::hide(full)));
		connections_.push_back(interface->signal_layer_moved().connect(sigc::hide(sigc::hide(sigc::hide(full)))));
		connections_.push_back(interface->signal_layer_new_description().connect(sigc::hide(sigc::hide(full))));
		connections_.push_back(interface->signal_layer_hit_locked_changed().connect(sigc::hide(sigc::hide(redraw))));
		connections_.push_back(interface->signal_rend_desc_changed().connect(full));
		connections_.push_back(interface->signal_layer_param_changed().connect(sigc::mem_fun(*this, &TimelinePanel::on_layer_changed)));
		connections_.push_back(interface->get_canvas()->signal_changed().connect(redraw));
		connections_.push_back(interface->get_canvas()->signal_meta_data_changed().connect([this](String key) {
			if (key.compare(0, 14, "lullaby_xsheet") == 0)
				queue_refresh(true);
		}));
		show_all_children();
	}

	~TimelinePanel() override
	{
#ifdef __APPLE__
		unregister_macos_pinch_target(&area_);
#endif
		conn_refresh_.disconnect();
		conn_thumbs_.disconnect();
		conn_waves_.disconnect();
		conn_layer_thumbs_.disconnect();
		for (sigc::connection& connection : connections_)
			connection.disconnect();
	}
};

} // namespace

Dock_Timeline::Dock_Timeline():
	Dock_CanvasSpecific("timeline", _("Timeline"), "time_track_icon")
{
	set_name("timeline_panel");
	set_use_scrolled(false);
	get_style_context()->add_class("synfigstudio-efficient-workspace");
}

Dock_Timeline::~Dock_Timeline() = default;

void
Dock_Timeline::init_canvas_view_vfunc(etl::loose_handle<CanvasView> canvas_view)
{
	canvas_view->set_ext_widget(get_name(), new TimelinePanel(canvas_view));
}

void
Dock_Timeline::changed_canvas_view_vfunc(etl::loose_handle<CanvasView> canvas_view)
{
	if (canvas_view)
		if (Gtk::Widget* panel = canvas_view->get_ext_widget(get_name())) {
			panel->show();
			add(*panel);
		}
}
