/* === L U L L A B Y ======================================================= */
/*!	\file valuenode_lullaby_drawing_pivot.h
**	\brief Vector that follows the pivot of the exposed drawing ("lullaby_drawing_pivot")
**
**	\legal
**	Copyright (c) 2026 Lullaby Contributors
**	GPL-2.0-or-later
**	\endlegal
*/
/* ========================================================================= */

#ifndef __SYNFIG_VALUENODE_LULLABY_DRAWING_PIVOT_H
#define __SYNFIG_VALUENODE_LULLABY_DRAWING_PIVOT_H

#include <synfig/valuenode.h>
#include <synfig/vector.h>

namespace synfig {

/*!	Base + the pivot of a drawing.
**
**	"drawing" is the value node that a Switch uses as Active Layer Name, so the pivot always changes
**	together with the drawing. "pivots" has a line for each drawing: X, a space, Y, a space, its name.
**	A drawing that is not in the list has its pivot at 0, 0.
*/
class ValueNode_LullabyDrawingPivot : public LinkableValueNode
{
	ValueNode::RHandle base_;
	ValueNode::RHandle drawing_;
	ValueNode::RHandle pivots_;

	explicit ValueNode_LullabyDrawingPivot(const ValueBase& value);
	Vector get_pivot(const Time& t) const;

public:
	typedef etl::handle<ValueNode_LullabyDrawingPivot> Handle;

	static ValueNode_LullabyDrawingPivot* create(const ValueBase& value = ValueBase(), etl::loose_handle<Canvas> canvas = nullptr);
	~ValueNode_LullabyDrawingPivot();

	String get_name() const override;
	String get_local_name() const override;
	static bool check_type(Type& type);

	ValueBase operator()(Time t) const override;
	InvertibleStatus is_invertible(const Time& t, const ValueBase& target_value, int* link_index = nullptr) const override;
	ValueBase get_inverse(const Time& t, const ValueBase& target_value) const override;

protected:
	LinkableValueNode* create_new() const override;
	bool set_link_vfunc(int i, ValueNode::Handle x) override;
	ValueNode::LooseHandle get_link_vfunc(int i) const override;
	Vocab get_children_vocab_vfunc() const override;
};

} // namespace synfig

#endif
