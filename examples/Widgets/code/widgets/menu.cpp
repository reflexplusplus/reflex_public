#include "widgets.h"


//
//Menu demo

namespace Widgets { namespace {

struct MenuDemo : GLX::Object
{
	static constexpr WString::View kMeters[] = { L"3/4", L"4/4", L"6/8" };

	MenuDemo()
	{
		GLX::AddFloat(*this, m_panel, GLX::kAlignmentCenter);
		GLX::AddFloat(m_panel, m_popup, GLX::kAlignmentCenter);
		Update();

		GLX::BindEvent(m_popup, GLX::Menu::kMenuOpen, [this](GLX::Object &, GLX::Event & e)
		{
			auto menu = GLX::GetMenu(e);
			auto sub = menu->AddSubMenu(L"Time signature");
			for (UInt idx = 0; idx < GetArraySize(kMeters); ++idx)
			{
				GLX::AddMenuOption(sub, kMeters[idx], m_meter == idx);
			}
			GLX::BindMenuSelect(sub, [this](UInt index)
			{
				m_meter = index;
				Update();
			});

			menu->AddSeparator();
			return false;	//let the panel append its actions
		});

		GLX::BindEvent(m_panel, GLX::Menu::kMenuOpen, [this](GLX::Object &, GLX::Event & e)
		{
			auto menu = GLX::GetMenu(e);
			GLX::AddMenuSection(menu, L"Tempo");
			GLX::BindClick(menu->AddItem(L"Slow (60 BPM)"), [this]()
			{
				m_tempo = 60;
				Update();
			});
			GLX::BindClick(menu->AddItem(L"Fast (180 BPM)"), [this]()
			{
				m_tempo = 180;
				Update();
			});
			menu->AddSeparator();
			return false;	//continue to the outer area
		});
	}

	bool OnEvent(GLX::Object & src, GLX::Event & e) override
	{
		if (GLX::IsRightClick(e) && (src == m_panel || src == *this))
		{
			GLX::OpenContextMenu(src);
			return true;
		}

		if (auto menu = GLX::GetMenu(e))
		{
			GLX::BindClick(menu->AddItem(L"Reset metronome"), [this]()
			{
				m_meter = 1;
				m_tempo = 120;
				Update();
			});
			return true;
		}

		return Object::OnEvent(src, e);
	}

	void OnSetStyle(const GLX::Style & style) override
	{
		m_panel.SetStyle(style["Panel"]);
		m_popup.SetStyle(style["Panel"]["Popup"]);
	}

	void OnUpdate() override
	{
		GLX::SetText(m_popup, Join(kMeters[m_meter], L"     ", ToWString(m_tempo), L" BPM"));
	}

	GLX::Object m_panel;
	GLX::Popup m_popup;
	UInt m_meter = 1;
	UInt m_tempo = 120;
};

} }

const Widgets::DemoDesc Widgets::g_menu = Widgets::MakeDemo("menu", L"Menu", true, []() -> Unretained <GLX::Object>
{
	return New<MenuDemo>();
});
