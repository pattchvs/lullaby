/* === S Y N F I G ========================================================= */
/*!	\file layer_sound.cpp
**	\brief Implementation of the "Sound" layer
**
**	\legal
**	......... ... 2014 Ivan Mahonin
**
**	This file is part of Synfig.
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
/* ========================================================================= */

/* === H E A D E R S ======================================================= */

#ifdef USING_PCH
#	include "pch.h"
#else
#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include <glibmm/convert.h>

#include <synfig/localization.h>

#include <synfig/real.h>
#include <synfig/soundprocessor.h>
#include <synfig/string.h>
#include <synfig/time.h>
#include <synfig/value.h>
#include <synfig/canvasfilenaming.h>
#include <synfig/context.h>

#include "layer_sound.h"
#include <algorithm>
#include <synfig/valuenodes/valuenode_animated.h>

#endif

/* === U S I N G =========================================================== */

using namespace synfig;

/* === G L O B A L S ======================================================= */

SYNFIG_LAYER_INIT(Layer_Sound);
SYNFIG_LAYER_SET_NAME(Layer_Sound,"sound");
SYNFIG_LAYER_SET_LOCAL_NAME(Layer_Sound,N_("Sound"));
SYNFIG_LAYER_SET_CATEGORY(Layer_Sound,N_("Other"));
SYNFIG_LAYER_SET_VERSION(Layer_Sound,"0.1");

/* === P R O C E D U R E S ================================================= */

/* === M E T H O D S ======================================================= */

/* === E N T R Y P O I N T ================================================= */

Layer_Sound::Layer_Sound():
	Layer_Invisible(),
	param_filename(String()),
	param_delay(Time()),
	param_volume(Real(1.0))
{
	SET_INTERPOLATION_DEFAULTS();
	SET_STATIC_DEFAULTS();
}

bool
Layer_Sound::set_param(const String &param, const ValueBase &value)
{
	IMPORT_VALUE_PLUS(param_filename,
		{
			param_filename = FileSystem::fix_slashes(value.get(String()));
		}
		);
	IMPORT_VALUE(param_delay);
	IMPORT_VALUE(param_volume);

	return Layer::set_param(param,value);
}

ValueBase
Layer_Sound::get_param(const String &param)const
{
	EXPORT_VALUE(param_filename);
	EXPORT_VALUE(param_delay);
	EXPORT_VALUE(param_volume);

	EXPORT_NAME();
	EXPORT_VERSION();

	return Layer::get_param(param);
}

Layer::Vocab
Layer_Sound::get_param_vocab()const
{
	Layer::Vocab ret(Layer::get_param_vocab());

	ret.push_back(ParamDesc("filename")
		.set_local_name(_("Filename"))
		.set_description(_("Path to sound file"))
		.set_static(true)
		.set_hint("filename")
	);

	ret.push_back(ParamDesc("delay")
		.set_local_name(_("Delay"))
		.set_description(_("Delay before play"))
		.set_static(true)
	);

	ret.push_back(ParamDesc("volume")
		.set_local_name(_("Volume"))
		.set_description(_("Volume of sound"))
		.set_static(true)
	);

	return ret;
}

void
Layer_Sound::fill_sound_processor(SoundProcessor &soundProcessor) const
{
	if (!get_canvas() || !get_canvas()->get_file_system())
		return;

	String filename = param_filename.get(String());
	filename = CanvasFileNaming::make_full_filename(get_canvas()->get_file_name(), filename);
	filename = get_canvas()->get_file_system()->get_real_uri(filename);
	if (filename.empty())
		return;
	filename = Glib::filename_from_uri(filename);
	if (filename.empty())
		return;

	Time delay = param_delay.get(Time());
	Real volume = param_volume.get(Real());
	Time fade_in(0), fade_out(0), crop_start(0), crop_end(-1);
	// An animated volume that rises from silence and falls back to it is played as a fade in
	// and a fade out; the sound ends where it falls silent. Older files keep a single volume.
	auto found = dynamic_param_list().find("volume");
	if (found != dynamic_param_list().end())
		if (ValueNode_Animated::Handle anim = ValueNode_Animated::Handle::cast_dynamic(ValueNode::Handle(found->second))) {
			const WaypointList& list = anim->waypoint_list();
			if (list.size() >= 2) {
				std::vector<std::pair<Time, Real> > points;
				for (const Waypoint& w : list) points.push_back({ w.get_time(), w.get_value(w.get_time()).get(Real()) });
				std::sort(points.begin(), points.end());
				Real peak = 0;
				for (const auto& p : points) peak = std::max(peak, p.second);
				volume = peak;
				const size_t n = points.size();
				if (points[0].second <= 1e-6 && points[1].second > 1e-6) {
					fade_in = points[1].first - points[0].first;
					// Silent until then: the sound starts there (a sound cut in two)
					if (points[0].first > delay + 1e-4) crop_start = points[0].first - delay;
				}
				if (points[n - 1].second <= 1e-6 && points[n - 2].second > 1e-6) {
					fade_out = points[n - 1].first - points[n - 2].first;
					crop_end = std::max(Time(0), points[n - 1].first - delay);
				}
			}
		}
	soundProcessor.addSound(SoundProcessor::PlayOptions(delay + crop_start, volume, crop_start, crop_end, fade_in, fade_out),
	                        SoundProcessor::Sound(filename));
}
