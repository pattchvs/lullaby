/* === L U L L A B Y ======================================================= */
/*!	\file synfigapp/rigparts.cpp
**	\brief Parts of a rig marked on its layers
**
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

#include <synfigapp/rigparts.h>

#include <cctype>
#include <sstream>

#include <synfigapp/action.h>
#include <synfigapp/canvasinterface.h>
#include <synfigapp/instance.h>
#include <synfigapp/localization.h>

#endif

using namespace synfig;
using namespace synfigapp;

namespace {

const char* const kPrefix = "part:";

// Most precise first: "eye_lid" is an eyelid before an eye, "hand_sleeve" a hand before clothes.
// Guessed when asked, not stored: a better table also serves scenes made before it.
const std::vector<RigParts::Part> kParts = {
	{ "eyelids", N_("Eyelids"),  "lid lids eyelid eyelids blink palpebra palpebras parpado parpados piscada" },
	{ "brows",   N_("Eyebrows"), "brow brows eyebrow eyebrows sobrancelha sobrancelhas ceja cejas" },
	{ "eyes",    N_("Eyes"),     "eye eyes pupil pupils iris olho olhos pupila pupilas ojo ojos" },
	{ "mouth",   N_("Mouth"),    "mouth mouths mth lip lips teeth tooth tongue boca bocas labio labios dente dentes lingua labios dientes lengua" },
	{ "hand",    N_("Hand"),     "hand hands finger fingers thumb fist palm mao maos dedo dedos polegar mano manos" },
	{ "foot",    N_("Foot"),     "foot feet toe toes shoe shoes boot boots pe pes sapato sapatos bota botas pie pies zapato zapatos" },
	{ "arm",     N_("Arm"),      "arm arms forearm uarm farm elbow braco bracos antebraco cotovelo brazo brazos codo" },
	{ "leg",     N_("Leg"),      "leg legs thigh shin knee perna pernas coxa canela joelho pierna piernas muslo rodilla" },
	{ "tail",    N_("Tail"),     "tail rabo cauda cola" },
	{ "hair",    N_("Hair"),     "hair bangs fringe ponytail cabelo cabelos franja pelo cabello" },
	{ "clothes", N_("Clothes"),  "shirt sleeve sleeves pants skirt sweater jacket coat hat cap hood scarf collar belt camisa camiseta manga mangas calca saia casaco touca chapeu bone gorro cinto gola falda chaqueta sombrero" },
	{ "head",    N_("Head"),     "head face ear ears nose cheek chin skull cabeca rosto cara orelha orelhas nariz bochecha queixo cabeza oreja orejas" },
	{ "torso",   N_("Torso"),    "torso chest body hip hips pelvis waist neck tronco peito corpo quadril cintura pescoco pecho cuerpo cadera cuello" },
	{ "other",   N_("Other"),    "" },
};

//! Lower case without accents: "Mão" -> "mao"
std::string fold(const std::string& text)
{
	static const char* const kFrom[] = { "á","à","â","ã","ä","é","ê","è","í","ì","ó","ô","õ","ò","ö","ú","ù","ü","ç","ñ",
		"Á","À","Â","Ã","É","Ê","Í","Ó","Ô","Õ","Ú","Ç","Ñ" };
	static const char* const kTo[] = { "a","a","a","a","a","e","e","e","i","i","o","o","o","o","o","u","u","u","c","n",
		"a","a","a","a","e","e","i","o","o","o","u","c","n" };
	std::string out;
	for (size_t i = 0; i < text.size();) {
		bool done = false;
		if ((unsigned char)text[i] >= 0x80)
			for (size_t k = 0; k < sizeof(kFrom) / sizeof(kFrom[0]); ++k) {
				const size_t n = std::char_traits<char>::length(kFrom[k]);
				if (text.compare(i, n, kFrom[k]) == 0) { out += kTo[k]; i += n; done = true; break; }
			}
		if (!done) { out += text[i]; ++i; }
	}
	return out;
}

//! "Brayo_Mouth_Chart1" -> brayo, mouth, chart; "LowerLid" -> lower, lid; "ponta-pe" -> ponta, pe
std::vector<std::string> words_of(const std::string& name)
{
	const std::string text = fold(name);
	std::vector<std::string> out;
	std::string word;
	auto flush = [&]() {
		while (!word.empty() && std::isdigit((unsigned char)word.back())) word.pop_back();
		if (!word.empty()) out.push_back(word);
		word.clear();
	};
	for (size_t i = 0; i < text.size(); ++i) {
		const unsigned char c = text[i];
		if (!std::isalnum(c)) { flush(); continue; }
		// a capital after a small letter starts a word
		if (std::isupper(c) && i > 0 && std::islower((unsigned char)text[i - 1])) flush();
		word += (char)std::tolower(c);
	}
	flush();
	return out;
}

} // namespace

const std::vector<RigParts::Part>&
RigParts::parts()
{
	return kParts;
}

const RigParts::Part*
RigParts::find_part(const std::string& key)
{
	for (const Part& p : kParts) if (key == p.key) return &p;
	return nullptr;
}

std::string
RigParts::readable(const std::string& name)
{
	std::string out;
	bool space = false;
	for (char c : name) {
		if (c == '_' || c == '-' || c == ' ') { space = !out.empty(); continue; }
		if (space) out += ' ';
		space = false;
		out += c;
	}
	if (out.empty()) return name;
	// Only the first letter, when it is plain ASCII: accented names keep their case
	if (out[0] >= 'a' && out[0] <= 'z') out[0] = char(out[0] - 'a' + 'A');
	return out;
}

std::string
RigParts::guess(const std::string& name)
{
	const std::vector<std::string> words = words_of(name);
	for (const Part& p : kParts) {
		std::istringstream list(p.words);
		for (std::string w; list >> w;)
			for (const std::string& have : words)
				if (have == w) return p.key;
	}
	return std::string();
}

std::string
RigParts::marked(const Layer::Handle& layer)
{
	if (!layer) return std::string();
	const String group = layer->get_group();
	if (group.compare(0, 5, kPrefix) != 0) return std::string();
	const std::string key = group.substr(5);
	return find_part(key) ? key : std::string();
}

std::string
RigParts::of(const Layer::Handle& layer)
{
	const std::string key = marked(layer);
	if (!key.empty() || !layer) return key;
	return guess(layer->get_description());
}

bool
RigParts::mark(etl::handle<CanvasInterface> ci, const Layer::Handle& layer, const std::string& key)
{
	if (!ci || !layer) return false;
	if (!key.empty() && !find_part(key)) return false;
	// Unmarking leaves a set of the user's own alone
	if (marked(layer) == key) return true;
	Action::Handle action = Action::create(key.empty() ? "GroupRemoveLayers" : "GroupAddLayers");
	if (!action) return false;
	action->set_param("canvas", layer->get_canvas());
	action->set_param("canvas_interface", ci);
	action->set_param("layer", layer);
	if (!key.empty()) action->set_param("group", String(kPrefix) + key);
	if (!action->is_ready()) return false;
	return ci->get_instance()->perform_action(action);
}

std::vector<Layer::Handle>
RigParts::find(const Canvas::Handle& canvas, const std::string& key, bool switches_only)
{
	std::vector<Layer::Handle> out;
	std::vector<std::pair<Canvas::Handle, int>> todo = { { canvas, 0 } };
	while (!todo.empty()) {
		const Canvas::Handle c = todo.back().first;
		const int depth = todo.back().second;
		todo.pop_back();
		if (!c || depth > 16) continue;
		for (Canvas::const_iterator it = c->begin(); it != c->end(); ++it) {
			const Layer::Handle& l = *it;
			if ((!switches_only || l->get_name() == "switch") && of(l) == key) out.push_back(l);
			const ValueBase inner = l->get_param("canvas");
			if (inner.is_valid() && inner.get_type() == type_canvas)
				todo.push_back({ inner.get(Canvas::Handle()), depth + 1 });
		}
	}
	return out;
}
