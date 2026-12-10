#pragma once

#include "reflex/file/virtual_filesystem/virtual_filesystem.h"




//
//Secondary API

namespace Reflex::File
{

	class SearchPath;

}




//
//SearchPath

class Reflex::File::SearchPath : public VirtualFileSystem::Locator
{
public:

	REFLEX_OBJECT(File::SearchPath, Locator);

	using VirtualFileSystem::Locator::Locator;

	[[nodiscard]] static Unretained <SearchPath> Create(WString::View path);
};

REFLEX_SET_TRAIT(File::SearchPath, IsAbstract);
