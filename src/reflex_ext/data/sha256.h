#pragma once

#include "reflex/data/types.h"




REFLEX_NS(Reflex::Data::Detail)

class SHA256State
{
public:

	SHA256State();

	void Update(const Archive::View & bytes);

	// Completes the hash and writes the digest to a 32-byte region. Call once after the last update.
	void Finalize(Archive::Region output);

private:

	void Transform(const UInt8 * block);

	UInt32 m_state[8];
	UInt8 m_tail[64];
	UInt64 m_total_bytes;
};

REFLEX_END
