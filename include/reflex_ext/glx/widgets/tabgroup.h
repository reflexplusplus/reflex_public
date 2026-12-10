#pragma once

#include "form.h"
#include "button.h"
#include "selector.h"




//
//Primary API

namespace Reflex::GLX
{

	class TabGroup;

}




//
//TabGroup

class Reflex::GLX::TabGroup : public Form
{
public:

	REFLEX_OBJECT(GLX::TabGroup, Form);



	//events

	static constexpr Key32 kSelectPanel = Selector::kSelectPanel;


	//styles

	REFLEX_DECLARE_KEY32(tab);



	//lifetime

	TabGroup();



	//content

	void Clear();

	void AddPanel(WillRetain <Object> tab, WillRetain <Object> content, Key32 style_id, Key32 tab_style_id);

	AlreadyRetained <Object> AddPanel(const WString::View & label, WillRetain <Object> content, Key32 style_id = kcontent, Key32 tab_style_id = ktab);

	void RemovePanel(UInt idx);



	//access

	AlreadyRetained <Selector> GetSelector() { return Cast<Selector>(body); }

	ConstAlreadyRetained <Selector> GetSelector() const { return Cast<Selector>(body); }



protected:

	virtual void OnSetStyle(const Style & style) override;
	
	virtual void OnUpdate() override;	//forward to selector

	virtual bool OnEvent(Object & src, Event & e) override;



private:

	Orientation m_content_alignment;

	Array < Pair <Reference <Object>, Key32> > m_tabs;

};

REFLEX_SET_TRAIT(Reflex::GLX::TabGroup, IsSingleThreadExclusive);




//
//impl

inline Reflex::AlreadyRetained <Reflex::GLX::Object> Reflex::GLX::TabGroup::AddPanel(const WString::View & label, WillRetain <Object> content, Key32 style_id, Key32 tab_style_id)
{
	auto tab = New<Button>(label);

	AddPanel(tab, content, style_id, tab_style_id);

	return tab;
}
