#include "view.h"

namespace PlateResonator { namespace {

constexpr UInt kCells = 48;
constexpr UInt kSide = kCells + 1;
constexpr UInt kGridStep = kCells / kGridSize;
static_assert(kCells % kGridSize == 0);
constexpr Float kGridWidth = 0.7f;

struct ViewImpl : public View
{
	explicit ViewImpl(Instance & instance)
		: View(instance, 0, L":res:PlateResonator/styles.glx", false), m_instance(instance)
	{
		for (UInt idx = 0; idx < kSide; ++idx)
		{
			for (UInt j = 0; j < kOrder; ++j)
			{
				m_basis[idx][j] = Sin(kPif * (j + 1) * idx / kCells);
			}
		}

		GLX::AddInlineFlex(*this, m_display);
		GLX::SetColourCanvas(m_display, "scope", [this](GLX::ColourCanvasContext & ctx) { DrawScope(ctx, m_scope); });

		GLX::AddFloat(*this, m_left, GLX::kOrientationNear, GLX::kOrientationFit);
		GLX::AddFloat(*this, m_right, GLX::kOrientationFar, GLX::kOrientationFit);
		GLX::SetFlow(m_left, GLX::kFlowY);
		GLX::SetFlow(m_right, GLX::kFlowY);
		GLX::AddInlineFlex(m_left, m_charge);
		GLX::SetFlow(m_charge, GLX::kFlowY | GLX::kFlowInvert);
		m_charge.SetProperty(GLX::krange, New<GLX::RangeProperty>(GLX::kNormalRange));
		m_charge.SetProperty(K32("region"), m_region);
		GLX::AddInline(m_left, m_chargeText);

		m_thickness_control = GLX::AddInlineFlex(m_right, Bootstrap::ParameterControl::Create(instance, kThickness));
		m_damping_control = GLX::AddInlineFlex(m_right, Bootstrap::ParameterControl::Create(instance, kDamping));

		GLX::EnableMouse(m_display);
		GLX::SetColourCanvas(m_display, "surface", [this](GLX::ColourCanvasContext & ctx) { Draw(ctx); });
		GLX::SetCanvas(m_display, "pickup", [this](GLX::CanvasContext & ctx)
		{
			auto [x, y] = m_pickup;
			GLX::Point outline[4 * kGridStep];
			for (UInt idx = 0; idx < kGridStep; ++idx)
			{
				auto offset = Float(idx) / kCells - kHalfCell;
				outline[idx] = Surface({ x + offset, y - kHalfCell });
				outline[kGridStep + idx] = Surface({ x + kHalfCell, y + offset });
				outline[2 * kGridStep + idx] = Surface({ x - offset, y + kHalfCell });
				outline[3 * kGridStep + idx] = Surface({ x - kHalfCell, y - offset });
			}
			GLX::AddPath(ctx.output, outline, true, kGridWidth);
			GLX::Translate(ctx.output, { ctx.size.w * 0.5f - m_centre.x, ctx.size.h * 0.5f - m_centre.y });
		});
		GLX::AttachAnimationClock(m_display, "plate", [this](Float delta)
		{
			bool scopeChanged = m_scope.Poll(m_instance.waveform, delta);
			m_instance.plate.Poll(m_amplitude);
			if (m_charging && m_force < 1) SetCharge(Min(1.0f, m_force + delta));
			bool moving = m_charging || m_age < 0.75f;
			m_age += delta;
			for (UInt idx = 0; idx < kModes; ++idx)
			{
				auto amplitude = m_amplitude.values[idx];
				moving |= amplitude > 0.00001f;
				// Keep the measured amplitude, but advance phase at a visible rate.
				auto rate = 0.85f + Frequency(idx) * m_thickness * 0.0011f;
				m_phase[idx] += k2Pif * rate * delta;
				m_weights[idx] = SquareRoot(amplitude) * Sin(m_phase[idx])
					* (0.056f / (SquareRoot(m_thickness) * (1 + Frequency(idx) / 600)));
			}
			if (scopeChanged || moving || m_moving) m_display.Redraw();
			m_moving = moving;
		});
	}

	void OnResetState(Key32) override {}
	void OnRestoreState(Data::Archive::View &, Key32) override {}
	void OnStoreState(Data::Archive &) const override {}

	void OnSetStyle(const GLX::Style & style) override
	{
		m_display.SetStyle(style["Display"]);
		m_left.SetStyle(style["Column"]);
		m_right.SetStyle(style["Column"]);
		m_charge.SetStyle(style["Charge"]);
		m_chargeText.SetStyle(style["ChargeText"]);
		m_thickness_control->SetStyle(style["Thickness"]);
		m_damping_control->SetStyle(style["Damping"]);
		SetCharge(m_force);
		Update();
	}

	void SetCharge(Float value)
	{
		m_force = value;
		GLX::SetText(m_chargeText, Join(ToWString(value * 100, 0), L'%'));
		m_region->value.length = value;
		m_charge.Realign();
	}

	void OnUpdate() override
	{
		auto params = m_instance.GetParameterValues();
		m_thickness = params[kThickness].fvalue;
		m_pickup = { params[kPickupX].fvalue, params[kPickupY].fvalue };
		m_display.Redraw();
	}

	void Strike(GLX::Point uv, Float force)
	{
		m_instance.plate.Poll(m_amplitude);
		if (m_instance.Strike(uv.x, uv.y, force))
		{
			// Add a velocity impulse to the existing motion when strikes overlap.
			for (UInt idx = 0; idx < kModes; ++idx)
			{
				auto amplitude = m_amplitude.values[idx];
				auto impulse = Shape(idx, uv) * Excitation(idx) * force;
				auto velocity = amplitude * Cos(m_phase[idx]) + impulse;
				auto position = amplitude * Sin(m_phase[idx]);
				m_phase[idx] = Atan2(position, velocity);
			}
			m_strike = uv;
			m_age = 0;
		}
	}

	GLX::Point Project(GLX::Point uv, Float height) const
	{
		auto x = uv.x - 0.5f, y = uv.y - 0.5f;
		return { m_centre.x + m_radius * (m_cos * x - m_sin * y),
			m_centre.y + m_radius * (m_tilt * (m_sin * x + m_cos * y) - m_lift * height) };
	}

	GLX::Point Surface(GLX::Point uv) const
	{
		Float x = uv.x * kCells, y = uv.y * kCells;
		UInt a = Min(UInt(x), kCells - 1), b = Min(UInt(y), kCells - 1);
		x -= a;
		y -= b;
		auto h = m_height[b][a] * (1 - x) + m_height[b][a + 1] * x;
		auto next = m_height[b + 1][a] * (1 - x) + m_height[b + 1][a + 1] * x;
		return Project(uv, h + y * (next - h));
	}

	// Intersect both triangles of each projected quad. At low elevations folds
	// can overlap, so retain the intersection closest to the viewer.
	bool Pick(GLX::Point p, GLX::Point & uv) const
	{
		Float nearest = -2;
		auto triangle = [&](UInt x, UInt y, int step)
		{
			auto a = m_mesh[y][x].a;
			auto b = m_mesh[y][x + step].a;
			auto c = m_mesh[y + step][x].a;
			auto cross = [](GLX::Point origin, GLX::Point u, GLX::Point v)
			{
				return (u.x - origin.x) * (v.y - origin.y) - (v.x - origin.x) * (u.y - origin.y);
			};
			auto area = cross(a, b, c);
			if (area == 0) return;
			auto u = cross(a, p, c) / area;
			auto v = cross(a, b, p) / area;
			if (u < 0 || v < 0 || u + v > 1) return;
			GLX::Point hit = { (x + step * u) / kCells, (y + step * v) / kCells };
			auto depth = m_sin * hit.x + m_cos * hit.y;
			if (depth > nearest)
			{
				nearest = depth;
				uv = hit;
			}
		};
		for (UInt y = 0; y < kCells; ++y)
			for (UInt x = 0; x < kCells; ++x)
			{
				triangle(x, y, 1);
				triangle(x + 1, y + 1, -1);
			}
		return nearest > -2;
	}

	bool OnEvent(GLX::Object & src, GLX::Event & e) override
	{
		bool down = e.id == GLX::kMouseDown;
		bool up = e.id == GLX::kMouseUp;
		if (!down && !up && e.id != GLX::kMouseDrag) return Bootstrap::View::OnEvent(src, e);

		if (src != m_display) return Bootstrap::View::OnEvent(src, e);
		if (up)
		{
			if (m_charging)
			{
				Strike(m_contact, 0.25f + 0.75f * m_force);
				m_charging = false;
				SetCharge(0);
			}
			if (m_drag)
			{
				m_instance.EndAutomation(kPickupY);
				m_instance.EndAutomation(kPickupX);
				m_drag = false;
			}
			return true;
		}
		auto p = GLX::GetPointerPosition(m_display, e);
		auto size = m_display.GetRect().size;
		p.x -= size.w * 0.5f - m_centre.x;
		p.y -= size.h * 0.5f - m_centre.y;
		if (down)
		{
			auto marker = Surface(m_pickup);
			m_drag = Square(p.x - marker.x) + Square(p.y - marker.y) < 18 * 18;
			if (m_drag)
			{
				m_instance.BeginAutomation(kPickupX);
				m_instance.BeginAutomation(kPickupY);
			}
			else
			{
				if (!Pick(p, m_contact)) return true;
				m_charging = true;
				SetCharge(0);
			}
			GLX::EnablePointerCapture(e, true);
		}
		else if (m_drag)
		{
			GLX::Point uv;
			if (Pick(p, uv))
			{
				m_instance.Automate(kPickupX, Clip((uv.x - kHalfCell) / (1 - 2 * kHalfCell), 0.0f, 1.0f));
				m_instance.Automate(kPickupY, Clip((uv.y - kHalfCell) / (1 - 2 * kHalfCell), 0.0f, 1.0f));
			}
		}
		return true;
	}

	void Displace()
	{
		// Separate the two spatial axes so each row shares its vertical sum.
		for (UInt y = 0; y < kSide; ++y)
		{
			Float row[kOrder]{};
			for (UInt j = 0; j < kOrder; ++j)
				for (UInt idx = 0; idx < kOrder; ++idx)
					row[idx] += m_weights[j * kOrder + idx] * m_basis[y][j];
			for (UInt x = 0; x < kSide; ++x)
			{
				Float h = 0;
				for (UInt idx = 0; idx < kOrder; ++idx)
					h += row[idx] * m_basis[x][idx];
				m_height[y][x] = h / (1 + 9 * Abs(h));
			}
		}
	}

	void Draw(GLX::ColourCanvasContext & ctx)
	{
		m_centre = { ctx.size.w * 0.5f, ctx.size.h * 0.5f };
		// Rotate a square with side length equal to the display height.
		m_radius = ctx.size.h;
		Displace();

		for (UInt y = 0; y < kSide; ++y)
		{
			for (UInt x = 0; x < kSide; ++x)
			{
				auto h = m_height[y][x];
				auto dx = m_height[y][Min(x + 1, kCells)] - m_height[y][x ? x - 1 : 0];
				auto dy = m_height[Min(y + 1, kCells)][x] - m_height[y ? y - 1 : 0][x];
				Float u = Float(x) / kCells, v = Float(y) / kCells;
				auto light = Clip(0.32f + 0.22f * (u - v) + 6 * h + 13 * (dy - dx), 0.0f, 1.0f);
				auto shine = Square(Square(light));
				auto opacity = 0.02f + light * 0.12f + shine * 0.65f;
				m_mesh[y][x] = { Project({ u, v }, h), { 1, 1, 1, opacity } };
			}
		}

		auto dst = Extend(ctx.output, kCells * kCells * 6).data;
		for (UInt y = 0; y < kCells; ++y)
		{
			for (UInt x = 0; x < kCells; ++x)
			{
				*dst++ = m_mesh[y][x];
				*dst++ = m_mesh[y + 1][x];
				*dst++ = m_mesh[y][x + 1];
				*dst++ = m_mesh[y][x + 1];
				*dst++ = m_mesh[y + 1][x];
				*dst++ = m_mesh[y + 1][x + 1];
			}
		}

		GLX::Points lines;
		GLX::Point path[kSide];
		for (UInt i = kGridStep; i < kCells; i += kGridStep)
		{
			for (UInt j = 0; j < kSide; ++j)
				path[j] = m_mesh[i][j].a;
			GLX::AddPath(lines, path, false, kGridWidth);
			for (UInt j = 0; j < kSide; ++j)
				path[j] = m_mesh[j][i].a;
			GLX::AddPath(lines, path, false, kGridWidth);
		}
		GLX::AddPointsWithColour(ctx.output, lines, { 1, 1, 1, 0.49f });

		GLX::Point rim[] = { m_mesh[0][0].a, m_mesh[0][kCells].a,
			m_mesh[kCells][kCells].a, m_mesh[kCells][0].a };
		lines.Clear();
		auto depth = 7 * m_thickness * m_lift;
		for (UInt idx = 0; idx < 4; ++idx)
		{
			auto a = rim[idx], b = rim[(idx + 1) % 4];
			if (a.x > b.x)
			{
				GLX::Point edge[] = { a, { a.x, a.y + depth }, { b.x, b.y + depth }, b };
				GLX::AddPath(lines, edge, false, 1.0f);
			}
		}
		GLX::AddPointsWithColour(ctx.output, lines, { 1, 1, 1, 0.71f });
		lines.Clear();
		GLX::AddPath(lines, rim, true, 1.5f);
		GLX::AddPointsWithColour(ctx.output, lines, { 1, 1, 1, 0.85f });

		if (m_charging || m_age < 0.7f)
		{
			auto p = Surface(m_charging ? m_contact : m_strike);
			auto radius = m_charging ? 9 + 14 * m_force : 9 + 40 * m_age;
			GLX::Point circle[40];
			for (UInt idx = 0; idx < 40; ++idx)
			{
				auto angle = k2Pif * idx / 40;
				circle[idx] = { p.x + radius * Cos(angle), p.y + m_tilt * radius * Sin(angle) };
			}
			lines.Clear();
			GLX::AddPath(lines, circle, true, 2.0f);
			GLX::AddPointsWithColour(ctx.output, lines, { 1, 1, 1, m_charging ? 1.0f : 1 - m_age / 0.7f });
		}
	}

	Instance & m_instance;
	Scope<Instance::WaveQueue> m_scope;
	Instance::PlateQueue::Buffer<> m_amplitude;

	GLX::Object m_display, m_left, m_right, m_charge, m_chargeText;
	AlreadyRetained<GLX::Object> m_thickness_control, m_damping_control;
	Retained<GLX::RangeProperty> m_region = Make<GLX::RangeProperty>(0.0f, 0.0f);

	Float m_force = 0;
	Float m_thickness = 0.5f;
	const Float m_cos = Cos(kPif / 4), m_sin = Sin(kPif / 4);
	const Float m_tilt = Sin(27 * kPif / 180), m_lift = Cos(27 * kPif / 180);
	GLX::Point m_contact{};
	bool m_charging = false;
	GLX::Point m_centre{}, m_pickup = kPickup, m_strike{ 0.5f, 0.5f };
	Float m_radius = 1, m_age = 1;
	bool m_drag = false;
	bool m_moving = false;
	Float m_phase[kModes]{}, m_weights[kModes]{};
	Float m_basis[kSide][kOrder], m_height[kSide][kSide]{};
	GLX::ColourPoint m_mesh[kSide][kSide];
};

} }

Reflex::Unretained<PlateResonator::View> PlateResonator::View::Create(Instance & instance)
{
	return Reflex::New<ViewImpl>(instance);
}
