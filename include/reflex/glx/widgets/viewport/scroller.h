#pragma once

#include "viewport.h"




//
//declarations

namespace Reflex::GLX
{

	template <class CONTENT_TYPE> class Scrollable;

	template <class CONTENT_TYPE> using ScrollerOfType = Scrollable <CONTENT_TYPE>;

}




//
//Scrollable

template <class CONTENT_TYPE>
class Reflex::GLX::Scrollable : public ScrollArea
{
public:

	//types

	using Base = Scrollable;

	using Content = CONTENT_TYPE;



	//lifetime

	Scrollable();

	template <class TYPE> Scrollable(TYPE && content);



	//content

	template <class auto_1> AlreadyRetained <CONTENT_TYPE> SetContent(auto_1 && content);


	AlreadyRetained <CONTENT_TYPE> GetContent();

	AlreadyRetained <const CONTENT_TYPE> GetContent() const;

};




//
//impl

REFLEX_NS(Reflex::GLX)

template <class CONTENT_TYPE> using ScrollerOfType [[deprecated("Use Scrollable <CONTENT_TYPE>")]] = Scrollable<CONTENT_TYPE>;

REFLEX_END

template <class CONTENT_TYPE> inline Reflex::GLX::Scrollable<CONTENT_TYPE>::Scrollable()
{
	ScrollArea::SetContent(New<CONTENT_TYPE>());
}

template <class CONTENT_TYPE> template <class TYPE> inline Reflex::GLX::Scrollable<CONTENT_TYPE>::Scrollable(TYPE && content)
{
	ScrollArea::SetContent(Deref(content));
}

template <class CONTENT_TYPE> template <class auto_1> inline Reflex::AlreadyRetained <CONTENT_TYPE> Reflex::GLX::Scrollable<CONTENT_TYPE>::SetContent(auto_1 && content)
{
	auto & ref = Deref(content);

	ScrollArea::SetContent(ref);

	return ref;
}

template <class CONTENT_TYPE> inline Reflex::AlreadyRetained <CONTENT_TYPE> Reflex::GLX::Scrollable<CONTENT_TYPE>::GetContent()
{
	if constexpr (IsType<CONTENT_TYPE,Object>::value)
	{
		return *ScrollArea::GetContent();
	}
	else
	{
		return *Cast<CONTENT_TYPE>(ScrollArea::GetContent());
	}
}

template <class CONTENT_TYPE> inline Reflex::AlreadyRetained <const CONTENT_TYPE> Reflex::GLX::Scrollable<CONTENT_TYPE>::GetContent() const
{
	if constexpr (IsType<CONTENT_TYPE,Object>::value)
	{
		return *ScrollArea::GetContent();
	}
	else
	{
		return *Cast<CONTENT_TYPE>(ScrollArea::GetContent());
	}
}
