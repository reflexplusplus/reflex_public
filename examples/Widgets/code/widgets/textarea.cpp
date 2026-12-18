#include "widgets.h"

namespace Widgets { namespace {

struct TextAreaDemo : GLX::Split
{
	TextAreaDemo()
	{
		EnableOnAttachDetachWindow();
		GLX::AddInline(*this, m_form);
		GLX::AddInlineFlex(*this, m_panel);
		behaviour->EnableSplit(m_form);
		SetSplitSize(m_form, 224);

		GLX::SetFlow(m_form, GLX::kFlowY);
		GLX::EnableTabNavigation(m_form);
		GLX::AddInline(m_form, New<GLX::Label>(L"Contact"))->id = "Heading";
		AddField(m_name, L"Name", L"Sam Rivera");
		AddField(m_email, L"Email", L"sam@example.com");
		AddField(m_phone, L"Phone", L"+1 202 555 0142");
		AddField(m_website, L"Website", L"https://example.com");

		GLX::SetFlow(m_panel, GLX::kFlowY);
		GLX::AddInline(m_panel, m_title);
		GLX::AddInlineFlex(m_panel, m_notes);
		m_notes.SetText(L"First meeting\n\nDiscuss the brief.\nAgree on a timeline.\nShare the first draft.");
	}

	void OnAttachWindow() override
	{
		GLX::Object::OnAttachWindow();
		m_name.Focus();
	}

	void AddField(GLX::TextArea & field, WString::View caption, WString::View hint)
	{
		GLX::AddInline(m_form, New<GLX::Label>(caption))->id = "Caption";
		GLX::AddInline(m_form, field)->id = "Field";
		Data::SetBool(field, GLX::kfocusable, true);
		field.GetContent()->SetProperty("hint", New<GLX::Text>(hint));
	}

	void OnSetStyle(const GLX::Style & style) override
	{
		m_form.SetStyle(style["Form"]);
		m_panel.SetStyle(style["Panel"]);
		for (auto & item : m_form) item.SetStyle(style[item.id]);
		m_title.SetStyle(style["Heading"]);
		m_notes.SetStyle(style["Editor"]);
	}

	GLX::Object m_form, m_panel;
	GLX::Label m_title{ L"Notes" };
	GLX::TextArea m_name;
	GLX::TextArea m_email{ System::kVirtualKeyboardInputEmail };
	GLX::TextArea m_phone{ System::kVirtualKeyboardInputPhoneNumber };
	GLX::TextArea m_website{ System::kVirtualKeyboardInputURL };
	GLX::TextArea m_notes{ true };
};

} }

const Widgets::DemoDesc Widgets::g_text_area = Widgets::MakeDemo("textarea", L"TextArea", true, []() -> Unretained <GLX::Object>
{
	return New<TextAreaDemo>();
});
