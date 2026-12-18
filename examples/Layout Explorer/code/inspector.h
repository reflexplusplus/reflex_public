#pragma once

#include "reflex_ext.h"

namespace LayoutExplorer
{
	using namespace Reflex;

	constexpr Key32 kPadding[] = { K32("padding"), K32("pad_l"), K32("pad_t"), K32("pad_r"), K32("pad_b") };
	constexpr Key32 kMargin[] = { K32("margin"), K32("margin_l"), K32("margin_t"), K32("margin_r"), K32("margin_b") };

	WString Name(const Data::PropertySet & node);
	GLX::Orientation Alignment(const Data::PropertySet & node, Key32 key, Key32 fallback);
	GLX::Margin Spacing(const Data::PropertySet & node, const Key32 * keys);

	class Inspector : public GLX::Object
	{
	public:
		static constexpr Key32 kChanged = K32("InspectorChanged");

		static Unretained<Inspector> Create();
		virtual void SetTargets(WillRetain<Data::PropertySet> container, Idx selected_child) = 0;
	};
}
