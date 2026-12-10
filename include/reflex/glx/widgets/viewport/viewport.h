#pragma once

#include "abstract_viewbar.h"




//
//Primary API

namespace Reflex::GLX
{

	class AbstractViewPort;


	class ScrollArea;

	class ZoomArea;

}




//
//AbstractViewPort

class Reflex::GLX::AbstractViewPort : public Object
{
public:

	REFLEX_OBJECT(GLX::AbstractViewPort,Object);

	static AbstractViewPort & null;



	//types

	struct Coordinates;

	[[deprecated("use Coordinates")]] typedef Coordinates ViewState;

	struct ViewBarType
	{
		FunctionPointer <Unretained<AbstractViewBar>(AbstractViewPort&)> create;
		FunctionPointer <Detail::Positioning(bool y, const Style&)> get_positioning = &AbstractViewBar::GetStandardPositioning;
	};



	//standard viewbars

	static const ViewBarType kPlaceholderBar, kScrollBar, kZoomBar;



	//lifetime

	~AbstractViewPort();



	//setup

	void SetViewBarTypes(ViewBarType x, ViewBarType y);

	void EnableViewBars(bool x, bool y);

	void InvertScrollAxis(bool enable = true);



	//content

	void SetContent(WillRetain <Object> content, Key32 style_id = kcontent);

	AlreadyRetained <Object> GetContent();

	ConstAlreadyRetained <Object> GetContent() const { return *RemoveConst(this)->GetContent(); }



	//visible area

	[[nodiscard]] Unretained <Reflex::Object> CreateListener(const Function <void()> & callback);



	//scroll

	void StartScroll(bool yaxis, Float offset);

	void StopScroll(bool yaxis);


	void Reveal(bool yaxis, Float offset, Float range, Float padding, bool animate = true);


	void EnableAutoScroll(Float amount = 0.95f, bool scoped = false);

	void DisableAutoScroll();



	//components

	ConstAlreadyRetained <Object> GetBody() const;

	AlreadyRetained <AbstractViewBar> GetViewBar(bool y);



	//info

	const bool zoomable;

	const Pair <bool> inverted;



	//view

	const AlreadyRetained <Coordinates> coordinates;



	//impl

	struct Impl;



	[[deprecated("use coordinates->SetMinView")]] void SetMinView(Size size);
	[[deprecated("use coordinates->GetMinView")]] Size GetMinView() const;
	[[deprecated("use coordinates->GetExtent")]] Size GetExtent() const;
	[[deprecated("use coordinates->SetView")]] void SetView(const Rect & view);
	[[deprecated("use coordinates->GetView")]] const Rect & GetView() const;
	[[deprecated("use coordinates->GetPixelsPerUnit")]] Size GetPixelsPerUnit() const;


	
protected:

	AbstractViewPort(bool zoomable);

	void InvertAxis(bool invertx, bool inverty);

	void OnSetStyle(const Style & style) override;

	bool OnEvent(Object & src, Event & e) override;

	
	Reflex::Detail::Initialiser <Impl,8,592> m_impl;

};

REFLEX_SET_TRAIT(Reflex::GLX::AbstractViewPort, IsSingleThreadExclusive);




//
//ScrollArea

class Reflex::GLX::ScrollArea : public AbstractViewPort
{
public:

	REFLEX_OBJECT(GLX::ScrollArea, AbstractViewPort);

	static ScrollArea & null;

	ScrollArea();

};

REFLEX_SET_TRAIT(Reflex::GLX::ScrollArea, IsSingleThreadExclusive);




//
//ZoomArea

class Reflex::GLX::ZoomArea : public AbstractViewPort
{
public:

	REFLEX_OBJECT(GLX::ZoomArea, AbstractViewPort);

	static ZoomArea & null;

	ZoomArea();

	[[deprecated]] ZoomArea(bool invertx, bool inverty);

	using AbstractViewPort::InvertAxis;

};
	
REFLEX_SET_TRAIT(Reflex::GLX::ZoomArea, IsSingleThreadExclusive);


	

//
//impl

REFLEX_NS(Reflex::GLX)

[[deprecated("use ScrollArea")]] typedef ScrollArea Scroller;
[[deprecated("use ZoomArea")]] typedef ZoomArea Zoomable;

REFLEX_END

struct Reflex::GLX::AbstractViewPort::Coordinates :
	public Reflex::Object,
	public Reflex::State,
	public Signal <>
{
	REFLEX_OBJECT(GLX::AbstractViewPort::Coordinates, Reflex::Object);

	static Coordinates & null;

	
	Coordinates(AbstractViewPort & owner);

	virtual void SetMinView(const Size & size) = 0;

	virtual Size GetMinView() const = 0;

	virtual Size GetExtent() const = 0;

	virtual void SetView(const Rect & visible) = 0;

	virtual const Rect & GetView() const = 0;

	virtual const Size & GetPixelsPerUnit() const = 0;


	const AlreadyRetained <AbstractViewPort> owner;
};

REFLEX_SET_TRAIT(Reflex::GLX::AbstractViewPort::Coordinates, IsSingleThreadExclusive);

inline void Reflex::GLX::AbstractViewPort::SetMinView(Size size)
{
	coordinates->SetMinView(size);
}

inline Reflex::GLX::Size Reflex::GLX::AbstractViewPort::GetMinView() const
{
	return coordinates->GetMinView();
}

inline Reflex::GLX::Size Reflex::GLX::AbstractViewPort::GetExtent() const
{
	return coordinates->GetExtent();
}

inline void Reflex::GLX::AbstractViewPort::SetView(const Rect & visible)
{
	coordinates->SetView(visible);
}

inline const Reflex::GLX::Rect & Reflex::GLX::AbstractViewPort::GetView() const
{
	return coordinates->GetView();
}

inline Reflex::GLX::Size Reflex::GLX::AbstractViewPort::GetPixelsPerUnit() const
{
	return coordinates->GetPixelsPerUnit();
}

inline Reflex::GLX::ScrollArea::ScrollArea()
	: AbstractViewPort(false)
{
}

inline Reflex::GLX::ZoomArea::ZoomArea()
	: AbstractViewPort(true)
{
}

inline Reflex::GLX::ZoomArea::ZoomArea(bool invertx, bool inverty)
	: AbstractViewPort(true)
{
	InvertAxis(invertx, inverty);
}
