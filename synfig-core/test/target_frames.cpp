/*!	\file target_frames.cpp
**	\brief The time of a frame must not depend on where the render starts
**
**	\legal
**	Copyright (c) 2026 Lullaby contributors
**
**	This file is part of Lullaby, based on Synfig.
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

#include <vector>

#include <synfig/target.h>

#include "test_base.h"

using namespace synfig;

namespace {

class FrameTarget : public Target
{
public:
	bool render(ProgressCallback*) override { return true; }

	static std::vector<double> times(float fps, const char* begin, const char* end)
	{
		RendDesc desc;
		desc.set_frame_rate(fps);
		desc.set_time_start(Time(begin, fps));
		desc.set_time_end(Time(end, fps));
		FrameTarget target;
		target.set_rend_desc(&desc);
		target.curr_frame_ = 0;

		std::vector<double> result;
		Time time;
		int remaining;
		do {
			remaining = target.next_frame(time);
			result.push_back(double(time));
		} while (remaining > 0);
		return result;
	}
};

}

void test_blocks_match_a_single_render()
{
	for (float fps : {24.f, 23.976f, 25.f, 29.97f}) {
		const std::vector<double> whole = FrameTarget::times(fps, "0f", "1440f");
		ASSERT_EQUAL(size_t(1441), whole.size())
		const std::vector<double> block = FrameTarget::times(fps, "1007f", "1013f");
		ASSERT_EQUAL(size_t(7), block.size())
		for (size_t i = 0; i < block.size(); ++i)
			ASSERT(block[i] == whole[1007 + i])
		ASSERT(FrameTarget::times(fps, "1007f", "1007f").front() == whole[1007])
	}
}

void test_times_between_frames_are_kept()
{
	const double time = FrameTarget::times(24.f, "0.51s", "0.51s").front();
	ASSERT(time > 0.5099 && time < 0.5101)
}

int main()
{
	TEST_SUITE_BEGIN()
	TEST_FUNCTION(test_blocks_match_a_single_render)
	TEST_FUNCTION(test_times_between_frames_are_kept)
	TEST_SUITE_END()
	return tst_exit_status;
}
