#include "inspector.h"

namespace LayoutExplorer { namespace {

constexpr Key32 kAlign[] = { K32("near"), K32("center"), K32("far"), K32("fit") };
constexpr WString::View kAlignNames[] = { L"Near", L"Center", L"Far", L"Fit" };
constexpr Key32 kModes[] = { K32("inline"), K32("float"), K32("absolute") };
constexpr WString::View kModeNames[] = { L"Inline", L"Float", L"Absolute" };

GLX::Detail::Positioning Positioning(const Data::PropertySet & child)
{
	auto mode = Data::GetKey32(child, "mode", "inline");
	if (mode == kModes[0]) return GLX::Detail::kPositioningInline;
	if (mode == kModes[1]) return GLX::Detail::kPositioningFloat;
	return GLX::Detail::kPositioningAbsolute;
}

WString FormatSize(Int32 w, Int32 h)
{
	return Join(w < 0 ? WString(L"None") : ToWString(w), L",", h < 0 ? WString(L"None") : ToWString(h));
}

WString FormatSpacing(GLX::Margin margin)
{
	return Join(ToWString(Int32(margin.near.w)), L",", ToWString(Int32(margin.near.h)), L",",
		ToWString(Int32(margin.far.w)), L",", ToWString(Int32(margin.far.h)));
}

bool ReadValues(WString::View text, Int32 * values, UInt count, bool allow_none, bool signed_values)
{
	auto parts = Split(text, L',');
	auto supplied = parts.GetSize();
	if (supplied != 1 && supplied != 2 && supplied != count) return false;

	auto minimum = signed_values ? -65535 : 0;
	for (UInt idx = 0; idx < supplied; ++idx)
	{
		auto part = Trim(parts[idx]);
		bool none = allow_none && (part == L"None" || part == L"none");
		values[idx] = none ? -1 : ToInt32(part);
		if (!none && (values[idx] < minimum || values[idx] > 65535)) return false;
	}

	for (UInt idx = supplied; idx < count; ++idx) values[idx] = values[idx % supplied];
	return true;
}

class InspectorImpl : public Inspector
{
public:
	InspectorImpl();
	void SetTargets(WillRetain<Data::PropertySet> container, Idx selected_child) override;

private:
	void OnSetStyle(const GLX::Style & style) override;
	void OnUpdate() override;
	bool OnEvent(GLX::Object & source, GLX::Event & e) override;

	void StyleAs(GLX::Object & object, Key32 style);
	AlreadyRetained <GLX::Object> Row(GLX::Object & panel, WString::View label);
	void AddOption(GLX::Object & row, GLX::Button & button, WString::View label);
	void AddField(GLX::Object & panel, GLX::Object & field, WString::View label);
	void BeginEdit(GLX::Object & field);
	bool ApplyEdit(GLX::Object & field, WString::View value);
	bool OpenMenu(GLX::Object & source, GLX::Menu & menu);
	bool ApplyClick(GLX::Object & source);
	void Changed();

	Reference<Data::PropertySet> m_container;
	Retained<Data::PropertySet> m_child;
	GLX::Object * m_editing = nullptr;
	Idx m_selected;
	bool m_wrapped = false;
	GLX::Detail::Positioning m_positioning = GLX::Detail::kNumPositioning;

	Array<Pair<GLX::Object *, Key32>> m_styles;
	GLX::Object m_container_panel, m_content_panel, m_flow_axis, m_axes, m_fixed_x;
	GLX::Object m_positioning_slot, m_fixed_inline, m_mode_panel, m_inline_rows, m_float_rows, m_absolute_rows;
	GLX::Object m_padding, m_container_min, m_container_max;
	GLX::Object m_margin, m_position, m_min_size, m_max_size;
	GLX::Popup m_layout, m_child_menu, m_mode;
	GLX::Button m_x, m_y, m_invert, m_center, m_fit_x, m_fit_y, m_flex;
	GLX::Button m_ortho[4], m_horizontal[4], m_vertical[4];
	GLX::Button m_add, m_send_bottom, m_send_top, m_delete;
};

InspectorImpl::InspectorImpl()
{
	GLX::SetFlow(*this, GLX::kFlowY);
	GLX::AddInlineFlex(*this, m_container_panel);
	for (auto * panel : { &m_container_panel, &m_content_panel, &m_mode_panel, &m_inline_rows, &m_float_rows, &m_absolute_rows })
	{
		GLX::SetFlow(*panel, GLX::kFlowY);
	}

	auto heading = GLX::AddInline(m_container_panel, New<GLX::Object>());
	GLX::SetText(heading, L"CONTAINER");
	StyleAs(heading, "Heading");
	GLX::AddInlineFlex(Row(m_container_panel, L"Layout"), m_layout, GLX::kOrientationCenter);
	StyleAs(m_layout, "Popup");

	auto flow = Row(m_container_panel, L"Flow");
	GLX::AddInline(flow, m_flow_axis);
	GLX::AddInline(m_flow_axis, m_axes);
	StyleAs(m_axes, "Axes");
	StyleAs(m_fixed_x, "Fixed");
	GLX::SetText(m_fixed_x, L"X");
	AddOption(m_axes, m_x, L"X");
	AddOption(m_axes, m_y, L"Y");
	AddOption(flow, m_invert, L"Invert");
	AddOption(flow, m_center, L"Center");
	auto fit = Row(m_container_panel, L"Auto fit");
	AddOption(fit, m_fit_x, L"X");
	AddOption(fit, m_fit_y, L"Y");
	AddField(m_container_panel, m_padding, L"Padding");
	AddField(m_container_panel, m_container_min, L"Min Size");
	AddField(m_container_panel, m_container_max, L"Max Size");
	GLX::AddInline(m_container_panel, m_add);
	StyleAs(m_add, "Add");

	heading = GLX::AddInline(m_content_panel, New<GLX::Object>());
	GLX::SetText(heading, L"CONTENT");
	StyleAs(heading, "Heading");
	GLX::AddInlineFlex(Row(m_content_panel, L"Child"), m_child_menu, GLX::kOrientationCenter);
	StyleAs(m_child_menu, "Popup");
	GLX::AddInlineFlex(Row(m_content_panel, L"Positioning"), m_positioning_slot);
	GLX::AddInlineFlex(m_positioning_slot, m_mode, GLX::kOrientationCenter);
	StyleAs(m_mode, "Popup");
	StyleAs(m_fixed_inline, "Fixed");
	GLX::SetText(m_fixed_inline, L"Inline");
	GLX::AddInline(m_content_panel, m_mode_panel);

	AddOption(Row(m_inline_rows, L"Axis"), m_flex, L"Flex");
	auto ortho = Row(m_inline_rows, L"Ortho");
	auto horizontal = Row(m_float_rows, L"Horizontal");
	auto vertical = Row(m_float_rows, L"Vertical");
	for (UInt idx = 0; idx < 4; ++idx)
	{
		AddOption(ortho, m_ortho[idx], kAlignNames[idx]);
		AddOption(horizontal, m_horizontal[idx], kAlignNames[idx]);
		AddOption(vertical, m_vertical[idx], kAlignNames[idx]);
	}
	AddField(m_absolute_rows, m_position, L"Position");
	AddField(m_content_panel, m_margin, L"Margin");
	AddField(m_content_panel, m_min_size, L"Min Size");
	AddField(m_content_panel, m_max_size, L"Max Size");

	StyleAs(GLX::AddInline(m_content_panel, New<GLX::Object>()), "Divider");
	GLX::AddInline(m_content_panel, m_send_bottom);
	GLX::AddInline(m_content_panel, m_send_top);
	GLX::AddInline(m_content_panel, m_delete);
	GLX::SetText(m_send_bottom, L"Send Bottom");
	GLX::SetText(m_send_top, L"Send Top");
	GLX::SetText(m_delete, L"Delete");
	StyleAs(m_send_bottom, "Action");
	StyleAs(m_send_top, "Action");
	StyleAs(m_delete, "Delete");
}

void InspectorImpl::StyleAs(GLX::Object & object, Key32 style)
{
	m_styles.Push({ &object, style });
}

AlreadyRetained <GLX::Object> InspectorImpl::Row(GLX::Object & panel, WString::View label)
{
	auto row = GLX::AddInline(panel, New<GLX::Object>());
	auto caption = GLX::AddInline(row, New<GLX::Object>());
	GLX::SetText(caption, label);
	StyleAs(row, "Row");
	StyleAs(caption, "Caption");
	return GLX::AddInlineFlex(row, New<GLX::Object>());
}

void InspectorImpl::AddOption(GLX::Object & row, GLX::Button & button, WString::View label)
{
	GLX::AddInlineFlex(row, button, GLX::kOrientationCenter);
	GLX::SetText(button, label);
	StyleAs(button, "Option");
}

void InspectorImpl::AddField(GLX::Object & panel, GLX::Object & field, WString::View label)
{
	GLX::AddInlineFlex(Row(panel, label), field, GLX::kOrientationCenter);
	field.EnablePointer(true, true);
	StyleAs(field, "Field");
}

void InspectorImpl::OnSetStyle(const GLX::Style & style)
{
	for (const auto & entry : m_styles) entry.a->SetStyle(style[entry.b]);
}

void InspectorImpl::SetTargets(WillRetain<Data::PropertySet> container, Idx selected_child)
{
	Retained<Data::PropertySet> child;
	if (selected_child)
	{
		child = Data::AcquirePropertySetArray(container, "children")->value[selected_child.value];
	}

	if (m_container.Adr() != container.Adr() || m_child != child)
	{
		if (m_editing)
		{
			m_editing = nullptr;
			GLX::Object::null.Focus();
		}
		GLX::Select(m_padding, false);
		GLX::Select(m_container_min, false);
		GLX::Select(m_container_max, false);
		GLX::Select(m_margin, false);
		GLX::Select(m_min_size, false);
		GLX::Select(m_max_size, false);
		GLX::Select(m_position, false);
	}
	m_container = container;
	m_child = child;
	m_selected = selected_child;
	Update();
}

void InspectorImpl::OnUpdate()
{
	REFLEX_ASSERT(m_container);
	auto & container = *m_container;
	if (SetFiltered(m_wrapped, Data::GetKey32(container, "model") == K32("wrapped")))
	{
		m_flow_axis.Clear();
		m_positioning_slot.Clear();
		if (m_wrapped)
		{
			GLX::AddInline(m_flow_axis, m_fixed_x);
			GLX::AddInline(m_positioning_slot, m_fixed_inline);
		}
		else
		{
			GLX::AddInline(m_flow_axis, m_axes);
			GLX::AddInlineFlex(m_positioning_slot, m_mode, GLX::kOrientationCenter);
		}
	}

	GLX::SetText(m_layout, m_wrapped ? L"Wrapped" : L"Standard");
	bool y = Data::GetKey32(container, "axis") == K32("y");
	GLX::Select(m_x, !y);
	GLX::Select(m_y, y);
	GLX::Select(m_invert, Data::GetBool(container, "invert"));
	GLX::Select(m_center, Data::GetBool(container, "center"));
	GLX::Select(m_fit_x, Data::GetBool(container, "fit_x", true));
	GLX::Select(m_fit_y, Data::GetBool(container, "fit_y", true));
	GLX::SetText(m_padding, FormatSpacing(Spacing(container, kPadding)));
	GLX::SetText(m_container_min, FormatSize(Data::GetInt32(container, "width", 96), Data::GetInt32(container, "height", 64)));
	GLX::SetText(m_container_max, FormatSize(Data::GetInt32(container, "max_w", -1), Data::GetInt32(container, "max_h", -1)));

	if (m_child)
	{
		if (m_content_panel.GetParent().Adr() != this) GLX::AddInline(*this, m_content_panel);

		auto & child = *m_child;
		auto positioning = m_wrapped ? GLX::Detail::kNumPositioning : Positioning(child);
		if (SetFiltered(m_positioning, positioning))
		{
			m_mode_panel.Clear();
			switch (positioning)
			{
			case GLX::Detail::kPositioningInline: GLX::AddInline(m_mode_panel, m_inline_rows); break;
			case GLX::Detail::kPositioningFloat: GLX::AddInline(m_mode_panel, m_float_rows); break;
			case GLX::Detail::kPositioningAbsolute: GLX::AddInline(m_mode_panel, m_absolute_rows); break;
			default: break;
			}
		}

		GLX::SetText(m_child_menu, Name(child));
		if (!m_wrapped) GLX::SetText(m_mode, kModeNames[positioning]);
		GLX::Select(m_flex, Data::GetBool(child, "flex"));
		auto ortho = Alignment(child, "align", "fit");
		auto horizontal = Alignment(child, "x_align", "center");
		auto vertical = Alignment(child, "y_align", "center");
		for (UInt idx = 0; idx < 4; ++idx)
		{
			GLX::Select(m_ortho[idx], idx == ortho);
			GLX::Select(m_horizontal[idx], idx == horizontal);
			GLX::Select(m_vertical[idx], idx == vertical);
		}
		GLX::SetText(m_position, Join(ToWString(Data::GetInt32(child, "x")), L",", ToWString(Data::GetInt32(child, "y"))));
		GLX::SetText(m_margin, FormatSpacing(Spacing(child, kMargin)));
		GLX::SetText(m_min_size, FormatSize(Data::GetInt32(child, "width", 96), Data::GetInt32(child, "height", 64)));
		GLX::SetText(m_max_size, FormatSize(Data::GetInt32(child, "max_w", -1), Data::GetInt32(child, "max_h", -1)));
		GLX::Activate(m_send_bottom, m_selected.value > 0);
		GLX::Activate(m_send_top, m_selected.value + 1 < Data::GetPropertySetArray(container, "children").size);
	}
	else
	{
		m_content_panel.Detach();
	}
}

bool InspectorImpl::OnEvent(GLX::Object & source, GLX::Event & e)
{
	if (e.id == GLX::Menu::kMenuOpen && OpenMenu(source, GLX::GetMenu(e))) return true;
	if (e.id == GLX::kMouseDown && ApplyClick(source)) return true;
	return Object::OnEvent(source, e);
}

bool InspectorImpl::OpenMenu(GLX::Object & source, GLX::Menu & menu)
{
	if (source == m_layout)
	{
		GLX::AddMenuOption(menu, L"Standard", !m_wrapped);
		GLX::AddMenuOption(menu, L"Wrapped", m_wrapped);
		GLX::BindMenuSelect(menu, [this](UInt index)
		{
			Data::SetKey32(*m_container, "model", index ? K32("wrapped") : K32("standard"));
			Changed();
		});
	}
	else if (source == m_child_menu)
	{
		auto children = Data::GetPropertySetArray(*m_container, "children");
		for (UInt idx = 0; idx < children.size; ++idx) GLX::AddMenuOption(menu, Name(*children[idx]), idx == m_selected.value);
		GLX::BindMenuSelect(menu, [this](UInt index) { m_selected = index; Changed(); });
	}
	else if (source == m_mode)
	{
		for (UInt idx = 0; idx < GetArraySize(kModes); ++idx) GLX::AddMenuOption(menu, kModeNames[idx], idx == m_positioning);
		GLX::BindMenuSelect(menu, [this](UInt index)
		{
			Data::SetKey32(*m_child, "mode", kModes[index]);
			Changed();
		});
	}
	else return false;
	return true;
}

bool InspectorImpl::ApplyClick(GLX::Object & source)
{
	if (source == m_padding || source == m_container_min || source == m_container_max ||
		source == m_margin || source == m_position || source == m_min_size || source == m_max_size)
	{
		BeginEdit(source);
		return true;
	}

	auto toggle = [](Data::PropertySet & target, Key32 key, bool fallback = false)
	{
		Data::SetBool(target, key, !Data::GetBool(target, key, fallback));
	};
	auto & container = *m_container;
	if (source == m_x || source == m_y) Data::SetKey32(container, "axis", source == m_y ? K32("y") : K32("x"));
	else if (source == m_invert) toggle(container, "invert");
	else if (source == m_center) toggle(container, "center");
	else if (source == m_fit_x) toggle(container, "fit_x", true);
	else if (source == m_fit_y) toggle(container, "fit_y", true);
	else if (source == m_flex) toggle(*m_child, "flex");
	else if (source == m_add || source == m_send_bottom || source == m_send_top || source == m_delete)
	{
		auto items = Data::AcquirePropertySetArray(container, "children");
		auto & children = items->value;
		auto & index = m_selected.value;
		if (source == m_add)
		{
			Int32 id = 0;
			for (auto & child : children) id = Max(id, Data::GetInt32(child, "id") + 1);
			m_selected = children.GetSize();
			Data::SetInt32(Data::AddPropertySet(items), "id", id);
		}
		else if (source == m_delete)
		{
			children.Remove(index);
			if (!children.GetSize()) m_selected = kInvalidIdx;
			else if (index == children.GetSize()) --index;
		}
		else if (source == m_send_bottom)
		{
			while (index)
			{
				Swap(children[index], children[index - 1]);
				--index;
			}
		}
		else
		{
			while (index + 1 < children.GetSize())
			{
				Swap(children[index], children[index + 1]);
				++index;
			}
		}
	}
	else
	{
		for (UInt idx = 0; idx < 4; ++idx)
		{
			if (source == m_ortho[idx]) Data::SetKey32(*m_child, "align", kAlign[idx]);
			else if (source == m_horizontal[idx]) Data::SetKey32(*m_child, "x_align", kAlign[idx]);
			else if (source == m_vertical[idx]) Data::SetKey32(*m_child, "y_align", kAlign[idx]);
			else continue;
			Changed();
			return true;
		}
		return false;
	}
	Changed();
	return true;
}

void InspectorImpl::BeginEdit(GLX::Object & field)
{
	GLX::Select(field, false);
	GLX::Detail::BeginTextEdit(field, [this, &field, original = WString(GLX::GetText(field))]
		(GLX::TransactionStage stage, const WString & value)
	{
		if (stage < GLX::kTransactionStageEnd || m_editing != &field) return;
		m_editing = nullptr;
		if (stage != GLX::kTransactionStageEnd || value == original) return;
		if (ApplyEdit(field, value)) Changed();
		else
		{
			GLX::SetText(field, original);
			GLX::Select(field, true);
		}
	});
	m_editing = &field;
}

bool InspectorImpl::ApplyEdit(GLX::Object & field, WString::View value)
{
	if (field == m_padding || field == m_margin)
	{
		bool padding = field == m_padding;
		auto & target = padding ? *m_container : *m_child;
		auto keys = padding ? kPadding : kMargin;
		Int32 sides[4];
		if (!ReadValues(value, sides, 4, false, !padding)) return false;
		for (UInt idx = 0; idx < 4; ++idx) Data::SetInt32(target, keys[idx + 1], sides[idx]);
		return true;
	}

	auto & target = field == m_container_min || field == m_container_max ? *m_container : *m_child;
	Int32 values[2];
	if (!ReadValues(value, values, 2, field == m_max_size || field == m_container_max, field == m_position)) return false;
	if (field == m_position)
	{
		Data::SetInt32(target, "x", values[0]);
		Data::SetInt32(target, "y", values[1]);
	}
	else if (field == m_min_size || field == m_container_min)
	{
		auto mw = Data::GetInt32(target, "max_w", -1), mh = Data::GetInt32(target, "max_h", -1);
		if ((mw >= 0 && values[0] > mw) || (mh >= 0 && values[1] > mh)) return false;
		Data::SetInt32(target, "width", values[0]);
		Data::SetInt32(target, "height", values[1]);
	}
	else
	{
		auto w = Data::GetInt32(target, "width", 96), h = Data::GetInt32(target, "height", 64);
		if ((values[0] >= 0 && values[0] < w) || (values[1] >= 0 && values[1] < h)) return false;
		Data::SetInt32(target, "max_w", values[0]);
		Data::SetInt32(target, "max_h", values[1]);
	}
	return true;
}

void InspectorImpl::Changed()
{
	GLX::Emit(*this, kChanged, K32("index"), UInt32(m_selected.value));
}

} }

// Public API

Reflex::WString LayoutExplorer::Name(const Data::PropertySet & node)
{
	if (auto name = Data::GetWString(node, "name")) return WString(name);
	auto id = Data::GetInt32(node, "id");
	if (id >= 26) return ToWString(id + 1);
	return Join(WChar('A' + id));
}

Reflex::GLX::Orientation LayoutExplorer::Alignment(const Data::PropertySet & node, Key32 key, Key32 fallback)
{
	auto value = Data::GetKey32(node, key, fallback);
	for (UInt idx = 0; idx < 4; ++idx) if (value == kAlign[idx]) return GLX::Orientation(idx);
	return GLX::kOrientationNear;
}

Reflex::GLX::Margin LayoutExplorer::Spacing(const Data::PropertySet & node, const Key32 * keys)
{
	auto value = Data::GetInt32(node, keys[0], keys[0] == kMargin[0] ? 4 : 0);
	return GLX::MakeMargin(Float(Data::GetInt32(node, keys[1], value)), Float(Data::GetInt32(node, keys[2], value)),
		Float(Data::GetInt32(node, keys[3], value)), Float(Data::GetInt32(node, keys[4], value)));
}

Reflex::Unretained<LayoutExplorer::Inspector> LayoutExplorer::Inspector::Create()
{
	return New<InspectorImpl>();
}
