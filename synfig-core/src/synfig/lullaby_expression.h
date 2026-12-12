/* === L U L L A B Y ======================================================= */
/*!	\file lullaby_expression.h
**	\brief Parser and evaluator of the text of an expression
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

#ifndef __SYNFIG_LULLABY_EXPRESSION_H
#define __SYNFIG_LULLABY_EXPRESSION_H

#include <memory>
#include <vector>

#include <synfig/real.h>
#include <synfig/string.h>

namespace synfig {

/*!	A formula in text, like the ones of Harmony's expression columns:
**	`value("ease_1", currentFrame - 5) * 2 + sin(currentFrame / 10)`.
**
**	It has numbers, arithmetic, comparisons, && || ! and ?:, currentFrame, numFrames, fps, PI, the functions
**	of functions(), value("name"[, frame]) for an exported value and base[(frame)] for the value that the
**	expression replaced. Positions are read with .x and .y, and written as two formulas with a comma between them.
**	There are no variables, loops or scripts: the same frame always gives the same number.
*/
class LullabyExpression
{
public:
	typedef std::shared_ptr<const LullabyExpression> Handle;

	enum Component { WHOLE, X, Y };
	static constexpr int BASE = -1;

	//! What the formula sees
	struct Environment
	{
		Real frame = 0, frames = 0, fps = 24;

		virtual ~Environment() { }
		//! Read names()[\a index], or the base value, at \a frame. Numbers are WHOLE. Throw a String to report an error.
		virtual Real read(int index, Real frame, Component component) const = 0;
	};

	struct Function
	{
		const char* name;
		const char* arguments;
		int min_arguments, max_arguments;
	};

	//! Never null: a text with a mistake has an error()
	static Handle parse(const String& text);

	static const std::vector<Function>& functions();

	//! \a name as it goes inside value()
	static String quote(const String& name);
	//! \a text with the references to \a from changed to \a to
	static String rename(const String& text, const String& from, const String& to);

	const String& error() const { return error_; }
	//! Byte of the text where the error is
	size_t error_position() const { return error_position_; }

	//! Exported values that the formula reads, each once
	const std::vector<String>& names() const { return names_; }

	//! Is the result a position?
	bool is_vector() const { return roots_.size() == 2; }

	//! Writes one number, or two for a position. Returns false and the reason when there is no result.
	bool evaluate(const Environment& environment, Real* result, String& error) const;

private:
	class Parser;

	struct Node
	{
		int op;
		Real number;
		int index;
		std::vector<int> arguments;
	};

	struct NameRange { size_t begin, end; int index; };

	std::vector<Node> nodes_;
	std::vector<int> roots_;
	std::vector<String> names_;
	std::vector<NameRange> ranges_;
	String error_;
	size_t error_position_ = 0;

	Real evaluate_node(const Environment& environment, int node) const;
};

} // END of namespace synfig

#endif
