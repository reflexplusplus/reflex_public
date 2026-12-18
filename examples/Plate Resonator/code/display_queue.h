#pragma once

#include "reflex_ext.h"

namespace PlateResonator
{
	using namespace Reflex;

	template <UInt FrameSize, UInt Capacity>
	class DisplayQueue
	{
	public:
		static constexpr UInt kFrameSize = FrameSize;

		template <UInt History = 1>
		struct Buffer
		{
			static_assert(History > 0);
			Float values[FrameSize * History]{};
		};

		class Writer
		{
		protected:
			explicit Writer(DisplayQueue & queue) : m_queue(queue) {}

			void Publish(const Buffer<> & frame) { m_queue.m_frames.Push(frame); }

		private:
			DisplayQueue & m_queue;
		};

		template <UInt History>
		bool Poll(Buffer<History> & buffer)
		{
			if constexpr (History == 1)
			{
				return m_frames.Flush(buffer);
			}
			else
			{
				Buffer<> frame;
				bool fresh = false;
				while (m_frames.Pop(frame))
				{
					MemMove(buffer.values + FrameSize, buffer.values, sizeof(buffer.values) - sizeof(frame.values));
					MemCopy(frame.values, buffer.values + FrameSize * (History - 1), sizeof(frame.values));
					fresh = true;
				}
				return fresh;
			}
		}

	private:
		Queue<Buffer<>, Capacity> m_frames;
	};
}
