#pragma once

#include "reflex_ext.h"
#include "scope.h"

namespace PlateResonator
{
	using namespace Reflex;

	extern Output output;
	enum : UInt { kThickness, kDamping, kPickupX, kPickupY, kParameterCount };
	constexpr UInt kOrder = 6;
	constexpr UInt kModes = kOrder * kOrder;
	constexpr UInt kGridSize = 24;
	constexpr Float kHalfCell = 0.5f / kGridSize;
	constexpr GLX::Point kPickup = { 15.0f / kGridSize, 4.0f / kGridSize };

	// Simply supported plate. A slight aspect ratio offset splits symmetric modes.
	inline Float Frequency(UInt i)
	{
		Float x = Float(i % kOrder + 1);
		Float y = Float(i / kOrder + 1);
		return 92.0f * x * x + 93.7f * y * y;
	}

	inline Float Shape(UInt i, GLX::Point position)
	{
		return Sin(kPif * (i % kOrder + 1) * position.x)
			* Sin(kPif * (i / kOrder + 1) * position.y);
	}

	inline Float Excitation(UInt i)
	{
		return 1.0f / (1 + Frequency(i) / 1900);
	}

	class Instance : public Bootstrap::AudioPlugin
	{
	public:
		static Array<Class> MakeClasses();
		static void PopulateParameters(const Class &, ArrayRegion<Pair<Key32, ConstReference<Bootstrap::ParameterDefinition>>> defs);
		static Unretained<Instance> Create(const Class & cls, System::AudioPlugin & owner);

		using WaveQueue = DisplayQueue<64, 32>;
		using PlateQueue = DisplayQueue<kModes, 8>;

		WaveQueue waveform;
		PlateQueue plate;

		bool Strike(Float x, Float y, Float velocity)
		{
			return strikes.Push({ { x, y }, velocity });
		}

	protected:
		using Bootstrap::AudioPlugin::AudioPlugin;
		Queue<Pair<GLX::Point, Float>, 32> strikes;
	};
}
