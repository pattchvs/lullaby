/* === L U L L A B Y ======================================================= */
/*!	\file valuenode_lullaby_drawing_pivot.cpp
**	\brief Vector that follows the pivot of the exposed drawing
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "valuenode_lullaby_drawing_pivot.h"

#include <locale>
#include <sstream>

#include <synfig/general.h>
#include <synfig/localization.h>
#include <synfig/valuenode_registry.h>
#include <synfig/valuenodes/valuenode_const.h>

#endif

using namespace synfig;

REGISTER_VALUENODE(ValueNode_LullabyDrawingPivot, RELEASE_VERSION_1_4_0, "lullaby_drawing_pivot", N_("Drawing Pivot"))

ValueNode_LullabyDrawingPivot::ValueNode_LullabyDrawingPivot(const ValueBase& value):
	LinkableValueNode(value.get_type())
{
	init_children_vocab();
	if (value.get_type() != type_vector)
		throw Exception::BadType(value.get_type().description.local_name);
	set_link("base", ValueNode_Const::create(value.get(Vector())));
	set_link("drawing", ValueNode_Const::create(String()));
	ValueBase pivots{String()};
	pivots.set_static(true);
	set_link("pivots", ValueNode_Const::create(pivots));
}

ValueNode_LullabyDrawingPivot::~ValueNode_LullabyDrawingPivot()
{
	unlink_all();
}

LinkableValueNode*
ValueNode_LullabyDrawingPivot::create_new() const
{
	return new ValueNode_LullabyDrawingPivot(get_type());
}

ValueNode_LullabyDrawingPivot*
ValueNode_LullabyDrawingPivot::create(const ValueBase& value, etl::loose_handle<Canvas>)
{
	return new ValueNode_LullabyDrawingPivot(value);
}

Vector
ValueNode_LullabyDrawingPivot::get_pivot(const Time& t) const
{
	const String drawing = (*drawing_)(t).get(String());
	if (drawing.empty())
		return Vector(0.0, 0.0);
	std::istringstream lines((*pivots_)(t).get(String()));
	for (String line; std::getline(lines, line);) {
		const size_t space = line.find(' ');
		const size_t name = space == String::npos ? space : line.find(' ', space + 1);
		if (name == String::npos || line.compare(name + 1, String::npos, drawing) != 0)
			continue;
		std::istringstream numbers(line.substr(0, name));
		numbers.imbue(std::locale::classic());
		Real x = 0.0, y = 0.0;
		if (numbers >> x >> y)
			return Vector(x, y);
	}
	return Vector(0.0, 0.0);
}

ValueBase
ValueNode_LullabyDrawingPivot::operator()(Time t) const
{
	return (*base_)(t).get(Vector()) + get_pivot(t);
}

LinkableValueNode::InvertibleStatus
ValueNode_LullabyDrawingPivot::is_invertible(const Time&, const ValueBase& target_value, int* link_index) const
{
	if (target_value.get_type() != type_vector)
		return INVERSE_ERROR_BAD_TYPE;
	if (link_index)
		*link_index = get_link_index_from_name("base");
	return INVERSE_OK;
}

ValueBase
ValueNode_LullabyDrawingPivot::get_inverse(const Time& t, const ValueBase& target_value) const
{
	return target_value.get(Vector()) - get_pivot(t);
}

bool
ValueNode_LullabyDrawingPivot::check_type(Type& type)
{
	return type == type_vector;
}

bool
ValueNode_LullabyDrawingPivot::set_link_vfunc(int i, ValueNode::Handle value)
{
	switch (i) {
	case 0: CHECK_TYPE_AND_SET_VALUE(base_, type_vector);
	case 1: CHECK_TYPE_AND_SET_VALUE(drawing_, type_string);
	case 2: CHECK_TYPE_AND_SET_VALUE(pivots_, type_string);
	}
	return false;
}

ValueNode::LooseHandle
ValueNode_LullabyDrawingPivot::get_link_vfunc(int i) const
{
	switch (i) {
	case 0: return base_;
	case 1: return drawing_;
	case 2: return pivots_;
	}
	return nullptr;
}

LinkableValueNode::Vocab
ValueNode_LullabyDrawingPivot::get_children_vocab_vfunc() const
{
	LinkableValueNode::Vocab ret;
	ret.push_back(ParamDesc("base")
		.set_local_name(_("Base"))
		.set_description(_("Value without the pivot of the drawing"))
	);
	ret.push_back(ParamDesc("drawing")
		.set_local_name(_("Drawing"))
		.set_description(_("Name of the exposed drawing"))
	);
	ret.push_back(ParamDesc("pivots")
		.set_local_name(_("Pivots"))
		.set_description(_("X, Y and name of each drawing. Use the Pivot Tool to change them"))
	);
	return ret;
}
