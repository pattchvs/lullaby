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

#include <synfigapp/action.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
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

const int kHeaderH = 22, kIndent = 8;
const int kRowH = 24, kThumbRowH = 52;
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
	std::map<Layer::Handle, String> colors_;
	std::map<std::pair<GUID, String>, Thumb> thumbs_;
	std::set<Layer::Handle> unconnected_; //!< used only by loose nodes
	std::map<String, std::unique_ptr<Waveform> > waves_; //!< by file name
	int hidden_ = synfigapp::Main::settings().get_value("timeline.hidden", 0);

	double zoom_ = synfigapp::Main::settings().get_value("timeline.zoom", 12.0); //!< pixels of a frame
	int names_w_ = synfigapp::Main::settings().get_value("timeline.names_width", 260);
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
	Gtk::Popover opacity_popover_;
	Gtk::SpinButton opacity_spin_;
	Layer::Handle opacity_layer_;
	studio::PasteSpecialPopover paste_special_popover_;
	studio::CyclePopover cycle_popover_;

	sigc::connection conn_refresh_, conn_thumbs_, conn_waves_;
	std::vector<sigc::connection> connections_;

	CanvasInterface& ci() const { return *canvas_view_->canvas_interface(); }
	int frame_now() const { return model_.frame_of_time(ci().get_time()); }
	bool has_thumbs(const Row& row) const { return row.column >= 0 && with_thumbs_.count(row.layer->get_guid()); }
	int height_of(const Row& row) const { return has_thumbs(row) ? kThumbRowH : kRowH; }
	double x_of(int frame) const { return names_w_ + (frame - model_.first_frame())*zoom_ - hadj_->get_value(); }
	int frame_at(double x) const
	{
		const int frame = model_.first_frame() + int(std::floor((x - names_w_ + hadj_->get_value())/zoom_));
		return std::max(model_.first_frame(), std::min(model_.last_frame(), frame));
	}

	int row_at(double y, double* top = nullptr) const
	{
		double row_y = kHeaderH - vadj_->get_value();
		for (int i = 0; y >= kHeaderH && i < int(rows_.size()); ++i) {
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

	void queue_refresh(bool rescan)
	{
		rescan_ = rescan_ || rescan;
		if (!get_mapped() || conn_refresh_.connected())
			return;
		conn_refresh_ = Glib::signal_idle().connect([this]() { refresh(); return false; });
	}

	void refresh()
	{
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

	void update_scroll()
	{
		double height = 0.0;
		for (const Row& row : rows_)
			height += height_of(row);
		const double page_w = std::max(1, area_.get_allocated_width() - names_w_), page_h = std::max(1, area_.get_allocated_height() - kHeaderH);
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
		double y = kHeaderH - vadj_->get_value();
		for (const Row& row : rows_) {
			const int h = height_of(row);
			if (has_thumbs(row) && row.column < model_.column_count() && y + h > kHeaderH && y < area_.get_allocated_height()) {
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

	void draw_keys(const Cairo::RefPtr<Cairo::Context>& cr, const Row& row, double y, int h, const Gdk::RGBA& text, double width)
	{
		std::set<int> frames;
		for (const auto& param : row.layer->dynamic_param_list()) {
			if (param.first == "layer_name" || param.first == "drawing" || param.first == "canvas")
				continue;
			for (const TimePoint& point : param.second->get_times())
				frames.insert(model_.frame_of_time(point.get_time()));
		}
		if (frames.empty())
			return;
		const double size = row.column >= 0 ? 2.8 : 3.8;
		const double center = row.column >= 0 ? y + h - 5.5 : y + h*0.5;

		// Harmony motion-keyframe connecting line between consecutive keyframes
		if (frames.size() >= 2) {
			const double x_first = std::max(double(names_w_), x_of(*frames.begin()) + zoom_*0.5);
			const double x_last  = std::min(width, x_of(*frames.rbegin()) + zoom_*0.5);
			if (x_last > x_first) {
				cr->set_source_rgba(0.10, 0.10, 0.10, 0.72);
				cr->set_line_width(1.6);
				cr->move_to(x_first, center);
				cr->line_to(x_last, center);
				cr->stroke();
				cr->set_line_width(1.0);
			}
		}

		// Classic Harmony black-centered keyframe markers with crisp light outline
		for (int frame : frames) {
			const double x = x_of(frame) + zoom_*0.5;
			if (x < names_w_ - size || x > width + size)
				continue;
			cr->arc(x, center, size, 0.0, 2.0 * M_PI);
			cr->set_source_rgba(0.08, 0.08, 0.08, 0.95);
			cr->fill_preserve();
			set_color(cr, text, row.column >= 0 ? 0.75 : 0.90);
			cr->set_line_width(0.9);
			cr->stroke();
		}
		cr->set_line_width(1.0);
	}

	bool on_area_draw(const Cairo::RefPtr<Cairo::Context>& cr)
	{
		const double width = area_.get_allocated_width(), height = area_.get_allocated_height();
		const Glib::RefPtr<Gtk::StyleContext> style = area_.get_style_context();
		const Gdk::RGBA text = style->get_color(area_.get_state_flags());
		style->render_background(cr, 0, 0, width, height);
		cr->set_line_width(1.0);

		const std::vector<Layer::Handle> selected = selected_layers();
		const int step = zoom_ >= 24.0 ? 1 : zoom_ >= 6.0 ? 5 : 10;

		cr->save();
		cr->rectangle(0, kHeaderH, width, height - kHeaderH);
		cr->clip();
		double y = kHeaderH - vadj_->get_value();
		for (int i = 0; i < int(rows_.size()) && y < height; ++i) {
			const Row& row = rows_[i];
			const int h = height_of(row);
			if (y + h > kHeaderH && (row.column < 0 || row.column < model_.column_count())) {
				// Harmony alternating row shading
				if (i % 2 == 1) {
					cr->set_source_rgba(1.0, 1.0, 1.0, 0.025);
					cr->rectangle(0, y, width, h);
					cr->fill();
				}
				const String color_name = color_of(row);
				const Gdk::RGBA color(color_name.empty() ? kDefaultColor : color_name);
				if (std::find(selected.begin(), selected.end(), row.layer) != selected.end()) {
					cr->set_source_rgba(0.29, 0.56, 0.89, 0.28); // Harmony blue row highlight
					cr->rectangle(0, y, width, h);
					cr->fill();
				}
				cr->save();
				cr->rectangle(names_w_, y, width - names_w_, h);
				cr->clip();
				if (row.column >= 0)
					draw_exposures(cr, row, i, y, h, color, text, width);
				else if (!waves_.empty())
					draw_wave(cr, row, y, h, color, width);
				draw_keys(cr, row, y, h, text, width);
				cr->restore();

				const double x = 4.0 + row.depth*kIndent;
				const double alpha = row.layer->active() ? 1.0 : 0.4;
				if (!color_name.empty()) {
					set_color(cr, color, 0.8);
					cr->rectangle(0, y + 1.0, 3.0, h - 2.0);
					cr->fill();
				}
				set_color(cr, text, alpha);
				if (row.is_group) {
					const double cy = y + h*0.5;
					if (row.is_open) {
						cr->move_to(x + 2.0, cy - 2.5);
						cr->line_to(x + 10.0, cy - 2.5);
						cr->line_to(x + 6.0, cy + 3.5);
					} else {
						cr->move_to(x + 3.5, cy - 4.0);
						cr->line_to(x + 9.5, cy);
						cr->line_to(x + 3.5, cy + 4.0);
					}
					cr->fill();
				}
				// Harmony Eyeball visibility toggle
				{
					const double ex = x + 20.0;
					const double cy = y + h*0.5;
					const bool vis = row.layer->active();
					set_color(cr, text, vis ? 0.88 : 0.28);
					cr->set_line_width(1.15);
					cr->move_to(ex - 5.0, cy);
					cr->curve_to(ex - 2.2, cy - 3.6, ex + 2.2, cy - 3.6, ex + 5.0, cy);
					cr->curve_to(ex + 2.2, cy + 3.6, ex - 2.2, cy + 3.6, ex - 5.0, cy);
					cr->stroke();
					if (vis) {
						cr->arc(ex, cy, 1.8, 0.0, 2.0*M_PI);
						cr->fill();
					} else {
						cr->move_to(ex - 4.2, cy + 3.2);
						cr->line_to(ex + 4.2, cy - 3.2);
						cr->stroke();
					}
					cr->set_line_width(1.0);
				}
				// Lock toggle (padlock) right beside the eyeball
				{
					const bool locked = LayerKeys::is_effectively_locked(row.layer);
					const double lx = x + 31.0;
					const double cy = y + h*0.5;
					if (locked)
						cr->set_source_rgba(0.95, 0.72, 0.28, 0.95);
					else
						set_color(cr, text, 0.25);
					// Shackle
					cr->set_line_width(1.2);
					cr->arc(lx + 3.5, cy - 2.0, 2.4, M_PI, 2.0*M_PI);
					cr->stroke();
					// Lock body
					cr->rectangle(lx + 0.5, cy - 1.5, 6.0, 5.0);
					if (locked)
						cr->fill();
					else
						cr->stroke();
				}
				// Harmony layer-type color badge pill (P=Peg, D=Drawing, S=Sound, C=Camera, E=Effect)
				{
					const String lname = row.layer->get_name();
					char badge = 'L';
					double br = 0.42, bg = 0.48, bb = 0.56;
					if (lname == "sound") {
						badge = 'S'; br = 0.24; bg = 0.72; bb = 0.44;
					} else if (row.column >= 0 || lname == "switch" || lname == "lullaby_drawing_clone") {
						badge = 'D'; br = 0.29; bg = 0.56; bb = 0.89;
					} else if (lname == "lullaby_camera") {
						badge = 'C'; br = 0.88; bg = 0.54; bb = 0.18;
					} else if (row.is_group || lname == "group" || lname == "paste_canvas") {
						badge = 'P'; br = 0.48; bg = 0.36; bb = 0.76;
					} else if (lname.find("blur") != String::npos || lname.find("filter") != String::npos || lname.find("deform") != String::npos || lname.find("color") != String::npos) {
						badge = 'E'; br = 0.24; bg = 0.66; bb = 0.68;
					}
					const double bx = x + 42.0;
					const double by = y + (h - 13.0) * 0.5;
					cr->set_source_rgba(br, bg, bb, alpha * 0.92);
					cr->rectangle(bx, by, 13.0, 13.0);
					cr->fill();
					cr->set_source_rgba(0.96, 0.96, 0.96, alpha);
					cr->select_font_face("Sans", Cairo::FONT_SLANT_NORMAL, Cairo::FONT_WEIGHT_BOLD);
					cr->set_font_size(8.5);
					char bstr[2] = { badge, 0 };
					cr->move_to(bx + 3.2, by + 10.0);
					cr->show_text(bstr);
				}
				set_color(cr, text, alpha);
				draw_text(cr, row.layer->get_non_empty_description(), x + 59.0, y, names_w_ - 46.0 - x - 59.0, h);
				const ValueBase amount = row.layer->get_param("amount");
				if (amount.get_type() == type_real)
					draw_text(cr, strprintf("%d%%", int(std::round(amount.get(Real())*100.0))), names_w_ - 44.0, y, 40.0, h, true);
			}
			set_color(cr, text, 0.12);
			cr->move_to(0, y + h - 0.5);
			cr->line_to(width, y + h - 0.5);
			cr->stroke();
			y += h;
		}
		cr->restore();

		// Header and current frame — Harmony classic red playhead (#D94343) + red scene end bracket
		cr->save();
		cr->set_source_rgba(0.20, 0.20, 0.20, 0.96);
		cr->rectangle(0, 0, names_w_, kHeaderH);
		cr->fill();
		set_color(cr, text, 0.75);
		draw_text(cr, _("Layers"), 8.0, 0.0, names_w_ - 16.0, kHeaderH);
		cr->restore();

		cr->save();
		cr->rectangle(names_w_, 0, width - names_w_, height);
		cr->clip();
		cr->set_source_rgba(0.20, 0.20, 0.20, 0.92);
		cr->rectangle(names_w_, 0, width - names_w_, kHeaderH);
		cr->fill();
		// Harmony red end-of-scene stop bracket on ruler
		{
			const double end_x = std::floor(x_of(model_.last_frame() + 1)) + 0.5;
			if (end_x >= names_w_ && end_x <= width) {
				cr->set_source_rgb(0.85, 0.26, 0.26);
				cr->set_line_width(2.0);
				cr->move_to(end_x - 5.0, 2.0);
				cr->line_to(end_x, 2.0);
				cr->line_to(end_x, kHeaderH - 2.0);
				cr->line_to(end_x - 5.0, kHeaderH - 2.0);
				cr->stroke();
				cr->set_line_width(1.0);
			}
		}
		const int now = frame_now();
		const double px = x_of(now);
		cr->set_source_rgba(0.85, 0.26, 0.26, 0.18);
		cr->rectangle(px, kHeaderH, std::max(2.0, zoom_), height - kHeaderH);
		cr->fill();
		// Crisp red playhead head & vertical needle
		cr->set_source_rgb(0.85, 0.26, 0.26);
		cr->rectangle(px, 0, std::max(6.0, zoom_), kHeaderH - 4.0);
		cr->fill();
		cr->set_line_width(1.5);
		cr->move_to(std::floor(px + std::max(2.0, zoom_) * 0.5) + 0.5, kHeaderH - 4.0);
		cr->line_to(std::floor(px + std::max(2.0, zoom_) * 0.5) + 0.5, height);
		cr->stroke();
		cr->set_line_width(1.0);
		for (int frame = frame_at(names_w_); frame <= frame_at(width); ++frame) {
			const double x = std::floor(x_of(frame)) + 0.5;
			const bool major = frame%step == 0;
			if (!major && zoom_ < 6.0)
				continue;
			set_color(cr, text, major ? 0.5 : 0.2);
			cr->move_to(x, kHeaderH - (major ? 8.0 : 4.0));
			cr->line_to(x, kHeaderH);
			cr->stroke();
			if (major) {
				set_color(cr, text, 0.9);
				draw_text(cr, std::to_string(frame), x + 2.0, 0, 40.0, kHeaderH - 6.0);
			}
		}
		cr->restore();
		set_color(cr, text, 0.3);
		cr->move_to(names_w_ - 0.5, 0);
		cr->line_to(names_w_ - 0.5, height);
		cr->move_to(0, kHeaderH - 0.5);
		cr->line_to(width, kHeaderH - 0.5);
		cr->stroke();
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
		if (event->y < kHeaderH) {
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
			const double x = event->x - 4.0 - row.depth*kIndent;
			if (x < 13.0) {
				if (row.is_group)
					set_open(row.layer, !row.is_open, false);
			} else if (x < 27.0) {
				Action::Handle action = Action::create("LayerActivate");
				action->set_param("canvas", Canvas::Handle(row.layer->get_canvas()));
				action->set_param("canvas_interface", canvas_view_->canvas_interface());
				action->set_param("layer", row.layer);
				action->set_param("new_status", !row.layer->active());
				if (action->is_ready())
					ci().get_instance()->perform_action(action);
			} else if (x < 40.0) {
				LayerKeys::set_layers_locked(canvas_view_->canvas_interface(), { row.layer }, !row.layer->is_hit_locked());
			} else if (event->x > names_w_ - 44.0 && row.layer->get_param("amount").get_type() == type_real) {
				if (LayerKeys::is_effectively_locked(row.layer)) {
					ci().get_ui_interface()->warning(_("The layer is locked. Unlock it before editing."));
					return true;
				}
				opacity_layer_ = row.layer;
				opacity_spin_.set_value(row.layer->get_param("amount").get(Real())*100.0);
				opacity_popover_.set_pointing_to(Gdk::Rectangle(names_w_ - 44, int(top), 40, height_of(row)));
				opacity_popover_.popup();
				opacity_spin_.grab_focus();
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
			double row_y = kHeaderH - vadj_->get_value();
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
			opacity_popover_.set_pointing_to(Gdk::Rectangle(names_w_ - 44, std::max(kHeaderH, int(row_y)), 40, row_h));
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
		return Gdk::Rectangle(x, kHeaderH, 24, kRowH);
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
		opacity_popover_(area_),
		opacity_spin_(Gtk::Adjustment::create(100, 0, 100, 1, 10, 0)),
		paste_special_popover_(area_),
		cycle_popover_(area_)
	{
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
		connections_.push_back(canvas_view_->signal_layer_selection_changed().connect([this]() { area_.queue_draw(); }));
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
