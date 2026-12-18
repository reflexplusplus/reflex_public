#pragma once

#include "../types.h"




//
//Secondary API

namespace Reflex::Data
{

	class History;		//edit history (undo/redo) helper

}




//
//History

class Reflex::Data::History
{
public:

	//lifetime

	~History();



	//info

	bool CanUndo() const;

	bool CanRedo() const;

	UInt GetEditCount() const;

	UInt GetUndoOffset() const;	//0 is top, 1 first undo etc

	UInt GetByteSize() const;

	UInt GetCapacity() const;

	void Enumerate(UInt start, UInt range, const Function <void(Archive::View item)> & callback);



protected:

	class Lock;	// Suppresses undo, redo and commit while held.



	//lifetime
	
	History(UInt capacity);



	//callbacks

	virtual void OnRestoreHistory(Archive::View stream, bool redo) = 0;



	//setup

	void SetCapacity(UInt bytes);



	//write

	void Commit(Archive::View archive);	// An edit larger than capacity clears undo and redo history.


	
	//traverse

	void Undo();

	void Redo();



	//persistence

	void Reset();

	void Deserialize(Archive::View & stream);

	void Serialize(Archive & stream) const;



private:

	struct ItemImpl : public Reflex::Item <ItemImpl>
	{
		[[nodiscard]] static Unretained <ItemImpl> Create(UInt size);

		using Item::Attach;
		using Item::Detach;
		using Item::InsertBefore;
		using Item::InsertAfter;

		UInt32 size;
		UInt8 data[4];
	};


	UInt32 m_capacity, m_bytesize, m_lockcount, m_offset;

	ItemImpl::List m_list;

	ItemImpl m_oldest, m_newest;

	ItemImpl * m_position;

};




//
//History::Lock

class Reflex::Data::History::Lock
{
public:
	
	REFLEX_NONCOPYABLE(Lock);
	
	Lock(History & history);
	
	~Lock();
	
	History & history;
};




//
//impl

inline Reflex::Data::History::Lock::Lock(History & history)
	: history(history)
{
	++history.m_lockcount;
}

inline Reflex::Data::History::Lock::~Lock()
{
	--history.m_lockcount;
}

inline void Reflex::Data::History::SetCapacity(UInt bytes)
{
	m_capacity = bytes;
}

inline Reflex::UInt Reflex::Data::History::GetCapacity() const
{
	return m_capacity;
}

inline bool Reflex::Data::History::CanUndo() const
{
	return !m_lockcount && m_position->GetPrev() != &m_oldest;
}

inline bool Reflex::Data::History::CanRedo() const
{
	return !m_lockcount && m_position != &m_newest;
}

inline Reflex::UInt Reflex::Data::History::GetEditCount() const
{
	return m_list.GetNumItem() - 2;
}

inline Reflex::UInt Reflex::Data::History::GetUndoOffset() const
{
	return m_offset;
}

inline Reflex::UInt Reflex::Data::History::GetByteSize() const
{
	return m_bytesize;
}
