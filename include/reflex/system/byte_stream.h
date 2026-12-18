#pragma once

#include "types.h"




//
//Secondary API

namespace Reflex::System
{
	
	class ByteStream;	// Sequential byte I/O, common interface for FileHandle and Socket.
	
}




//
//ByteStream

class Reflex::System::ByteStream : public Object
{
public:

	REFLEX_OBJECT(System::ByteStream, Object);

	static ByteStream & null;


	virtual UInt32 Read(void * ptr, UInt32 max_size) = 0;

	virtual UInt32 Write(const void * ptr, UInt size) = 0;
};
