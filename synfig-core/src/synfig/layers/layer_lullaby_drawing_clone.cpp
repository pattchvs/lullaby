/*!	\file layer_lullaby_drawing_clone.cpp
**	\brief A Switch with the drawings of another Switch and its own timing
**
**	\legal
**	This file is part of Lullaby, a fork of Synfig.
**
**	Synfig is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 2 of the License, or
**	(at your option) any later version.
**
**	Synfig is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with Synfig.  If not, see <https://www.gnu.org/licenses/>.
**	\endlegal
*/

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include <algorithm>
#include <mutex>
#include <set>
#include <vector>

#include <synfig/localization.h>

#include <synfig/canvas.h>
#include <synfig/paramdesc.h>
#include <synfig/value.h>

#include "layer_lullaby_drawing_clone.h"

#endif

using namespace synfig;

SYNFIG_LAYER_INIT(Layer_LullabyDrawingClone);
SYNFIG_LAYER_SET_NAME(Layer_LullabyDrawingClone,"lullaby_drawing_clone");
SYNFIG_LAYER_SET_LOCAL_NAME(Layer_LullabyDrawingClone,N_("Drawing Clone"));
SYNFIG_LAYER_SET_CATEGORY(Layer_LullabyDrawingClone,CATEGORY_DO_NOT_USE);
SYNFIG_LAYER_SET_VERSION(Layer_LullabyDrawingClone,"1.0");

namespace {

// Both live as long as the process: layers may be destroyed at exit.
std::mutex& clones_mutex()
{
	static std::mutex* mutex = new std::mutex();
	return *mutex;
}

std::set<Layer_LullabyDrawingClone*>& clones()
{
	static std::set<Layer_LullabyDrawingClone*>* set = new std::set<Layer_LullabyDrawingClone*>();
	return *set;
}

std::vector<Layer_LullabyDrawingClone*> list_clones()
{
	std::lock_guard<std::mutex> lock(clones_mutex());
	return std::vector<Layer_LullabyDrawingClone*>(clones().begin(), clones().end());
}

std::vector<Node*> parents_of(const Node* node)
{
	std::vector<Node*> parents;
	const_cast<Node*>(node)->foreach_parent([&parents](Node* parent) -> bool {
		parents.push_back(parent);
		return false;
	});
	return parents;
}

//! Is \a node the same as \a ancestor, or inside it?
bool is_inside(const Node* node, const Node* ancestor)
{
	std::set<const Node*> visited;
	std::vector<const Node*> queue(1, node);
	while (!queue.empty()) {
		const Node* current = queue.back();
		queue.pop_back();
		if (current == ancestor)
			return true;
		if (visited.insert(current).second)
			for (const Node* parent : parents_of(current))
				queue.push_back(parent);
	}
	return false;
}

//! False for a deleted layer that only the undo history keeps, also when it was deleted with its group.
bool is_in_scene(const Layer* layer)
{
	const Canvas::LooseHandle canvas = layer->get_canvas();
	if (!canvas || !layer->is_child_of(canvas.get()))
		return false;
	if (!canvas->is_inline())
		return true;
	for (Node* parent : parents_of(canvas.get()))
		if (const Layer_PasteCanvas* group = dynamic_cast<Layer_PasteCanvas*>(parent))
			if (is_in_scene(group))
				return true;
	return false;
}

Layer_PasteCanvas* find_owner(const Canvas* drawings)
{
	Layer_PasteCanvas* owner = nullptr;
	for (Node* parent : parents_of(drawings)) {
		Layer_PasteCanvas* layer = dynamic_cast<Layer_PasteCanvas*>(parent);
		if (!layer || !is_in_scene(layer))
			continue;
		if (!dynamic_cast<Layer_LullabyDrawingClone*>(layer))
			return layer;
		// The same clone stays the owner.
		const bool is_holder = layer->get_canvas().get() == drawings->parent().get();
		const bool owner_is_holder = owner && owner->get_canvas().get() == drawings->parent().get();
		if (!owner || (is_holder != owner_is_holder ? is_holder : layer->get_guid() < owner->get_guid()))
			owner = layer;
	}
	return owner;
}

String escape_name(const String& name)
{
	String text;
	for (char c : name) {
		if (c == '/' || c == '#' || c == '\\')
			text += '\\';
		text += c;
	}
	return text;
}

String name_in_path(const Canvas* canvas, const Layer* layer, const Layer* clone)
{
	int number = 1;
	for (Canvas::const_iterator i = canvas->begin(); i != canvas->end() && i->get() != layer; ++i)
		if (i->get() != clone && (*i)->get_description() == layer->get_description())
			++number;
	const String name = escape_name(layer->get_description());
	return number == 1 ? name : name + "#" + std::to_string(number);
}

Layer::Handle find_layer(const Canvas* canvas, const String& path, const Layer* clone)
{
	for (Canvas::const_iterator i = canvas->begin(); i != canvas->end(); ++i) {
		// A cheap test first: most layers have another name.
		const String start = escape_name((*i)->get_description());
		if (i->get() == clone || path.compare(0, start.size(), start) != 0)
			continue;
		const String name = name_in_path(canvas, i->get(), clone);
		if (path == name)
			return *i;
		const Layer_PasteCanvas* group = dynamic_cast<const Layer_PasteCanvas*>(i->get());
		if (group && !group->is_sub_canvas_shared() && group->get_sub_canvas() && group->get_sub_canvas()->is_inline()
		 && path.compare(0, name.size() + 1, name + "/") == 0)
			return find_layer(group->get_sub_canvas().get(), path.substr(name.size() + 1), clone);
	}
	return Layer::Handle();
}

} // namespace

Layer_LullabyDrawingClone::Layer_LullabyDrawingClone()
{
	std::lock_guard<std::mutex> lock(clones_mutex());
	clones().insert(this);
}

Layer_LullabyDrawingClone::~Layer_LullabyDrawingClone()
{
	std::lock_guard<std::mutex> lock(clones_mutex());
	clones().erase(this);
}

String
Layer_LullabyDrawingClone::get_local_name() const
{
	return _("Drawing Clone");
}

bool
Layer_LullabyDrawingClone::is_sub_canvas_shared() const
{
	if (!get_sub_canvas())
		return false;
	const Layer_PasteCanvas* owner = find_owner(get_sub_canvas().get());
	return owner && owner != this;
}

Layer::Vocab
Layer_LullabyDrawingClone::get_param_vocab() const
{
	Vocab vocab(Layer_Switch::get_param_vocab());
	if (get_sub_canvas() && !is_sub_canvas_shared())
		return vocab; // an ordinary Switch, with its drawings
	// The drawings have one time for all the layers that use them.
	vocab.erase(std::remove_if(vocab.begin(), vocab.end(), [](const ParamDesc& desc) {
		const String& name = desc.get_name();
		return name == "canvas" || name == "time_dilation" || name == "time_offset" || name == "outline_grow";
	}), vocab.end());
	vocab.push_back(ParamDesc("source")
		.set_local_name(_("Original Layer"))
		.set_description(_("Layer with the drawings"))
		.set_static(true)
	);
	return vocab;
}

bool
Layer_LullabyDrawingClone::set_param(const String& param, const ValueBase& value)
{
	if (param == "source" && value.get_type() == type_string) {
		const String path = value.get(String());
		if (path != get_param("source").get(String())) {
			if (is_sub_canvas_shared())
				set_sub_canvas(nullptr);
			source = path;
		}
		return true;
	}
	return Layer_Switch::set_param(param, value);
}

ValueBase
Layer_LullabyDrawingClone::get_param(const String& param) const
{
	if (param == "source") {
		const Layer_PasteCanvas* owner = get_sub_canvas() ? find_owner(get_sub_canvas().get()) : nullptr;
		ValueBase value(owner == this ? String() : owner ? get_path(owner, this) : source);
		value.set_static(true);
		return value;
	}
	// Nobody else may look for the drawings here.
	if (param == "canvas" && is_sub_canvas_shared())
		return ValueBase(Canvas::Handle());

	EXPORT_NAME();
	EXPORT_VERSION();

	return Layer_Switch::get_param(param);
}

void
Layer_LullabyDrawingClone::on_canvas_set()
{
	// The canvas of the drawings stays inside its owner.
	if (is_sub_canvas_shared())
		Layer_Composite::on_canvas_set();
	else
		Layer_Switch::on_canvas_set();
}

String
Layer_LullabyDrawingClone::get_path(const Layer* layer, const Layer* clone)
{
	String path;
	while (layer && layer->get_canvas()) {
		const Canvas::LooseHandle canvas = layer->get_canvas();
		path = name_in_path(canvas.get(), layer, clone) + (path.empty() ? "" : "/") + path;
		if (!canvas->is_inline())
			break;
		layer = find_owner(canvas.get());
	}
	return path;
}

void
Layer_LullabyDrawingClone::update()
{
	if (!is_in_scene(this))
		return;
	if (const Canvas::Handle drawings = get_sub_canvas()) {
		const Layer_PasteCanvas* owner = find_owner(drawings.get());
		if (drawings->is_inline() && owner && drawings->parent() != owner->get_canvas())
			drawings->set_inline(owner->get_canvas());
		if (was_shared != (owner != this)) {
			was_shared = !was_shared;
			signal_subcanvas_changed()(); // the list of layers shows the drawings in their owner
		}
		return;
	}
	if (source.empty())
		return;
	const Layer::Handle layer = find_layer(get_canvas()->get_non_inline_ancestor().get(), source, this);
	const etl::handle<Layer_Switch> original = etl::handle<Layer_Switch>::cast_dynamic(layer);
	if (!original || !original->get_sub_canvas() || is_inside(this, original->get_sub_canvas().get()))
		return;
	set_sub_canvas(original->get_sub_canvas());
	was_shared = true;
	on_childs_changed();
	clear_time_mark();
	changed();
}

void
Layer_LullabyDrawingClone::update_all()
{
	for (Layer_LullabyDrawingClone* clone : list_clones())
		clone->update();
}

void
Layer_LullabyDrawingClone::unlink_cycles(const Layer* layer, const Canvas* canvas)
{
	for (Layer_LullabyDrawingClone* clone : list_clones())
		if (clone->get_sub_canvas() && is_inside(clone, layer) && is_inside(canvas, clone->get_sub_canvas().get())) {
			clone->source = clone->get_param("source").get(String());
			clone->set_sub_canvas(nullptr);
		}
}
