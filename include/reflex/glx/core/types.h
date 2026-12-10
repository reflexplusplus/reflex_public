#pragma once

#include "forward.h"

REFLEX_NS(Reflex::GLX)

enum RedrawFlags : UInt8
{
	kRedrawContentChanged = 1 << 0,	//general redraw, without a more specific content reason
	kRedrawSizeChanged = 1 << 1,
	kRedrawScaleChanged = 1 << 2,
	kRedrawDensityChanged = 1 << 3,
	kRedrawAll = kRedrawContentChanged | kRedrawSizeChanged | kRedrawScaleChanged | kRedrawDensityChanged,
};

REFLEX_END




//
//Internal

REFLEX_NS(Reflex::GLX::Core)

class Desktop;

class WindowClient;

class Object;

struct Context;

struct RenderContext;

struct Accessor;

using WeakReference = Reflex::Detail::LegacyWeakReference <GLX::Object>;


enum PointerAction : UInt8
{
	kPointerActionMouseMove,
	kPointerActionPress,
	kPointerActionMouseWheel,
	kPointerActionDragAndDrop,

	kNumPointerAction
};

[[deprecated("use PointerAction")]] typedef PointerAction MouseAction;
[[deprecated("use kPointerActionMouseMove")]] constexpr auto kMouseActionMove = kPointerActionMouseMove;
[[deprecated("use kPointerActionPress")]] constexpr auto kMouseActionClick = kPointerActionPress;
[[deprecated("use kPointerActionMouseWheel")]] constexpr auto kMouseActionWheel = kPointerActionMouseWheel;
[[deprecated("use kPointerActionDragAndDrop")]] constexpr auto kMouseActionDragAndDrop = kPointerActionDragAndDrop;

enum Trap : UInt8
{
	kTrapThru,
	kTrapPassive,
	kTrapActive,

	kTrapCallbackSpecific,
	kTrapReject = kTrapCallbackSpecific,				//for OnMouseOver, OnDragOver
	kTrapActiveIncremental = kTrapCallbackSpecific,		//for OnMouseClick

	kNumTrap,
};

REFLEX_END




//
//overloads

REFLEX_NS(Reflex::System)

Colour operator+(const Colour & a, const Colour & b);

Colour operator-(const Colour & a, const Colour & b);

Colour operator*(const Colour & a, const Colour & b);

REFLEX_END




//
//impl

REFLEX_SET_TRAIT(GLX::Object, IsObject);	//FUCKKKKKKK

REFLEX_INLINE Reflex::System::Colour Reflex::System::operator+(const Colour & a, const Colour & b)
{
	return { a.r + b.r, a.g + b.g, a.b + b.b, a.a + b.a };
}

REFLEX_INLINE Reflex::System::Colour Reflex::System::operator-(const Colour & a, const Colour & b)
{
	return { a.r - b.r, a.g - b.g, a.b - b.b, a.a - b.a };
}

REFLEX_INLINE Reflex::System::Colour Reflex::System::operator*(const Colour & a, const Colour & b)
{
	return { a.r * b.r, a.g * b.g, a.b * b.b, a.a * b.a };
}
