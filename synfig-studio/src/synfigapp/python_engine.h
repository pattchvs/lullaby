/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/python_engine.h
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

#ifndef __SYNFIG_APP_PYTHON_ENGINE_H
#define __SYNFIG_APP_PYTHON_ENGINE_H

#include <functional>
#include <string>
#include <vector>

#include <synfig/handle.h>
#include <synfig/string.h>

// Forward-declare PyObject so callers without Python.h can include this header.
struct _object;
typedef struct _object PyObject;

namespace synfigapp {

class CanvasInterface;

struct PythonExecResult
{
	bool ok = false;
	synfig::String stdout_text;
	synfig::String stderr_text;
	synfig::String error_message;
};

struct PythonDebugResult
{
	bool ok = false;
	synfig::String stdout_text;
	synfig::String stderr_text;
	synfig::String trace_log;
	std::vector<int> hit_breakpoints;
};

/*!	\class PythonEngine
**	\brief Singleton managing the embedded CPython 3 interpreter and the `lullaby` module.
**
**	Lives in libsynfigapp (no GTK dependency) so the live scripting API and undo
**	integration can be tested headlessly in CTest. synfig-studio registers a UI
**	initializer hook to attach `lullaby.ui` (GTK dialogs & Cairo panels) and a
**	scene provider / redraw callback for the active CanvasView.
*/
class PythonEngine
{
public:
	using SceneProvider = std::function<etl::loose_handle<CanvasInterface>()>;
	using RedrawCallback = std::function<void(etl::loose_handle<CanvasInterface>)>;
	using UIInitializer = std::function<void(PyObject* lullaby_module)>;

	static PythonEngine& instance();

	//! Initialize embedded CPython (idempotent). Returns false on fatal init error.
	bool initialize(const std::vector<synfig::String>& extra_sys_paths = {});
	bool is_initialized() const { return initialized_; }

	//! Append a directory to sys.path (safe to call before or after initialize()).
	void add_sys_path(const synfig::String& dir);

	//! Register how `lullaby.active_scene()` finds the active CanvasInterface.
	void set_active_canvas_interface(etl::loose_handle<CanvasInterface> ci);
	void set_active_scene_provider(SceneProvider provider);
	etl::loose_handle<CanvasInterface> get_active_canvas_interface() const;

	//! Register redraw notification triggered by `scene.redraw()` / `scene.set_frame()`.
	void set_redraw_callback(RedrawCallback cb);
	void notify_redraw(etl::loose_handle<CanvasInterface> ci) const;

	//! Register GUI module hook (called once with the `lullaby` module object).
	void set_ui_module_initializer(UIInitializer init);

	//! Execute a Python snippet in the persistent interactive console namespace.
	PythonExecResult exec_console(const synfig::String& code);

	//! Execute a Python snippet in a fresh isolated namespace.
	PythonExecResult exec_string(const synfig::String& code, const synfig::String& filename = "<string>");

	//! Execute a Python script file on disk (live plugin entrypoint) in a fresh namespace.
	PythonExecResult exec_file(const synfig::String& script_path);

	//! Reset the interactive console namespace.
	void reset_console_namespace();

	//! Return the embedded Python version string (e.g. "3.12.3").
	synfig::String python_version() const;

	// T6.9 Scripting API for widgets, Message Log, onFrameChanged, and Script Debugger
	void log_message(const synfig::String& message);
	const std::vector<synfig::String>& message_log() const { return message_log_; }
	void clear_message_log() { message_log_.clear(); }
	void notify_frame_changed(int frame);
	PythonDebugResult debug_exec(const synfig::String& code, const std::vector<int>& breakpoints);

private:
	PythonEngine() = default;
	~PythonEngine() = default;
	PythonEngine(const PythonEngine&) = delete;
	PythonEngine& operator=(const PythonEngine&) = delete;

	bool initialized_ = false;
	etl::loose_handle<CanvasInterface> explicit_ci_;
	SceneProvider scene_provider_;
	RedrawCallback redraw_callback_;
	UIInitializer ui_initializer_;
	std::vector<synfig::String> pending_sys_paths_;
	std::vector<synfig::String> message_log_;
	PyObject* console_globals_ = nullptr;

	PythonExecResult run_in_namespace(
		const synfig::String& code,
		const synfig::String& filename,
		PyObject* globals,
		bool allow_single_expr_echo);

	void apply_sys_paths();
};

} // namespace synfigapp

#endif
