#include "../../../../include/reflex_ext/glx/widgets/textarea.h"




//
//impl

REFLEX_BEGIN_INTERNAL(Reflex::GLX)

struct TextAreaContent : public GLX::Object
{
	TextAreaContent(System::VirtualKeyboardInputType input_type, Key32 textid)
		: m_textid(textid)
		, m_input_type(input_type)
		, m_lose_focus_depth(0)
	{
		auto multi_line = input_type == System::kVirtualKeyboardInputMultiLine;

		SetProperty(textid, New<Text>(multi_line));

		SetFlow(*this, FlowFlags(multi_line));
	}

	bool OnEvent(GLX::Object & src, Event & e) override
	{
		if (e.id == kFocus)
		{
			if (!m_editable) return true;

			if (!QueryDelegate<TextEditBehaviour>())
			{
				SetDelegate(TextEditBehaviour::kTextEdit, TextEditBehaviour::Create(m_textid, m_input_type));
			}
		}
		else if (e.id == kLoseFocus)
		{
			Retained <TextAreaContent> keep_alive(*this);

			++m_lose_focus_depth;

			bool handled = GLX::Object::OnEvent(src, e);

			if (--m_lose_focus_depth == 0 && (!m_editable || Core::desktop->GetFocus() != *this))
			{
				ClearDelegate(TextEditBehaviour::kTextEdit);
			}

			return handled;
		}

		return GLX::Object::OnEvent(src, e);
	}


	const Key32 m_textid;

	const System::VirtualKeyboardInputType m_input_type;

	UInt m_lose_focus_depth;

	bool m_editable = true;
};

REFLEX_END_INTERNAL

Reflex::GLX::TextArea::TextArea(bool multi_line, Key32 textid)
	: TextArea(multi_line ? System::kVirtualKeyboardInputMultiLine : System::kVirtualKeyboardInputNormal, textid)
{
}

Reflex::GLX::TextArea::TextArea(System::VirtualKeyboardInputType input_type, Key32 textid)
	: m_textid(textid)
{
	auto multi_line = input_type == System::kVirtualKeyboardInputMultiLine;

	SetContent(New<TextAreaContent>(input_type, textid));

	EnableAutoFit(*this, false, !multi_line);

	InvertScrollAxis(!multi_line);
}

void Reflex::GLX::TextArea::SetEditable(bool editable)
{
	//TODO move to TextEditBehaviour to support read-only selection and copying
	
	auto content = Cast<TextAreaContent>(GetContent());

	if (SetFiltered(content->m_editable, editable) && Core::desktop->GetFocus() == content)
	{
		if (editable)
		{
			content->SetDelegate(TextEditBehaviour::kTextEdit, TextEditBehaviour::Create(m_textid, content->m_input_type));
		}
		else
		{
			GLX::Object::null.Focus();	//end the transaction and remove the delegate on focus loss
		}
	}
}
