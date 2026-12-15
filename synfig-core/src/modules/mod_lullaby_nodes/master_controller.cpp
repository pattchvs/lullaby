/* === L U L L A B Y ======================================================= */
/*!	\file mod_lullaby_nodes/master_controller.cpp
**	\brief Native Master Controller engine implementation (T6.9).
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

#include "master_controller.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <locale>
#include <set>
#include <sstream>

#endif

using namespace synfig;

namespace {

inline Real clamp_real(Real v, Real lo, Real hi)
{
	if (lo > hi) std::swap(lo, hi);
	return std::max(lo, std::min(hi, v));
}

std::vector<Real> split_nums(const String& s)
{
	std::vector<Real> out;
	String cur;
	for (size_t i = 0; i <= s.size(); ++i) {
		const char c = (i < s.size()) ? s[i] : ',';
		if (c == ',' || c == ' ' || c == '\t') {
			if (!cur.empty()) {
				char* endp = nullptr;
				const double v = std::strtod(cur.c_str(), &endp);
				if (endp && endp != cur.c_str() && std::isfinite(v))
					out.push_back(static_cast<Real>(v));
				cur.clear();
			}
		} else {
			cur.push_back(c);
		}
	}
	return out;
}

std::vector<String> split_char(const String& s, char sep)
{
	std::vector<String> out;
	size_t pos = 0;
	while (pos <= s.size()) {
		size_t next = s.find(sep, pos);
		if (next == String::npos) next = s.size();
		const String part = s.substr(pos, next - pos);
		if (!part.empty())
			out.push_back(part);
		if (next == s.size())
			break;
		pos = next + 1;
	}
	return out;
}

void accumulate_pose(
	std::map<String, MasterControllerDelta>& out,
	const MasterControllerPose& pose,
	Real w)
{
	if (std::fabs(w) <= Real(1e-9))
		return;
	for (auto it = pose.targets.begin(); it != pose.targets.end(); ++it)
		out[it->first].add_weighted(it->second, w);
}

} // anonymous namespace

bool
MasterControllerDelta::is_zero(Real eps) const
{
	return std::fabs(dx) <= eps
	    && std::fabs(dy) <= eps
	    && std::fabs(angle_deg) <= eps
	    && std::fabs(dsx) <= eps
	    && std::fabs(dsy) <= eps
	    && std::fabs(dopacity) <= eps;
}

MasterControllerDelta
MasterControllerDelta::scaled(Real w) const
{
	MasterControllerDelta d;
	d.dx = dx * w;
	d.dy = dy * w;
	d.angle_deg = angle_deg * w;
	d.dsx = dsx * w;
	d.dsy = dsy * w;
	d.dopacity = dopacity * w;
	return d;
}

void
MasterControllerDelta::add_weighted(const MasterControllerDelta& other, Real w)
{
	dx += other.dx * w;
	dy += other.dy * w;
	angle_deg += other.angle_deg * w;
	dsx += other.dsx * w;
	dsy += other.dsy * w;
	dopacity += other.dopacity * w;
}

std::vector<MasterControllerPose>
synfig::mc_parse_pose_bank(const String& spec)
{
	std::vector<MasterControllerPose> poses;
	const std::vector<String> entries = split_char(spec, '|');
	for (size_t i = 0; i < entries.size(); ++i) {
		const size_t at = entries[i].find('@');
		if (at == String::npos)
			continue;
		const std::vector<Real> pnums = split_nums(entries[i].substr(0, at));
		if (pnums.size() < 2)
			continue;
		MasterControllerPose pose;
		pose.pos = Point(pnums[0], pnums[1]);
		const std::vector<String> targets = split_char(entries[i].substr(at + 1), ';');
		for (size_t k = 0; k < targets.size(); ++k) {
			const size_t colon = targets[k].find(':');
			if (colon == String::npos || colon == 0)
				continue;
			const String tkey = targets[k].substr(0, colon);
			const std::vector<Real> vals = split_nums(targets[k].substr(colon + 1));
			MasterControllerDelta d;
			if (vals.size() > 0) d.dx = vals[0];
			if (vals.size() > 1) d.dy = vals[1];
			if (vals.size() > 2) d.angle_deg = vals[2];
			if (vals.size() > 3) d.dsx = vals[3];
			if (vals.size() > 4) d.dsy = vals[4];
			if (vals.size() > 5) d.dopacity = vals[5];
			pose.targets[tkey] = d;
		}
		poses.push_back(pose);
	}
	return poses;
}

String
synfig::mc_serialize_pose_bank(const std::vector<MasterControllerPose>& poses)
{
	std::ostringstream oss;
	oss.imbue(std::locale::classic());
	oss << std::setprecision(6);
	for (size_t i = 0; i < poses.size(); ++i) {
		if (i > 0) oss << '|';
		oss << poses[i].pos[0] << ',' << poses[i].pos[1] << '@';
		bool first_t = true;
		for (auto it = poses[i].targets.begin(); it != poses[i].targets.end(); ++it) {
			if (!first_t) oss << ';';
			first_t = false;
			const MasterControllerDelta& d = it->second;
			oss << it->first << ':'
			    << d.dx << ',' << d.dy << ',' << d.angle_deg << ','
			    << d.dsx << ',' << d.dsy << ',' << d.dopacity;
		}
	}
	return oss.str();
}

std::map<String, MasterControllerDelta>
synfig::mc_evaluate(const MasterControllerConfig& cfg)
{
	std::map<String, MasterControllerDelta> out;
	if (cfg.setup_mode)
		return out;
	const Real master_w = clamp_real(cfg.weight, Real(0.0), Real(1.0));
	if (master_w <= Real(1e-7))
		return out;

	// Mode 4: Function Wizard — Set Value (checkbox / slider / point2d -> chosen target attribute)
	if (cfg.interp_mode == MC_INTERP_SET_VALUE) {
		const std::vector<String> tpaths = split_char(cfg.target_paths, ';');
		if (tpaths.empty())
			return out;
		Real vx = cfg.value_x;
		Real vy = cfg.value_y;
		if (cfg.widget_type == MC_WIDGET_CHECKBOX) {
			vx = cfg.checked ? Real(1.0) : Real(0.0);
			vy = vx;
		} else if (cfg.widget_type == MC_WIDGET_SLIDER) {
			const Real span = std::max(Real(1e-6), cfg.max_x - cfg.min_x);
			Real u = clamp_real((cfg.value_x - cfg.min_x) / span, Real(0.0), Real(1.0));
			if (cfg.invert) u = Real(1.0) - u;
			vx = cfg.min_x + u * span;
			vy = vx;
		}
		MasterControllerDelta d;
		const String& attr = cfg.target_attribute;
		if (attr == "tx" || attr == "offset_x") d.dx = vx;
		else if (attr == "ty" || attr == "offset_y") d.dy = vx;
		else if (attr == "pos" || attr == "position" || attr == "offset") { d.dx = vx; d.dy = vy; }
		else if (attr == "angle" || attr == "rotation") d.angle_deg = vx;
		else if (attr == "scale_x") d.dsx = vx;
		else if (attr == "scale_y") d.dsy = vx;
		else if (attr == "scale") { d.dsx = vx; d.dsy = (cfg.widget_type == MC_WIDGET_POINT2D) ? vy : vx; }
		else if (attr == "opacity" || attr == "amount") d.dopacity = vx;
		else { d.dx = vx; d.dy = (cfg.widget_type == MC_WIDGET_POINT2D) ? vy : Real(0.0); }

		const MasterControllerDelta scaled = d.scaled(master_w);
		for (size_t i = 0; i < tpaths.size(); ++i)
			out[tpaths[i]] = scaled;
		return out;
	}

	std::vector<MasterControllerPose> poses = mc_parse_pose_bank(cfg.pose_bank);
	if (poses.empty())
		return out;

	// Mode 0 (Slider Interpolator) & Mode 3 (Slider Timeline Interpolator)
	if (cfg.interp_mode == MC_INTERP_SLIDER || cfg.interp_mode == MC_INTERP_TIMELINE) {
		const Real lo = (cfg.interp_mode == MC_INTERP_TIMELINE) ? cfg.timeline_start : cfg.min_x;
		const Real hi = (cfg.interp_mode == MC_INTERP_TIMELINE) ? cfg.timeline_end : cfg.max_x;
		const Real raw_v = cfg.horizontal ? cfg.value_x : cfg.value_y;
		const Real span = std::max(Real(1e-6), hi - lo);
		Real u = clamp_real((raw_v - lo) / span, Real(0.0), Real(1.0));
		if (cfg.invert) u = Real(1.0) - u;
		const Real query = lo + u * span;

		std::sort(poses.begin(), poses.end(), [](const MasterControllerPose& a, const MasterControllerPose& b) {
			return a.pos[0] < b.pos[0];
		});
		if (poses.size() == 1 || query <= poses.front().pos[0] + Real(1e-6)) {
			accumulate_pose(out, poses.front(), master_w);
			return out;
		}
		if (query >= poses.back().pos[0] - Real(1e-6)) {
			accumulate_pose(out, poses.back(), master_w);
			return out;
		}
		for (size_t i = 0; i + 1 < poses.size(); ++i) {
			const Real x0 = poses[i].pos[0];
			const Real x1 = poses[i + 1].pos[0];
			if (query >= x0 - Real(1e-6) && query <= x1 + Real(1e-6)) {
				const Real seg = std::max(Real(1e-6), x1 - x0);
				const Real alpha = clamp_real((query - x0) / seg, Real(0.0), Real(1.0));
				accumulate_pose(out, poses[i], (Real(1.0) - alpha) * master_w);
				accumulate_pose(out, poses[i + 1], alpha * master_w);
				return out;
			}
		}
		accumulate_pose(out, poses.back(), master_w);
		return out;
	}

	// Mode 1: Grid 2D Interpolator (bilinear N×M grid with custom center, cell size, and Interpolate Grid toggle)
	if (cfg.interp_mode == MC_INTERP_GRID2D) {
		const int cols = std::max(2, cfg.grid_cols);
		const int rows = std::max(2, cfg.grid_rows);
		if (static_cast<int>(poses.size()) >= cols * rows) {
			const Real cw = std::max(Real(1e-4), cfg.cell_size[0]);
			const Real ch = std::max(Real(1e-4), cfg.cell_size[1]);
			const Real half_w = Real(0.5) * Real(cols - 1) * cw;
			const Real half_h = Real(0.5) * Real(rows - 1) * ch;
			const Real gx = clamp_real((cfg.value_x - (cfg.grid_center[0] - half_w)) / cw, Real(0.0), Real(cols - 1));
			const Real gy = clamp_real((cfg.value_y - (cfg.grid_center[1] - half_h)) / ch, Real(0.0), Real(rows - 1));

			if (!cfg.interpolate_grid) {
				const int ci = std::max(0, std::min(cols - 1, static_cast<int>(std::floor(gx + Real(0.5)))));
				const int ri = std::max(0, std::min(rows - 1, static_cast<int>(std::floor(gy + Real(0.5)))));
				accumulate_pose(out, poses[static_cast<size_t>(ri * cols + ci)], master_w);
				return out;
			}

			const int c0 = std::min(cols - 2, std::max(0, static_cast<int>(std::floor(gx))));
			const int r0 = std::min(rows - 2, std::max(0, static_cast<int>(std::floor(gy))));
			const int c1 = c0 + 1;
			const int r1 = r0 + 1;
			const Real tx = clamp_real(gx - Real(c0), Real(0.0), Real(1.0));
			const Real ty = clamp_real(gy - Real(r0), Real(0.0), Real(1.0));

			accumulate_pose(out, poses[static_cast<size_t>(r0 * cols + c0)], (Real(1.0) - tx) * (Real(1.0) - ty) * master_w);
			accumulate_pose(out, poses[static_cast<size_t>(r0 * cols + c1)], tx * (Real(1.0) - ty) * master_w);
			accumulate_pose(out, poses[static_cast<size_t>(r1 * cols + c0)], (Real(1.0) - tx) * ty * master_w);
			accumulate_pose(out, poses[static_cast<size_t>(r1 * cols + c1)], tx * ty * master_w);
			return out;
		}
		// Fall through to Multi-Point Blend if pose count < cols * rows
	}

	// Mode 2: Multi-Point Blend Interpolator (arbitrary free 2D positions via Shepard inverse-distance weights)
	const Point q(cfg.value_x, cfg.value_y);
	for (size_t i = 0; i < poses.size(); ++i) {
		if ((poses[i].pos - q).mag_squared() <= Real(1e-10)) {
			accumulate_pose(out, poses[i], master_w);
			return out;
		}
	}
	std::vector<Real> weights(poses.size(), Real(0.0));
	Real wsum = Real(0.0);
	for (size_t i = 0; i < poses.size(); ++i) {
		const Real d2 = (poses[i].pos - q).mag_squared();
		const Real w = Real(1.0) / (d2 + Real(1e-6));
		weights[i] = w;
		wsum += w;
	}
	if (wsum > Real(1e-9)) {
		const Real inv = master_w / wsum;
		for (size_t i = 0; i < poses.size(); ++i)
			accumulate_pose(out, poses[i], weights[i] * inv);
	}
	return out;
}

void
synfig::mc_train_pose(
	std::vector<MasterControllerPose>& poses,
	const Point& pos,
	const std::map<String, MasterControllerDelta>& snapshot,
	bool auto_create_position,
	bool train_nearest,
	Real nearest_threshold)
{
	if (train_nearest && !poses.empty()) {
		size_t best_idx = 0;
		Real best_d2 = (poses[0].pos - pos).mag_squared();
		for (size_t i = 1; i < poses.size(); ++i) {
			const Real d2 = (poses[i].pos - pos).mag_squared();
			if (d2 < best_d2) {
				best_d2 = d2;
				best_idx = i;
			}
		}
		if (best_d2 <= nearest_threshold * nearest_threshold) {
			poses[best_idx].targets = snapshot;
			return;
		}
	}
	if (auto_create_position || poses.empty()) {
		MasterControllerPose np;
		np.pos = pos;
		np.targets = snapshot;
		poses.push_back(np);
	}
}

void
synfig::mc_filter_unchanged_targets(std::vector<MasterControllerPose>& poses, Real eps)
{
	if (poses.size() < 2)
		return;
	std::set<String> all_keys;
	for (size_t i = 0; i < poses.size(); ++i)
		for (auto it = poses[i].targets.begin(); it != poses[i].targets.end(); ++it)
			all_keys.insert(it->first);

	std::set<String> static_keys;
	for (auto kit = all_keys.begin(); kit != all_keys.end(); ++kit) {
		const String& key = *kit;
		MasterControllerDelta ref;
		auto it0 = poses[0].targets.find(key);
		if (it0 != poses[0].targets.end())
			ref = it0->second;
		bool varies = false;
		for (size_t i = 1; i < poses.size(); ++i) {
			MasterControllerDelta cur;
			auto iti = poses[i].targets.find(key);
			if (iti != poses[i].targets.end())
				cur = iti->second;
			if (std::fabs(cur.dx - ref.dx) > eps
			 || std::fabs(cur.dy - ref.dy) > eps
			 || std::fabs(cur.angle_deg - ref.angle_deg) > eps
			 || std::fabs(cur.dsx - ref.dsx) > eps
			 || std::fabs(cur.dsy - ref.dsy) > eps
			 || std::fabs(cur.dopacity - ref.dopacity) > eps) {
				varies = true;
				break;
			}
		}
		if (!varies)
			static_keys.insert(key);
	}

	if (static_keys.empty())
		return;
	for (size_t i = 0; i < poses.size(); ++i) {
		for (auto sit = static_keys.begin(); sit != static_keys.end(); ++sit)
			poses[i].targets.erase(*sit);
	}
}

bool
synfig::mc_target_matches_node(
	const String& target_key,
	const String& mc_group,
	const String& node_id,
	const String& node_name,
	const String& node_group)
{
	if (target_key.empty())
		return false;
	if (target_key == node_id)
		return true;

	// Relative path inside character group: "./Mouth" or "Mouth" matches node_name in same group (or subgroup)
	if (target_key.compare(0, 2, "./") == 0) {
		const String rel = target_key.substr(2);
		const String full = mc_group.empty() ? rel : (mc_group + "/" + rel);
		const String node_full = node_group.empty() ? node_name : (node_group + "/" + node_name);
		return node_full == full || (node_group == mc_group && node_name == rel);
	}
	if (target_key.find('/') != String::npos) {
		const String node_full = node_group.empty() ? node_name : (node_group + "/" + node_name);
		return node_full == target_key;
	}
	// Bare name: prefer same group when controller lives inside a character group
	if (!mc_group.empty())
		return node_group == mc_group && node_name == target_key;
	return node_name == target_key;
}
