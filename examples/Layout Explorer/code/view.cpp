#include "view.h"
#include "inspector.h"

namespace LayoutExplorer { namespace {

constexpr Key32 kColours[] = { K32("Blue"), K32("Green"), K32("Apricot") };

Idx FindChild(const Data::PropertySet & parent, const Data::PropertySet & child)
{
	auto children = Data::GetPropertySetArray(parent, "children");
	for (UInt idx = 0; idx < children.size; ++idx)
	{
		if (children[idx].Adr() == &child) return idx;
	}
	return kInvalidIdx;
}

WString Dimensions(GLX::Size size)
{
	return Join(ToWString(Truncate(size.w)), L" x ", ToWString(Truncate(size.h)));
}

GLX::Size Minimum(const Data::PropertySet & node)
{
	return { Float(Data::GetInt32(node, "width", 96)), Float(Data::GetInt32(node, "height", 64)) };
}

GLX::Size Maximum(const Data::PropertySet & node)
{
	auto w = Data::GetInt32(node, "max_w", -1), h = Data::GetInt32(node, "max_h", -1);
	return { w >= 0 ? Float(w) : GLX::kLarge.w, h >= 0 ? Float(h) : GLX::kLarge.h };
}

void SetMinimum(Data::PropertySet & node, GLX::Size size)
{
	Data::SetInt32(node, "width", Truncate(size.w));
	Data::SetInt32(node, "height", Truncate(size.h));
}

struct ViewImpl : public View
{
	static constexpr UInt16 kChunkVersion = 2;

	explicit ViewImpl(App & app);

	void OnResetState(Key32) override;
	void OnRestoreState(Data::Archive::View & stream, Key32) override;
	bool OnImport(UInt16 version, Data::Archive::View & stream, Key32) override;
	void OnStoreState(Data::Archive & stream) const override;
	void OnSetStyle(const GLX::Style & style) override;
	void OnUpdate() override;
	bool OnEvent(GLX::Object & source, GLX::Event & e) override;

	void ResetNavigation();
	void RestoreNavigation(Data::Archive::View & stream, bool legacy);
	void Enter(UInt index);
	void Navigate(UInt depth);
	void PathChanged();
	void BuildBreadcrumb();
	void Populate(GLX::Object & parent, const Data::PropertySet & node);
	void Measure();

	GLX::Object m_body, m_header, m_path;
	GLX::Object m_stage, m_frame, m_box, m_grip;
	const AlreadyRetained<App> m_app;
	Retained<Data::PropertySet> m_container;
	Retained<Inspector> m_inspector = Inspector::Create();
	GLX::Popup m_preset_menu;
	GLX::Button m_reset, m_guides, m_enter;
	Array<Pair<Retained<Data::PropertySet>, Idx>> m_history;
	UInt m_depth = 0;
	Array<GLX::Rect> m_measured;
	GLX::Size m_drag, m_drag_min, m_actual = {};
	Idx m_selected;
	bool m_show_guides = false;
};

ViewImpl::ViewImpl(App & app)
	: View(app, kChunkVersion, L":res:layout_explorer/styles.glx", true)
	, m_app(app)
{
	GLX::SetFlow(*this, GLX::kFlowX);
	GLX::AddInlineFlex(*this, m_body);
	GLX::SetFlow(m_body, GLX::kFlowY);
	GLX::AddInline(m_body, m_header);
	GLX::AddInline(m_header, m_preset_menu, GLX::kOrientationCenter);
	GLX::SetText(m_preset_menu, L"Preset");
	GLX::BindEvent(m_preset_menu, GLX::Menu::kMenuOpen, [this](GLX::Object &, GLX::Event & e)
	{
		auto menu = GLX::GetMenu(e);
		const UInt count = m_app->GetNumPresets();
		for (UInt idx = 0; idx < count; ++idx)
		{
			GLX::AddMenuOption(menu, m_app->GetPresetName(idx), idx == m_app->GetPreset().value);
		}
		GLX::BindMenuSelect(menu, [this](UInt idx)
		{
			m_app->LoadPreset(idx);
			ResetNavigation();
		});
		return true;
	});
	GLX::AddInlineFlex(m_header, m_path);
	GLX::EnableAutoFit(m_path, false, true);
	GLX::AddInline(m_header, m_reset, GLX::kOrientationCenter);
	GLX::AddInline(m_header, m_guides, GLX::kOrientationCenter);
	GLX::SetText(m_reset, L"Reset");
	GLX::BindClick(m_reset, [this]() { m_app->Reset(); });
	GLX::SetText(m_guides, L"Guides");
	GLX::BindClick(m_guides, [this]() { m_show_guides = !m_show_guides; Update(); });

	GLX::AddInlineFlex(m_body, m_stage);
	// The preview must never increase the minimum size of the window.
	GLX::EnableAutoFit(m_stage, false, false);
	GLX::SetCanvas(m_stage, "dots", [](GLX::CanvasContext & ctx)
	{
		for (Float y = 8; y < ctx.size.h; y += 16)
		{
			for (Float x = 8; x < ctx.size.w; x += 16) GLX::AddRectFill(ctx.output, { { x, y }, { 1, 1 } });
		}
	});
	GLX::AddFloat(m_stage, m_frame, GLX::kAlignmentCenter);
	GLX::BindClick(m_enter, [this]() { Enter(m_selected.value); });
	m_grip.EnablePointer(true, true);
	m_grip.SetMouseCursor(System::kMouseCursorTopLeftBottomRight);
	GLX::BindEvent(m_grip, GLX::kMouseDown, [this](GLX::Object &, GLX::Event & e)
	{
		m_drag = m_frame.GetRect().size;
		m_drag_min = Minimum(*m_container);
		GLX::EnablePointerCapture(e, true);
		return true;
	});
	GLX::BindEvent(m_grip, GLX::kMouseDrag, [this](GLX::Object &, GLX::Event & e)
	{
		auto delta = GLX::GetDelta(e);
		auto area = m_stage.GetRect().size;
		auto limit = Maximum(*m_container);
		// Both edges move because the frame stays centred.
		auto size = m_drag_min;
		if (delta.x) size.w = Min(limit.w, Clip(m_drag.w + 2 * delta.x, 0.0f, Max(0.0f, area.w - 48)));
		if (delta.y) size.h = Min(limit.h, Clip(m_drag.h + 2 * delta.y, 0.0f, Max(0.0f, area.h - 144)));
		SetMinimum(*m_container, size);
		GLX::SetBounds(m_frame, "preview", Minimum(*m_container), limit);
		m_inspector->Update();
		return true;
	});

	GLX::AttachAnimationClock(m_stage, "measure", [this](Float) { Measure(); });
	GLX::SetCanvas(m_box, "guides", [this](GLX::CanvasContext & ctx)
	{
		auto child = m_box.GetFirst();
		for (auto rect : m_measured)
		{
			auto margin = child->GetComputedStyle()->GetMargin();
			rect.origin.x -= margin.near.w;
			rect.origin.y -= margin.near.h;
			rect.size.w += margin.near.w + margin.far.w;
			rect.size.h += margin.near.h + margin.far.h;
			GLX::AddRectFill(ctx.output, rect);
			child = child->GetNext();
		}
	});
	GLX::SetCanvas(m_box, "padding", [this](GLX::CanvasContext & ctx)
	{
		auto padding = m_box.GetComputedStyle()->GetPadding();
		auto w = ctx.size.w, h = ctx.size.h;
		GLX::AddRectFill(ctx.output, { {}, { w, padding.near.h } });
		GLX::AddRectFill(ctx.output, { {}, { padding.near.w, h } });
		GLX::AddRectFill(ctx.output, { { w - padding.far.w, 0 }, { padding.far.w, h } });
		GLX::AddRectFill(ctx.output, { { 0, h - padding.far.h }, { w, padding.far.h } });
	});

	GLX::AddInline(*this, m_inspector);
}

void ViewImpl::OnResetState(Key32)
{
	ResetNavigation();
}

void ViewImpl::ResetNavigation()
{
	auto root = m_app->GetRoot();
	m_history.Clear();
	m_depth = 0;
	auto children = Data::GetPropertySetArray(root, "children");
	m_selected = children.size ? Idx(children.size > 1 ? 1 : 0) : kInvalidIdx;
	SetMinimum(root, { Float(Data::GetInt32(root, "width", 448)), Float(Data::GetInt32(root, "height", 252)) });
	m_history.Push({ root, m_selected });
	m_show_guides = false;
	PathChanged();
}

void ViewImpl::OnStoreState(Data::Archive & stream) const
{
	Data::Serialize(stream, m_show_guides);
	Data::Serialize(stream, m_depth);
	Data::Serialize(stream, m_history.GetSize());

	for (UInt idx = 0; idx < m_history.GetSize(); ++idx)
	{
		auto & level = m_history[idx];
		// The forward breadcrumb can differ from the selection after navigating back.
		if (idx)
		{
			auto branch = FindChild(*m_history[idx - 1].a, *level.a);
			REFLEX_ASSERT(branch);
			Data::Serialize(stream, branch.value);
		}

		auto selected = idx == m_depth ? m_selected : level.b;
		Data::Serialize(stream, selected.value);
	}
}

void ViewImpl::OnRestoreState(Data::Archive::View & stream, Key32)
{
	RestoreNavigation(stream, false);
}

bool ViewImpl::OnImport(UInt16 version, Data::Archive::View & stream, Key32)
{
	if (version != 1) return false;
	RestoreNavigation(stream, true);
	return true;
}

void ViewImpl::RestoreNavigation(Data::Archive::View & stream, bool legacy)
{
	Data::Deserialize(stream, m_show_guides);
	m_depth = Data::Deserialize<UInt>(stream);
	auto count = Data::Deserialize<UInt>(stream);

	m_history.Clear();
	auto node = m_app->GetRoot();
	for (UInt idx = 0; idx < count; ++idx)
	{
		if (idx)
		{
			auto branch = Data::Deserialize<UInt>(stream);
			node = Data::AcquirePropertySetArray(node, "children")->value[branch];
		}

		Idx selected = Data::Deserialize<UInt>(stream);
		if (legacy)
		{
			// Only the old root preview had no corresponding child bounds.
			auto size = Data::Deserialize<GLX::Size>(stream);
			if (!idx) SetMinimum(node, Max(size, GLX::Size{ 32, 32 }));
		}
		m_history.Push({ node, selected });
	}

	m_selected = m_history[m_depth].b;
	PathChanged();
}

void ViewImpl::Enter(UInt index)
{
	auto children = Data::AcquirePropertySetArray(*m_container, "children");
	Retained<Data::PropertySet> child = children->value[index];
	auto next = m_depth + 1;
	if (next == m_history.GetSize() || m_history[next].a != child)
	{
		m_history.SetSize(next);
		m_history.Push({ child, 0 });
	}
	m_selected = index;
	Navigate(next);
}

void ViewImpl::Navigate(UInt depth)
{
	m_history[m_depth].b = m_selected;
	m_depth = depth;
	m_selected = m_history[depth].b;
	PathChanged();
}

void ViewImpl::PathChanged()
{
	m_container = kNullObject;
	Update();
}

bool ViewImpl::OnEvent(GLX::Object & source, GLX::Event & e)
{
	if (source == *m_inspector && e.id == Inspector::kChanged)
	{
		m_selected = Data::GetUInt32(e, "index");
		if (m_depth + 1 < m_history.GetSize())
		{
			auto & next = m_history[m_depth + 1].a;
			if (!FindChild(*m_container, *next))
			{
				m_history.SetSize(m_depth + 1);
				PathChanged();
				return true;
			}
		}
		Update();
		return true;
	}
	if (e.id == GLX::kKeyDown && GLX::GetKeyCode(e) == System::kKeyCodeEscape && m_depth)
	{
		Navigate(m_depth - 1);
		return true;
	}
	return Bootstrap::View::OnEvent(source, e);
}

void ViewImpl::OnSetStyle(const GLX::Style & style)
{
	auto header = style["Header"];
	m_header.SetStyle(header);
	m_preset_menu.SetStyle(header["Preset"]);
	m_reset.SetStyle(header["Chip"]);
	m_guides.SetStyle(header["Chip"]);
	m_path.SetStyle(header["BreadCrumb"]);

	auto stage = style["Stage"];
	m_stage.SetStyle(stage);
	m_enter.SetStyle(stage["Enter"]);
	m_frame.SetStyle(stage["Frame"]);
	m_grip.SetStyle(stage["Grip"]);
	m_box.SetStyle(stage["Box"]);

	m_inspector->SetStyle(style["Inspector"]);
	PathChanged();
}

void ViewImpl::BuildBreadcrumb()
{
	auto style = m_path.GetStyle();
	m_path.Clear();
	m_container = m_history[m_depth].a;
	auto last = m_history.GetSize() - 1;
	// Keep Root and up to three levels around the active container visible.
	UInt first = last <= 3 || m_depth <= 2 ? 1 : Min(m_depth - 1, last - 2);
	for (UInt idx = 0; idx <= last && idx < first + 3; ++idx)
	{
		if (idx && idx < first) continue;
		auto text = idx == 0 ? WString(L"Root") : Name(*m_history[idx].a);
		auto crumb = GLX::AddInline(m_path, GLX::Init(New<GLX::Button>(), style["Crumb"], text));
		GLX::Select(crumb, idx == m_depth);
		if (idx != m_depth)
		{
			GLX::BindClick(crumb, [this, idx]() { Navigate(idx); });
		}
		else if (idx > 0)
		{
			GLX::BindClick(crumb, [node = m_container, &control = *crumb]()
			{
				GLX::Detail::BeginTextEdit(control, [node, &control](GLX::TransactionStage stage, const WString & value)
				{
					if (stage == GLX::kTransactionStageEnd)
					{
						Data::SetWString(*node, "name", Trim(value));
						GLX::SetText(control, Name(*node));
					}
				});
			});
		}
		if (idx < last)
		{
			auto separator = GLX::AddInline(m_path, New<GLX::Object>());
			bool omitted = (idx == 0 && first > 1) || idx == first + 2;
			separator->SetStyle(omitted ? style["Ellipsis"] : style["Separator"]);
		}
	}
}

void ViewImpl::OnUpdate()
{
	if (!m_container) BuildBreadcrumb();
	auto & node = *m_container;

	GLX::Select(m_guides, m_show_guides);
	GLX::Select(m_box, m_show_guides);
	GLX::SetBounds(m_frame, "preview", Minimum(node), Maximum(node));
	m_frame.Clear();
	m_box.Clear();
	GLX::AddStretch(m_frame, m_box);
	GLX::AddFloat(m_frame, m_grip, GLX::kAlignmentBottomRight);
	m_measured.Clear();
	Populate(m_box, node);
	m_box.Redraw();
	auto children = Data::GetPropertySetArray(node, "children");
	if (!children.size) m_selected = kInvalidIdx;
	m_inspector->SetTargets(node, m_selected);
	if (m_selected)
	{
		GLX::SetText(m_enter, Join(L"Enter ", Name(*children[m_selected.value])));
		if (m_enter.GetParent().Adr() != &m_stage)
			GLX::AddFloat(m_stage, m_enter, GLX::kAlignmentBottom);
	}
	else m_enter.Detach();
}

void ViewImpl::Populate(GLX::Object & parent, const Data::PropertySet & node)
{
	bool wrapped = Data::GetKey32(node, "model") == K32("wrapped");
	parent.SetLayoutModel(wrapped ? GLX::kStandardLayoutWrapped : GLX::kStandardLayout);
	GLX::SetFlow(parent, (Data::GetKey32(node, "axis") == K32("y") ? GLX::kFlowY : GLX::kFlowX)
		| (Data::GetBool(node, "invert") ? GLX::kFlowInvert : 0)
		| (Data::GetBool(node, "center") ? GLX::kFlowCenter : 0));
	GLX::EnableAutoFit(parent, Data::GetBool(node, "fit_x", true), Data::GetBool(node, "fit_y", true));

	GLX::SetPadding(parent, "spacing", Spacing(node, kPadding));
	if (&parent != &m_box) GLX::SetMargin(parent, "spacing", Spacing(node, kMargin));

	auto children = Data::GetPropertySetArray(node, "children");
	for (UInt idx = 0; idx < children.size; ++idx)
	{
		auto & child = *children[idx];
		auto tile = Make<GLX::Button>();
		auto nested = Data::GetPropertySetArray(child, "children").size > 0;
		auto id = Data::GetInt32(child, "id");
		tile->SetStyle(m_stage.GetStyle()[kColours[id % 3]]);
		if (!nested) GLX::SetText(tile, Name(child));
		if (&parent == &m_box)
		{
			m_measured.Push({});
			GLX::Select(tile, idx == m_selected.value);
			GLX::BindEvent(tile, GLX::kMouseDown, [this, idx](GLX::Object &, GLX::Event & e)
			{
				if (GLX::IsDoubleClick(e)) Enter(idx);
				else if (m_selected.value != idx) { m_selected = idx; Update(); }
				return true;
			});
		}
		else tile->EnablePointer(false);

		GLX::SetBounds(tile, "base", Minimum(child), Maximum(child));

		auto mode = Data::GetKey32(child, "mode");
		if (wrapped)
			GLX::AddInline(parent, tile, GLX::kOrientationNear);
		else if (mode == K32("float"))
			GLX::AddFloat(parent, tile, Alignment(child, "x_align", "center"), Alignment(child, "y_align", "center"));
		else if (mode == K32("absolute"))
			GLX::AddAbsolute(parent, tile, { Float(Data::GetInt32(child, "x")), Float(Data::GetInt32(child, "y")) });
		else if (Data::GetBool(child, "flex"))
			GLX::AddInlineFlex(parent, tile, Alignment(child, "align", "fit"));
		else
			GLX::AddInline(parent, tile, Alignment(child, "align", "fit"));
		Populate(*tile, child);
	}
}

void ViewImpl::Measure()
{
	if (SetFiltered(m_actual, m_frame.GetRect().size))
	{
		GLX::SetText(m_frame, Dimensions(m_actual), "dimensions");
	}
	auto tile = m_box.GetFirst();
	for (auto & previous : m_measured)
	{
		auto rect = tile->GetRect();
		if (SetFiltered(previous, rect))
		{
			auto size = rect.size;
			GLX::SetText(*tile, !tile->GetFirst() && size.w >= 70 && size.h >= 46 ? Dimensions(size) : WString(), "dimensions");
			if (m_show_guides) m_box.Redraw();
		}
		tile = tile->GetNext();
	}
}

} }

Reflex::Unretained<LayoutExplorer::View> LayoutExplorer::View::Create(App & app)
{
	return Reflex::New<ViewImpl>(app);
}
