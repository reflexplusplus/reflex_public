#include "instance.h"

namespace PlateResonator { namespace {

constexpr UInt8 kPlateGroup = MakeBit(0);
constexpr UInt8 kPickupGroup = MakeBit(1);

struct InstanceImpl :
	public Instance,
	private Scope<Instance::WaveQueue>::Writer,
	private Instance::PlateQueue::Writer
{
	InstanceImpl(const Class & cls, System::AudioPlugin & owner)
		: Instance(cls, owner, MakeKey32("ResonantPlate"), 0)
		, Scope<Instance::WaveQueue>::Writer(waveform)
		, Instance::PlateQueue::Writer(plate)
	{
	}

	void OnReset(Key32) override {}
	void OnRestore(Data::Archive::View &, Key32) override {}
	void OnStore(Data::Archive &) const override {}

	bool OnPrepareProcessing(UInt, Float32 rate, UInt, UInt outputs) override
	{
		m_rate = rate;
		m_smoothing = 1 - Exp(-180.0f / rate);
		for (auto & mode : m_modes) mode = {};
		UpdateCoefficients(kPlateGroup | kPickupGroup);
		for (auto & mode : m_modes) mode.pickup = mode.target;
		return outputs > 0;
	}

	void UpdateCoefficients(UInt flags)
	{
		auto params = GetParameterValues();
		if (flags & kPlateGroup)
		{
			auto thickness = params[kThickness].fvalue;
			auto damping = params[kDamping].fvalue;
			auto decay = 7.5f * Pow(0.65f / 7.5f, damping);
			for (UInt idx = 0; idx < kModes; ++idx)
			{
				auto hz = Frequency(idx) * thickness;
				m_modes[idx].excitation = Excitation(idx) * Clip((0.46f - hz / m_rate) * 20, 0.0f, 1.0f);
				if (hz >= m_rate * 0.46f) m_modes[idx].velocity = m_modes[idx].position = 0;
				auto angle = k2Pif * hz / m_rate;
				// Amplitude falls by 60 dB in the chosen time, faster for higher modes.
				auto radius = Exp(-6.90776f * (1 + hz / 1550) / (m_rate * decay));
				m_modes[idx].c = radius * Cos(angle);
				m_modes[idx].s = radius * Sin(angle);
			}
		}

		if (flags & kPickupGroup)
		{
			GLX::Point pickup = { params[kPickupX].fvalue, params[kPickupY].fvalue };
			for (UInt idx = 0; idx < kModes; ++idx)
				m_modes[idx].target = Shape(idx, pickup);
		}
	}

	void OnProcessRt(UInt samples, UInt flags, const EventBuffer &, Array<Event> &, const ArrayView<const Float *> &, const ArrayView<Float *> & outputs) override
	{
		if (flags) UpdateCoefficients(flags);

		Pair<GLX::Point, Float> strike;
		while (strikes.Pop(strike))
		{
			for (UInt idx = 0; idx < kModes; ++idx)
			{
				auto & i = m_modes[idx];
				i.velocity += Shape(idx, strike.a) * i.excitation * strike.b;
			}
		}

		for (UInt sample = 0; sample < samples; ++sample)
		{
			Float sum = 0;
			for (auto & mode : m_modes)
			{
				auto x = mode.position * mode.c + mode.velocity * mode.s;
				mode.velocity = mode.velocity * mode.c - mode.position * mode.s;
				mode.position = x;
				mode.pickup += m_smoothing * (mode.target - mode.pickup);
				sum += x * mode.pickup;
			}
			sum *= 0.12f;
			auto value = sum / SquareRoot(1.0f + sum * sum);
			for (auto channel : outputs) channel[sample] = value;
		}

		Push({ outputs[0], samples });

		PlateQueue::Buffer<> amplitude;
		for (UInt idx = 0; idx < kModes; ++idx)
		{
			auto & mode = m_modes[idx];
			auto energy = Square(mode.position) + Square(mode.velocity);
			if (energy < 1e-16f) mode.position = mode.velocity = 0;
			amplitude.values[idx] = SquareRoot(energy);
		}
		PlateQueue::Writer::Publish(amplitude);
	}

	struct Mode
	{
		Float position, velocity, c, s, excitation, pickup, target;
	};

	Mode m_modes[kModes]{};
	Float m_rate, m_smoothing;
};

} }

void PlateResonator::Instance::PopulateParameters(const Class &, ArrayRegion<Pair<Key32, ConstReference<Bootstrap::ParameterDefinition>>> defs)
{
	defs[kThickness] =
	{
		K32("thickness"),
		Bootstrap::DefineContinuousParameter(L"Thickness", 0.5f, 2, 0, 0.5f, kPlateGroup, [](Bootstrap::Value32 value)
		{
			return Join(ToWString(value.fvalue, 2), L'\u00d7');
		})
	};

	defs[kDamping] =
	{
		K32("damping_amount"),
		Bootstrap::DefineContinuousParameter(L"Damping", 0, 1, 0, 0.05f, kPlateGroup, [](Bootstrap::Value32 value)
		{
			return Join(ToWString(value.fvalue * 100, 0), L'%');
		})
	};

	defs[kPickupX] = { K32("pickup_x"), Bootstrap::DefineContinuousParameter(L"Pickup X", kHalfCell, 1 - kHalfCell, 0, kPickup.x, kPickupGroup) };
	defs[kPickupY] = { K32("pickup_y"), Bootstrap::DefineContinuousParameter(L"Pickup Y", kHalfCell, 1 - kHalfCell, 0, kPickup.y, kPickupGroup) };
}

Reflex::Unretained <PlateResonator::Instance> PlateResonator::Instance::Create(const Class & cls, System::AudioPlugin & instance)
{
	return New<InstanceImpl>(cls, instance);
}

Reflex::Output PlateResonator::output("PlateResonator");
