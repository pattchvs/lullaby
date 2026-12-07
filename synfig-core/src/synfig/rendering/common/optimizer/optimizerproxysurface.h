/* === S Y N F I G ========================================================= */
/*!	\file synfig/rendering/common/optimizer/optimizerproxysurface.h
**	\brief OptimizerProxySurface Header — cached viewport image proxies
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
/* ========================================================================= */

#ifndef __SYNFIG_RENDERING_OPTIMIZERPROXYSURFACE_H
#define __SYNFIG_RENDERING_OPTIMIZERPROXYSURFACE_H

#include "../../optimizer.h"

namespace synfig
{
namespace rendering
{

//! Preview-only optimizer that substitutes large imported bitmap surfaces with
//! cached downscaled proxies. Never registered in the final-render RendererSW.
class OptimizerProxySurface: public Optimizer
{
public:
	enum { DEFAULT_MAX_PROXY_SIZE = 1024 };

	int max_proxy_size;

	explicit OptimizerProxySurface(int max_proxy_size = DEFAULT_MAX_PROXY_SIZE);

	virtual void run(const RunParams &params) const;

	//! Resolve or build a cached downscaled proxy for `source`. Returns `source`
	//! unchanged when it already fits within `max_dim` or cannot be downscaled.
	static SurfaceResource::Handle get_or_create_proxy(
		const SurfaceResource::Handle &source,
		int max_dim );

	//! Clear the global in-memory proxy cache.
	static void clear_cache();
};

} /* end namespace rendering */
} /* end namespace synfig */

#endif
