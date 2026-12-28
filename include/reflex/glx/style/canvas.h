#pragma once

#include "../object.h"
#include "../functions/drawing.h"




//
//Primary API

namespace Reflex::GLX
{

	struct CanvasProperties
	{
		Size size;
		Size pixel_size;
		UInt8 redraw_flags = 0;
	};

	struct CanvasContext : CanvasProperties
	{
		Points & output;
	};

	struct ColourCanvasContext : CanvasProperties
	{
		ColourPoints & output;
	};

	struct GraphicCanvasContext : CanvasProperties
	{
		Unretained <Graphic> output;
	};


	void SetCanvas(Object & object, Key32 id, const Function <void(CanvasContext & ctx)> & ondraw, UInt8 redraw_mask = kRedrawLocal);

	void SetColourCanvas(Object & object, Key32 id, const Function <void(ColourCanvasContext & ctx)> & ondraw, UInt8 redraw_mask = kRedrawLocal);

	void SetGraphicCanvas(Object & object, Key32 id, const Function <void(GraphicCanvasContext & ctx)> & ondraw, UInt8 redraw_mask = kRedrawLocal);

	void UnsetCanvas(Object & object, Key32 id);


	using ColorCanvasContext = ColourCanvasContext;

	void SetColorCanvas(Object & object, Key32 id, const Function <void(ColorCanvasContext & ctx)> & ondraw, UInt8 redraw_mask = kRedrawLocal);

}




//
//impl

inline void Reflex::GLX::SetColorCanvas(Object & object, Key32 id, const Function <void(ColorCanvasContext & ctx)> & ondraw, UInt8 redraw_mask)
{
	SetColourCanvas(object, id, ondraw, redraw_mask);
}
