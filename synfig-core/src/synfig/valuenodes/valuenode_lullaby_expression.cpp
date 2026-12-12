/* === L U L L A B Y ======================================================= */
/*!	\file valuenode_lullaby_expression.cpp
**	\brief Value calculated by a formula in text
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

#include "valuenode_lullaby_expression.h"

#include <algorithm>
#include <cmath>

#include <synfig/canvas.h>
#include <synfig/general.h>
#include <synfig/localization.h>
#include <synfig/valuenode_registry.h>
#include <synfig/valuenodes/valuenode_const.h>
#include <synfig/vector.h>

#endif

using namespace synfig;

REGISTER_VALUENODE(ValueNode_LullabyExpression, RELEASE_VERSION_1_4_0, "lullaby_expression", N_("Expression"))

namespace {

constexpr Real FPS_WITHOUT_CANVAS = 24;

//! Expressions being calculated now, to stop one that ends up reading itself
thread_local std::vector<const ValueNode*> evaluating;

Real
read_number(const ValueNode& node, const Time& time, Real fps, LullabyExpression::Component component)
{
	const ValueBase value = node(time);
	const Type& type = value.get_type();
	if (type == type_vector) {
		if (component == LullabyExpression::WHOLE)
			throw String(_("The value is a position: add .x or .y"));
		return value.get(Vector())[component == LullabyExpression::X ? 0 : 1];
	}
	if (component != LullabyExpression::WHOLE)
		throw String(_("Only positions have .x and .y"));
	if (type == type_real) return value.get(Real());
	if (type == type_angle) return Angle::deg(value.get(Angle())).get();
	if (type == type_time) return Real(value.get(Time()))*fps;
	if (type == type_integer) return value.get(int());
	if (type == type_bool) return value.get(bool());
	throw String(_("The value is not a number or a position"));
}

} // END of anonymous namespace

struct ValueNode_LullabyExpression::Environment : public LullabyExpression::Environment
{
	const ValueNode& base;
	const std::vector<String>& names;
	const std::vector<ValueNode::Handle>& references;
	Time time;

	Environment(const ValueNode& base, const std::vector<String>& names, const std::vector<ValueNode::Handle>& references, Time time):
		base(base), names(names), references(references), time(time) { }

	Real read(int index, Real at, LullabyExpression::Component component) const override
	{
		// The current frame is the exact time, not one rebuilt from the frame
		const Time moment = at == frame ? time : Time(at/fps);
		if (index == LullabyExpression::BASE)
			return read_number(base, moment, fps, component);
		if (!references[index])
			throw strprintf(_("There is no exported value '%s' that can be read here"), names[index].c_str());
		return read_number(*references[index], moment, fps, component);
	}
};

ValueNode_LullabyExpression::ValueNode_LullabyExpression(Type& type):
	LinkableValueNode(type)
{
	if (!check_type(type))
		throw Exception::BadType(type.description.local_name);
	init_children_vocab();
	set_link("expression", ValueNode_Const::create(get_default_text(type)));
	set_link("base", ValueNode_Const::create(type));
}

ValueNode_LullabyExpression::~ValueNode_LullabyExpression()
{
	for (auto& reference : references_)
		drop(reference.second);
	unlink_all();
}

LinkableValueNode*
ValueNode_LullabyExpression::create_new() const
{
	return new ValueNode_LullabyExpression(get_type());
}

ValueNode_LullabyExpression*
ValueNode_LullabyExpression::create(const ValueBase& value, etl::loose_handle<Canvas>)
{
	ValueNode_LullabyExpression* node = new ValueNode_LullabyExpression(value.get_type());
	if (value.is_valid())
		node->set_link("base", ValueNode_Const::create(value));
	return node;
}

bool
ValueNode_LullabyExpression::check_type(Type& type)
{
	return type == type_real || type == type_angle || type == type_time || type == type_integer
		|| type == type_bool || type == type_vector;
}

String
ValueNode_LullabyExpression::get_default_text(const Type& type)
{
	return type == type_vector ? "base.x, base.y" : "base";
}

LullabyExpression::Handle
ValueNode_LullabyExpression::get_formula(const String& text) const
{
	std::lock_guard<std::mutex> lock(mutex_);
	if (!formula_ || text != text_) {
		formula_ = LullabyExpression::parse(text);
		text_ = text;
	}
	return formula_;
}

ValueNode::Handle
ValueNode_LullabyExpression::find_exported(const String& name) const
{
	Canvas::LooseHandle canvas = get_parent_canvas() ? get_parent_canvas() : get_root_canvas();
	for (; canvas; canvas = canvas->parent())
		for (const ValueNode::Handle& node : canvas->value_node_list())
			if (node && node->get_id() == name) {
				// Something that depends on this expression cannot be read by it
				if (node.get() == this || PlaceholderValueNode::Handle::cast_dynamic(node)
				 || node->is_ancestor_of(const_cast<ValueNode_LullabyExpression*>(this)))
					return nullptr;
				return node;
			}
	return nullptr;
}

void
ValueNode_LullabyExpression::drop(Reference& reference) const
{
	reference.id_changed.disconnect();
	if (reference.node && reference.node != expression_ && reference.node != base_)
		const_cast<ValueNode_LullabyExpression*>(this)->remove_child(reference.node.get());
	reference.node = nullptr;
	reference.watched = nullptr;
}

std::vector<ValueNode::Handle>
ValueNode_LullabyExpression::resolve(const LullabyExpression& formula) const
{
	ValueNode_LullabyExpression* self = const_cast<ValueNode_LullabyExpression*>(this);
	const std::vector<String>& names = formula.names();
	std::vector<ValueNode::Handle> nodes;

	std::lock_guard<std::mutex> lock(mutex_);
	for (std::map<String, Reference>::iterator it = references_.begin(); it != references_.end();) {
		// A removed or replaced value leaves its name
		const bool named = std::find(names.begin(), names.end(), it->first) != names.end();
		if (named && it->second.node && it->second.node->get_id() == it->first) {
			++it;
		} else {
			drop(it->second);
			it = references_.erase(it);
		}
	}
	for (const String& name : names) {
		std::map<String, Reference>::iterator it = references_.find(name);
		if (it == references_.end()) {
			const ValueNode::Handle node = find_exported(name);
			if (!node) {
				nodes.push_back(nullptr);
				continue;
			}
			it = references_.emplace(name, Reference()).first;
			it->second.node = node;
		}
		Reference& reference = it->second;
		// Also after a replace of the value, or when it stopped being the base
		if (!reference.node->is_child_of(this))
			self->add_child(reference.node.get());
		if (reference.watched != reference.node.get()) {
			reference.id_changed.disconnect();
			reference.id_changed = reference.node->signal_id_changed().connect(
				sigc::bind(sigc::mem_fun(*self, &ValueNode_LullabyExpression::on_reference_renamed), name));
			reference.watched = reference.node.get();
		}
		nodes.push_back(reference.node);
	}
	return nodes;
}

void
ValueNode_LullabyExpression::on_reference_renamed(String name)
{
	String new_name;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		const std::map<String, Reference>::const_iterator it = references_.find(name);
		if (it == references_.end() || !it->second.node)
			return;
		new_name = it->second.node->get_id();
	}
	const ValueNode_Const::Handle text = ValueNode_Const::Handle::cast_dynamic(expression_);
	// An empty name is a value that is not exported anymore
	if (new_name.empty() || new_name == name || !text)
		return;
	text->set_value(LullabyExpression::rename(text->get_value().get(String()), name, new_name));
}

bool
ValueNode_LullabyExpression::evaluate(const String& text, const Time& t, ValueBase& result, String& error) const
{
	const LullabyExpression::Handle formula = get_formula(text);
	if (!formula->error().empty()) {
		error = formula->error();
		return false;
	}
	const bool vector = get_type() == type_vector;
	if (formula->is_vector() != vector) {
		error = vector ? _("A position needs two formulas with a comma between them") : _("This value is a single number, without a comma");
		return false;
	}
	if (std::find(evaluating.begin(), evaluating.end(), this) != evaluating.end()) {
		error = _("The expression reads itself");
		return false;
	}

	const std::vector<ValueNode::Handle> references = resolve(*formula);
	Environment environment(*base_, formula->names(), references, t);
	environment.fps = FPS_WITHOUT_CANVAS;
	if (const Canvas::LooseHandle root = get_root_canvas()) {
		const RendDesc& desc = root->rend_desc();
		if (desc.get_frame_rate() > 0)
			environment.fps = desc.get_frame_rate();
		environment.frames = std::round(Real(desc.get_time_end() - desc.get_time_start())*environment.fps);
	}
	// Times are made from frames, so a whole frame comes back with a tiny error
	environment.frame = Real(t)*environment.fps;
	if (std::fabs(environment.frame - std::round(environment.frame)) < 1e-4)
		environment.frame = std::round(environment.frame);

	struct Guard
	{
		explicit Guard(const ValueNode* node) { evaluating.push_back(node); }
		~Guard() { evaluating.pop_back(); }
	} guard(this);

	Real number[2] = { 0, 0 };
	if (!formula->evaluate(environment, number, error))
		return false;

	const Type& type = get_type();
	if (type == type_vector)
		result = ValueBase(Vector(number[0], number[1]));
	else if (type == type_real)
		result = ValueBase(number[0]);
	else if (type == type_angle)
		result = ValueBase(Angle(Angle::deg(number[0])));
	else if (type == type_time)
		result = ValueBase(Time(number[0]/environment.fps));
	else if (type == type_bool)
		result = ValueBase(number[0] != 0);
	else
		result = ValueBase((int)std::floor(std::max(Real(-2147483647), std::min(Real(2147483647), number[0])) + 0.5));
	return true;
}

ValueBase
ValueNode_LullabyExpression::operator()(Time t) const
{
	DEBUG_LOG("SYNFIG_DEBUG_VALUENODE_OPERATORS",
		"%s:%d operator()\n", __FILE__, __LINE__);
	ValueBase result;
	String error;
	return evaluate((*expression_)(t).get(String()), t, result, error) ? result : (*base_)(t);
}

String
ValueNode_LullabyExpression::get_error(const Time& t) const
{
	ValueBase result;
	String error;
	evaluate((*expression_)(t).get(String()), t, result, error);
	return error;
}

bool
ValueNode_LullabyExpression::try_text(const String& text, const Time& t, ValueBase& result, String& error) const
{
	const bool ok = evaluate(text, t, result, error);
	// Back to the values of the real formula
	resolve(*get_formula((*expression_)(t).get(String())));
	return ok;
}

void
ValueNode_LullabyExpression::on_changed()
{
	// Be ready for a rename even if nobody asks for the value before it
	if (expression_ && base_ && get_root_canvas())
		resolve(*get_formula((*expression_)(Time(0)).get(String())));
	LinkableValueNode::on_changed();
}

void
ValueNode_LullabyExpression::get_times_vfunc(Node::time_set& set) const
{
	LinkableValueNode::get_times_vfunc(set);
	const LullabyExpression::Handle formula = get_formula((*expression_)(Time(0)).get(String()));
	for (const ValueNode::Handle& node : resolve(*formula))
		if (node) {
			const Node::time_set& times = node->get_times();
			set.insert(times.begin(), times.end());
		}
}

void
ValueNode_LullabyExpression::get_values_vfunc(std::map<Time, ValueBase>& x) const
{
	// The result can change in frames where no link changes
	calc_values(x);
}

bool
ValueNode_LullabyExpression::set_link_vfunc(int i, ValueNode::Handle value)
{
	switch (i) {
	case 0: CHECK_TYPE_AND_SET_VALUE(expression_, type_string);
	case 1: CHECK_TYPE_AND_SET_VALUE(base_, get_type());
	}
	return false;
}

ValueNode::LooseHandle
ValueNode_LullabyExpression::get_link_vfunc(int i) const
{
	switch (i) {
	case 0: return expression_;
	case 1: return base_;
	}
	return nullptr;
}

LinkableValueNode::Vocab
ValueNode_LullabyExpression::get_children_vocab_vfunc() const
{
	LinkableValueNode::Vocab ret;
	ret.push_back(ParamDesc("expression")
		.set_local_name(_("Expression"))
		.set_description(_("Formula that gives the value, such as base + sin(currentFrame / 10)"))
	);
	ret.push_back(ParamDesc("base")
		.set_local_name(_("Base"))
		.set_description(_("Value that the formula reads as base. It is also the result while the formula has a mistake"))
	);
	return ret;
}
