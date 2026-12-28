#pragma once

#include "types.h"




//
//Primary API

namespace Reflex
{

	template <bool MT> class ChangeCount;

	
	using State = ChangeCount <false>;

	using StateMt = ChangeCount <true>;

}




//
//ChangeCount

template <bool MT>
class Reflex::ChangeCount
{
public:

	//types

	using Storage = ConditionalType<MT, AtomicUInt32, UInt32>;

	class Monitor;



	//lifetime

	ChangeCount();



	//info

	UInt32 GetCurrentCount() const;

	const Storage * GetAdr() const { return &m_count; }



protected:

	ChangeCount(const ChangeCount &) {}


	//notify

	void Notify();



private:

	friend class Monitor;


	Storage m_count;

};




//
//ChangeCount::Monitor

template <bool MT>
class Reflex::ChangeCount<MT>::Monitor
{
public:

	//lifetime

	Monitor();

	Monitor(const ChangeCount & state);

	Monitor(const Monitor & monitor);



	//setup

	void Connect(const ChangeCount & state);	//first Poll returns true

	void Disconnect();

	bool Connected() const;


	void Invalidate();	//force next Poll to true



	//read

	bool Poll() const;



private:

	mutable UInt32 m_count;

	mutable Storage m_count_disconnected;

	const Storage * m_state_counter;

};




//
//impl

template <bool MT> REFLEX_INLINE Reflex::ChangeCount<MT>::ChangeCount()
	: m_count(0)
{
}

template <bool MT> REFLEX_INLINE Reflex::UInt32 Reflex::ChangeCount<MT>::GetCurrentCount() const
{
	if constexpr (MT)
	{
		return m_count.load(std::memory_order_acquire);
	}
	else
	{
		return m_count;
	}
}

template <bool MT> REFLEX_INLINE void Reflex::ChangeCount<MT>::Notify()
{
	if constexpr (MT)
	{
		m_count.fetch_add(1, std::memory_order_release);
	}
	else
	{
		++m_count;
	}
}

template <bool MT> REFLEX_INLINE Reflex::ChangeCount<MT>::Monitor::Monitor()
	: m_count(0)
	, m_count_disconnected(0)
	, m_state_counter(&m_count_disconnected)
{
}

template <bool MT> REFLEX_INLINE Reflex::ChangeCount<MT>::Monitor::Monitor(const ChangeCount & state)
	: m_count(0)
	, m_count_disconnected(0)
	, m_state_counter(&m_count_disconnected)
{
	Connect(state);
}

template <bool MT> REFLEX_INLINE Reflex::ChangeCount<MT>::Monitor::Monitor(const Monitor & monitor)
	: m_count(0)
	, m_count_disconnected(0)
	, m_state_counter(&m_count_disconnected)
{
	if (monitor.Connected()) m_state_counter = monitor.m_state_counter;

	Invalidate();
}

template <bool MT> REFLEX_INLINE void Reflex::ChangeCount<MT>::Monitor::Connect(const ChangeCount & state)
{
	m_state_counter = &state.m_count;

	Invalidate();
}

template <bool MT> REFLEX_INLINE void Reflex::ChangeCount<MT>::Monitor::Invalidate()
{
	if constexpr (MT)
	{
		m_count = m_state_counter->load(std::memory_order_acquire) - 1;
	}
	else
	{
		m_count = (*m_state_counter) - 1;
	}
}

template <bool MT> REFLEX_INLINE void Reflex::ChangeCount<MT>::Monitor::Disconnect()
{
	if constexpr (MT)
	{
		m_count_disconnected.store(m_count, std::memory_order_relaxed);
	}
	else
	{
		m_count_disconnected = m_count;
	}

	m_state_counter = &m_count_disconnected;
}

template <bool MT> REFLEX_INLINE bool Reflex::ChangeCount<MT>::Monitor::Connected() const
{
	return m_state_counter != &m_count_disconnected;
}

template <bool MT> REFLEX_INLINE bool Reflex::ChangeCount<MT>::Monitor::Poll() const
{
	if constexpr (MT)
	{
		return SetFiltered(m_count, m_state_counter->load(std::memory_order_acquire));
	}
	else
	{
		return SetFiltered(m_count, *m_state_counter);
	}
}
