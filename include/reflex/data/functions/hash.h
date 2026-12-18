#pragma once

#include "../types.h"




//
//Primary API

namespace Reflex::Data
{

	constexpr UInt32 kFNV1a32Seed = 2166136261u;

	constexpr UInt64 kFNV1a64Seed = 1469598103934665603ull;

	UInt32 FNV1a32(const Archive::View & bytes, UInt32 seed = kFNV1a32Seed);

	UInt64 FNV1a64(const Archive::View & bytes, UInt64 seed = kFNV1a64Seed);

}
