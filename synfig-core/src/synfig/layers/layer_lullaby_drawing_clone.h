/*!	\file layer_lullaby_drawing_clone.h
**	\brief A Switch with the drawings of another Switch and its own timing
**
**	\legal
**	This file is part of Lullaby, a fork of Synfig.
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

#ifndef __SYNFIG_LAYER_LULLABY_DRAWING_CLONE_H
#define __SYNFIG_LAYER_LULLABY_DRAWING_CLONE_H

#include "layer_switch.h"

namespace synfig {

/*!	\class Layer_LullabyDrawingClone
**	\brief A Switch with the drawings of another Switch and its own timing.
**
**	Both layers use the same inline canvas, so a change in a drawing shows in all of them.
**	One layer owns the canvas and writes it in the file. The others write only the path of the owner.
**	The owner is the original Switch. When it is deleted, a clone becomes the owner, so no drawing is lost.
*/
class Layer_LullabyDrawingClone : public Layer_Switch
{
	SYNFIG_LAYER_MODULE_EXT

private:
	//! Path of the owner, used until the drawings are found
	String source;
	//! What the list of layers shows now
	bool was_shared = false;

	void update();

public:
	typedef etl::handle<Layer_LullabyDrawingClone> Handle;

	Layer_LullabyDrawingClone();
	virtual ~Layer_LullabyDrawingClone();

	virtual String get_local_name() const override;
	virtual bool set_param(const String& param, const ValueBase& value) override;
	virtual ValueBase get_param(const String& param) const override;
	virtual Vocab get_param_vocab() const override;
	virtual bool is_sub_canvas_shared() const override;
	virtual void on_canvas_set() override;

	//! Path of a layer inside its file or exported canvas. Names that repeat have a number.
	//! A clone does not count itself, so the path is the same before and after it is added.
	static String get_path(const Layer* layer, const Layer* clone = nullptr);
	//! Find the drawings of the clones, and the owner of drawings that lost it.
	//! Call it after loading a scene or changing its layers. Without clones it does nothing.
	static void update_all();
	//! Cut the clones that would be inside their own drawings when \a layer enters \a canvas.
	static void unlink_cycles(const Layer* layer, const Canvas* canvas);
};

} // namespace synfig

#endif
