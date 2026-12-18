#pragma once

#include "../defines.h"




//
//Primary API

namespace Reflex::GLX
{

	void UnsetPointProperty(Data::PropertySet & object, Key32 property_id);
	
	void SetPointProperty(Data::PropertySet & object, Key32 property_id, Point value);
	
	Point GetPointProperty(const Data::PropertySet & object, Key32 property_id);
	
	Point GetPointProperty(const Data::PropertySet & object, Key32 property_id, Point fallback);


	void UnsetSizeProperty(Data::PropertySet & object, Key32 property_id);
	
	void SetSizeProperty(Data::PropertySet & object, Key32 property_id, Size value);
	
	Size GetSizeProperty(const Data::PropertySet & object, Key32 property_id);
	
	Size GetSizeProperty(const Data::PropertySet & object, Key32 property_id, Size fallback);


	void UnsetMarginProperty(Data::PropertySet & object, Key32 property_id);
	
	void SetMarginProperty(Data::PropertySet & object, Key32 property_id, const Margin & value);
	
	Margin GetMarginProperty(const Data::PropertySet & object, Key32 property_id);
	
	Margin GetMarginProperty(const Data::PropertySet & object, Key32 property_id, const Margin & fallback);


	void UnsetColourProperty(Data::PropertySet & object, Key32 property_id);
	
	void SetColourProperty(Data::PropertySet & object, Key32 property_id, const Colour & value);
	
	Colour GetColourProperty(const Data::PropertySet & object, Key32 property_id);
	
	Colour GetColourProperty(const Data::PropertySet & object, Key32 property_id, const Colour & fallback);


	void UnsetColorProperty(Data::PropertySet & object, Key32 property_id);
	
	void SetColorProperty(Data::PropertySet & object, Key32 property_id, const Colour & value);
	
	Colour GetColorProperty(const Data::PropertySet & object, Key32 property_id);
	
	Colour GetColorProperty(const Data::PropertySet & object, Key32 property_id, const Colour & fallback);

}




//
//impl

REFLEX_NS(Reflex::GLX::Detail)

ConstAlreadyRetained <PointProperty> GetPointProperty(const Data::PropertySet & object, Key32 property_id);
ConstAlreadyRetained <SizeProperty> GetSizeProperty(const Data::PropertySet & object, Key32 property_id);
ConstAlreadyRetained <MarginProperty> GetMarginProperty(const Data::PropertySet & object, Key32 property_id);
ConstAlreadyRetained <ColourProperty> GetColourProperty(const Data::PropertySet & object, Key32 property_id);

REFLEX_INLINE ConstAlreadyRetained <ColourProperty> GetColorProperty(const Data::PropertySet & object, Key32 property_id)
{
	return Detail::GetColourProperty(object, property_id);
}

REFLEX_END

REFLEX_NS(Reflex::GLX)

[[deprecated("Use UnsetPointProperty")]] inline void UnsetPoint(Data::PropertySet & object, Key32 property_id)
{
	UnsetPointProperty(object, property_id);
}

[[deprecated("Use SetPointProperty")]] inline void SetPoint(Data::PropertySet & object, Key32 property_id, Point value)
{
	SetPointProperty(object, property_id, value);
}

[[deprecated("Use GetPointProperty")]] inline Point GetPoint(const Data::PropertySet & object, Key32 property_id, Point fallback = {})
{
	return GetPointProperty(object, property_id, fallback);
}

[[deprecated("Use UnsetSizeProperty")]] inline void UnsetSize(Data::PropertySet & object, Key32 property_id)
{
	UnsetSizeProperty(object, property_id);
}

[[deprecated("Use SetSizeProperty")]] inline void SetSize(Data::PropertySet & object, Key32 property_id, Size value)
{
	SetSizeProperty(object, property_id, value);
}

[[deprecated("Use GetSizeProperty")]] inline Size GetSize(const Data::PropertySet & object, Key32 property_id, Size fallback = {})
{
	return GetSizeProperty(object, property_id, fallback);
}

[[deprecated("Use UnsetColourProperty")]] inline void UnsetColour(Data::PropertySet & object, Key32 property_id)
{
	UnsetColourProperty(object, property_id);
}

[[deprecated("Use SetColourProperty")]] inline void SetColour(Data::PropertySet & object, Key32 property_id, const Colour & value)
{
	SetColourProperty(object, property_id, value);
}

[[deprecated("Use GetColourProperty")]] inline Colour GetColour(const Data::PropertySet & object, Key32 property_id, const Colour & fallback = kWhite)
{
	return GetColourProperty(object, property_id, fallback);
}

[[deprecated("Use UnsetColorProperty")]] inline void UnsetColor(Data::PropertySet & object, Key32 property_id)
{
	UnsetColorProperty(object, property_id);
}

[[deprecated("Use SetColorProperty")]] inline void SetColor(Data::PropertySet & object, Key32 property_id, const Colour & value)
{
	SetColorProperty(object, property_id, value);
}

[[deprecated("Use GetColorProperty")]] inline Colour GetColor(const Data::PropertySet & object, Key32 property_id, const Colour & fallback = kWhite)
{
	return GetColorProperty(object, property_id, fallback);
}

REFLEX_END

REFLEX_INLINE Reflex::GLX::Point Reflex::GLX::GetPointProperty(const Data::PropertySet & object, Key32 property_id)
{
	return Detail::GetPointProperty(object, property_id)->value;
}

REFLEX_INLINE Reflex::GLX::Size Reflex::GLX::GetSizeProperty(const Data::PropertySet & object, Key32 property_id)
{
	return Detail::GetSizeProperty(object, property_id)->value;
}

REFLEX_INLINE Reflex::GLX::Margin Reflex::GLX::GetMarginProperty(const Data::PropertySet & object, Key32 property_id)
{
	return Detail::GetMarginProperty(object, property_id)->value;
}

REFLEX_INLINE Reflex::GLX::Colour Reflex::GLX::GetColourProperty(const Data::PropertySet & object, Key32 property_id)
{
	return Detail::GetColourProperty(object, property_id)->value;
}

REFLEX_INLINE Reflex::GLX::Colour Reflex::GLX::GetColorProperty(const Data::PropertySet & object, Key32 property_id)
{
	return Detail::GetColorProperty(object, property_id)->value;
}

REFLEX_INLINE void Reflex::GLX::UnsetColorProperty(Data::PropertySet & object, Key32 property_id)
{
	UnsetColourProperty(object, property_id);
}

REFLEX_INLINE void Reflex::GLX::SetColorProperty(Data::PropertySet & object, Key32 property_id, const Colour & value)
{
	SetColourProperty(object, property_id, value);
}

REFLEX_INLINE Reflex::GLX::Colour Reflex::GLX::GetColorProperty(const Data::PropertySet & object, Key32 property_id, const Colour & fallback)
{
	return GetColourProperty(object, property_id, fallback);
}
