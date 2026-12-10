#pragma once

#include "reflex/file.h"

#if defined(REFLEX_DYNAMIC_LIBRARY_EXPORTS)
	#define LIBRARY_API REFLEX_EXPORT
#else
	#define LIBRARY_API
#endif

namespace _PRODUCT-NAME-SYMBOL_
{
	using namespace Reflex;

	// Call after loading the library and before using its Reflex APIs.
	extern "C" LIBRARY_API void InitLibrary();

	// Call after releasing library-owned objects and before unloading the library.
	extern "C" LIBRARY_API void DeinitLibrary();

	extern "C" LIBRARY_API UInt32 GetVersion();
}

#undef LIBRARY_API
