/* === L U L L A B Y ======================================================= */
/*!	\file valuenode_lullaby_expression.h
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

#ifndef __SYNFIG_VALUENODE_LULLABY_EXPRESSION_H
#define __SYNFIG_VALUENODE_LULLABY_EXPRESSION_H

#include <map>
#include <mutex>

#include <synfig/lullaby_expression.h>
#include <synfig/valuenode.h>

namespace synfig {

/*!	Calculates its value with the formula of its "expression" link (see LullabyExpression).
**	Angles are in degrees and times in frames, like the numbers the animator sees.
**	The exported values that the formula names are parents-children in the graph of nodes as if they were links,
**	so a change in them reaches what uses the expression. The names follow a rename of the value.
**	When the formula has a mistake the result is the "base" value.
*/
class ValueNode_LullabyExpression : public LinkableValueNode
{
	struct Reference
	{
		ValueNode::RHandle node;
		ValueNode* watched = nullptr;
		sigc::connection id_changed;
	};

	ValueNode::RHandle expression_;
	ValueNode::RHandle base_;

	mutable std::mutex mutex_;
	mutable String text_;
	mutable LullabyExpression::Handle formula_;
	mutable std::map<String, Reference> references_;

	struct Environment;

	ValueNode_LullabyExpression(Type& type);

	LullabyExpression::Handle get_formula(const String& text) const;
	//! Find the values that the formula names, and drop the ones it does not name anymore
	std::vector<ValueNode::Handle> resolve(const LullabyExpression& formula) const;
	ValueNode::Handle find_exported(const String& name) const;
	void drop(Reference& reference) const;
	void on_reference_renamed(String name);
	bool evaluate(const String& text, const Time& t, ValueBase& result, String& error) const;

public:
	typedef etl::handle<ValueNode_LullabyExpression> Handle;
	typedef etl::handle<const ValueNode_LullabyExpression> ConstHandle;

	static ValueNode_LullabyExpression* create(const ValueBase& value = ValueBase(), etl::loose_handle<Canvas> canvas = nullptr);
	virtual ~ValueNode_LullabyExpression();

	virtual String get_name() const override;
	virtual String get_local_name() const override;
	static bool check_type(Type& type);

	virtual ValueBase operator()(Time t) const override;

	//! Why there is no result at \a t, or an empty text when the formula works
	String get_error(const Time& t) const;

	//! Result of another text in the place of this one, without changing anything.
	//! \return false with the reason in \a error, and \a result untouched
	bool try_text(const String& text, const Time& t, ValueBase& result, String& error) const;

	//! The text that leaves a value of this type as it is
	static String get_default_text(const Type& type);

protected:
	virtual LinkableValueNode* create_new() const override;
	virtual bool set_link_vfunc(int i, ValueNode::Handle value) override;
	virtual ValueNode::LooseHandle get_link_vfunc(int i) const override;
	virtual Vocab get_children_vocab_vfunc() const override;
	virtual void on_changed() override;
	virtual void get_times_vfunc(Node::time_set& set) const override;
	virtual void get_values_vfunc(std::map<Time, ValueBase>& x) const override;
};

} // END of namespace synfig

#endif
