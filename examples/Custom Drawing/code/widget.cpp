#include "widget.h"




//
//Custom drawing widget

namespace CustomDrawing { namespace {

GLX::Colour Mul(const GLX::Colour & c, Float x)
{
	return { c.r * x, c.g * x, c.b * x, c.a * x };
}

void MakeHexagon(GLX::Point output[6], GLX::Size size, Float radius)
{
	auto cx = size.w * 0.5f;
	auto cy = size.h * 0.5f;

	auto start = -kPif * 0.5f;

	for (UInt idx = 0; idx < 6; ++idx)
	{
		auto a = start + k2Pif * Float(idx) / 6.0f;

		output[idx] = { cx + Cos(a) * radius, cy + Sin(a) * radius };
	}
}

struct WidgetImpl : public GLX::Object
{
	WidgetImpl();

	bool OnEvent(GLX::Object & source, GLX::Event & e) override;

	void OnSetStyle(const GLX::Style & style) override;

	void OnUpdate() override;


	Float32 m_value = 0.35f;
};

WidgetImpl::WidgetImpl()
{
	Update();
}

bool WidgetImpl::OnEvent(GLX::Object & src, GLX::Event & e)
{
	if (e.id == GLX::kMouseDown)
	{
		Data::SetFloat32(*this, "init", m_value);

		GLX::EnablePointerCapture(e, true, true);

		return true;
	}
	else if (e.id == GLX::kMouseDrag)
	{
		auto delta = GLX::GetDelta(e);

		auto value = Data::GetFloat32(*this, "init");

		m_value = Clip(value - (delta.y / 256.0f), -1.0f, 1.0f);

		Redraw();	//schedule the OnDraw callback

		Update();	//schedule OnUpdate, where we update the text

		return true;
	}
	else if (e.id == GLX::kMouseUp)
	{
		return true;
	}

	return GLX::Object::OnEvent(src, e);
}

void WidgetImpl::OnSetStyle(const GLX::Style & style)
{
	auto width = Data::GetFloat32(style, "width", 2.0f);

	auto rings = Make<ObjectOf<Array<GLX::ColourPoints>>>();
	rings->value.SetSize(21);

	GLX::SetColourCanvas(*this, {}, [this, width, size_z = Make<GLX::SizeProperty>(), rings](GLX::ColourCanvasContext & ctx)
	{
		auto size = ctx.size;
		auto count = rings->value.GetSize();

		// Cache the unrotated paths so dragging only changes their angles.
		if (SetFiltered(size_z->value, size))
		{
			constexpr GLX::Colour kCyan = { 0.08f, 0.94f, 1.0f, 1.0f };
			constexpr GLX::Colour kViolet = { 0.48f, 0.32f, 1.0f, 1.0f };
			constexpr GLX::Colour kMagenta = { 1.0f, 0.24f, 0.78f, 1.0f };

			GLX::Points path;
			for (UInt idx = 0; idx < count; ++idx)
			{
				auto t = Float(idx) / Float(count - 1);
				auto radius = Min(size.w, size.h) * (0.46f - 0.30f * t);
				GLX::Point hexagon[6];
				MakeHexagon(hexagon, size, radius);

				path.Clear();
				GLX::AddPath(path, hexagon, true, width, GLX::kPathJoinRound, GLX::kPathCapButt);

				auto colour = t < 0.5f
					? kCyan + Mul(kViolet - kCyan, t * 2.0f)
					: kViolet + Mul(kMagenta - kViolet, t * 2.0f - 1.0f);

				auto & ring = rings->value[idx];
				ring.Clear();
				auto vertex = Extend(ring, path.GetSize()).data;
				for (const auto & point : path)
					*vertex++ = { point, colour };
			}
		}

		// Keep the outside fixed and increase the twist towards the centre.
		for (UInt idx = 0; idx < count; ++idx)
		{
			const auto & ring = rings->value[idx];
			auto start = ctx.output.GetSize();
			ctx.output.Append(ring);

			ArrayRegion<GLX::ColourPoint> region = { ctx.output.GetData() + start, ring.GetSize() };
			auto angle = m_value * k2Pif * Float(idx) / Float(count - 1);
			GLX::Rotate(region, { size.w * 0.5f, size.h * 0.5f }, angle);
		}
	});
}

void WidgetImpl::OnUpdate()
{
	GLX::SetText(*this, Join(ToWString(m_value * 100.0f, 1), L'%'));
}

} }

Reflex::Unretained <Reflex::GLX::Object> CustomDrawing::CreateWidget()
{
	return New<WidgetImpl>();
}
