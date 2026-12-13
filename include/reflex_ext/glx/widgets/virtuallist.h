#pragma once

#include "abstractlist.h"




//
//Experimental API

namespace Reflex::GLX
{

	class VirtualList;

	using VirtualListScroller = Scrollable <VirtualList>;

}




//
//VirtualList

class Reflex::GLX::VirtualList : public AbstractList
{
public:

	REFLEX_OBJECT(GLX::VirtualList, AbstractList);



	//types

	using Reference = Reflex::Reference <Object>;

	using PopulateCallback = Function <void(UInt start, ArrayRegion <Reference> items, const Style & style)>;



	//lifetime

	VirtualList();



	//setup

	void SetPopulateCallback(const PopulateCallback & onpopulate);



	//content

	void ClearItems();

	void SetNumItem(UInt n, bool force_refresh = false);


	void Rebuild();


	AlreadyRetained <Object> GetItem(UInt idx);	//will return NULL if out of currently visible objects



protected:

	void OnSetStyle(const Style & style) override;

	bool OnEvent(Object & src, Event & e) override;



private:

	using PopulateCallbackProperty = ObjectOf <PopulateCallback>;


	UInt OnGetSize() const override;

	Idx OnGetIndex(Object & child) override;

	void OnSelect(UInt idx) override;

	void OnDeselect(UInt idx) override;

	void OnEnumerateSelection(UInt start, UInt range, const Function <void(UInt idx, UInt n)> & callback) const override;

	void OnReveal(UInt idx) override;


	template <bool Y, bool GRID> static void OnAccommodate(VirtualList & object, bool & isresponsive, Size & contentsize);

	template <bool Y, bool GRID> static void OnAlign(VirtualList & object, bool isresponsive, Float & contenth);



	ConstAlreadyRetained <Style> m_item;

	Size m_itemsize;

	bool m_grid;
	UInt m_grid_span;

	PopulateCallbackProperty * m_pcallback;


	UInt m_nitem;

	Pair <Int> m_visible;

	Array <Reference> m_items;

	Map <UInt> m_selection;

};

REFLEX_SET_TRAIT(Reflex::GLX::VirtualList, IsSingleThreadExclusive);
