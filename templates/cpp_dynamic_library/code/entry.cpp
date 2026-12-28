#define REFLEX_DYNAMIC_LIBRARY_EXPORTS
#include "api.h"
#undef REFLEX_DYNAMIC_LIBRARY_EXPORTS

void _PRODUCT-NAME-SYMBOL_::InitLibrary()
{
	root_module.Init();
}

void _PRODUCT-NAME-SYMBOL_::DeinitLibrary()
{
	root_module.Deinit();
}
