#pragma once

#include "reflex/data/types.h"




REFLEX_NS(Reflex::Data::Detail)

class SHA256State
{
public:

	SHA256State();

	void Update(const Archive::View & bytes);

	void Finalize(Archive::Region output);	//Call once after the last update.



private:

	void Transform(const UInt8 * block);

	UInt32 m_state[8];
	UInt8 m_tail[64];
	UInt64 m_total_bytes;
};

REFLEX_END
