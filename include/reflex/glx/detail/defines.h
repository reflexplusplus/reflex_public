#pragma once

#include "[require].h"
#include "../layout/standard.h"




//
//Detail

namespace Reflex::GLX::Detail
{

	using Graphic = System::Renderer::Graphic;

	enum FitMode : UInt8
	{
		kFitModeNone,
		kFitModeStretch,
		kFitModeContain,
		kFitModeCover,
	};


	extern const Key32 kOrientationKeys[kNumOrientation];

	constexpr System::fRect kNormalRect = { { 0.0f, 0.0f }, { 1.0f, 1.0f } };


	extern Float32 g_pixel_size;	//set by framework, do not modify


	extern Data::Detail::PropertySheetInterface & iresource;

	extern Data::Detail::PropertySheetInterface & istylesheet;

	extern bool g_render_to_texture;	//set by framework, do not modify

}