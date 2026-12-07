/* === L U L L A B Y ======================================================= */
/*!	\file gui/python_ui.cpp
**	\brief Native GTK `lullaby.ui` submodule (Dialog, Panel/Cairo, message helpers) for T2.4.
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

#define PY_SSIZE_T_CLEAN
#include <Python.h>

#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "python_ui.h"

#include <cmath>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/checkbutton.h>
#include <gtkmm/comboboxtext.h>
#include <gtkmm/dialog.h>
#include <gtkmm/drawingarea.h>
#include <gtkmm/entry.h>
#include <gtkmm/filechooserdialog.h>
#include <gtkmm/grid.h>
#include <gtkmm/label.h>
#include <gtkmm/scale.h>
#include <gtkmm/window.h>
#include <pangomm/layout.h>

#include <gui/app.h>
#include <gui/localization.h>
#include <gui/mainwindow.h>
#include <synfig/general.h>

using namespace synfig;
using namespace studio;

namespace {

// --- Canvas2D Cairo wrapper passed into Panel.on_draw(ctx, w, h) ------------

struct PyCanvas2DObject
{
	PyObject_HEAD
	Cairo::Context* cr;
	Gtk::DrawingArea* area;
};

extern PyTypeObject PyCanvas2DType;

PyObject* py_c2d_clear(PyCanvas2DObject* self, PyObject* args)
{
	double r = 0.12, g = 0.14, b = 0.16, a = 1.0;
	if (!PyArg_ParseTuple(args, "ddd|d", &r, &g, &b, &a))
		return nullptr;
	if (self->cr) {
		self->cr->set_source_rgba(r, g, b, a);
		self->cr->paint();
	}
	Py_RETURN_NONE;
}

PyObject* py_c2d_set_color(PyCanvas2DObject* self, PyObject* args)
{
	double r = 1.0, g = 1.0, b = 1.0, a = 1.0;
	if (!PyArg_ParseTuple(args, "ddd|d", &r, &g, &b, &a))
		return nullptr;
	if (self->cr)
		self->cr->set_source_rgba(r, g, b, a);
	Py_RETURN_NONE;
}

PyObject* py_c2d_set_line_width(PyCanvas2DObject* self, PyObject* args)
{
	double w = 1.0;
	if (!PyArg_ParseTuple(args, "d", &w))
		return nullptr;
	if (self->cr)
		self->cr->set_line_width(w);
	Py_RETURN_NONE;
}

PyObject* py_c2d_rect(PyCanvas2DObject* self, PyObject* args, PyObject* kwargs)
{
	double x = 0, y = 0, w = 0, h = 0;
	int fill = 1;
	static char* kwlist[] = {
		const_cast<char*>("x"), const_cast<char*>("y"),
		const_cast<char*>("w"), const_cast<char*>("h"),
		const_cast<char*>("fill"), nullptr
	};
	if (!PyArg_ParseTupleAndKeywords(args, kwargs, "dddd|p", kwlist, &x, &y, &w, &h, &fill))
		return nullptr;
	if (self->cr) {
		self->cr->rectangle(x, y, w, h);
		if (fill) self->cr->fill();
		else      self->cr->stroke();
	}
	Py_RETURN_NONE;
}

PyObject* py_c2d_circle(PyCanvas2DObject* self, PyObject* args, PyObject* kwargs)
{
	double cx = 0, cy = 0, r = 4;
	int fill = 1;
	static char* kwlist[] = {
		const_cast<char*>("cx"), const_cast<char*>("cy"),
		const_cast<char*>("r"), const_cast<char*>("fill"), nullptr
	};
	if (!PyArg_ParseTupleAndKeywords(args, kwargs, "ddd|p", kwlist, &cx, &cy, &r, &fill))
		return nullptr;
	if (self->cr) {
		self->cr->arc(cx, cy, r, 0.0, 2.0 * M_PI);
		if (fill) self->cr->fill();
		else      self->cr->stroke();
	}
	Py_RETURN_NONE;
}

PyObject* py_c2d_line(PyCanvas2DObject* self, PyObject* args)
{
	double x1 = 0, y1 = 0, x2 = 0, y2 = 0;
	if (!PyArg_ParseTuple(args, "dddd", &x1, &y1, &x2, &y2))
		return nullptr;
	if (self->cr) {
		self->cr->move_to(x1, y1);
		self->cr->line_to(x2, y2);
		self->cr->stroke();
	}
	Py_RETURN_NONE;
}

PyObject* py_c2d_text(PyCanvas2DObject* self, PyObject* args, PyObject* kwargs)
{
	double x = 0, y = 0, size = 11.0;
	const char* text = "";
	static char* kwlist[] = {
		const_cast<char*>("x"), const_cast<char*>("y"),
		const_cast<char*>("text"), const_cast<char*>("size"), nullptr
	};
	if (!PyArg_ParseTupleAndKeywords(args, kwargs, "dds|d", kwlist, &x, &y, &text, &size))
		return nullptr;
	if (self->cr && self->area) {
		auto layout = self->area->create_pango_layout(text);
		Pango::FontDescription fd;
		fd.set_size(static_cast<int>(size * PANGO_SCALE));
		layout->set_font_description(fd);
		self->cr->move_to(x, y);
		layout->show_in_cairo_context(Cairo::RefPtr<Cairo::Context>(new Cairo::Context(self->cr->cobj(), false)));
	}
	Py_RETURN_NONE;
}

PyMethodDef py_c2d_methods[] = {
	{"clear",          (PyCFunction)py_c2d_clear,          METH_VARARGS,                 "Clear canvas with RGBA"},
	{"set_color",      (PyCFunction)py_c2d_set_color,      METH_VARARGS,                 "Set RGBA drawing color"},
	{"set_line_width", (PyCFunction)py_c2d_set_line_width, METH_VARARGS,                 "Set stroke line width"},
	{"rect",           (PyCFunction)py_c2d_rect,           METH_VARARGS | METH_KEYWORDS, "Draw rectangle"},
	{"circle",         (PyCFunction)py_c2d_circle,         METH_VARARGS | METH_KEYWORDS, "Draw circle"},
	{"line",           (PyCFunction)py_c2d_line,           METH_VARARGS,                 "Draw line segment"},
	{"text",           (PyCFunction)py_c2d_text,           METH_VARARGS | METH_KEYWORDS, "Draw text"},
	{nullptr, nullptr, 0, nullptr}
};

PyTypeObject PyCanvas2DType = {
	PyVarObject_HEAD_INIT(nullptr, 0)
	"lullaby.ui.Canvas2D", sizeof(PyCanvas2DObject), 0,
	nullptr,
	0, nullptr, nullptr, nullptr, nullptr,
	nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
	Py_TPFLAGS_DEFAULT,
	"Cairo 2D drawing context for lullaby.ui.Panel",
	nullptr, nullptr, nullptr, 0, nullptr, nullptr,
	py_c2d_methods,
};

// --- lullaby.ui.Dialog (native GTK modal dialog with live on_change) --------

struct DialogFieldSpec
{
	enum Kind { SLIDER, CHOICE, CHECK, TEXT, FILE };
	Kind kind;
	String key;
	String label;
	double min_val = 0.0;
	double max_val = 100.0;
	double step = 1.0;
	double num_default = 0.0;
	bool bool_default = false;
	String str_default;
	std::vector<String> choices;
	bool file_save = false;
};

struct PyDialogObject
{
	PyObject_HEAD
	String title;
	std::vector<DialogFieldSpec> fields;
	std::map<String, double> num_values;
	std::map<String, bool> bool_values;
	std::map<String, String> str_values;
	PyObject* on_change_cb;
};

extern PyTypeObject PyDialogType;

PyObject* build_dialog_values_dict(const PyDialogObject* self)
{
	PyObject* d = PyDict_New();
	if (!d) return nullptr;
	for (const auto& f : self->fields) {
		PyObject* val = nullptr;
		switch (f.kind) {
		case DialogFieldSpec::SLIDER: {
			auto it = self->num_values.find(f.key);
			val = PyFloat_FromDouble(it != self->num_values.end() ? it->second : f.num_default);
			break;
		}
		case DialogFieldSpec::CHECK: {
			auto it = self->bool_values.find(f.key);
			val = PyBool_FromLong((it != self->bool_values.end() ? it->second : f.bool_default) ? 1 : 0);
			break;
		}
		case DialogFieldSpec::CHOICE:
		case DialogFieldSpec::TEXT:
		case DialogFieldSpec::FILE: {
			auto it = self->str_values.find(f.key);
			const String& s = (it != self->str_values.end()) ? it->second : f.str_default;
			val = PyUnicode_FromStringAndSize(s.data(), static_cast<Py_ssize_t>(s.size()));
			break;
		}
		}
		if (val) {
			PyDict_SetItemString(d, f.key.c_str(), val);
			Py_DECREF(val);
		}
	}
	return d;
}

void fire_dialog_on_change(PyDialogObject* self)
{
	if (!self->on_change_cb || !PyCallable_Check(self->on_change_cb))
		return;
	PyObject* d = build_dialog_values_dict(self);
	if (!d) {
		PyErr_Clear();
		return;
	}
	PyObject* res = PyObject_CallFunctionObjArgs(self->on_change_cb, d, nullptr);
	Py_DECREF(d);
	if (!res) {
		PyErr_Print();
		PyErr_Clear();
	} else {
		Py_DECREF(res);
	}
}

PyObject* py_dialog_new(PyTypeObject* type, PyObject* args, PyObject* kwargs)
{
	const char* title = "Lullaby";
	static char* kwlist[] = {const_cast<char*>("title"), nullptr};
	if (!PyArg_ParseTupleAndKeywords(args, kwargs, "|s", kwlist, &title))
		return nullptr;

	auto* self = reinterpret_cast<PyDialogObject*>(type->tp_alloc(type, 0));
	if (!self) return nullptr;
	new (&self->title) String(title);
	new (&self->fields) std::vector<DialogFieldSpec>();
	new (&self->num_values) std::map<String, double>();
	new (&self->bool_values) std::map<String, bool>();
	new (&self->str_values) std::map<String, String>();
	self->on_change_cb = nullptr;
	return reinterpret_cast<PyObject*>(self);
}

void py_dialog_dealloc(PyDialogObject* self)
{
	Py_XDECREF(self->on_change_cb);
	self->str_values.~map();
	self->bool_values.~map();
	self->num_values.~map();
	self->fields.~vector();
	self->title.~String();
	Py_TYPE(self)->tp_free(reinterpret_cast<PyObject*>(self));
}

PyObject* py_dialog_add_slider(PyDialogObject* self, PyObject* args, PyObject* kwargs)
{
	const char* key = nullptr;
	const char* label = nullptr;
	double min_v = 0.0, max_v = 100.0, def_v = 50.0, step = 1.0;
	static char* kwlist[] = {
		const_cast<char*>("key"), const_cast<char*>("label"),
		const_cast<char*>("min"), const_cast<char*>("max"),
		const_cast<char*>("default"), const_cast<char*>("step"), nullptr
	};
	if (!PyArg_ParseTupleAndKeywords(args, kwargs, "ssddd|d", kwlist, &key, &label, &min_v, &max_v, &def_v, &step))
		return nullptr;

	DialogFieldSpec spec;
	spec.kind = DialogFieldSpec::SLIDER;
	spec.key = key;
	spec.label = label;
	spec.min_val = min_v;
	spec.max_val = max_v;
	spec.num_default = def_v;
	spec.step = step > 0.0 ? step : 1.0;
	self->num_values[spec.key] = def_v;
	self->fields.push_back(std::move(spec));
	Py_INCREF(self);
	return reinterpret_cast<PyObject*>(self);
}

PyObject* py_dialog_add_choice(PyDialogObject* self, PyObject* args, PyObject* kwargs)
{
	const char* key = nullptr;
	const char* label = nullptr;
	PyObject* opts_obj = nullptr;
	const char* def_str = nullptr;
	static char* kwlist[] = {
		const_cast<char*>("key"), const_cast<char*>("label"),
		const_cast<char*>("options"), const_cast<char*>("default"), nullptr
	};
	if (!PyArg_ParseTupleAndKeywords(args, kwargs, "ssO|z", kwlist, &key, &label, &opts_obj, &def_str))
		return nullptr;

	PyObject* seq = PySequence_Fast(opts_obj, "options must be a sequence of strings");
	if (!seq) return nullptr;

	DialogFieldSpec spec;
	spec.kind = DialogFieldSpec::CHOICE;
	spec.key = key;
	spec.label = label;
	const Py_ssize_t n = PySequence_Fast_GET_SIZE(seq);
	for (Py_ssize_t i = 0; i < n; ++i) {
		PyObject* item = PySequence_Fast_GET_ITEM(seq, i);
		const char* s = PyUnicode_AsUTF8(item);
		if (!s) {
			Py_DECREF(seq);
			return nullptr;
		}
		spec.choices.push_back(String(s));
	}
	Py_DECREF(seq);

	spec.str_default = def_str ? String(def_str) : (spec.choices.empty() ? String() : spec.choices.front());
	self->str_values[spec.key] = spec.str_default;
	self->fields.push_back(std::move(spec));
	Py_INCREF(self);
	return reinterpret_cast<PyObject*>(self);
}

PyObject* py_dialog_add_check(PyDialogObject* self, PyObject* args, PyObject* kwargs)
{
	const char* key = nullptr;
	const char* label = nullptr;
	int def_b = 0;
	static char* kwlist[] = {
		const_cast<char*>("key"), const_cast<char*>("label"), const_cast<char*>("default"), nullptr
	};
	if (!PyArg_ParseTupleAndKeywords(args, kwargs, "ss|p", kwlist, &key, &label, &def_b))
		return nullptr;

	DialogFieldSpec spec;
	spec.kind = DialogFieldSpec::CHECK;
	spec.key = key;
	spec.label = label;
	spec.bool_default = (def_b != 0);
	self->bool_values[spec.key] = spec.bool_default;
	self->fields.push_back(std::move(spec));
	Py_INCREF(self);
	return reinterpret_cast<PyObject*>(self);
}

PyObject* py_dialog_add_text(PyDialogObject* self, PyObject* args, PyObject* kwargs)
{
	const char* key = nullptr;
	const char* label = nullptr;
	const char* def_s = "";
	static char* kwlist[] = {
		const_cast<char*>("key"), const_cast<char*>("label"), const_cast<char*>("default"), nullptr
	};
	if (!PyArg_ParseTupleAndKeywords(args, kwargs, "ss|s", kwlist, &key, &label, &def_s))
		return nullptr;

	DialogFieldSpec spec;
	spec.kind = DialogFieldSpec::TEXT;
	spec.key = key;
	spec.label = label;
	spec.str_default = def_s;
	self->str_values[spec.key] = spec.str_default;
	self->fields.push_back(std::move(spec));
	Py_INCREF(self);
	return reinterpret_cast<PyObject*>(self);
}

PyObject* py_dialog_add_file(PyDialogObject* self, PyObject* args, PyObject* kwargs)
{
	const char* key = nullptr;
	const char* label = nullptr;
	int save = 0;
	static char* kwlist[] = {
		const_cast<char*>("key"), const_cast<char*>("label"), const_cast<char*>("save"), nullptr
	};
	if (!PyArg_ParseTupleAndKeywords(args, kwargs, "ss|p", kwlist, &key, &label, &save))
		return nullptr;

	DialogFieldSpec spec;
	spec.kind = DialogFieldSpec::FILE;
	spec.key = key;
	spec.label = label;
	spec.file_save = (save != 0);
	self->str_values[spec.key] = String();
	self->fields.push_back(std::move(spec));
	Py_INCREF(self);
	return reinterpret_cast<PyObject*>(self);
}

PyObject* py_dialog_on_change(PyDialogObject* self, PyObject* args)
{
	PyObject* cb = nullptr;
	if (!PyArg_ParseTuple(args, "O", &cb))
		return nullptr;
	if (cb != Py_None && !PyCallable_Check(cb)) {
		PyErr_SetString(PyExc_TypeError, "on_change callback must be callable");
		return nullptr;
	}
	Py_XDECREF(self->on_change_cb);
	self->on_change_cb = (cb == Py_None) ? nullptr : cb;
	Py_XINCREF(self->on_change_cb);
	Py_INCREF(self);
	return reinterpret_cast<PyObject*>(self);
}

PyObject* py_dialog_values(PyDialogObject* self, PyObject*)
{
	return build_dialog_values_dict(self);
}

PyObject* py_dialog_run(PyDialogObject* self, PyObject*)
{
	Gtk::Dialog dlg(self->title, true);
	if (App::main_window)
		dlg.set_transient_for(*App::main_window);
	dlg.set_default_size(360, -1);
	dlg.add_button(_("_Cancel"), Gtk::RESPONSE_CANCEL);
	dlg.add_button(_("_OK"), Gtk::RESPONSE_OK);
	dlg.set_default_response(Gtk::RESPONSE_OK);

	Gtk::Grid grid;
	grid.set_row_spacing(8);
	grid.set_column_spacing(10);
	grid.set_border_width(12);
	dlg.get_content_area()->pack_start(grid, Gtk::PACK_EXPAND_WIDGET);

	int row = 0;
	for (const auto& f : self->fields) {
		auto* lbl = Gtk::manage(new Gtk::Label(f.label));
		lbl->set_halign(Gtk::ALIGN_END);
		grid.attach(*lbl, 0, row, 1, 1);

		const String key = f.key;
		if (f.kind == DialogFieldSpec::SLIDER) {
			auto* scale = Gtk::manage(new Gtk::Scale(Gtk::ORIENTATION_HORIZONTAL));
			scale->set_range(f.min_val, f.max_val);
			scale->set_increments(f.step, f.step * 10.0);
			scale->set_digits(f.step < 1.0 ? 2 : 0);
			scale->set_value(self->num_values[key]);
			scale->set_hexpand(true);
			scale->set_size_request(200, -1);
			scale->signal_value_changed().connect([self, key, scale]() {
				self->num_values[key] = scale->get_value();
				fire_dialog_on_change(self);
			});
			grid.attach(*scale, 1, row, 1, 1);
		} else if (f.kind == DialogFieldSpec::CHOICE) {
			auto* combo = Gtk::manage(new Gtk::ComboBoxText());
			combo->set_hexpand(true);
			for (const String& opt : f.choices)
				combo->append(opt, opt);
			combo->set_active_id(self->str_values[key]);
			combo->signal_changed().connect([self, key, combo]() {
				self->str_values[key] = combo->get_active_id().raw();
				fire_dialog_on_change(self);
			});
			grid.attach(*combo, 1, row, 1, 1);
		} else if (f.kind == DialogFieldSpec::CHECK) {
			auto* check = Gtk::manage(new Gtk::CheckButton());
			check->set_active(self->bool_values[key]);
			check->signal_toggled().connect([self, key, check]() {
				self->bool_values[key] = check->get_active();
				fire_dialog_on_change(self);
			});
			grid.attach(*check, 1, row, 1, 1);
		} else if (f.kind == DialogFieldSpec::TEXT) {
			auto* entry = Gtk::manage(new Gtk::Entry());
			entry->set_text(self->str_values[key]);
			entry->set_hexpand(true);
			entry->signal_changed().connect([self, key, entry]() {
				self->str_values[key] = entry->get_text().raw();
				fire_dialog_on_change(self);
			});
			grid.attach(*entry, 1, row, 1, 1);
		} else if (f.kind == DialogFieldSpec::FILE) {
			auto* hbox = Gtk::manage(new Gtk::Box(Gtk::ORIENTATION_HORIZONTAL, 4));
			auto* entry = Gtk::manage(new Gtk::Entry());
			entry->set_text(self->str_values[key]);
			entry->set_hexpand(true);
			auto* btn = Gtk::manage(new Gtk::Button(_("Browse...")));
			const bool is_save = f.file_save;
			btn->signal_clicked().connect([self, key, entry, &dlg, is_save]() {
				Gtk::FileChooserDialog fc(
					dlg,
					is_save ? _("Save File") : _("Choose File"),
					is_save ? Gtk::FILE_CHOOSER_ACTION_SAVE : Gtk::FILE_CHOOSER_ACTION_OPEN);
				fc.add_button(_("_Cancel"), Gtk::RESPONSE_CANCEL);
				fc.add_button(is_save ? _("_Save") : _("_Open"), Gtk::RESPONSE_OK);
				if (fc.run() == Gtk::RESPONSE_OK) {
					entry->set_text(fc.get_filename());
					self->str_values[key] = fc.get_filename();
					fire_dialog_on_change(self);
				}
			});
			entry->signal_changed().connect([self, key, entry]() {
				self->str_values[key] = entry->get_text().raw();
				fire_dialog_on_change(self);
			});
			hbox->pack_start(*entry, Gtk::PACK_EXPAND_WIDGET);
			hbox->pack_start(*btn, Gtk::PACK_SHRINK);
			grid.attach(*hbox, 1, row, 1, 1);
		}
		++row;
	}

	dlg.show_all();

	// Fire initial on_change once so live preview reflects default values immediately on open.
	fire_dialog_on_change(self);

	const int resp = dlg.run();
	if (resp == Gtk::RESPONSE_OK)
		return build_dialog_values_dict(self);
	Py_RETURN_NONE;
}

PyMethodDef py_dialog_methods[] = {
	{"add_slider", (PyCFunction)py_dialog_add_slider, METH_VARARGS | METH_KEYWORDS, "Add slider field"},
	{"add_choice", (PyCFunction)py_dialog_add_choice, METH_VARARGS | METH_KEYWORDS, "Add dropdown choice field"},
	{"add_check",  (PyCFunction)py_dialog_add_check,  METH_VARARGS | METH_KEYWORDS, "Add checkbox field"},
	{"add_text",   (PyCFunction)py_dialog_add_text,   METH_VARARGS | METH_KEYWORDS, "Add text field"},
	{"add_file",   (PyCFunction)py_dialog_add_file,   METH_VARARGS | METH_KEYWORDS, "Add file picker field"},
	{"on_change",  (PyCFunction)py_dialog_on_change,  METH_VARARGS,                 "Register live change callback"},
	{"values",     (PyCFunction)py_dialog_values,     METH_NOARGS,                  "Return current field values dict"},
	{"run",        (PyCFunction)py_dialog_run,        METH_NOARGS,                  "Show modal dialog; returns dict or None"},
	{nullptr, nullptr, 0, nullptr}
};

PyTypeObject PyDialogType = {
	PyVarObject_HEAD_INIT(nullptr, 0)
	"lullaby.ui.Dialog", sizeof(PyDialogObject), 0,
	(destructor)py_dialog_dealloc,
	0, nullptr, nullptr, nullptr, nullptr,
	nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
	Py_TPFLAGS_DEFAULT,
	"Native GTK modal dialog with live preview callbacks",
	nullptr, nullptr, nullptr, 0, nullptr, nullptr,
	py_dialog_methods, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, 0, nullptr, nullptr,
	py_dialog_new,
};

// --- lullaby.ui.Panel (modeless custom Cairo drawing panel for plugins / T2.6) ---

class PythonPanelWindow : public Gtk::Window
{
public:
	PyObject* on_draw_cb = nullptr;
	PyObject* on_click_cb = nullptr;
	PyObject* on_drag_cb = nullptr;
	Gtk::DrawingArea area;
	bool dragging = false;

	PythonPanelWindow(const String& title, int w, int h)
	{
		set_title(title);
		set_default_size(w, h);
		if (App::main_window)
			set_transient_for(*App::main_window);

		area.add_events(Gdk::BUTTON_PRESS_MASK | Gdk::BUTTON_RELEASE_MASK | Gdk::POINTER_MOTION_MASK);
		area.signal_draw().connect(sigc::mem_fun(*this, &PythonPanelWindow::handle_draw));
		area.signal_button_press_event().connect(sigc::mem_fun(*this, &PythonPanelWindow::handle_press));
		area.signal_button_release_event().connect(sigc::mem_fun(*this, &PythonPanelWindow::handle_release));
		area.signal_motion_notify_event().connect(sigc::mem_fun(*this, &PythonPanelWindow::handle_motion));
		add(area);
		area.show();
	}

	~PythonPanelWindow() override
	{
		Py_XDECREF(on_draw_cb);
		Py_XDECREF(on_click_cb);
		Py_XDECREF(on_drag_cb);
	}

private:
	bool handle_draw(const Cairo::RefPtr<Cairo::Context>& cr)
	{
		if (!on_draw_cb || !PyCallable_Check(on_draw_cb))
			return true;
		auto* c2d = PyObject_New(PyCanvas2DObject, &PyCanvas2DType);
		if (!c2d) {
			PyErr_Clear();
			return true;
		}
		c2d->cr = cr.operator->();
		c2d->area = &area;
		PyObject* res = PyObject_CallFunction(
			on_draw_cb, "Oii", c2d, area.get_allocated_width(), area.get_allocated_height());
		c2d->cr = nullptr;
		c2d->area = nullptr;
		Py_DECREF(c2d);
		if (!res) {
			PyErr_Print();
			PyErr_Clear();
		} else {
			Py_DECREF(res);
		}
		return true;
	}

	bool handle_press(GdkEventButton* ev)
	{
		if (ev->button == 1)
			dragging = true;
		if (on_click_cb && PyCallable_Check(on_click_cb)) {
			PyObject* res = PyObject_CallFunction(on_click_cb, "ddi", ev->x, ev->y, static_cast<int>(ev->button));
			if (!res) { PyErr_Print(); PyErr_Clear(); }
			else Py_DECREF(res);
		}
		return true;
	}

	bool handle_release(GdkEventButton*)
	{
		dragging = false;
		return true;
	}

	bool handle_motion(GdkEventMotion* ev)
	{
		if (dragging && on_drag_cb && PyCallable_Check(on_drag_cb)) {
			PyObject* res = PyObject_CallFunction(on_drag_cb, "dd", ev->x, ev->y);
			if (!res) { PyErr_Print(); PyErr_Clear(); }
			else Py_DECREF(res);
		}
		return true;
	}
};

struct PyPanelObject
{
	PyObject_HEAD
	std::unique_ptr<PythonPanelWindow> win;
};

extern PyTypeObject PyPanelType;

PyObject* py_panel_new(PyTypeObject* type, PyObject* args, PyObject* kwargs)
{
	const char* title = "Lullaby Panel";
	int w = 480, h = 320;
	static char* kwlist[] = {
		const_cast<char*>("title"), const_cast<char*>("width"), const_cast<char*>("height"), nullptr
	};
	if (!PyArg_ParseTupleAndKeywords(args, kwargs, "|sii", kwlist, &title, &w, &h))
		return nullptr;

	auto* self = reinterpret_cast<PyPanelObject*>(type->tp_alloc(type, 0));
	if (!self) return nullptr;
	new (&self->win) std::unique_ptr<PythonPanelWindow>(new PythonPanelWindow(title, w, h));
	return reinterpret_cast<PyObject*>(self);
}

void py_panel_dealloc(PyPanelObject* self)
{
	self->win.~unique_ptr();
	Py_TYPE(self)->tp_free(reinterpret_cast<PyObject*>(self));
}

PyObject* py_panel_on_draw(PyPanelObject* self, PyObject* args)
{
	PyObject* cb = nullptr;
	if (!PyArg_ParseTuple(args, "O", &cb)) return nullptr;
	if (self->win) {
		Py_XDECREF(self->win->on_draw_cb);
		self->win->on_draw_cb = (cb == Py_None) ? nullptr : cb;
		Py_XINCREF(self->win->on_draw_cb);
	}
	Py_INCREF(self);
	return reinterpret_cast<PyObject*>(self);
}

PyObject* py_panel_on_click(PyPanelObject* self, PyObject* args)
{
	PyObject* cb = nullptr;
	if (!PyArg_ParseTuple(args, "O", &cb)) return nullptr;
	if (self->win) {
		Py_XDECREF(self->win->on_click_cb);
		self->win->on_click_cb = (cb == Py_None) ? nullptr : cb;
		Py_XINCREF(self->win->on_click_cb);
	}
	Py_INCREF(self);
	return reinterpret_cast<PyObject*>(self);
}

PyObject* py_panel_on_drag(PyPanelObject* self, PyObject* args)
{
	PyObject* cb = nullptr;
	if (!PyArg_ParseTuple(args, "O", &cb)) return nullptr;
	if (self->win) {
		Py_XDECREF(self->win->on_drag_cb);
		self->win->on_drag_cb = (cb == Py_None) ? nullptr : cb;
		Py_XINCREF(self->win->on_drag_cb);
	}
	Py_INCREF(self);
	return reinterpret_cast<PyObject*>(self);
}

PyObject* py_panel_show(PyPanelObject* self, PyObject*)
{
	if (self->win) self->win->present();
	Py_RETURN_NONE;
}

PyObject* py_panel_close(PyPanelObject* self, PyObject*)
{
	if (self->win) self->win->hide();
	Py_RETURN_NONE;
}

PyObject* py_panel_redraw(PyPanelObject* self, PyObject*)
{
	if (self->win) self->win->area.queue_draw();
	Py_RETURN_NONE;
}

PyMethodDef py_panel_methods[] = {
	{"on_draw",  (PyCFunction)py_panel_on_draw,  METH_VARARGS, "Set Cairo draw callback(ctx, w, h)"},
	{"on_click", (PyCFunction)py_panel_on_click, METH_VARARGS, "Set mouse click callback(x, y, button)"},
	{"on_drag",  (PyCFunction)py_panel_on_drag,  METH_VARARGS, "Set mouse drag callback(x, y)"},
	{"show",     (PyCFunction)py_panel_show,     METH_NOARGS,  "Show panel window"},
	{"close",    (PyCFunction)py_panel_close,    METH_NOARGS,  "Hide panel window"},
	{"redraw",   (PyCFunction)py_panel_redraw,   METH_NOARGS,  "Request Cairo redraw"},
	{nullptr, nullptr, 0, nullptr}
};

PyTypeObject PyPanelType = {
	PyVarObject_HEAD_INIT(nullptr, 0)
	"lullaby.ui.Panel", sizeof(PyPanelObject), 0,
	(destructor)py_panel_dealloc,
	0, nullptr, nullptr, nullptr, nullptr,
	nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
	Py_TPFLAGS_DEFAULT,
	"Custom Cairo drawing panel for plugins",
	nullptr, nullptr, nullptr, 0, nullptr, nullptr,
	py_panel_methods, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, 0, nullptr, nullptr,
	py_panel_new,
};

// --- Module-level UI helpers ------------------------------------------------

PyObject* py_ui_message(PyObject*, PyObject* args)
{
	const char* title = "Lullaby";
	const char* text = "";
	if (!PyArg_ParseTuple(args, "ss", &title, &text))
		return nullptr;
	App::dialog_message_1b("INFO", title, text, _("Close"));
	Py_RETURN_NONE;
}

PyObject* py_ui_error(PyObject*, PyObject* args)
{
	const char* title = "Error";
	const char* text = "";
	if (!PyArg_ParseTuple(args, "ss", &title, &text))
		return nullptr;
	App::dialog_message_1b("ERROR", title, text, _("Close"));
	Py_RETURN_NONE;
}

PyMethodDef ui_module_methods[] = {
	{"message", py_ui_message, METH_VARARGS, "Show an info message dialog"},
	{"error",   py_ui_error,   METH_VARARGS, "Show an error message dialog"},
	{nullptr, nullptr, 0, nullptr}
};

PyModuleDef ui_module_def = {
	PyModuleDef_HEAD_INIT,
	"lullaby.ui",
	"Native GTK dialogs and Cairo panels for Lullaby plugins",
	-1,
	ui_module_methods,
	nullptr, nullptr, nullptr, nullptr
};

} // anonymous namespace

void
studio::register_python_ui_module(PyObject* lullaby_module)
{
	if (!lullaby_module)
		return;
	if (PyType_Ready(&PyCanvas2DType) < 0) { PyErr_Clear(); return; }
	if (PyType_Ready(&PyDialogType) < 0)   { PyErr_Clear(); return; }
	if (PyType_Ready(&PyPanelType) < 0)    { PyErr_Clear(); return; }

	PyObject* ui_mod = PyModule_Create(&ui_module_def);
	if (!ui_mod) {
		PyErr_Clear();
		return;
	}
	Py_INCREF(&PyCanvas2DType); PyModule_AddObject(ui_mod, "Canvas2D", reinterpret_cast<PyObject*>(&PyCanvas2DType));
	Py_INCREF(&PyDialogType);   PyModule_AddObject(ui_mod, "Dialog",   reinterpret_cast<PyObject*>(&PyDialogType));
	Py_INCREF(&PyPanelType);    PyModule_AddObject(ui_mod, "Panel",    reinterpret_cast<PyObject*>(&PyPanelType));

	// Register in sys.modules as "lullaby.ui" so `import lullaby.ui` works too!
	PyObject* sys_modules = PyImport_GetModuleDict();
	if (sys_modules)
		PyDict_SetItemString(sys_modules, "lullaby.ui", ui_mod);

	PyModule_AddObject(lullaby_module, "ui", ui_mod); // steals ref
}
