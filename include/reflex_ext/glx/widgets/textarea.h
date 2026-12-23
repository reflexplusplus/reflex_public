#pragma once

#include "reflex/glx.h"




//
//Primary API

namespace Reflex::GLX
{

	class TextArea;

}




//
//Primary API

class Reflex::GLX::TextArea : public ScrollArea
{
public:

	REFLEX_OBJECT(GLX::TextArea, ScrollArea);



	//lifetime

	TextArea(bool multi_line = false, Key32 textid = kvalue);

	TextArea(System::VirtualKeyboardInputType input_type, Key32 textid = kvalue);



	//access

	void SetEditable(bool editable);

	void ClearText();

	void SetText(WString && label);

	void SetText(const WString & label);

	WString::View GetText() const;

	TextEditBehaviour * QueryTextEditBehaviour();



protected:

	bool OnEvent(Object & src, Event & e) override;



private:

	const Key32 m_textid;

};




//
//impl

REFLEX_NS(Reflex::GLX)

//setting text on TextArea container is typically unintended error, use textarea.SetText(). Cast to GLX::Object if really intended
void ClearText(TextArea & textarea) = delete;
void SetText(TextArea & textarea, WString && label, Key32 value = kvalue) = delete;
void SetText(TextArea & textarea, const WString & label, Key32 value = kvalue) = delete;
void SetText(TextArea & textarea, const WString::View & label, Key32 value = kvalue) = delete;
void SetMultiLineText(TextArea &, WString &&, Key32 = kvalue) = delete;
void SetMultiLineText(TextArea &, const WString &, Key32 = kvalue) = delete;
void SetMultiLineText(TextArea &, ArrayView<WString>, Key32 = kvalue) = delete;
WString::View GetText(const TextArea & textarea) = delete;

REFLEX_END

inline void Reflex::GLX::TextArea::ClearText()
{
	GLX::ClearText(GetContent(), m_textid);

	if (Core::desktop->GetFocus() == GetContent())
	{
		if (auto behaviour = QueryTextEditBehaviour())
		{
			behaviour->Update();
		}
	}
}

inline void Reflex::GLX::TextArea::SetText(WString && label)
{
	GLX::SetText(GetContent(), std::move(label), m_textid);

	if (Core::desktop->GetFocus() == GetContent())
	{
		if (auto behaviour = QueryTextEditBehaviour())
		{
			behaviour->Update();
		}
	}
}

inline void Reflex::GLX::TextArea::SetText(const WString & label)
{
	SetText(Copy(label));
}

inline Reflex::WString::View Reflex::GLX::TextArea::GetText() const
{
	return GLX::GetText(GetContent(), m_textid);
}

inline Reflex::GLX::TextEditBehaviour * Reflex::GLX::TextArea::QueryTextEditBehaviour()
{
	return GetContent()->QueryDelegate<TextEditBehaviour>();
}
