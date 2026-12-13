#include "../../../../include/reflex_ext/glx/widgets/virtuallist.h"
#include "../../../../include/reflex_ext/glx/functions/focus.h"




//
//implementation

REFLEX_BEGIN_INTERNAL(Reflex::GLX)

struct VirtualListComputedStyle : public Reflex::Object
{
	VirtualListComputedStyle(const Style & style)
		: item(style[K32("item")])
		, item_size(item ? Detail::Compile<Detail::ComputedStyle>(item)->GetMinMax().a : MakeSize(20.0f))
		, grid(Detail::GetBool(style, K32("grid")))
	{
	}

	const ConstAlreadyRetained <Style> item;

	const Size item_size;

	const bool grid;
};

Pair <UInt,UInt> GetRange(const Map <UInt> & selection, UInt start, UInt range)
{
	if (auto idx = selection.SearchGTE(start))
	{
		auto range_start = idx.value;

		if (auto end = selection.SearchLT(start + range))
		{
			return { range_start, (end.value - range_start) + 1 };
		}
	}

	return { 0, 0 };
}

REFLEX_DECLARE_KEY32(Callback);

REFLEX_END_INTERNAL

Reflex::GLX::VirtualList::VirtualList()
	: GLX::AbstractList([](GLX::Object & self) -> Unretained <Detail::LayoutModel>
	{
		struct Layout : public Detail::LayoutModel
		{
			Pair <AccommodateFn,AlignFn> OnRebuild(GLX::Object & object, UInt8 layout_flags) override
			{
				auto & list = *Cast<VirtualList>(object);

				if (list.m_pcallback)
				{
					bool yaxis = BitCheck(layout_flags, Detail::kStandardLayoutY);

					if (list.m_grid)
					{
						if (yaxis)
						{
							return CastLayoutFns<VirtualList>(&OnAccommodate<false, true>, &OnAlign<false, true>);
						}
						else
						{
							return CastLayoutFns<VirtualList>(&OnAccommodate<true, true>, &OnAlign<true, true>);
						}
					}
					else if (yaxis)
					{
						return CastLayoutFns<VirtualList>(&OnAccommodate<true, false>, &OnAlign<true, false>);
					}
					else
					{
						return CastLayoutFns<VirtualList>(&OnAccommodate<false, false>, &OnAlign<false, false>);
					}
				}
				else
				{
					return
					{
						[](GLX::Object & object, bool & isresponsive, Size & contentsize) {},
						[](GLX::Object & object, bool isresponsive, Float & contenth) {}
					};
				}
			}
		};

		return New<Layout>();
	})
	, m_itemsize({ 20.0f, 20.0f })
	, m_grid(false)
	, m_grid_span(1)
	, m_pcallback(nullptr)
	, m_nitem(0)
	, m_visible({ 0,-1 })
{
	SetFlow(*this, kFlowY);
}

void Reflex::GLX::VirtualList::SetPopulateCallback(const PopulateCallback & callback)
{
	m_pcallback = REFLEX_CREATE(PopulateCallbackProperty, callback);

	SetProperty(kCallback, m_pcallback);

	RebuildLayout();

	m_visible = { 0, -1 };
}

void Reflex::GLX::VirtualList::ClearItems()
{
	m_nitem = 0;

	m_selection.Clear();

	m_visible = { 0, -1 };

	Accommodate();
}

void Reflex::GLX::VirtualList::SetNumItem(UInt n, bool forcerebuild)
{
	if (SetFiltered(m_nitem, n) || forcerebuild)
	{
		auto & selection = Reinterpret<Sequence<UInt>>(m_selection);

		if (UInt nsel = selection.GetSize())
		{
			while (selection.GetLast().key >= n)
			{
				selection.Remove(--nsel);

				if (selection.Empty()) break;
			}
		}

		m_visible = { 0, -1 };

		Accommodate();
	}
}

void Reflex::GLX::VirtualList::Rebuild()
{
	auto n = m_nitem;

	m_nitem = 0;

	SetNumItem(n);
}

Reflex::AlreadyRetained <Reflex::GLX::Object> Reflex::GLX::VirtualList::GetItem(UInt idx)
{
	if (Reflex::Inside(Reinterpret<Int>(idx), m_visible.a, m_visible.b)) return m_items[idx - m_visible.a];

	return {};
}

Reflex::UInt Reflex::GLX::VirtualList::OnGetSize() const
{
	return m_nitem;
}

Reflex::Idx Reflex::GLX::VirtualList::OnGetIndex(Object & child)
{
	if (auto idx = LookupIndex(child)) return idx.value + m_visible.a;

	return {};
}

void Reflex::GLX::VirtualList::OnSelect(UInt idx)
{
	auto first = m_visible.a;

	if (Reflex::Inside<Int>(idx, first, m_visible.b))
	{
		auto & item = *m_items[idx - first];

		GLX::Select(item);

		RedirectFocus(*this, item);
	}

	m_selection.Set(idx);
}

void Reflex::GLX::VirtualList::OnDeselect(UInt idx)
{
	auto first = m_visible.a;

	if (Reflex::Inside<Int>(idx, first, m_visible.b))
	{
		auto & item = *m_items[idx - first];

		GLX::Select(item, false);
	}

	m_selection.Unset(idx);
}

void Reflex::GLX::VirtualList::OnEnumerateSelection(UInt start, UInt range, const Function <void(UInt idx, UInt n)> & callback) const
{
	if (m_selection.GetSize() == m_nitem)
	{
		callback(0, m_nitem);
	}
	else
	{
		auto [idx,n] = GetRange(m_selection, start, range);

		auto pselection = m_selection.GetData();

		while (n--)
		{
			callback(pselection[idx++]->key, 1);
		}
	}
}

void Reflex::GLX::VirtualList::OnReveal(UInt idx)
{
	auto viewport = GetContainingViewPort(*this);

	if (viewport->GetContent().Adr() == this)
	{
		bool scroll_y = GetAxis(*this) != m_grid;

		auto itemsize = Detail::GetSize(scroll_y, m_itemsize);

		Float position;

		if (m_grid)
		{
			auto padding = GetComputedStyle()->GetPadding();
			position = Detail::GetSize(scroll_y, padding.near) + (idx / m_grid_span) * itemsize;
		}
		else
		{
			position = idx * itemsize;
		}

		viewport->Reveal(scroll_y, position, itemsize, itemsize);
	}
}

void Reflex::GLX::VirtualList::OnSetStyle(const Style & style)
{
	auto cstyle = Detail::Compile<VirtualListComputedStyle>(style);

	m_item = cstyle->item;

	m_itemsize = Max(cstyle->item_size, GLX::kNormal);

	m_grid = cstyle->grid;

	Rebuild();
}

bool Reflex::GLX::VirtualList::OnEvent(Object & src, Event & e)
{
	if (e.id == kFocus && &src != this)
	{
		Focus();

		return true;
	}

	if (m_grid && e.id == kKeyDown && m_nitem)
	{
		auto key = GetKeyCode(e);
		bool horizontal = key == kKeyCodeLeft || key == kKeyCodeRight;
		bool vertical = key == kKeyCodeUp || key == kKeyCodeDown;

		if (horizontal || vertical)
		{
			auto selection = GetListSelection(*this);
			bool forward = key == kKeyCodeRight || key == kKeyCodeDown;
			UInt target = forward ? 0 : m_nitem - 1;

			if (selection)
			{
				auto idx = forward ? selection.GetLast() : selection.GetFirst();
				bool along_flow = vertical == GetAxis(*this);
				UInt step = along_flow ? 1 : m_grid_span;

				if (along_flow && idx % m_grid_span == (forward ? m_grid_span - 1 : 0)) return true;
				if (forward ? m_nitem - idx <= step : idx < step) return true;

				target = forward ? idx + step : idx - step;
			}

			OnReveal(target);

			if (GetModifierKeys(e) & kModifierKeyShift) ExtendSelection(*this, selection, target);
			else
			{
				SelectNone();
				Select(target);
			}

			return true;
		}
	}

	return AbstractList::OnEvent(src, e);
}

template <bool Y, bool GRID> void Reflex::GLX::VirtualList::OnAccommodate(VirtualList & self, bool & isresponsive, Size & contentsize)
{
	typedef ConditionalType <Y,Detail::YAxis,Detail::XAxis> AXIS;

	auto cstyle = self.GetComputedStyle();

	if constexpr (GRID && Y)
	{
		isresponsive = true;
		contentsize = Sum(cstyle->GetPadding());
	}
	else
	{
		auto count = self.m_nitem;
		if constexpr (GRID) count = count / self.m_grid_span + (count % self.m_grid_span != 0);

		contentsize = AXIS::MakeSize(count * AXIS::GetSize(self.m_itemsize)) + Sum(cstyle->GetPadding());
	}

	contentsize = Max(contentsize, cstyle->GetMinMax().a);

	Detail::AccommodateRenderer(self, isresponsive, contentsize);
}

template <bool Y, bool GRID> void Reflex::GLX::VirtualList::OnAlign(VirtualList & self, bool isresponsive, Float & contenth)
{
	typedef ConditionalType <Y,Detail::YAxis,Detail::XAxis> AXIS;
	using Ortho = typename AXIS::Ortho;

	auto & vr = self.GetParent()->GetRect().size;// self.m_coordinates->GetViewRange();

	auto & rect = self.GetRect();
	auto cstyle = self.GetComputedStyle();
	auto inner = Indent(rect.size, cstyle->GetPadding());
	auto & size = inner.size;
	Float axis_size = AXIS::GetSize(self.m_itemsize);
	Float ortho_size = Ortho::GetSize(self.m_itemsize);
	UInt span = 1;

	if constexpr (GRID)
	{
		span = Max(1, Truncate(Ortho::GetSize(size) / ortho_size));

		self.m_grid_span = span;

		if constexpr (Y)
		{
			auto rows = self.m_nitem / span + (self.m_nitem % span != 0);
			contenth = Max(cstyle->GetMinMax().a.h, rows * axis_size + Sum(cstyle->GetPadding()).h);
		}
	}

	if (AXIS::GetSize(vr))
	{
		auto & items = self.m_items;

		Int range = Max(ToInt32(AXIS::GetSize(vr) / axis_size) + 2, 0);

		Float vo_axis = -AXIS::GetPoint(rect.origin);

		if constexpr (GRID) vo_axis -= AXIS::GetPoint(inner.origin);

		Int first = Truncate(vo_axis / axis_size);

		Rect itemrect;

		if constexpr (GRID)
		{
			first = Max<Int>(0, first);
			itemrect = { AXIS::MakePoint(first * axis_size) + inner.origin, self.m_itemsize };

			Ortho::SetSize(itemrect.size, Min(ortho_size, Max(0.0f, Ortho::GetSize(size))));

			Int last = Min<Int>((first + range) * span, self.m_nitem);
			first = Min<Int>(first * span, last);
			range = last - first;
		}
		else
		{
			Int last = Min<Int>(first + range, self.m_nitem);
			range = Max<Int>(last - first, 0);

			itemrect = { AXIS::MakePoint(first * axis_size) + inner.origin, AXIS::MakeSize(axis_size, Max(Ortho::GetSize(size), 0.0f)) };
		}

		UInt cross_index = 0;

		auto advance = [&]()
		{
			if constexpr (GRID)
			{
				if (++cross_index == span)
				{
					cross_index = 0;
					Ortho::SetPoint(itemrect.origin, Ortho::GetPoint(inner.origin));
					AXIS::IncPoint(itemrect.origin, axis_size);
				}
				else
				{
					Ortho::IncPoint(itemrect.origin, ortho_size);
				}
			}
			else
			{
				AXIS::SetPoint(itemrect.origin, AXIS::GetPoint(itemrect.origin) + axis_size);
			}
		};

		auto visible = MakeTuple(first, range);

		if (SetFiltered(self.m_visible, visible))
		{
			AnimationScope scope(false);

			self.Core::Object::Clear();

			items.SetSize(range);

			self.m_pcallback->value(visible.a, items, self.m_item);

			for (auto & i : items)
			{
				auto item = AddInline(self, i);

				item->SetRect(itemrect);

				advance();
			}

			auto selection_range = GetRange(self.m_selection, first, range);

			auto pselection = self.m_selection.GetData() + selection_range.a;

			auto n = selection_range.b;

			while (n--)
			{
				UInt selectionidx = (*pselection++)->key;

				GLX::Select(*items[selectionidx - first]);
			}
		}
		else
		{
			REFLEX_LOOP(idx, range)
			{
				auto & item = *items[idx];

				item.SetRect(itemrect);

				advance();

				GLX::Select(item, True(self.m_selection.Search(idx + first)));
			}
		}
	}

	Detail::AlignRenderer(self, contenth);
}
