#define REFLEX_DYNAMIC_LIBRARY_EXPORTS
#include "api.h"
#undef REFLEX_DYNAMIC_LIBRARY_EXPORTS

REFLEX_BEGIN_INTERNAL(_PRODUCT-NAME-SYMBOL_)

Reflex::Detail::Module g_module("_PRODUCT-NAME_", File::module);

struct Globals
{
	// Put non-trivial globals here.
};

Reflex::Detail::Module::Member <Globals> g_globals(g_module);

REFLEX_END_INTERNAL

void _PRODUCT-NAME-SYMBOL_::InitLibrary()
{
	root_module.Init();
}

void _PRODUCT-NAME-SYMBOL_::DeinitLibrary()
{
	root_module.Deinit();
}

Reflex::UInt32 _PRODUCT-NAME-SYMBOL_::GetVersion()
{
	return 1;
}
