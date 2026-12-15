/* === L U L L A B Y ======================================================= */
/*!	\file valuedesccreateik.h
**	\brief Action to wire two connected bones to the 2-bone IK converter ("Create IK").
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

#ifndef __SYNFIG_APP_ACTION_VALUEDESCCREATEIK_H
#define __SYNFIG_APP_ACTION_VALUEDESCCREATEIK_H

#include <list>
#include <synfigapp/action.h>
#include <synfigapp/value_desc.h>

namespace synfigapp {

namespace Action {

class ValueDescCreateIK :
	public Super
{
private:
	ValueDesc value_desc;
	std::list<ValueDesc> selected_value_descs;
	synfig::Time time;
	bool apply_constraints;
	synfig::Real constraint_weight;
	synfig::String min_angles_spec;
	synfig::String max_angles_spec;

public:
	ValueDescCreateIK();

	static ParamVocab get_param_vocab();
	static bool is_candidate(const ParamList& x);

	virtual bool set_param(const synfig::String& name, const Param& param) override;
	virtual bool is_ready() const override;

	virtual void prepare() override;

	ACTION_MODULE_EXT
};

} // END of namespace Action

} // END of namespace synfigapp

#endif
