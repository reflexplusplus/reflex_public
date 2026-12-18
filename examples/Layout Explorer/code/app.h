#pragma once

#include "reflex_ext.h"

namespace LayoutExplorer
{

	using namespace Reflex;

	class App;

	extern Output output;
}

class LayoutExplorer::App : public Bootstrap::App
{
public:
	static constexpr WString::View kFileExt = L"layout-explorer";
	static Unretained<App> Create();

	virtual AlreadyRetained<Data::PropertySet> GetRoot() = 0;
	virtual UInt GetNumPresets() const = 0;
	virtual WString GetPresetName(UInt idx) const = 0;
	virtual Idx GetPreset() const = 0;
	virtual void LoadPreset(UInt idx) = 0;

protected:
	using Bootstrap::App::App;
};
