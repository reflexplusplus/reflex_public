#pragma once

#include "byte_stream.h"




//
//Secondary API

namespace Reflex::System
{

	class FileHandle;

}




//
//FileHandle

class Reflex::System::FileHandle : public ByteStream
{
public:

	REFLEX_OBJECT(System::FileHandle, ByteStream);

	static FileHandle & null;



	//mode

	enum Mode : UInt8
	{
		kModeRead,
		kModeOverwrite,
		kModeAppend,
	};

	enum Lock : UInt8
	{
		kLockNone,
		kLockTry,
		kLockWait,
	};

	enum StandardStream : UInt8
	{
		kStandardIn,
		kStandardOut,
		kStandardError,

		kStandardStreamIn = kStandardIn,
		kStandardStreamOut = kStandardOut,
		kStandardStreamError = kStandardError,
	};



	//lifetime

	[[nodiscard]] static Unretained <FileHandle> Create(const WString & path, Mode mode = kModeRead, Lock lock = kLockTry, Allocator & allocator = g_default_allocator);

	// Borrows the process stream without closing it on destruction; returns null when unavailable.
	[[nodiscard]] static Unretained <FileHandle> Create(StandardStream stream, Allocator & allocator = g_default_allocator);



	//interface

	virtual bool IsWriteable() const = 0;


	virtual UInt64 GetSize() const = 0;


	virtual bool SetPosition(UInt64 position) = 0;

	virtual UInt64 GetPosition() const = 0;


	using ByteStream::Read;

	using ByteStream::Write;


	virtual bool Truncate() = 0;

	virtual bool Flush(bool commit) = 0;

};
