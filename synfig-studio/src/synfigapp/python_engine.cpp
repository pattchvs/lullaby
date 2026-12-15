/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/python_engine.cpp
**	\brief Embedded CPython interpreter and live `lullaby` scripting API (T2.4).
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

#include "python_engine.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <memory>
#include <set>
#include <sstream>
#include <vector>

#include <synfig/angle.h>
#include <synfig/bone.h>
#include <synfig/canvas.h>
#include <synfig/color.h>
#include <synfig/filesystem_path.h>
#include <synfig/filesystemnative.h>
#include <synfig/general.h>
#include <synfig/layer.h>
#include <synfig/layers/layer_pastecanvas.h>
#include <synfig/os.h>
#include <synfig/product.h>
#include <synfig/renddesc.h>
#include <synfig/transformation.h>
#include <synfig/valuenode.h>
#include <synfig/valuenodes/valuenode_animated.h>
#include <synfig/valuenodes/valuenode_const.h>
#include <synfig/vector.h>
#include <synfig/waypoint.h>

#include "action.h"
#include "action_system.h"
#include "canvasinterface.h"
#include "instance.h"
#include "nodeviewmodel.h"
#include "selectionmanager.h"
#include "value_desc.h"

using namespace synfig;
using namespace synfigapp;

namespace {

// --- Helpers: time, interpolation, ValueBase <-> PyObject -------------------

float canvas_fps(const Canvas::Handle& canvas)
{
	if (!canvas)
		return 24.0f;
	const float fps = canvas->rend_desc().get_frame_rate();
	return fps > 0.0f ? fps : 24.0f;
}

Time frame_to_time(const Canvas::Handle& canvas, int frame)
{
	return Time(static_cast<double>(frame) / static_cast<double>(canvas_fps(canvas)));
}

int time_to_frame(const Canvas::Handle& canvas, const Time& t)
{
	return static_cast<int>(std::llround(static_cast<double>(t) * static_cast<double>(canvas_fps(canvas))));
}

const char* interpolation_to_str(Interpolation interp)
{
	switch (interp) {
	case INTERPOLATION_TCB:      return "tcb";
	case INTERPOLATION_CONSTANT: return "constant";
	case INTERPOLATION_HALT:     return "halt";
	case INTERPOLATION_LINEAR:   return "linear";
	case INTERPOLATION_MANUAL:   return "manual";
	case INTERPOLATION_CLAMPED:  return "clamped";
	default:                     return "clamped";
	}
}

Interpolation str_to_interpolation(const String& s)
{
	if (s == "constant") return INTERPOLATION_CONSTANT;
	if (s == "linear")   return INTERPOLATION_LINEAR;
	if (s == "halt" || s == "ease") return INTERPOLATION_HALT;
	if (s == "tcb" || s == "auto")  return INTERPOLATION_TCB;
	if (s == "manual")   return INTERPOLATION_MANUAL;
	return INTERPOLATION_CLAMPED;
}

String type_to_name(const Type& t)
{
	if (t == type_real)           return "real";
	if (t == type_integer)        return "integer";
	if (t == type_bool)           return "bool";
	if (t == type_string)         return "string";
	if (t == type_angle)          return "angle";
	if (t == type_time)           return "time";
	if (t == type_vector)         return "vector";
	if (t == type_color)          return "color";
	if (t == type_transformation) return "transformation";
	if (t == type_bone_object)    return "bone_object";
	if (t == type_bline_point)    return "bline_point";
	if (t == type_list)           return "list";
	return t.description.name;
}

PyObject* valuebase_to_py(const ValueBase& v)
{
	if (!v.is_valid())
		Py_RETURN_NONE;
	const Type& t = v.get_type();
	if (t == type_real)
		return PyFloat_FromDouble(static_cast<double>(v.get(Real())));
	if (t == type_integer)
		return PyLong_FromLong(v.get(int()));
	if (t == type_bool)
		return PyBool_FromLong(v.get(bool()) ? 1 : 0);
	if (t == type_string) {
		const String s = v.get(String());
		return PyUnicode_FromStringAndSize(s.data(), static_cast<Py_ssize_t>(s.size()));
	}
	if (t == type_angle)
		return PyFloat_FromDouble(static_cast<double>(Angle::deg(v.get(Angle())).get()));
	if (t == type_time)
		return PyFloat_FromDouble(static_cast<double>(v.get(Time())));
	if (t == type_vector) {
		const Vector vec = v.get(Vector());
		return Py_BuildValue("(dd)", static_cast<double>(vec[0]), static_cast<double>(vec[1]));
	}
	if (t == type_color) {
		const Color c = v.get(Color());
		return Py_BuildValue("(dddd)",
			static_cast<double>(c.get_r()),
			static_cast<double>(c.get_g()),
			static_cast<double>(c.get_b()),
			static_cast<double>(c.get_a()));
	}
	if (t == type_transformation) {
		const Transformation tr = v.get(Transformation());
		PyObject* d = PyDict_New();
		PyObject* off = Py_BuildValue("(dd)", static_cast<double>(tr.offset[0]), static_cast<double>(tr.offset[1]));
		PyObject* ang = PyFloat_FromDouble(static_cast<double>(Angle::deg(tr.angle).get()));
		PyObject* skew = PyFloat_FromDouble(static_cast<double>(Angle::deg(tr.skew_angle).get()));
		PyObject* scl = Py_BuildValue("(dd)", static_cast<double>(tr.scale[0]), static_cast<double>(tr.scale[1]));
		PyDict_SetItemString(d, "offset", off);
		PyDict_SetItemString(d, "angle", ang);
		PyDict_SetItemString(d, "skew_angle", skew);
		PyDict_SetItemString(d, "scale", scl);
		Py_DECREF(off); Py_DECREF(ang); Py_DECREF(skew); Py_DECREF(scl);
		return d;
	}
	if (t == type_bone_object) {
		const Bone b = v.get(Bone());
		PyObject* d = PyDict_New();
		PyObject* name = PyUnicode_FromString(b.get_name().c_str());
		PyObject* orig = Py_BuildValue("(dd)", static_cast<double>(b.get_origin()[0]), static_cast<double>(b.get_origin()[1]));
		PyObject* ang = PyFloat_FromDouble(static_cast<double>(Angle::deg(b.get_angle()).get()));
		PyObject* len = PyFloat_FromDouble(static_cast<double>(b.get_length()));
		PyDict_SetItemString(d, "name", name);
		PyDict_SetItemString(d, "origin", orig);
		PyDict_SetItemString(d, "angle", ang);
		PyDict_SetItemString(d, "length", len);
		Py_DECREF(name); Py_DECREF(orig); Py_DECREF(ang); Py_DECREF(len);
		return d;
	}
	Py_RETURN_NONE;
}

bool py_to_pair_double(PyObject* obj, double& a, double& b)
{
	PyObject* seq = PySequence_Fast(obj, "expected a 2-element sequence");
	if (!seq)
		return false;
	if (PySequence_Fast_GET_SIZE(seq) != 2) {
		Py_DECREF(seq);
		PyErr_SetString(PyExc_ValueError, "expected a 2-element (x, y) sequence");
		return false;
	}
	a = PyFloat_AsDouble(PySequence_Fast_GET_ITEM(seq, 0));
	b = PyFloat_AsDouble(PySequence_Fast_GET_ITEM(seq, 1));
	Py_DECREF(seq);
	return !PyErr_Occurred();
}

bool py_to_valuebase(PyObject* obj, const Type& target_type, ValueBase& out)
{
	if (target_type == type_real) {
		const double d = PyFloat_AsDouble(obj);
		if (PyErr_Occurred()) return false;
		out = ValueBase(Real(d));
		return true;
	}
	if (target_type == type_integer) {
		const long l = PyLong_AsLong(obj);
		if (PyErr_Occurred()) return false;
		out = ValueBase(static_cast<int>(l));
		return true;
	}
	if (target_type == type_bool) {
		const int b = PyObject_IsTrue(obj);
		if (b < 0) return false;
		out = ValueBase(b != 0);
		return true;
	}
	if (target_type == type_string) {
		if (!PyUnicode_Check(obj)) {
			PyErr_SetString(PyExc_TypeError, "expected str for string parameter");
			return false;
		}
		Py_ssize_t len = 0;
		const char* s = PyUnicode_AsUTF8AndSize(obj, &len);
		if (!s) return false;
		out = ValueBase(String(s, static_cast<size_t>(len)));
		return true;
	}
	if (target_type == type_angle) {
		const double deg = PyFloat_AsDouble(obj);
		if (PyErr_Occurred()) return false;
		out = ValueBase(Angle::deg(deg));
		return true;
	}
	if (target_type == type_time) {
		const double sec = PyFloat_AsDouble(obj);
		if (PyErr_Occurred()) return false;
		out = ValueBase(Time(sec));
		return true;
	}
	if (target_type == type_vector) {
		double x = 0.0, y = 0.0;
		if (!py_to_pair_double(obj, x, y)) return false;
		out = ValueBase(Vector(x, y));
		return true;
	}
	if (target_type == type_color) {
		PyObject* seq = PySequence_Fast(obj, "expected (r, g, b[, a]) sequence for color");
		if (!seq) return false;
		const Py_ssize_t n = PySequence_Fast_GET_SIZE(seq);
		if (n != 3 && n != 4) {
			Py_DECREF(seq);
			PyErr_SetString(PyExc_ValueError, "expected 3 or 4 floats for color");
			return false;
		}
		const float r = static_cast<float>(PyFloat_AsDouble(PySequence_Fast_GET_ITEM(seq, 0)));
		const float g = static_cast<float>(PyFloat_AsDouble(PySequence_Fast_GET_ITEM(seq, 1)));
		const float b = static_cast<float>(PyFloat_AsDouble(PySequence_Fast_GET_ITEM(seq, 2)));
		const float a = (n == 4) ? static_cast<float>(PyFloat_AsDouble(PySequence_Fast_GET_ITEM(seq, 3))) : 1.0f;
		Py_DECREF(seq);
		if (PyErr_Occurred()) return false;
		out = ValueBase(Color(r, g, b, a));
		return true;
	}
	if (target_type == type_transformation) {
		if (!PyDict_Check(obj)) {
			PyErr_SetString(PyExc_TypeError, "expected dict for transformation");
			return false;
		}
		Transformation tr;
		if (PyObject* off = PyDict_GetItemString(obj, "offset")) {
			double x = 0.0, y = 0.0;
			if (!py_to_pair_double(off, x, y)) return false;
			tr.offset = Vector(x, y);
		}
		if (PyObject* ang = PyDict_GetItemString(obj, "angle")) {
			const double d = PyFloat_AsDouble(ang);
			if (PyErr_Occurred()) return false;
			tr.angle = Angle::deg(d);
		}
		if (PyObject* skew = PyDict_GetItemString(obj, "skew_angle")) {
			const double d = PyFloat_AsDouble(skew);
			if (PyErr_Occurred()) return false;
			tr.skew_angle = Angle::deg(d);
		}
		if (PyObject* scl = PyDict_GetItemString(obj, "scale")) {
			double sx = 1.0, sy = 1.0;
			if (!py_to_pair_double(scl, sx, sy)) return false;
			tr.scale = Vector(sx, sy);
		}
		out = ValueBase(tr);
		return true;
	}

	PyErr_Format(PyExc_TypeError, "unsupported Synfig parameter type '%s'", type_to_name(target_type).c_str());
	return false;
}

// --- Forward declarations of Python wrapper types ---------------------------

extern PyTypeObject PySceneType;
extern PyTypeObject PyLayerType;
extern PyTypeObject PyParamType;
extern PyTypeObject PyWaypointType;
extern PyTypeObject PyUndoGroupType;

struct PySceneObject
{
	PyObject_HEAD
	etl::loose_handle<CanvasInterface> ci;
};

struct PyLayerObject
{
	PyObject_HEAD
	etl::loose_handle<CanvasInterface> ci;
	Layer::Handle layer;
};

struct PyParamObject
{
	PyObject_HEAD
	etl::loose_handle<CanvasInterface> ci;
	ValueDesc desc;
};

struct PyWaypointObject
{
	PyObject_HEAD
	int frame;
	double time;
	PyObject* value;
	String before;
	String after;
};

struct PyUndoGroupObject
{
	PyObject_HEAD
	etl::loose_handle<CanvasInterface> ci;
	String name;
	std::unique_ptr<Action::PassiveGrouper> grouper;
};

PyObject* make_py_scene(etl::loose_handle<CanvasInterface> ci)
{
	if (!ci)
		Py_RETURN_NONE;
	auto* obj = PyObject_New(PySceneObject, &PySceneType);
	if (!obj) return nullptr;
	new (&obj->ci) etl::loose_handle<CanvasInterface>(ci);
	return reinterpret_cast<PyObject*>(obj);
}

PyObject* make_py_layer(etl::loose_handle<CanvasInterface> ci, const Layer::Handle& layer)
{
	if (!layer)
		Py_RETURN_NONE;
	auto* obj = PyObject_New(PyLayerObject, &PyLayerType);
	if (!obj) return nullptr;
	new (&obj->ci) etl::loose_handle<CanvasInterface>(ci);
	new (&obj->layer) Layer::Handle(layer);
	return reinterpret_cast<PyObject*>(obj);
}

PyObject* make_py_param(etl::loose_handle<CanvasInterface> ci, const ValueDesc& vd)
{
	if (!vd.is_valid())
		Py_RETURN_NONE;
	auto* obj = PyObject_New(PyParamObject, &PyParamType);
	if (!obj) return nullptr;
	new (&obj->ci) etl::loose_handle<CanvasInterface>(ci);
	new (&obj->desc) ValueDesc(vd);
	return reinterpret_cast<PyObject*>(obj);
}

PyObject* make_py_waypoint(int frame, double time, PyObject* py_val, const String& before, const String& after)
{
	auto* obj = PyObject_New(PyWaypointObject, &PyWaypointType);
	if (!obj) {
		Py_XDECREF(py_val);
		return nullptr;
	}
	obj->frame = frame;
	obj->time = time;
	obj->value = py_val; // steals ref
	new (&obj->before) String(before);
	new (&obj->after) String(after);
	return reinterpret_cast<PyObject*>(obj);
}

// --- Waypoint methods & type ------------------------------------------------

void py_waypoint_dealloc(PyWaypointObject* self)
{
	Py_XDECREF(self->value);
	self->before.~String();
	self->after.~String();
	PyObject_Del(self);
}

PyObject* py_waypoint_get_frame(PyWaypointObject* self, void*) { return PyLong_FromLong(self->frame); }
PyObject* py_waypoint_get_time(PyWaypointObject* self, void*)  { return PyFloat_FromDouble(self->time); }
PyObject* py_waypoint_get_value(PyWaypointObject* self, void*)
{
	if (!self->value) Py_RETURN_NONE;
	Py_INCREF(self->value);
	return self->value;
}
PyObject* py_waypoint_get_before(PyWaypointObject* self, void*) { return PyUnicode_FromString(self->before.c_str()); }
PyObject* py_waypoint_get_after(PyWaypointObject* self, void*)  { return PyUnicode_FromString(self->after.c_str()); }

PyObject* py_waypoint_repr(PyWaypointObject* self)
{
	PyObject* val_repr = self->value ? PyObject_Repr(self->value) : PyUnicode_FromString("None");
	if (!val_repr) return nullptr;
	PyObject* res = PyUnicode_FromFormat("Waypoint(frame=%d, value=%U, before='%s', after='%s')",
		self->frame, val_repr, self->before.c_str(), self->after.c_str());
	Py_DECREF(val_repr);
	return res;
}

PyGetSetDef py_waypoint_getset[] = {
	{"frame",  (getter)py_waypoint_get_frame,  nullptr, "Frame number", nullptr},
	{"time",   (getter)py_waypoint_get_time,   nullptr, "Time in seconds", nullptr},
	{"value",  (getter)py_waypoint_get_value,  nullptr, "Waypoint value", nullptr},
	{"before", (getter)py_waypoint_get_before, nullptr, "Before interpolation", nullptr},
	{"after",  (getter)py_waypoint_get_after,  nullptr, "After interpolation", nullptr},
	{nullptr, nullptr, nullptr, nullptr, nullptr}
};

PyTypeObject PyWaypointType = {
	PyVarObject_HEAD_INIT(nullptr, 0)
	"lullaby.Waypoint", sizeof(PyWaypointObject), 0,
	(destructor)py_waypoint_dealloc,
	0, nullptr, nullptr, nullptr,
	(reprfunc)py_waypoint_repr,
	nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
	Py_TPFLAGS_DEFAULT,
	"Waypoint on an animated parameter",
	nullptr, nullptr, nullptr, 0, nullptr, nullptr,
	nullptr, nullptr, py_waypoint_getset,
};

// --- UndoGroup context manager ----------------------------------------------

void py_undogroup_dealloc(PyUndoGroupObject* self)
{
	self->grouper.~unique_ptr();
	self->name.~String();
	self->ci.~loose_handle();
	PyObject_Del(self);
}

PyObject* py_undogroup_enter(PyUndoGroupObject* self, PyObject*)
{
	if (!self->ci || !self->ci->get_instance()) {
		PyErr_SetString(PyExc_RuntimeError, "scene is no longer active");
		return nullptr;
	}
	self->grouper.reset(new Action::PassiveGrouper(self->ci->get_instance().get(), self->name));
	Py_INCREF(self);
	return reinterpret_cast<PyObject*>(self);
}

PyObject* py_undogroup_exit(PyUndoGroupObject* self, PyObject* args)
{
	PyObject *exc_type = nullptr, *exc_val = nullptr, *exc_tb = nullptr;
	if (!PyArg_ParseTuple(args, "OOO", &exc_type, &exc_val, &exc_tb))
		return nullptr;
	if (self->grouper) {
		if (exc_type != Py_None)
			self->grouper->cancel();
		self->grouper.reset();
	}
	Py_RETURN_FALSE;
}

PyObject* py_undogroup_cancel(PyUndoGroupObject* self, PyObject*)
{
	if (self->grouper)
		self->grouper->cancel();
	Py_RETURN_NONE;
}

PyMethodDef py_undogroup_methods[] = {
	{"__enter__", (PyCFunction)py_undogroup_enter, METH_NOARGS, "Enter undo group"},
	{"__exit__",  (PyCFunction)py_undogroup_exit,  METH_VARARGS, "Exit undo group"},
	{"cancel",    (PyCFunction)py_undogroup_cancel, METH_NOARGS, "Cancel undo group"},
	{nullptr, nullptr, 0, nullptr}
};

PyTypeObject PyUndoGroupType = {
	PyVarObject_HEAD_INIT(nullptr, 0)
	"lullaby.UndoGroup", sizeof(PyUndoGroupObject), 0,
	(destructor)py_undogroup_dealloc,
	0, nullptr, nullptr, nullptr, nullptr,
	nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
	Py_TPFLAGS_DEFAULT,
	"Undo transaction group backed by PassiveGrouper",
	nullptr, nullptr, nullptr, 0, nullptr, nullptr,
	py_undogroup_methods,
};

// --- Param (ValueDesc) helpers & methods ------------------------------------

ValueNode_Animated::Handle ensure_param_animated(
	etl::loose_handle<CanvasInterface> ci,
	ValueDesc& desc)
{
	if (!ci || !ci->get_instance() || !ci->get_canvas())
		return ValueNode_Animated::Handle();

	if (desc.is_value_node()) {
		if (auto anim = ValueNode_Animated::Handle::cast_dynamic(desc.get_value_node()))
			return anim;
	}

	Canvas::Handle canvas = ci->get_canvas();
	auto instance = ci->get_instance();
	const Time seed_t = canvas->rend_desc().get_time_start();
	const ValueBase initial_val = desc.get_value(seed_t);
	if (!initial_val.is_valid())
		return ValueNode_Animated::Handle();

	ValueNode_Animated::Handle anim = ValueNode_Animated::create(initial_val, seed_t);
	if (!anim)
		return ValueNode_Animated::Handle();

	if (desc.parent_is_layer()) {
		Action::Handle act = Action::create("LayerParamConnect");
		if (!act) return ValueNode_Animated::Handle();
		act->set_param("canvas", canvas);
		act->set_param("canvas_interface", ci);
		act->set_param("layer", desc.get_layer());
		act->set_param("param", desc.get_param_name());
		act->set_param("value_node", ValueNode::Handle(anim));
		if (!act->is_ready() || !instance->perform_action(act))
			return ValueNode_Animated::Handle();
		return anim;
	}

	if (desc.parent_is_linkable_value_node()) {
		Action::Handle act = Action::create("ValueNodeLinkConnect");
		if (!act) return ValueNode_Animated::Handle();
		act->set_param("canvas", canvas);
		act->set_param("canvas_interface", ci);
		act->set_param("parent_value_node", ValueNode::Handle(desc.get_parent_value_node()));
		act->set_param("index", desc.get_index());
		act->set_param("value_node", ValueNode::Handle(anim));
		if (!act->is_ready() || !instance->perform_action(act))
			return ValueNode_Animated::Handle();
		return anim;
	}

	return ValueNode_Animated::Handle();
}

void py_param_dealloc(PyParamObject* self)
{
	self->desc.~ValueDesc();
	self->ci.~loose_handle();
	PyObject_Del(self);
}

PyObject* py_param_get_name(PyParamObject* self, void*)
{
	const String n = self->desc.get_name();
	return PyUnicode_FromStringAndSize(n.data(), static_cast<Py_ssize_t>(n.size()));
}

PyObject* py_param_get_type(PyParamObject* self, void*)
{
	const String t = type_to_name(self->desc.get_value_type());
	return PyUnicode_FromStringAndSize(t.data(), static_cast<Py_ssize_t>(t.size()));
}

PyObject* py_param_get_is_animated(PyParamObject* self, void*)
{
	const bool anim = self->desc.is_value_node()
		&& static_cast<bool>(ValueNode_Animated::Handle::cast_dynamic(self->desc.get_value_node()));
	return PyBool_FromLong(anim ? 1 : 0);
}

PyObject* py_param_get_is_constant(PyParamObject* self, void*)
{
	const bool c = self->desc.is_const()
		|| (self->desc.is_value_node()
		    && static_cast<bool>(ValueNode_Const::Handle::cast_dynamic(self->desc.get_value_node())));
	return PyBool_FromLong(c ? 1 : 0);
}

PyObject* py_param_get_is_exported(PyParamObject* self, void*)
{
	return PyBool_FromLong(self->desc.is_exported() ? 1 : 0);
}

PyObject* py_param_get_vn_type(PyParamObject* self, void*)
{
	if (self->desc.is_value_node() && self->desc.get_value_node()) {
		const String n = self->desc.get_value_node()->get_name();
		return PyUnicode_FromStringAndSize(n.data(), static_cast<Py_ssize_t>(n.size()));
	}
	return PyUnicode_FromString("static");
}

PyObject* py_param_value(PyParamObject* self, PyObject* args, PyObject* kwargs)
{
	PyObject* frame_obj = Py_None;
	static char* kwlist[] = {const_cast<char*>("frame"), nullptr};
	if (!PyArg_ParseTupleAndKeywords(args, kwargs, "|O", kwlist, &frame_obj))
		return nullptr;
	if (!self->ci || !self->ci->get_canvas()) {
		PyErr_SetString(PyExc_RuntimeError, "scene is no longer active");
		return nullptr;
	}
	Time t = self->ci->get_time();
	if (frame_obj != Py_None) {
		const long f = PyLong_AsLong(frame_obj);
		if (PyErr_Occurred()) return nullptr;
		t = frame_to_time(self->ci->get_canvas(), static_cast<int>(f));
	}
	return valuebase_to_py(self->desc.get_value(t));
}

PyObject* py_param_set(PyParamObject* self, PyObject* args, PyObject* kwargs)
{
	PyObject* val_obj = nullptr;
	PyObject* frame_obj = Py_None;
	static char* kwlist[] = {const_cast<char*>("value"), const_cast<char*>("frame"), nullptr};
	if (!PyArg_ParseTupleAndKeywords(args, kwargs, "O|O", kwlist, &val_obj, &frame_obj))
		return nullptr;
	if (!self->ci || !self->ci->get_canvas() || !self->ci->get_instance()) {
		PyErr_SetString(PyExc_RuntimeError, "scene is no longer active");
		return nullptr;
	}
	ValueBase vb;
	if (!py_to_valuebase(val_obj, self->desc.get_value_type(), vb))
		return nullptr;

	Time t = self->ci->get_time();
	if (frame_obj != Py_None) {
		const long f = PyLong_AsLong(frame_obj);
		if (PyErr_Occurred()) return nullptr;
		t = frame_to_time(self->ci->get_canvas(), static_cast<int>(f));
	}

	Action::Handle act = Action::create("ValueDescSet");
	if (!act) {
		PyErr_SetString(PyExc_RuntimeError, "ValueDescSet action not available");
		return nullptr;
	}
	act->set_param("canvas", self->ci->get_canvas());
	act->set_param("canvas_interface", self->ci);
	act->set_param("value_desc", self->desc);
	act->set_param("new_value", vb);
	act->set_param("time", t);
	const bool ok = act->is_ready() && self->ci->get_instance()->perform_action(act);
	return PyBool_FromLong(ok ? 1 : 0);
}

PyObject* py_param_waypoints(PyParamObject* self, PyObject*)
{
	PyObject* list = PyList_New(0);
	if (!list) return nullptr;
	if (!self->ci || !self->ci->get_canvas() || !self->desc.is_value_node())
		return list;

	auto anim = ValueNode_Animated::Handle::cast_dynamic(self->desc.get_value_node());
	if (!anim)
		return list;

	Canvas::Handle canvas = self->ci->get_canvas();
	std::vector<Waypoint> wps(anim->waypoint_list().begin(), anim->waypoint_list().end());
	std::sort(wps.begin(), wps.end(), [](const Waypoint& a, const Waypoint& b) {
		return a.get_time() < b.get_time();
	});

	for (const auto& wp : wps) {
		const int f = time_to_frame(canvas, wp.get_time());
		PyObject* val = valuebase_to_py(wp.get_value(wp.get_time()));
		if (!val) {
			Py_DECREF(list);
			return nullptr;
		}
		PyObject* py_wp = make_py_waypoint(
			f,
			static_cast<double>(wp.get_time()),
			val,
			interpolation_to_str(wp.get_before()),
			interpolation_to_str(wp.get_after()));
		if (!py_wp) {
			Py_DECREF(list);
			return nullptr;
		}
		PyList_Append(list, py_wp);
		Py_DECREF(py_wp);
	}
	return list;
}

PyObject* py_param_set_waypoint(PyParamObject* self, PyObject* args, PyObject* kwargs)
{
	int frame = 0;
	PyObject* val_obj = nullptr;
	const char* before_str = "clamped";
	const char* after_str = "clamped";
	static char* kwlist[] = {
		const_cast<char*>("frame"),
		const_cast<char*>("value"),
		const_cast<char*>("before"),
		const_cast<char*>("after"),
		nullptr
	};
	if (!PyArg_ParseTupleAndKeywords(args, kwargs, "iO|ss", kwlist, &frame, &val_obj, &before_str, &after_str))
		return nullptr;
	if (!self->ci || !self->ci->get_canvas() || !self->ci->get_instance()) {
		PyErr_SetString(PyExc_RuntimeError, "scene is no longer active");
		return nullptr;
	}

	ValueBase vb;
	if (!py_to_valuebase(val_obj, self->desc.get_value_type(), vb))
		return nullptr;

	Canvas::Handle canvas = self->ci->get_canvas();
	auto instance = self->ci->get_instance();
	ValueNode_Animated::Handle anim = ensure_param_animated(self->ci, self->desc);
	if (!anim) {
		PyErr_SetString(PyExc_RuntimeError, "cannot animate this parameter");
		return nullptr;
	}

	const Time t = frame_to_time(canvas, frame);
	const Interpolation before = str_to_interpolation(before_str);
	const Interpolation after = str_to_interpolation(after_str);

	for (const auto& existing : anim->waypoint_list()) {
		if (time_to_frame(canvas, existing.get_time()) == frame) {
			Waypoint updated(existing);
			updated.set_time(t);
			updated.set_value(vb);
			updated.set_before(before);
			updated.set_after(after);

			Action::Handle act = Action::create("WaypointSet");
			if (!act) Py_RETURN_FALSE;
			act->set_param("canvas", canvas);
			act->set_param("canvas_interface", self->ci);
			act->set_param("value_node", ValueNode::Handle(anim));
			act->set_param("waypoint", updated);
			const bool ok = act->is_ready() && instance->perform_action(act);
			return PyBool_FromLong(ok ? 1 : 0);
		}
	}

	Waypoint wp(vb, t);
	wp.set_before(before);
	wp.set_after(after);
	Action::Handle act = Action::create("WaypointAdd");
	if (!act) Py_RETURN_FALSE;
	act->set_param("canvas", canvas);
	act->set_param("canvas_interface", self->ci);
	act->set_param("value_node", ValueNode::Handle(anim));
	act->set_param("waypoint", wp);
	const bool ok = act->is_ready() && instance->perform_action(act);
	return PyBool_FromLong(ok ? 1 : 0);
}

PyObject* py_param_remove_waypoint(PyParamObject* self, PyObject* args)
{
	int frame = 0;
	if (!PyArg_ParseTuple(args, "i", &frame))
		return nullptr;
	if (!self->ci || !self->ci->get_canvas() || !self->ci->get_instance()) {
		PyErr_SetString(PyExc_RuntimeError, "scene is no longer active");
		return nullptr;
	}
	if (!self->desc.is_value_node())
		Py_RETURN_FALSE;
	auto anim = ValueNode_Animated::Handle::cast_dynamic(self->desc.get_value_node());
	if (!anim)
		Py_RETURN_FALSE;

	Canvas::Handle canvas = self->ci->get_canvas();
	for (const auto& existing : anim->waypoint_list()) {
		if (time_to_frame(canvas, existing.get_time()) == frame) {
			Action::Handle act = Action::create("WaypointRemove");
			if (!act) Py_RETURN_FALSE;
			act->set_param("canvas", canvas);
			act->set_param("canvas_interface", self->ci);
			act->set_param("value_node", ValueNode::Handle(anim));
			act->set_param("waypoint", existing);
			const bool ok = act->is_ready() && self->ci->get_instance()->perform_action(act);
			return PyBool_FromLong(ok ? 1 : 0);
		}
	}
	Py_RETURN_FALSE;
}

PyObject* py_param_links(PyParamObject* self, PyObject*)
{
	PyObject* list = PyList_New(0);
	if (!list) return nullptr;
	if (!self->desc.is_value_node())
		return list;
	auto linkable = LinkableValueNode::Handle::cast_dynamic(self->desc.get_value_node());
	if (!linkable)
		return list;
	const int n = linkable->link_count();
	for (int i = 0; i < n; ++i) {
		ValueDesc child_vd(linkable, i);
		PyObject* item = make_py_param(self->ci, child_vd);
		if (!item) {
			Py_DECREF(list);
			return nullptr;
		}
		PyList_Append(list, item);
		Py_DECREF(item);
	}
	return list;
}

PyObject* py_param_convert(PyParamObject* self, PyObject* args)
{
	const char* conv_type = nullptr;
	if (!PyArg_ParseTuple(args, "s", &conv_type))
		return nullptr;
	if (!self->ci || !self->ci->get_canvas() || !self->ci->get_instance()) {
		PyErr_SetString(PyExc_RuntimeError, "scene is no longer active");
		return nullptr;
	}
	Action::Handle act = Action::create("ValueDescConvert");
	if (!act) Py_RETURN_FALSE;
	act->set_param("canvas", self->ci->get_canvas());
	act->set_param("canvas_interface", self->ci);
	act->set_param("value_desc", self->desc);
	act->set_param("type", String(conv_type));
	const bool ok = act->is_ready() && self->ci->get_instance()->perform_action(act);
	return PyBool_FromLong(ok ? 1 : 0);
}

PyObject* py_param_disconnect(PyParamObject* self, PyObject*)
{
	if (!self->ci || !self->ci->get_canvas() || !self->ci->get_instance()) {
		PyErr_SetString(PyExc_RuntimeError, "scene is no longer active");
		return nullptr;
	}
	Action::Handle act = Action::create("ValueDescDisconnect");
	if (!act) Py_RETURN_FALSE;
	act->set_param("canvas", self->ci->get_canvas());
	act->set_param("canvas_interface", self->ci);
	act->set_param("value_desc", self->desc);
	act->set_param("time", self->ci->get_time());
	const bool ok = act->is_ready() && self->ci->get_instance()->perform_action(act);
	return PyBool_FromLong(ok ? 1 : 0);
}

PyObject* py_param_export(PyParamObject* self, PyObject* args)
{
	const char* export_id = nullptr;
	if (!PyArg_ParseTuple(args, "s", &export_id))
		return nullptr;
	if (!self->ci || !self->ci->get_canvas() || !self->ci->get_instance()) {
		PyErr_SetString(PyExc_RuntimeError, "scene is no longer active");
		return nullptr;
	}
	Action::Handle act = Action::create("ValueDescExport");
	if (!act) Py_RETURN_FALSE;
	act->set_param("canvas", self->ci->get_canvas());
	act->set_param("canvas_interface", self->ci);
	act->set_param("value_desc", self->desc);
	act->set_param("name", String(export_id));
	const bool ok = act->is_ready() && self->ci->get_instance()->perform_action(act);
	return PyBool_FromLong(ok ? 1 : 0);
}

PyObject* py_param_repr(PyParamObject* self)
{
	return PyUnicode_FromFormat("Param('%s', type='%s')",
		self->desc.get_name().c_str(),
		type_to_name(self->desc.get_value_type()).c_str());
}

PyGetSetDef py_param_getset[] = {
	{"name",            (getter)py_param_get_name,        nullptr, "Parameter name", nullptr},
	{"type",            (getter)py_param_get_type,        nullptr, "Parameter value type", nullptr},
	{"is_animated",     (getter)py_param_get_is_animated, nullptr, "True if ValueNode_Animated", nullptr},
	{"is_constant",     (getter)py_param_get_is_constant, nullptr, "True if static/const", nullptr},
	{"is_exported",     (getter)py_param_get_is_exported, nullptr, "True if exported in Library", nullptr},
	{"value_node_type", (getter)py_param_get_vn_type,     nullptr, "Underlying ValueNode name", nullptr},
	{nullptr, nullptr, nullptr, nullptr, nullptr}
};

PyMethodDef py_param_methods[] = {
	{"value",           (PyCFunction)py_param_value,           METH_VARARGS | METH_KEYWORDS, "Evaluate parameter value"},
	{"set",             (PyCFunction)py_param_set,             METH_VARARGS | METH_KEYWORDS, "Set parameter value via Undo action"},
	{"waypoints",       (PyCFunction)py_param_waypoints,       METH_NOARGS,                  "List waypoints if animated"},
	{"set_waypoint",    (PyCFunction)py_param_set_waypoint,    METH_VARARGS | METH_KEYWORDS, "Add or update waypoint via Undo action"},
	{"remove_waypoint", (PyCFunction)py_param_remove_waypoint, METH_VARARGS,                 "Remove waypoint at frame via Undo action"},
	{"links",           (PyCFunction)py_param_links,           METH_NOARGS,                  "Return child linked Params"},
	{"convert",         (PyCFunction)py_param_convert,         METH_VARARGS,                 "Convert parameter to converter type"},
	{"disconnect",      (PyCFunction)py_param_disconnect,      METH_NOARGS,                  "Disconnect ValueNode"},
	{"export",          (PyCFunction)py_param_export,          METH_VARARGS,                 "Export parameter to Library"},
	{nullptr, nullptr, 0, nullptr}
};

PyTypeObject PyParamType = {
	PyVarObject_HEAD_INIT(nullptr, 0)
	"lullaby.Param", sizeof(PyParamObject), 0,
	(destructor)py_param_dealloc,
	0, nullptr, nullptr, nullptr,
	(reprfunc)py_param_repr,
	nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
	Py_TPFLAGS_DEFAULT,
	"Layer parameter or ValueNode link (ValueDesc)",
	nullptr, nullptr, nullptr, 0, nullptr, nullptr,
	py_param_methods, nullptr, py_param_getset,
};

// --- Layer methods & type ---------------------------------------------------

void py_layer_dealloc(PyLayerObject* self)
{
	self->layer.~handle();
	self->ci.~loose_handle();
	PyObject_Del(self);
}

PyObject* py_layer_get_name(PyLayerObject* self, void*)
{
	const String d = self->layer ? self->layer->get_description() : String();
	return PyUnicode_FromStringAndSize(d.data(), static_cast<Py_ssize_t>(d.size()));
}

int py_layer_set_name(PyLayerObject* self, PyObject* value, void*)
{
	if (!value || !PyUnicode_Check(value)) {
		PyErr_SetString(PyExc_TypeError, "layer.name must be a str");
		return -1;
	}
	if (!self->ci || !self->ci->get_canvas() || !self->ci->get_instance() || !self->layer) {
		PyErr_SetString(PyExc_RuntimeError, "layer/scene is no longer active");
		return -1;
	}
	const char* s = PyUnicode_AsUTF8(value);
	if (!s) return -1;
	Action::Handle act = Action::create("LayerSetDesc");
	if (!act) return -1;
	act->set_param("canvas", self->ci->get_canvas());
	act->set_param("canvas_interface", self->ci);
	act->set_param("layer", self->layer);
	act->set_param("new_description", String(s));
	return (act->is_ready() && self->ci->get_instance()->perform_action(act)) ? 0 : -1;
}

PyObject* py_layer_get_type(PyLayerObject* self, void*)
{
	const String t = self->layer ? self->layer->get_name() : String();
	return PyUnicode_FromStringAndSize(t.data(), static_cast<Py_ssize_t>(t.size()));
}

PyObject* py_layer_get_active(PyLayerObject* self, void*)
{
	return PyBool_FromLong((self->layer && self->layer->active()) ? 1 : 0);
}

int py_layer_set_active(PyLayerObject* self, PyObject* value, void*)
{
	if (!value) return -1;
	const int b = PyObject_IsTrue(value);
	if (b < 0) return -1;
	if (!self->ci || !self->ci->get_canvas() || !self->ci->get_instance() || !self->layer) {
		PyErr_SetString(PyExc_RuntimeError, "layer/scene is no longer active");
		return -1;
	}
	Action::Handle act = Action::create("LayerActivate");
	if (!act) return -1;
	act->set_param("canvas", self->ci->get_canvas());
	act->set_param("canvas_interface", self->ci);
	act->set_param("layer", self->layer);
	act->set_param("new_status", b != 0);
	return (act->is_ready() && self->ci->get_instance()->perform_action(act)) ? 0 : -1;
}

PyObject* py_layer_get_params(PyLayerObject* self, void*)
{
	PyObject* list = PyList_New(0);
	if (!list || !self->layer) return list;
	for (const auto& desc : self->layer->get_param_vocab()) {
		PyObject* s = PyUnicode_FromString(desc.get_name().c_str());
		PyList_Append(list, s);
		Py_DECREF(s);
	}
	return list;
}

PyObject* py_layer_get_children(PyLayerObject* self, void*)
{
	PyObject* list = PyList_New(0);
	if (!list || !self->layer) return list;
	if (auto pc = etl::handle<Layer_PasteCanvas>::cast_dynamic(self->layer)) {
		if (Canvas::Handle sub = pc->get_sub_canvas()) {
			for (auto it = sub->begin(); it != sub->end(); ++it) {
				if (!*it) continue;
				PyObject* item = make_py_layer(self->ci, *it);
				PyList_Append(list, item);
				Py_DECREF(item);
			}
		}
	}
	return list;
}

PyObject* py_layer_param(PyLayerObject* self, PyObject* args)
{
	const char* pname = nullptr;
	if (!PyArg_ParseTuple(args, "s", &pname))
		return nullptr;
	if (!self->layer)
		Py_RETURN_NONE;
	// Verify parameter exists in vocab
	bool found = false;
	for (const auto& desc : self->layer->get_param_vocab()) {
		if (desc.get_name() == pname) {
			found = true;
			break;
		}
	}
	if (!found) {
		PyErr_Format(PyExc_KeyError, "layer '%s' has no parameter '%s'",
			self->layer->get_description().c_str(), pname);
		return nullptr;
	}
	return make_py_param(self->ci, ValueDesc(self->layer, String(pname)));
}

PyObject* py_layer_repr(PyLayerObject* self)
{
	if (!self->layer)
		return PyUnicode_FromString("Layer(<null>)");
	return PyUnicode_FromFormat("Layer('%s', type='%s')",
		self->layer->get_description().c_str(),
		self->layer->get_name().c_str());
}

PyGetSetDef py_layer_getset[] = {
	{"name",     (getter)py_layer_get_name,     (setter)py_layer_set_name,   "Layer description", nullptr},
	{"type",     (getter)py_layer_get_type,     nullptr,                     "Layer internal type name", nullptr},
	{"active",   (getter)py_layer_get_active,   (setter)py_layer_set_active, "Layer visibility", nullptr},
	{"params",   (getter)py_layer_get_params,   nullptr,                     "Parameter names", nullptr},
	{"children", (getter)py_layer_get_children, nullptr,                     "Child layers (if Group/Switch/NodeGraph)", nullptr},
	{nullptr, nullptr, nullptr, nullptr, nullptr}
};

PyMethodDef py_layer_methods[] = {
	{"param", (PyCFunction)py_layer_param, METH_VARARGS, "Get Param wrapper by name"},
	{nullptr, nullptr, 0, nullptr}
};

PyTypeObject PyLayerType = {
	PyVarObject_HEAD_INIT(nullptr, 0)
	"lullaby.Layer", sizeof(PyLayerObject), 0,
	(destructor)py_layer_dealloc,
	0, nullptr, nullptr, nullptr,
	(reprfunc)py_layer_repr,
	nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
	Py_TPFLAGS_DEFAULT,
	"Scene layer handle",
	nullptr, nullptr, nullptr, 0, nullptr, nullptr,
	py_layer_methods, nullptr, py_layer_getset,
};

// --- Scene methods & type ---------------------------------------------------

void py_scene_dealloc(PySceneObject* self)
{
	self->ci.~loose_handle();
	PyObject_Del(self);
}

PyObject* py_scene_get_name(PySceneObject* self, void*)
{
	const String n = (self->ci && self->ci->get_canvas()) ? self->ci->get_canvas()->get_name() : String();
	return PyUnicode_FromStringAndSize(n.data(), static_cast<Py_ssize_t>(n.size()));
}

PyObject* py_scene_get_fps(PySceneObject* self, void*)
{
	return PyFloat_FromDouble(static_cast<double>(canvas_fps(self->ci ? self->ci->get_canvas() : Canvas::Handle())));
}

PyObject* py_scene_get_frame(PySceneObject* self, void*)
{
	if (!self->ci || !self->ci->get_canvas()) return PyLong_FromLong(0);
	return PyLong_FromLong(time_to_frame(self->ci->get_canvas(), self->ci->get_time()));
}

PyObject* py_scene_get_time(PySceneObject* self, void*)
{
	if (!self->ci) return PyFloat_FromDouble(0.0);
	return PyFloat_FromDouble(static_cast<double>(self->ci->get_time()));
}

PyObject* py_scene_get_start_frame(PySceneObject* self, void*)
{
	if (!self->ci || !self->ci->get_canvas()) return PyLong_FromLong(0);
	Canvas::Handle c = self->ci->get_canvas();
	return PyLong_FromLong(time_to_frame(c, c->rend_desc().get_time_start()));
}

PyObject* py_scene_get_end_frame(PySceneObject* self, void*)
{
	if (!self->ci || !self->ci->get_canvas()) return PyLong_FromLong(0);
	Canvas::Handle c = self->ci->get_canvas();
	return PyLong_FromLong(time_to_frame(c, c->rend_desc().get_time_end()));
}

PyObject* py_scene_get_layers(PySceneObject* self, void*)
{
	PyObject* list = PyList_New(0);
	if (!list || !self->ci || !self->ci->get_canvas()) return list;
	Canvas::Handle c = self->ci->get_canvas();
	for (auto it = c->begin(); it != c->end(); ++it) {
		if (!*it) continue;
		PyObject* item = make_py_layer(self->ci, *it);
		PyList_Append(list, item);
		Py_DECREF(item);
	}
	return list;
}

PyObject* py_scene_set_frame(PySceneObject* self, PyObject* args)
{
	int frame = 0;
	if (!PyArg_ParseTuple(args, "i", &frame))
		return nullptr;
	if (!self->ci || !self->ci->get_canvas())
		Py_RETURN_NONE;
	self->ci->set_time(frame_to_time(self->ci->get_canvas(), frame));
	PythonEngine::instance().notify_redraw(self->ci);
	Py_RETURN_NONE;
}

PyObject* py_scene_set_time(PySceneObject* self, PyObject* args)
{
	double sec = 0.0;
	if (!PyArg_ParseTuple(args, "d", &sec))
		return nullptr;
	if (!self->ci)
		Py_RETURN_NONE;
	self->ci->set_time(Time(sec));
	PythonEngine::instance().notify_redraw(self->ci);
	Py_RETURN_NONE;
}

PyObject* py_scene_selected_layers(PySceneObject* self, PyObject*)
{
	PyObject* list = PyList_New(0);
	if (!list || !self->ci) return list;
	if (auto sm = self->ci->get_selection_manager()) {
		for (const auto& layer : sm->get_selected_layers()) {
			if (!layer) continue;
			PyObject* item = make_py_layer(self->ci, layer);
			PyList_Append(list, item);
			Py_DECREF(item);
		}
	}
	return list;
}

PyObject* py_scene_selected_params(PySceneObject* self, PyObject*)
{
	PyObject* list = PyList_New(0);
	if (!list || !self->ci) return list;
	if (auto sm = self->ci->get_selection_manager()) {
		for (const auto& lp : sm->get_selected_layer_parameters()) {
			if (!lp.first || lp.second.empty()) continue;
			ValueDesc vd(lp.first, lp.second);
			if (!vd.is_valid()) continue;
			PyObject* item = make_py_param(self->ci, vd);
			PyList_Append(list, item);
			Py_DECREF(item);
		}
	}
	return list;
}

void collect_layers_recursive(
	const Canvas::Handle& canvas,
	const char* filter_name,
	const char* filter_type,
	std::set<const Canvas*>& visited,
	std::vector<Layer::Handle>& out)
{
	if (!canvas || !visited.insert(canvas.get()).second)
		return;
	for (auto it = canvas->begin(); it != canvas->end(); ++it) {
		Layer::Handle l = *it;
		if (!l) continue;
		const bool name_ok = (!filter_name || l->get_description() == filter_name);
		const bool type_ok = (!filter_type || l->get_name() == filter_type);
		if (name_ok && type_ok)
			out.push_back(l);
		if (auto pc = etl::handle<Layer_PasteCanvas>::cast_dynamic(l)) {
			if (Canvas::Handle sub = pc->get_sub_canvas())
				collect_layers_recursive(sub, filter_name, filter_type, visited, out);
		}
	}
}

PyObject* py_scene_find_layers(PySceneObject* self, PyObject* args, PyObject* kwargs)
{
	const char* filter_name = nullptr;
	const char* filter_type = nullptr;
	static char* kwlist[] = {const_cast<char*>("name"), const_cast<char*>("type"), nullptr};
	if (!PyArg_ParseTupleAndKeywords(args, kwargs, "|zz", kwlist, &filter_name, &filter_type))
		return nullptr;

	PyObject* list = PyList_New(0);
	if (!list || !self->ci || !self->ci->get_canvas()) return list;

	std::set<const Canvas*> visited;
	std::vector<Layer::Handle> found;
	collect_layers_recursive(self->ci->get_canvas(), filter_name, filter_type, visited, found);
	for (const auto& l : found) {
		PyObject* item = make_py_layer(self->ci, l);
		PyList_Append(list, item);
		Py_DECREF(item);
	}
	return list;
}

PyObject* py_scene_undo_group(PySceneObject* self, PyObject* args)
{
	const char* name = "Python Script";
	if (!PyArg_ParseTuple(args, "|s", &name))
		return nullptr;
	auto* obj = PyObject_New(PyUndoGroupObject, &PyUndoGroupType);
	if (!obj) return nullptr;
	new (&obj->ci) etl::loose_handle<CanvasInterface>(self->ci);
	new (&obj->name) String(name);
	new (&obj->grouper) std::unique_ptr<Action::PassiveGrouper>();
	return reinterpret_cast<PyObject*>(obj);
}

PyObject* py_scene_undo(PySceneObject* self, PyObject*)
{
	if (!self->ci || !self->ci->get_instance())
		Py_RETURN_FALSE;
	const bool ok = self->ci->get_instance()->undo();
	if (ok)
		PythonEngine::instance().notify_redraw(self->ci);
	return PyBool_FromLong(ok ? 1 : 0);
}

PyObject* py_scene_redo(PySceneObject* self, PyObject*)
{
	if (!self->ci || !self->ci->get_instance())
		Py_RETURN_FALSE;
	const bool ok = self->ci->get_instance()->redo();
	if (ok)
		PythonEngine::instance().notify_redraw(self->ci);
	return PyBool_FromLong(ok ? 1 : 0);
}

PyObject* py_scene_perform_action(PySceneObject* self, PyObject* args, PyObject* kwargs)
{
	const char* action_name = nullptr;
	if (!PyArg_ParseTuple(args, "s", &action_name))
		return nullptr;
	if (!self->ci || !self->ci->get_canvas() || !self->ci->get_instance()) {
		PyErr_SetString(PyExc_RuntimeError, "scene is no longer active");
		return nullptr;
	}

	Action::Handle act = Action::create(action_name);
	if (!act) {
		PyErr_Format(PyExc_KeyError, "unknown synfigapp action '%s'", action_name);
		return nullptr;
	}

	act->set_param("canvas", self->ci->get_canvas());
	act->set_param("canvas_interface", self->ci);

	if (kwargs && PyDict_Check(kwargs)) {
		PyObject *key = nullptr, *val = nullptr;
		Py_ssize_t pos = 0;
		while (PyDict_Next(kwargs, &pos, &key, &val)) {
			const char* k = PyUnicode_AsUTF8(key);
			if (!k) return nullptr;
			const String kstr(k);
			if (PyObject_TypeCheck(val, &PyLayerType)) {
				act->set_param(kstr, reinterpret_cast<PyLayerObject*>(val)->layer);
			} else if (PyObject_TypeCheck(val, &PyParamType)) {
				act->set_param(kstr, reinterpret_cast<PyParamObject*>(val)->desc);
			} else if (PyBool_Check(val)) {
				act->set_param(kstr, val == Py_True);
			} else if (PyLong_Check(val)) {
				act->set_param(kstr, static_cast<int>(PyLong_AsLong(val)));
			} else if (PyFloat_Check(val)) {
				if (kstr == "time")
					act->set_param(kstr, Time(PyFloat_AsDouble(val)));
				else
					act->set_param(kstr, Real(PyFloat_AsDouble(val)));
			} else if (PyUnicode_Check(val)) {
				const char* s = PyUnicode_AsUTF8(val);
				if (!s) return nullptr;
				act->set_param(kstr, String(s));
			}
		}
	}

	if (!act->is_ready()) {
		PyErr_Format(PyExc_ValueError, "action '%s' missing or invalid parameters", action_name);
		return nullptr;
	}
	const bool ok = self->ci->get_instance()->perform_action(act);
	return PyBool_FromLong(ok ? 1 : 0);
}

PyObject* py_scene_redraw(PySceneObject* self, PyObject*)
{
	if (self->ci && self->ci->get_canvas()) {
		self->ci->get_canvas()->set_time(self->ci->get_time());
		self->ci->signal_dirty_preview()();
		PythonEngine::instance().notify_redraw(self->ci);
	}
	Py_RETURN_NONE;
}

PyGetSetDef py_scene_getset[] = {
	{"name",        (getter)py_scene_get_name,        nullptr, "Scene name", nullptr},
	{"fps",         (getter)py_scene_get_fps,         nullptr, "Frame rate", nullptr},
	{"frame",       (getter)py_scene_get_frame,       nullptr, "Current frame", nullptr},
	{"time",        (getter)py_scene_get_time,        nullptr, "Current time in seconds", nullptr},
	{"start_frame", (getter)py_scene_get_start_frame, nullptr, "First frame", nullptr},
	{"end_frame",   (getter)py_scene_get_end_frame,   nullptr, "Last frame", nullptr},
	{"layers",      (getter)py_scene_get_layers,      nullptr, "Top-level layers", nullptr},
	{nullptr, nullptr, nullptr, nullptr, nullptr}
};

PyMethodDef py_scene_methods[] = {
	{"set_frame",       (PyCFunction)py_scene_set_frame,       METH_VARARGS,                 "Set current playhead frame"},
	{"set_time",        (PyCFunction)py_scene_set_time,        METH_VARARGS,                 "Set current playhead time (seconds)"},
	{"selected_layers", (PyCFunction)py_scene_selected_layers, METH_NOARGS,                  "Return selected layers"},
	{"selected_params", (PyCFunction)py_scene_selected_params, METH_NOARGS,                  "Return selected parameters"},
	{"find_layers",     (PyCFunction)py_scene_find_layers,     METH_VARARGS | METH_KEYWORDS, "Recursively find layers by name/type"},
	{"undo_group",      (PyCFunction)py_scene_undo_group,      METH_VARARGS,                 "Context manager grouping edits into one Undo step"},
	{"undo",            (PyCFunction)py_scene_undo,            METH_NOARGS,                  "Undo last action"},
	{"redo",            (PyCFunction)py_scene_redo,            METH_NOARGS,                  "Redo last undone action"},
	{"perform_action",  (PyCFunction)py_scene_perform_action,  METH_VARARGS | METH_KEYWORDS, "Run any registered synfigapp Action"},
	{"redraw",          (PyCFunction)py_scene_redraw,          METH_NOARGS,                  "Evaluate current time and redraw canvas"},
	{nullptr, nullptr, 0, nullptr}
};

PyTypeObject PySceneType = {
	PyVarObject_HEAD_INIT(nullptr, 0)
	"lullaby.Scene", sizeof(PySceneObject), 0,
	(destructor)py_scene_dealloc,
	0, nullptr, nullptr, nullptr, nullptr,
	nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
	Py_TPFLAGS_DEFAULT,
	"Open Lullaby scene",
	nullptr, nullptr, nullptr, 0, nullptr, nullptr,
	py_scene_methods, nullptr, py_scene_getset,
};

// --- Module `lullaby` functions & init --------------------------------------

PyObject* py_lullaby_active_scene(PyObject*, PyObject*)
{
	return make_py_scene(PythonEngine::instance().get_active_canvas_interface());
}

PyObject* py_lullaby_version(PyObject*, PyObject*)
{
#ifdef VERSION
	return PyUnicode_FromString(VERSION);
#else
	return PyUnicode_FromString("1.5.5");
#endif
}

PyObject* py_lullaby_log_message(PyObject*, PyObject* args)
{
	const char* msg = nullptr;
	if (!PyArg_ParseTuple(args, "s", &msg))
		return nullptr;
	PythonEngine::instance().log_message(msg ? String(msg) : String());
	Py_RETURN_NONE;
}

PyObject* py_lullaby_get_message_log(PyObject*, PyObject*)
{
	const auto& log = PythonEngine::instance().message_log();
	PyObject* list = PyList_New(static_cast<Py_ssize_t>(log.size()));
	for (size_t i = 0; i < log.size(); ++i)
		PyList_SetItem(list, static_cast<Py_ssize_t>(i), PyUnicode_FromStringAndSize(log[i].data(), static_cast<Py_ssize_t>(log[i].size())));
	return list;
}

PyObject* py_lullaby_clear_message_log(PyObject*, PyObject*)
{
	PythonEngine::instance().clear_message_log();
	Py_RETURN_NONE;
}

PyObject* py_lullaby_create_mc_node(PyObject*, PyObject* args)
{
	int widget_type = 0, interp_mode = 0;
	const char* name = "Controller";
	double x = 0.0, y = 0.0;
	const char* group = "";
	if (!PyArg_ParseTuple(args, "ii|sdds", &widget_type, &interp_mode, &name, &x, &y, &group))
		return nullptr;
	auto ci = PythonEngine::instance().get_active_canvas_interface();
	if (!ci) {
		PyErr_SetString(PyExc_RuntimeError, "No active scene");
		return nullptr;
	}
	NodeViewModel model;
	model.set_canvas_interface(ci);
	if (model.find_node_graph_layers().empty())
		model.create_node_graph_layer("NodeGraph");
	const String id = model.add_master_controller(widget_type, interp_mode, name ? String(name) : String("Controller"), x, y, group ? String(group) : String());
	return PyUnicode_FromStringAndSize(id.data(), static_cast<Py_ssize_t>(id.size()));
}

PyObject* py_lullaby_set_mc_value(PyObject*, PyObject* args)
{
	const char* node_id = nullptr;
	double vx = 0.0, vy = 0.0;
	int checked = 0;
	if (!PyArg_ParseTuple(args, "sdd|p", &node_id, &vx, &vy, &checked))
		return nullptr;
	auto ci = PythonEngine::instance().get_active_canvas_interface();
	if (!ci || !node_id)
		Py_RETURN_FALSE;
	NodeViewModel model;
	model.set_canvas_interface(ci);
	if (Layer::Handle pl = model.find_layer_for_node(node_id)) {
		pl->set_param("value_x", ValueBase(Real(vx)));
		pl->set_param("value_y", ValueBase(Real(vy)));
		pl->set_param("checked", ValueBase(checked != 0));
		PythonEngine::instance().notify_redraw(ci);
		Py_RETURN_TRUE;
	}
	Py_RETURN_FALSE;
}

PyObject* py_lullaby_resolve_node_path(PyObject*, PyObject* args)
{
	const char* path = nullptr;
	const char* group = "";
	if (!PyArg_ParseTuple(args, "s|s", &path, &group))
		return nullptr;
	auto ci = PythonEngine::instance().get_active_canvas_interface();
	if (!ci || !path)
		Py_RETURN_NONE;
	NodeViewModel model;
	model.set_canvas_interface(ci);
	const String p(path);
	const String g(group ? group : "");
	const auto& nodes = model.graph().nodes;
	for (size_t i = 0; i < nodes.size(); ++i) {
		const LullabyGraphNode& n = nodes[i];
		const String full = n.group.empty() ? n.name : (n.group + "/" + n.name);
		if (n.id == p || full == p)
			return PyUnicode_FromStringAndSize(n.id.data(), static_cast<Py_ssize_t>(n.id.size()));
		if (p.compare(0, 2, "./") == 0) {
			const String rel = p.substr(2);
			const String target = g.empty() ? rel : (g + "/" + rel);
			if (full == target || (n.group == g && n.name == rel))
				return PyUnicode_FromStringAndSize(n.id.data(), static_cast<Py_ssize_t>(n.id.size()));
		} else if (!g.empty() && n.group == g && n.name == p) {
			return PyUnicode_FromStringAndSize(n.id.data(), static_cast<Py_ssize_t>(n.id.size()));
		} else if (g.empty() && n.name == p) {
			return PyUnicode_FromStringAndSize(n.id.data(), static_cast<Py_ssize_t>(n.id.size()));
		}
	}
	Py_RETURN_NONE;
}

PyMethodDef lullaby_module_methods[] = {
	{"active_scene",       py_lullaby_active_scene,      METH_NOARGS,  "Return the active open Scene, or None"},
	{"version",            py_lullaby_version,           METH_NOARGS,  "Return the Lullaby version string"},
	{"log_message",        py_lullaby_log_message,       METH_VARARGS, "Append a message to the Lullaby Message Log"},
	{"get_message_log",    py_lullaby_get_message_log,   METH_NOARGS,  "Return all entries in the Lullaby Message Log"},
	{"clear_message_log",  py_lullaby_clear_message_log, METH_NOARGS,  "Clear the Lullaby Message Log"},
	{"_create_mc_node",    py_lullaby_create_mc_node,    METH_VARARGS, "Create a native Master Controller node in the active scene"},
	{"_set_mc_value",      py_lullaby_set_mc_value,      METH_VARARGS, "Set value_x, value_y and checked on a Master Controller node"},
	{"resolve_node_path",  py_lullaby_resolve_node_path, METH_VARARGS, "Resolve a relative or group-qualified node path to a node ID"},
	{nullptr, nullptr, 0, nullptr}
};

PyModuleDef lullaby_module_def = {
	PyModuleDef_HEAD_INIT,
	"lullaby",
	"Lullaby live scripting API",
	-1,
	lullaby_module_methods,
	nullptr, nullptr, nullptr, nullptr
};

PyMODINIT_FUNC PyInit_lullaby()
{
	if (PyType_Ready(&PySceneType) < 0)     return nullptr;
	if (PyType_Ready(&PyLayerType) < 0)     return nullptr;
	if (PyType_Ready(&PyParamType) < 0)     return nullptr;
	if (PyType_Ready(&PyWaypointType) < 0)  return nullptr;
	if (PyType_Ready(&PyUndoGroupType) < 0) return nullptr;

	PyObject* m = PyModule_Create(&lullaby_module_def);
	if (!m) return nullptr;

	Py_INCREF(&PySceneType);     PyModule_AddObject(m, "Scene",     reinterpret_cast<PyObject*>(&PySceneType));
	Py_INCREF(&PyLayerType);     PyModule_AddObject(m, "Layer",     reinterpret_cast<PyObject*>(&PyLayerType));
	Py_INCREF(&PyParamType);     PyModule_AddObject(m, "Param",     reinterpret_cast<PyObject*>(&PyParamType));
	Py_INCREF(&PyWaypointType);  PyModule_AddObject(m, "Waypoint",  reinterpret_cast<PyObject*>(&PyWaypointType));
	Py_INCREF(&PyUndoGroupType); PyModule_AddObject(m, "UndoGroup", reinterpret_cast<PyObject*>(&PyUndoGroupType));
	return m;
}

String fetch_py_string(PyObject* io_obj)
{
	if (!io_obj) return String();
	PyObject* val = PyObject_CallMethod(io_obj, "getvalue", nullptr);
	if (!val) {
		PyErr_Clear();
		return String();
	}
	Py_ssize_t len = 0;
	const char* s = PyUnicode_AsUTF8AndSize(val, &len);
	String out = s ? String(s, static_cast<size_t>(len)) : String();
	Py_DECREF(val);
	return out;
}

String format_current_python_exception()
{
	PyObject *ptype = nullptr, *pvalue = nullptr, *ptraceback = nullptr;
	PyErr_Fetch(&ptype, &pvalue, &ptraceback);
	PyErr_NormalizeException(&ptype, &pvalue, &ptraceback);

	String result;
	PyObject* tb_mod = PyImport_ImportModule("traceback");
	if (tb_mod) {
		PyObject* fmt = PyObject_GetAttrString(tb_mod, "format_exception");
		if (fmt) {
			PyObject* lines = PyObject_CallFunctionObjArgs(
				fmt,
				ptype ? ptype : Py_None,
				pvalue ? pvalue : Py_None,
				ptraceback ? ptraceback : Py_None,
				nullptr);
			if (lines) {
				PyObject* sep = PyUnicode_FromString("");
				PyObject* joined = PyUnicode_Join(sep, lines);
				Py_DECREF(sep);
				Py_DECREF(lines);
				if (joined) {
					const char* s = PyUnicode_AsUTF8(joined);
					if (s) result = s;
					Py_DECREF(joined);
				}
			}
			Py_DECREF(fmt);
		}
		Py_DECREF(tb_mod);
	}
	if (result.empty() && pvalue) {
		PyObject* s_obj = PyObject_Str(pvalue);
		if (s_obj) {
			const char* s = PyUnicode_AsUTF8(s_obj);
			if (s) result = s;
			Py_DECREF(s_obj);
		}
	}
	Py_XDECREF(ptype);
	Py_XDECREF(pvalue);
	Py_XDECREF(ptraceback);
	PyErr_Clear();
	return result;
}

} // anonymous namespace

// --- PythonEngine implementation --------------------------------------------

PythonEngine&
PythonEngine::instance()
{
	static PythonEngine* engine = new PythonEngine();
	return *engine;
}

bool
PythonEngine::initialize(const std::vector<String>& extra_sys_paths)
{
	for (const String& p : extra_sys_paths)
		pending_sys_paths_.push_back(p);

	if (initialized_) {
		apply_sys_paths();
		return true;
	}

	if (PyImport_AppendInittab("lullaby", &PyInit_lullaby) == -1) {
		synfig::error("PythonEngine: failed to register built-in 'lullaby' module");
		return false;
	}

	PyConfig config;
	PyConfig_InitPythonConfig(&config);
	config.write_bytecode = 0;
	config.install_signal_handlers = 0;

	// If Lullaby ships a bundled stdlib at <app_root>/lib/pythonX.Y, point PYTHONHOME there
	// so AppImage / macOS .app / Windows NSIS are completely self-contained.
	const filesystem::Path root = OS::get_binary_path().parent_path().parent_path();
	const String py_subdir = "python" + std::to_string(PY_MAJOR_VERSION) + "." + std::to_string(PY_MINOR_VERSION);
	const filesystem::Path bundled_stdlib = root / filesystem::Path("lib") / filesystem::Path(py_subdir);
	if (FileSystemNative::instance()->is_directory(bundled_stdlib.u8string())) {
		PyConfig_SetBytesString(&config, &config.home, root.u8string().c_str());
	}

	const PyStatus status = Py_InitializeFromConfig(&config);
	PyConfig_Clear(&config);
	if (PyStatus_Exception(status)) {
		synfig::error("PythonEngine: Py_InitializeFromConfig failed: %s",
			status.err_msg ? status.err_msg : "unknown error");
		return false;
	}

	initialized_ = true;
	apply_sys_paths();

	// Import `lullaby` eagerly and attach Widget/Signal scripting API + optional GTK UI submodule.
	PyObject* lullaby_mod = PyImport_ImportModule("lullaby");
	if (lullaby_mod) {
		static const char* kWidgetBootstrap = R"PY(
class Signal:
    def __init__(self):
        self._slots = []
    def connect(self, fn):
        if fn not in self._slots:
            self._slots.append(fn)
    def disconnect(self, fn):
        if fn in self._slots:
            self._slots.remove(fn)
    def emit(self, *args, **kwargs):
        for fn in list(self._slots):
            fn(*args, **kwargs)

class Widget:
    def __init__(self, kind="slider", name="Widget", x=0.0, y=0.0, group="", interp_mode=0):
        self.kind = kind
        self.name = name
        self.group = group
        self.valueChanged = Signal()
        wmap = {"slider": 0, "point2d": 1, "checkbox": 2, "line2d": 3, "grid": 1}
        imap = {"slider": 0, "grid": 1, "point2d": 2, "checkbox": 4, "line2d": 0}
        wt = wmap.get(kind, 0)
        im = imap.get(kind, interp_mode) if interp_mode == 0 else interp_mode
        self.node_id = _create_mc_node(wt, im, name, float(x), float(y), group)
        self._x = 0.0
        self._y = 0.0
        self._checked = False
    def set_value(self, x=0.0, y=0.0, checked=False):
        self._x = float(x)
        self._y = float(y)
        self._checked = bool(checked)
        _set_mc_value(self.node_id, self._x, self._y, self._checked)
        self.valueChanged.emit(self._x, self._y, self._checked)
    def value(self):
        if self.kind == "checkbox":
            return self._checked
        if self.kind in ("point2d", "grid", "line2d"):
            return (self._x, self._y)
        return self._x

class SliderWidget(Widget):
    def __init__(self, name="Slider", x=0.0, y=0.0, group=""):
        super().__init__("slider", name, x, y, group, 0)

class Point2DWidget(Widget):
    def __init__(self, name="Point2D", x=0.0, y=0.0, group=""):
        super().__init__("point2d", name, x, y, group, 2)

class CheckboxWidget(Widget):
    def __init__(self, name="Checkbox", x=0.0, y=0.0, group=""):
        super().__init__("checkbox", name, x, y, group, 4)

class GridWidget(Widget):
    def __init__(self, name="Grid", x=0.0, y=0.0, group=""):
        super().__init__("grid", name, x, y, group, 1)

onFrameChanged = Signal()
def emit_frame_changed(frame):
    onFrameChanged.emit(int(frame))
)PY";
		PyObject* mod_dict = PyModule_GetDict(lullaby_mod);
		PyDict_SetItemString(mod_dict, "__builtins__", PyEval_GetBuiltins());
		PyObject* boot = PyRun_String(kWidgetBootstrap, Py_file_input, mod_dict, mod_dict);
		if (!boot) {
			synfig::warning("PythonEngine: widget bootstrap failed: %s", format_current_python_exception().c_str());
		} else {
			Py_DECREF(boot);
		}
		if (ui_initializer_)
			ui_initializer_(lullaby_mod);
		Py_DECREF(lullaby_mod);
	} else {
		synfig::error("PythonEngine: failed to import lullaby: %s", format_current_python_exception().c_str());
	}

	reset_console_namespace();
	return true;
}

void
PythonEngine::add_sys_path(const String& dir)
{
	if (dir.empty())
		return;
	pending_sys_paths_.push_back(dir);
	if (initialized_)
		apply_sys_paths();
}

void
PythonEngine::apply_sys_paths()
{
	if (!initialized_ || pending_sys_paths_.empty())
		return;
	PyObject* sys_path = PySys_GetObject("path"); // borrowed
	if (!sys_path || !PyList_Check(sys_path))
		return;
	for (const String& dir : pending_sys_paths_) {
		PyObject* py_dir = PyUnicode_FromStringAndSize(dir.data(), static_cast<Py_ssize_t>(dir.size()));
		if (!py_dir) continue;
		const int present = PySequence_Contains(sys_path, py_dir);
		if (present == 0)
			PyList_Append(sys_path, py_dir);
		Py_DECREF(py_dir);
	}
	pending_sys_paths_.clear();
}

void
PythonEngine::set_active_canvas_interface(etl::loose_handle<CanvasInterface> ci)
{
	explicit_ci_ = ci;
}

void
PythonEngine::set_active_scene_provider(SceneProvider provider)
{
	scene_provider_ = std::move(provider);
}

etl::loose_handle<CanvasInterface>
PythonEngine::get_active_canvas_interface() const
{
	if (scene_provider_) {
		auto ci = scene_provider_();
		if (ci)
			return ci;
	}
	return explicit_ci_;
}

void
PythonEngine::set_redraw_callback(RedrawCallback cb)
{
	redraw_callback_ = std::move(cb);
}

void
PythonEngine::notify_redraw(etl::loose_handle<CanvasInterface> ci) const
{
	if (redraw_callback_ && ci)
		redraw_callback_(ci);
}

void
PythonEngine::set_ui_module_initializer(UIInitializer init)
{
	ui_initializer_ = std::move(init);
	if (initialized_ && ui_initializer_) {
		PyObject* lullaby_mod = PyImport_ImportModule("lullaby");
		if (lullaby_mod) {
			ui_initializer_(lullaby_mod);
			Py_DECREF(lullaby_mod);
		} else {
			PyErr_Clear();
		}
	}
}

void
PythonEngine::reset_console_namespace()
{
	if (!initialized_)
		return;
	Py_XDECREF(console_globals_);
	console_globals_ = PyDict_New();
	PyDict_SetItemString(console_globals_, "__builtins__", PyEval_GetBuiltins());
	if (PyObject* mod = PyImport_ImportModule("lullaby")) {
		PyDict_SetItemString(console_globals_, "lullaby", mod);
		Py_DECREF(mod);
	} else {
		PyErr_Clear();
	}
}

String
PythonEngine::python_version() const
{
	const String v = Py_GetVersion();
	const size_t sp = v.find(' ');
	return sp == String::npos ? v : v.substr(0, sp);
}

PythonExecResult
PythonEngine::run_in_namespace(
	const String& code,
	const String& filename,
	PyObject* globals,
	bool allow_single_expr_echo)
{
	PythonExecResult res;
	if (!initialized_ && !initialize()) {
		res.ok = false;
		res.error_message = "Embedded Python failed to initialize.";
		return res;
	}

	// Redirect sys.stdout / sys.stderr into StringIO buffers during execution.
	PyObject* io_mod = PyImport_ImportModule("io");
	PyObject* out_buf = io_mod ? PyObject_CallMethod(io_mod, "StringIO", nullptr) : nullptr;
	PyObject* err_buf = io_mod ? PyObject_CallMethod(io_mod, "StringIO", nullptr) : nullptr;
	PyObject* old_out = PySys_GetObject("stdout");
	PyObject* old_err = PySys_GetObject("stderr");
	Py_XINCREF(old_out);
	Py_XINCREF(old_err);
	if (out_buf) PySys_SetObject("stdout", out_buf);
	if (err_buf) PySys_SetObject("stderr", err_buf);

	PyObject* compiled = nullptr;
	bool is_expr = false;
	if (allow_single_expr_echo) {
		compiled = Py_CompileString(code.c_str(), filename.c_str(), Py_eval_input);
		if (compiled) {
			is_expr = true;
		} else {
			PyErr_Clear();
		}
	}
	if (!compiled)
		compiled = Py_CompileString(code.c_str(), filename.c_str(), Py_file_input);

	if (!compiled) {
		res.ok = false;
		res.error_message = format_current_python_exception();
	} else {
		PyObject* val = PyEval_EvalCode(compiled, globals, globals);
		Py_DECREF(compiled);
		if (!val) {
			res.ok = false;
			res.error_message = format_current_python_exception();
		} else {
			res.ok = true;
			if (is_expr && val != Py_None) {
				PyObject* r = PyObject_Repr(val);
				if (r) {
					const char* s = PyUnicode_AsUTF8(r);
					if (s) {
						res.stdout_text += s;
						res.stdout_text += "\n";
					}
					Py_DECREF(r);
				}
			}
			Py_DECREF(val);
		}
	}

	if (out_buf) res.stdout_text = fetch_py_string(out_buf) + res.stdout_text;
	if (err_buf) res.stderr_text = fetch_py_string(err_buf);
	if (!res.error_message.empty()) {
		if (!res.stderr_text.empty() && res.stderr_text.back() != '\n')
			res.stderr_text += "\n";
		res.stderr_text += res.error_message;
	}

	if (old_out) PySys_SetObject("stdout", old_out);
	if (old_err) PySys_SetObject("stderr", old_err);
	Py_XDECREF(old_out);
	Py_XDECREF(old_err);
	Py_XDECREF(out_buf);
	Py_XDECREF(err_buf);
	Py_XDECREF(io_mod);
	return res;
}

PythonExecResult
PythonEngine::exec_console(const String& code)
{
	if (!initialized_ && !initialize()) {
		PythonExecResult r;
		r.error_message = "Embedded Python failed to initialize.";
		return r;
	}
	if (!console_globals_)
		reset_console_namespace();
	return run_in_namespace(code, "<console>", console_globals_, true);
}

PythonExecResult
PythonEngine::exec_string(const String& code, const String& filename)
{
	if (!initialized_ && !initialize()) {
		PythonExecResult r;
		r.error_message = "Embedded Python failed to initialize.";
		return r;
	}
	PyObject* globals = PyDict_New();
	PyDict_SetItemString(globals, "__builtins__", PyEval_GetBuiltins());
	PyObject* py_name = PyUnicode_FromString("__main__");
	PyDict_SetItemString(globals, "__name__", py_name);
	Py_DECREF(py_name);
	PythonExecResult res = run_in_namespace(code, filename, globals, false);
	Py_DECREF(globals);
	return res;
}

PythonExecResult
PythonEngine::exec_file(const String& script_path)
{
	PythonExecResult res;
	if (!initialized_ && !initialize()) {
		res.error_message = "Embedded Python failed to initialize.";
		return res;
	}

	std::ifstream file(script_path.c_str(), std::ios::binary);
	if (!file.is_open()) {
		res.error_message = "Cannot open Python script: " + script_path;
		return res;
	}
	std::ostringstream ss;
	ss << file.rdbuf();
	const String code = ss.str();

	// Temporarily add script's parent directory to sys.path so relative imports work.
	const String parent_dir = filesystem::Path(script_path).parent_path().u8string();
	PyObject* sys_path = PySys_GetObject("path");
	PyObject* py_parent = nullptr;
	bool pushed_path = false;
	if (sys_path && PyList_Check(sys_path) && !parent_dir.empty()) {
		py_parent = PyUnicode_FromString(parent_dir.c_str());
		if (py_parent && PySequence_Contains(sys_path, py_parent) == 0) {
			PyList_Insert(sys_path, 0, py_parent);
			pushed_path = true;
		}
	}

	PyObject* globals = PyDict_New();
	PyDict_SetItemString(globals, "__builtins__", PyEval_GetBuiltins());
	PyObject* py_name = PyUnicode_FromString("__main__");
	PyObject* py_file = PyUnicode_FromString(script_path.c_str());
	PyDict_SetItemString(globals, "__name__", py_name);
	PyDict_SetItemString(globals, "__file__", py_file);
	Py_DECREF(py_name);
	Py_DECREF(py_file);

	res = run_in_namespace(code, script_path, globals, false);
	Py_DECREF(globals);

	if (pushed_path && sys_path && py_parent) {
		PyObject* rm = PyObject_CallMethod(sys_path, "remove", "O", py_parent);
		Py_XDECREF(rm);
		PyErr_Clear();
	}
	Py_XDECREF(py_parent);
	return res;
}

void
PythonEngine::log_message(const String& message)
{
	message_log_.push_back(message);
	if (message_log_.size() > 500)
		message_log_.erase(message_log_.begin());
}

void
PythonEngine::notify_frame_changed(int frame)
{
	if (!initialized_)
		return;
	PyObject* mod = PyImport_ImportModule("lullaby");
	if (!mod) {
		PyErr_Clear();
		return;
	}
	PyObject* ret = PyObject_CallMethod(mod, "emit_frame_changed", "i", frame);
	if (!ret)
		PyErr_Clear();
	else
		Py_DECREF(ret);
	Py_DECREF(mod);
}

PythonDebugResult
PythonEngine::debug_exec(const String& code, const std::vector<int>& breakpoints)
{
	PythonDebugResult out;
	if (!initialized_ && !initialize()) {
		out.stderr_text = "Embedded Python failed to initialize.";
		return out;
	}

	std::ostringstream bp_ss;
	bp_ss << "{";
	for (size_t i = 0; i < breakpoints.size(); ++i) {
		if (i > 0) bp_ss << ",";
		bp_ss << breakpoints[i];
	}
	bp_ss << "}";

	PyObject* globals = PyDict_New();
	PyDict_SetItemString(globals, "__builtins__", PyEval_GetBuiltins());
	if (PyObject* mod = PyImport_ImportModule("lullaby")) {
		PyDict_SetItemString(globals, "lullaby", mod);
		Py_DECREF(mod);
	} else {
		PyErr_Clear();
	}
	PyObject* py_code_str = PyUnicode_FromStringAndSize(code.data(), static_cast<Py_ssize_t>(code.size()));
	PyDict_SetItemString(globals, "_lullaby_dbg_code", py_code_str);
	Py_DECREF(py_code_str);

	const String driver =
		"import sys\n"
		"_dbg_bps = " + bp_ss.str() + "\n"
		"_dbg_hits = []\n"
		"_dbg_trace = []\n"
		"def _lullaby_tracer(frame, event, arg):\n"
		"    if event == 'line' and frame.f_code.co_filename == '<debug>':\n"
		"        ln = frame.f_lineno\n"
		"        if ln in _dbg_bps:\n"
		"            _dbg_hits.append(ln)\n"
		"            snap = {k: repr(v) for k, v in frame.f_locals.items() if not k.startswith('_')}\n"
		"            _dbg_trace.append(f'BREAK line {ln}: {snap}')\n"
		"        else:\n"
		"            _dbg_trace.append(f'step line {ln}')\n"
		"    return _lullaby_tracer\n"
		"_dbg_ns = {'__builtins__': __builtins__, 'lullaby': lullaby}\n"
		"_compiled = compile(_lullaby_dbg_code, '<debug>', 'exec')\n"
		"sys.settrace(_lullaby_tracer)\n"
		"try:\n"
		"    exec(_compiled, _dbg_ns, _dbg_ns)\n"
		"finally:\n"
		"    sys.settrace(None)\n";

	const PythonExecResult res = run_in_namespace(driver, "<debugger>", globals, false);
	out.ok = res.ok;
	out.stdout_text = res.stdout_text;
	out.stderr_text = res.stderr_text;

	if (PyObject* hits = PyDict_GetItemString(globals, "_dbg_hits")) {
		if (PyList_Check(hits)) {
			const Py_ssize_t n = PyList_Size(hits);
			for (Py_ssize_t i = 0; i < n; ++i)
				out.hit_breakpoints.push_back(static_cast<int>(PyLong_AsLong(PyList_GetItem(hits, i))));
		}
	}
	if (PyObject* trace = PyDict_GetItemString(globals, "_dbg_trace")) {
		if (PyList_Check(trace)) {
			const Py_ssize_t n = PyList_Size(trace);
			for (Py_ssize_t i = 0; i < n; ++i) {
				const char* line = PyUnicode_AsUTF8(PyList_GetItem(trace, i));
				if (line) {
					out.trace_log += line;
					out.trace_log.push_back('\n');
				}
			}
		}
	}
	Py_DECREF(globals);
	return out;
}
