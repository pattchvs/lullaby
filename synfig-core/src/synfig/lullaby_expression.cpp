/* === L U L L A B Y ======================================================= */
/*!	\file lullaby_expression.cpp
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

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "lullaby_expression.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <locale>
#include <sstream>

#include <synfig/general.h>
#include <synfig/localization.h>

#endif

using namespace synfig;

namespace {

constexpr Real EXPRESSION_PI = 3.14159265358979323846;
constexpr Real EXPRESSION_E = 2.71828182845904523536;
constexpr int MAX_DEPTH = 100;

enum Op {
	NUMBER, FRAME, FRAMES, FPS,
	READ, READ_X, READ_Y, // index: name; argument: frame, or nothing for now
	NEGATE, NOT,
	ADD, SUBTRACT, MULTIPLY, DIVIDE, MODULO,
	LESS, LESS_EQUAL, GREATER, GREATER_EQUAL, EQUAL, NOT_EQUAL,
	AND, OR, CHOOSE,
	CALL // index: function
};

enum FunctionId {
	F_ABS, F_ACOS, F_ASIN, F_ATAN, F_ATAN2, F_CEIL, F_CLAMP, F_COS, F_DEGREES, F_EXP, F_FLOOR, F_LERP, F_LOG,
	F_MAX, F_MIN, F_MOD, F_POW, F_RADIANS, F_RANDOM, F_ROUND, F_SIGN, F_SIN, F_SQRT, F_TAN, F_TRUNC
};

//! Remainder with the sign of the divisor, so a loop also works before frame 0
Real
modulo(Real a, Real b)
{
	const Real r = std::fmod(a, b);
	return r != 0 && (r < 0) != (b < 0) ? r + b : r;
}

//! Same number on every machine: only integers are mixed
Real
random_number(Real seed, Real other)
{
	const auto whole = [](Real x) { return (uint64_t)(int64_t)std::max(Real(-1e15), std::min(Real(1e15), std::floor(x + 1e-6))); };
	uint64_t x = whole(seed)*0x9E3779B97F4A7C15ULL + whole(other)*0xD1B54A32D192ED03ULL + 0x632BE59BD9B4E019ULL;
	x = (x ^ (x >> 30))*0xBF58476D1CE4E5B9ULL;
	x = (x ^ (x >> 27))*0x94D049BB133111EBULL;
	x ^= x >> 31;
	return Real(x >> 11)/Real(1ULL << 53);
}

struct ParseError { String message; size_t position; };

bool is_letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
bool is_digit(char c) { return c >= '0' && c <= '9'; }

} // END of anonymous namespace

const std::vector<LullabyExpression::Function>&
LullabyExpression::functions()
{
	// In the order of FunctionId
	static const std::vector<Function> list = {
		{ "abs", "x", 1, 1 }, { "acos", "x", 1, 1 }, { "asin", "x", 1, 1 }, { "atan", "x", 1, 1 }, { "atan2", "y, x", 2, 2 },
		{ "ceil", "x", 1, 1 }, { "clamp", "x, min, max", 3, 3 }, { "cos", "x", 1, 1 }, { "degrees", "x", 1, 1 },
		{ "exp", "x", 1, 1 }, { "floor", "x", 1, 1 }, { "lerp", "a, b, t", 3, 3 }, { "log", "x", 1, 1 },
		{ "max", "a, b", 1, 16 }, { "min", "a, b", 1, 16 }, { "mod", "x, n", 2, 2 }, { "pow", "x, n", 2, 2 },
		{ "radians", "x", 1, 1 }, { "random", "seed", 1, 2 }, { "round", "x", 1, 1 }, { "sign", "x", 1, 1 },
		{ "sin", "x", 1, 1 }, { "sqrt", "x", 1, 1 }, { "tan", "x", 1, 1 }, { "trunc", "x", 1, 1 }
	};
	return list;
}

class LullabyExpression::Parser
{
	const String& text_;
	LullabyExpression& out_;
	size_t pos_ = 0;
	int depth_ = 0;

	struct Deeper
	{
		Parser& parser;
		explicit Deeper(Parser& parser): parser(parser)
			{ if (++parser.depth_ > MAX_DEPTH) parser.fail(_("The formula is too deep")); }
		~Deeper() { --parser.depth_; }
	};

	[[noreturn]] void fail(const String& message) const { throw ParseError{ message, pos_ }; }
	[[noreturn]] void fail(const String& message, size_t position) const { throw ParseError{ message, position }; }

	void skip()
	{
		while (pos_ < text_.size() && std::strchr(" \t\r\n", text_[pos_]))
			++pos_;
	}

	bool take(const char* token)
	{
		skip();
		const size_t size = std::strlen(token);
		if (text_.compare(pos_, size, token) != 0)
			return false;
		pos_ += size;
		return true;
	}

	void need(const char* token)
	{
		if (!take(token))
			fail(strprintf(_("Expected '%s'"), token));
	}

	int add(int op, std::vector<int> arguments = {}, int index = 0, Real number = 0)
	{
		out_.nodes_.push_back(Node{ op, number, index, std::move(arguments) });
		return (int)out_.nodes_.size() - 1;
	}

	String word()
	{
		const size_t begin = pos_;
		while (pos_ < text_.size() && (is_letter(text_[pos_]) || is_digit(text_[pos_])))
			++pos_;
		return text_.substr(begin, pos_ - begin);
	}

	int number()
	{
		const size_t begin = pos_;
		while (pos_ < text_.size() && is_digit(text_[pos_])) ++pos_;
		if (pos_ < text_.size() && text_[pos_] == '.') {
			++pos_;
			while (pos_ < text_.size() && is_digit(text_[pos_])) ++pos_;
		}
		if (pos_ < text_.size() && (text_[pos_] == 'e' || text_[pos_] == 'E')) {
			size_t end = pos_ + 1;
			if (end < text_.size() && (text_[end] == '+' || text_[end] == '-')) ++end;
			if (end < text_.size() && is_digit(text_[end])) {
				while (end < text_.size() && is_digit(text_[end])) ++end;
				pos_ = end;
			}
		}
		// strtod would follow the language of the system
		std::istringstream stream(text_.substr(begin, pos_ - begin));
		stream.imbue(std::locale::classic());
		Real value = 0;
		if (!(stream >> value) || (pos_ < text_.size() && (is_letter(text_[pos_]) || is_digit(text_[pos_]) || text_[pos_] == '.')))
			fail(_("Bad number"), begin);
		return add(NUMBER, {}, 0, value);
	}

	//! A name between quotes; returns its place in names_
	int name()
	{
		skip();
		const size_t start = pos_;
		const char quote = pos_ < text_.size() ? text_[pos_] : '\0';
		if (quote != '"' && quote != '\'')
			fail(_("Expected the name of a value between quotes"));
		++pos_;
		String result;
		while (pos_ < text_.size() && text_[pos_] != quote) {
			if (text_[pos_] == '\\' && pos_ + 1 < text_.size())
				++pos_;
			result += text_[pos_++];
		}
		if (pos_ >= text_.size())
			fail(_("The name has no closing quote"), start);
		++pos_;
		if (result.empty())
			fail(_("Expected the name of a value between quotes"), start);
		const std::vector<String>::iterator found = std::find(out_.names_.begin(), out_.names_.end(), result);
		const int index = (int)(found - out_.names_.begin());
		if (found == out_.names_.end())
			out_.names_.push_back(result);
		out_.ranges_.push_back(NameRange{ start, pos_, index });
		return index;
	}

	//! Optional .x or .y after a value
	int read(int index, std::vector<int> arguments)
	{
		int op = READ;
		if (take(".")) {
			const size_t begin = pos_;
			const String component = word();
			if (component != "x" && component != "y")
				fail(_("Expected .x or .y"), begin);
			op = component == "x" ? READ_X : READ_Y;
		}
		return add(op, std::move(arguments), index);
	}

	int identifier()
	{
		const size_t begin = pos_;
		String id = word();
		if (id == "Math") {
			need(".");
			id = word();
		}
		if (id == "currentFrame") return add(FRAME);
		if (id == "numFrames") return add(FRAMES);
		if (id == "fps") return add(FPS);
		if (id == "PI" || id == "pi") return add(NUMBER, {}, 0, EXPRESSION_PI);
		if (id == "E") return add(NUMBER, {}, 0, EXPRESSION_E);
		if (id == "true" || id == "false") return add(NUMBER, {}, 0, id == "true");

		if (id == "base") {
			std::vector<int> arguments;
			if (take("(")) {
				arguments.push_back(choose());
				need(")");
			}
			return read(BASE, arguments);
		}
		if (id == "value") {
			need("(");
			// column("name") is how Harmony writes it
			const size_t inner = (skip(), pos_);
			const bool column = word() == "column";
			if (column)
				need("(");
			else
				pos_ = inner;
			const int index = name();
			if (column)
				need(")");
			std::vector<int> arguments;
			if (take(","))
				arguments.push_back(choose());
			need(")");
			return read(index, arguments);
		}

		const std::vector<Function>& list = functions();
		for (size_t i = 0; i < list.size(); ++i) {
			if (id != list[i].name)
				continue;
			need("(");
			std::vector<int> arguments;
			if (!take(")")) {
				do
					arguments.push_back(choose());
				while (take(","));
				need(")");
			}
			const int count = (int)arguments.size();
			if (count < list[i].min_arguments || count > list[i].max_arguments)
				fail(strprintf(_("Use %s(%s)"), list[i].name, list[i].arguments), begin);
			return add(CALL, std::move(arguments), (int)i);
		}
		fail(strprintf(_("Unknown name '%s'. Exported values are read with value(\"name\")"), id.c_str()), begin);
	}

	int primary()
	{
		skip();
		if (pos_ >= text_.size())
			fail(_("The formula is not complete"));
		const char c = text_[pos_];
		if (take("(")) {
			const int node = choose();
			need(")");
			return node;
		}
		if (is_digit(c) || (c == '.' && pos_ + 1 < text_.size() && is_digit(text_[pos_ + 1])))
			return number();
		if (is_letter(c))
			return identifier();
		fail(_("Expected a number, a name or '('"));
	}

	int unary()
	{
		const Deeper deeper(*this);
		skip();
		if (take("-")) return add(NEGATE, { unary() });
		if (take("+")) return unary();
		if (text_.compare(pos_, 2, "!=") != 0 && take("!")) return add(NOT, { unary() });
		return primary();
	}

	int product()
	{
		int left = unary();
		for (;;) {
			if (take("*")) left = add(MULTIPLY, { left, unary() });
			else if (take("/")) left = add(DIVIDE, { left, unary() });
			else if (take("%")) left = add(MODULO, { left, unary() });
			else return left;
		}
	}

	int sum()
	{
		int left = product();
		for (;;) {
			if (take("+")) left = add(ADD, { left, product() });
			else if (take("-")) left = add(SUBTRACT, { left, product() });
			else return left;
		}
	}

	int comparison()
	{
		int left = sum();
		for (;;) {
			if (take("<=")) left = add(LESS_EQUAL, { left, sum() });
			else if (take(">=")) left = add(GREATER_EQUAL, { left, sum() });
			else if (take("<")) left = add(LESS, { left, sum() });
			else if (take(">")) left = add(GREATER, { left, sum() });
			else return left;
		}
	}

	int equality()
	{
		int left = comparison();
		for (;;) {
			if (take("===") || take("==")) left = add(EQUAL, { left, comparison() });
			else if (take("!==") || take("!=")) left = add(NOT_EQUAL, { left, comparison() });
			else return left;
		}
	}

	int both()
	{
		int left = equality();
		while (take("&&")) left = add(AND, { left, equality() });
		return left;
	}

	int either()
	{
		int left = both();
		while (take("||")) left = add(OR, { left, both() });
		return left;
	}

	int choose()
	{
		const Deeper deeper(*this);
		const int condition = either();
		if (!take("?"))
			return condition;
		const int yes = choose();
		need(":");
		const int no = choose();
		return add(CHOOSE, { condition, yes, no });
	}

public:
	Parser(const String& text, LullabyExpression& out): text_(text), out_(out) { }

	void run()
	{
		// A long sum makes a deep tree too, and the evaluation follows it
		if (text_.size() > 8192)
			fail(_("The formula is too long"), 8192);
		out_.roots_.push_back(choose());
		if (take(","))
			out_.roots_.push_back(choose());
		take(";");
		skip();
		if (pos_ < text_.size())
			fail(strprintf(_("Unexpected text '%s'"), text_.substr(pos_, 20).c_str()));
	}
};

LullabyExpression::Handle
LullabyExpression::parse(const String& text)
{
	std::shared_ptr<LullabyExpression> expression(new LullabyExpression());
	try {
		Parser(text, *expression).run();
	} catch (const ParseError& error) {
		expression->nodes_.clear();
		expression->roots_.clear();
		expression->error_ = error.message;
		expression->error_position_ = std::min(error.position, text.size());
	}
	return expression;
}

String
LullabyExpression::quote(const String& name)
{
	String result = "\"";
	for (const char c : name) {
		if (c == '"' || c == '\\')
			result += '\\';
		result += c;
	}
	return result + '"';
}

String
LullabyExpression::rename(const String& text, const String& from, const String& to)
{
	const Handle expression = parse(text);
	String result = text;
	// From the end, so the other places stay right
	for (std::vector<NameRange>::const_reverse_iterator range = expression->ranges_.rbegin(); range != expression->ranges_.rend(); ++range)
		if (expression->names_[range->index] == from)
			result.replace(range->begin, range->end - range->begin, quote(to));
	return result;
}

Real
LullabyExpression::evaluate_node(const Environment& environment, int index) const
{
	const Node& node = nodes_[index];
	const auto argument = [&](size_t i) { return evaluate_node(environment, node.arguments[i]); };
	switch (node.op) {
	case NUMBER: return node.number;
	case FRAME: return environment.frame;
	case FRAMES: return environment.frames;
	case FPS: return environment.fps;
	case READ:
	case READ_X:
	case READ_Y: {
		const Real frame = node.arguments.empty() ? environment.frame : argument(0);
		if (!std::isfinite(frame))
			throw String(_("The frame is not a number"));
		return environment.read(node.index, frame, node.op == READ ? WHOLE : node.op == READ_X ? X : Y);
	}
	case NEGATE: return -argument(0);
	case NOT: return argument(0) == 0;
	case ADD: return argument(0) + argument(1);
	case SUBTRACT: return argument(0) - argument(1);
	case MULTIPLY: return argument(0)*argument(1);
	case DIVIDE:
	case MODULO: {
		const Real a = argument(0), b = argument(1);
		if (b == 0)
			throw String(_("Division by zero"));
		return node.op == DIVIDE ? a/b : modulo(a, b);
	}
	case LESS: return argument(0) < argument(1);
	case LESS_EQUAL: return argument(0) <= argument(1);
	case GREATER: return argument(0) > argument(1);
	case GREATER_EQUAL: return argument(0) >= argument(1);
	case EQUAL: return argument(0) == argument(1);
	case NOT_EQUAL: return argument(0) != argument(1);
	case AND: return argument(0) != 0 && argument(1) != 0;
	case OR: return argument(0) != 0 || argument(1) != 0;
	case CHOOSE: return argument(0) != 0 ? argument(1) : argument(2);
	case CALL: break;
	}

	std::vector<Real> x;
	for (size_t i = 0; i < node.arguments.size(); ++i)
		x.push_back(argument(i));
	switch (node.index) {
	case F_ABS: return std::fabs(x[0]);
	case F_ACOS: return std::acos(x[0]);
	case F_ASIN: return std::asin(x[0]);
	case F_ATAN: return std::atan(x[0]);
	case F_ATAN2: return std::atan2(x[0], x[1]);
	case F_CEIL: return std::ceil(x[0]);
	case F_CLAMP: return std::max(x[1], std::min(x[2], x[0]));
	case F_COS: return std::cos(x[0]);
	case F_DEGREES: return x[0]*180/EXPRESSION_PI;
	case F_EXP: return std::exp(x[0]);
	case F_FLOOR: return std::floor(x[0]);
	case F_LERP: return x[0] + (x[1] - x[0])*x[2];
	case F_LOG: return std::log(x[0]);
	case F_MAX: return *std::max_element(x.begin(), x.end());
	case F_MIN: return *std::min_element(x.begin(), x.end());
	case F_MOD:
		if (x[1] == 0)
			throw String(_("Division by zero"));
		return modulo(x[0], x[1]);
	case F_POW: return std::pow(x[0], x[1]);
	case F_RADIANS: return x[0]*EXPRESSION_PI/180;
	case F_RANDOM: return random_number(x[0], x.size() > 1 ? x[1] : 0);
	case F_ROUND: return std::floor(x[0] + 0.5);
	case F_SIGN: return (x[0] > 0) - (x[0] < 0);
	case F_SIN: return std::sin(x[0]);
	case F_SQRT: return std::sqrt(x[0]);
	case F_TAN: return std::tan(x[0]);
	case F_TRUNC: return std::trunc(x[0]);
	}
	return 0;
}

bool
LullabyExpression::evaluate(const Environment& environment, Real* result, String& error) const
{
	if (!error_.empty()) {
		error = error_;
		return false;
	}
	try {
		for (size_t i = 0; i < roots_.size(); ++i) {
			result[i] = evaluate_node(environment, roots_[i]);
			if (!std::isfinite(result[i]))
				throw String(_("The result is not a number"));
		}
	} catch (const String& message) {
		error = message;
		return false;
	}
	return true;
}
