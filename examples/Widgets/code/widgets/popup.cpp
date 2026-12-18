#include "widgets.h"




//
//Popup demo

namespace Widgets { namespace {

struct PopupDemo : GLX::Object
{
	static constexpr WString::View kLengths[] = { L"Half note", L"Quarter note", L"Eighth note" };
	static constexpr UInt kDefault = 1;

	PopupDemo()
	{
		GLX::AddFloat(*this, m_popup, GLX::kAlignmentCenter);
		SetLength(kDefault);
	}

	void SetLength(UInt index)
	{
		m_selected = index;
		GLX::SetText(m_popup, kLengths[index]);
	}

	bool OnEvent(GLX::Object & src, GLX::Event & e) override
	{
		if (auto menu = GLX::GetMenu(e); menu && src == m_popup)
		{
			for (UInt idx = 0; idx < GetArraySize(kLengths); ++idx)
			{
				auto option = GLX::AddMenuOption(menu, kLengths[idx], m_selected == idx);
				GLX::BindClick(option, [this, idx]() { SetLength(idx); });
			}

			menu->AddSeparator();
			GLX::BindClick(menu->AddItem(L"Reset"), [this]() { SetLength(kDefault); });
			return true;
		}

		return Object::OnEvent(src, e);
	}

	void OnSetStyle(const GLX::Style & style) override
	{
		m_popup.SetStyle(style["Popup"]);
	}

	GLX::Popup m_popup;
	UInt m_selected;
};

} }

const Widgets::DemoDesc Widgets::g_popup = Widgets::MakeDemo("popup", L"Popup", false, []() -> Unretained <GLX::Object>
{
	return New<PopupDemo>();
});
