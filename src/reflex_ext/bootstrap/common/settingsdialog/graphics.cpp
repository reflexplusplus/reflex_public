#include "reflex_ext/bootstrap/common/functions.h"




//
//impl

REFLEX_BEGIN_INTERNAL(Reflex::Bootstrap)

struct GraphicsSettings : public GLX::Object
{
	GraphicsSettings(const GLX::Style & styles, bool resizeable);


	bool OnEvent(GLX::Object & source, GLX::Event & e) override;

	void OnUpdate() override;


	void ToggleOption(Key32 option);

	static void SetGraphicsConfig(const Data::PropertySet & config, bool restart = true)
	{
		Data::SetPropertySet(global->prefs, Detail::kViewGraphicsConfig, New<Data::PropertySet>(config));

		if (restart) GLX::Restart();
	}


	Array < Tuple < Key32, UInt, WString::View> > m_optionids;

	CString m_renderer_name;


	GLX::Form m_glx;

	GLX::Form m_system;

	GLX::Form m_renderer;


	Array <AlreadyRetained <GLX::Form>> m_options;


	static constexpr const WChar * kDpiAware = L"DPI Aware";
	static constexpr const WChar * kRetina = L"Retina";
	static constexpr const WChar * kNativePixelDensity = L"Native Pixel Density";

	static constexpr WString::View kHdLabels[System::kNumPlatform] = { kDpiAware, kRetina, kNativePixelDensity, kNativePixelDensity, kRetina, kNativePixelDensity };
};

GraphicsSettings::GraphicsSettings(const GLX::Style & styles, bool resizeable)
	: m_glx(L"GLX"),
	m_system(L"System"),
	m_renderer(L"Renderer")
{
	GLX::SetFlow(*this, GLX::kFlowY);

	GLX::SetFlow(m_glx.body, GLX::kFlowY);

	GLX::SetFlow(m_system.body, GLX::kFlowY);

	GLX::SetFlow(m_renderer.body, GLX::kFlowY);


	auto section_style = styles["Section"];

	auto popup_style = styles["PopupProperty"];

	auto button_style = styles["ButtonProperty"];

	m_glx.SetStyle(section_style);

	m_system.SetStyle(section_style);


	m_optionids.Push({ GLX::kemulate_mobile, true, L"Emulate Mobile" });

	m_optionids.Push({ GLX::kincremental_mouse, true, L"Relative Mouse" });

	m_optionids.Push({ GLX::kanimations, true, L"Animated Transitions" });


	m_optionids.Push({ GLX::khigh_density, 0, kHdLabels[System::kPlatform] });

	m_optionids.Push({ GLX::krender_to_texture, 0, L"Texture Rendering" });


	auto & config = GLX::Core::desktop->GetGraphicsConfig();

	auto engines = System::Renderer::GetEngines();

	if (engines.GetSize() > 1)
	{
		GLX::AddInline(m_system.body, m_renderer);

		InitPopup(m_renderer, popup_style);
	}


	AlreadyRetained <GLX::Object> parents[] = { m_system.body, m_glx.body };

	for (auto & i : m_optionids)
	{
		if (i.b || config.QueryProperty<Data::BoolProperty>(i.a))
		{
			auto button = GLX::AddInline(parents[i.b], New<GLX::Form>(i.c));

			m_options.Push(InitButton(*button, button_style, i.a));
		}
	}

	GLX::AddInline(*this, m_glx);

	GLX::AddInline(*this, m_system);

	Update();
}

bool GraphicsSettings::OnEvent(GLX::Object & src, GLX::Event & e)
{
	if (auto menu = GLX::GetMenu(e); menu && src == m_renderer.body)
	{
		for (auto & i : System::Renderer::GetEngines())
		{
			GLX::BindClick(GLX::AddMenuOption(menu, ToWString(i.a), m_renderer_name == i.a), [i]()
			{
				auto config = GLX::Core::desktop->GetGraphicsConfig();

				Data::SetKey32(config, GLX::kengine, Key32(i.a));

				SetGraphicsConfig(config);
			});
		}

		return true;
	}
	else if (e.id == GLX::kMouseDown)
	{
		if (IsSet(src.id))
		{
			ToggleOption(src.id);

			return true;
		}
	}

	return false;
}

void GraphicsSettings::OnUpdate()
{
	m_renderer_name = GLX::Core::g_renderer->GetEngineName();

	GLX::SetText(m_renderer.body, ToWString(m_renderer_name));


	auto & config = GLX::Core::desktop->GetGraphicsConfig();

	for (auto & i : m_options)
	{
		auto button = i->body;

		GLX::Select(button, Data::GetBool(config, button->id));
	}
}

void GraphicsSettings::ToggleOption(Key32 id)
{
	auto config = GLX::Core::desktop->GetGraphicsConfig();

	bool enabled = !Data::GetBool(config, id);

	Data::SetBool(config, id, enabled);

	if (id == GLX::khigh_density && System::kPlatform == System::kPlatformWindows)
	{
		GLX::output.Log(L"DPI Awareness will be", enabled ? L"enabled" : L"disabled", L"on next start");

		SetGraphicsConfig(config, false);

		Update();
	}
	else
	{
		SetGraphicsConfig(config);
	}
}

REFLEX_END_INTERNAL
