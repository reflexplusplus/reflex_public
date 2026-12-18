#pragma once

#include "core.h"




//
//Secondary API

namespace Reflex::GLX
{

	REFLEX_DECLARE_KEY32(engine);
	REFLEX_DECLARE_KEY32(render_to_texture);
	REFLEX_DECLARE_KEY32(high_density);
	REFLEX_DECLARE_KEY32(incremental_mouse);
	REFLEX_DECLARE_KEY32(emulate_mobile);
	REFLEX_DECLARE_KEY32(animations);


	Reference <Reflex::Object> Start(File::ResourcePool & resourcepool, const Data::PropertySet & config = Data::PropertySet::null);

	void Restart();


	bool IsMobile();

	bool IsDarkTheme();		//cached from System

	Float GetFontScale();	//cached from System


	Key32 RegisterKey(CString::View key);				//debug only

	ConstAlreadyRetained <Data::KeyMap> GetKeyMap();	//debug only

	CString::View GetKey(Key32 id);						//debug only


	extern Reflex::Detail::Module module;	//no dependencies, initalised by Start, use as parent of UI nulls

}




//
//impl

REFLEX_NS(Reflex::GLX::Detail)

extern bool g_is_mobile;	//set by framework, do not modify
extern bool g_dark_theme;	//set by framework, do not modify
extern Float g_font_scale;	//set by framework, do not modify

REFLEX_END

inline bool Reflex::GLX::IsMobile() { return Detail::g_is_mobile; }
inline bool Reflex::GLX::IsDarkTheme() { return Detail::g_dark_theme; }
inline Reflex::Float Reflex::GLX::GetFontScale() { return Detail::g_font_scale; }

#if !REFLEX_DEBUG
inline Reflex::Key32 Reflex::GLX::RegisterKey(CString::View key) { return key; }
inline Reflex::ConstAlreadyRetained <Reflex::Data::KeyMap> Reflex::GLX::GetKeyMap() { return {}; }
inline Reflex::CString::View Reflex::GLX::GetKey(Key32 id) { return {}; }
#endif
