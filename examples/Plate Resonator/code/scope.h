#pragma once

#include "display_queue.h"

namespace PlateResonator
{
	using namespace Reflex;

	template <class WaveQueue>
	class Scope
	{
	public:

		class Writer;

		static constexpr UInt kHistory = 12;
		static constexpr UInt kTrace = WaveQueue::kFrameSize * kHistory;

		bool Poll(WaveQueue & queue, Float delta)
		{
			bool fresh = queue.Poll(m_samples);
			m_stale = fresh ? 0 : m_stale + delta;
			if (!fresh && m_stale < 0.12f) return false;

			auto previous = m_peak;
			m_peak = 0;
			if (fresh)
			{
				for (auto value : m_samples.values) m_peak = Max(m_peak, Abs(value));
			}

			return m_peak > 0.0001f || previous > 0.0001f;
		}

		ArrayView<Float> GetSamples() const { return m_samples.values; }

		Float GetPeak() const { return m_peak; }


	private:
		typename WaveQueue::template Buffer<kHistory> m_samples;

		Float m_peak = 0, m_stale = 0;
	};

	template <class WaveQueue>
	class Scope<WaveQueue>::Writer : private WaveQueue::Writer
	{
	protected:
		explicit Writer(WaveQueue & queue) : WaveQueue::Writer(queue) {}

		void Push(ArrayView<Float> samples)
		{
			// Carry partial averages and frames across audio callbacks.
			for (auto sample : samples)
			{
				m_sum += sample;
				if (++m_count != 4) continue;
				m_frame.values[m_position++] = m_sum * 0.25f;
				m_sum = 0;
				m_count = 0;
				if (m_position == WaveQueue::kFrameSize)
				{
					this->Publish(m_frame);
					m_position = 0;
				}
			}
		}

	private:
		typename WaveQueue::template Buffer<> m_frame;
		UInt m_position = 0, m_count = 0;
		Float m_sum = 0;
	};

	template <class TYPE> inline void DrawScope(GLX::ColourCanvasContext & ctx, const Scope <TYPE> & scope)
	{
		auto peak = scope.GetPeak();
		if (peak <= 0.0001f) return;
		auto samples = scope.GetSamples();
		GLX::Point wave[Scope<TYPE>::kTrace];
		auto scale = ctx.size.h * 0.43f / Max(0.30f, peak);
		for (UInt idx = 0; idx < samples.size; ++idx)
		{
			wave[idx] = { ctx.size.w * idx / (samples.size - 1), ctx.size.h * 0.5f - scale * samples[idx] };
		}
		GLX::Points line;
		GLX::AddPath(line, wave, false, 1.25f, GLX::kPathJoinRound, GLX::kPathCapButt);
		auto opacity = Min(1.0f, SquareRoot(peak * 12));
		GLX::AddPointsWithColour(ctx.output, line, { 1.0f, 1.0f, 1.0f, opacity });
	}
}
