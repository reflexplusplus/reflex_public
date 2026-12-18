#pragma once

#include "../byte_stream.h"




//
//Experimental API

namespace Reflex::System
{

	class Socket;

}




//
//Socket

class Reflex::System::Socket : public ByteStream
{
public:

	REFLEX_OBJECT(System::Socket, ByteStream);

	static Socket & null;

	struct Options
	{
		bool secure = false;
		CString server_name;
	};

	enum TimeoutType : UInt8
	{
		// On Windows, limits each TCP connection wait and initial TLS I/O wait,
		// rather than the total Connect() duration. DNS resolution is not bounded.
		kConnectTimeout,
		kWriteTimeout,
		kReadTimeout,
		kAcceptTimeout
	};

	enum Error : UInt8
	{
		kErrorNone,
		kErrorEndOfStream,
		kErrorTimeout,
		kErrorNotConnected,
		kErrorSystem,
		kErrorInvalidArgument
	};



	//lifetime

	[[nodiscard]] static Unretained <Socket> Create(const Options & options);

	virtual void Close() = 0;



	//config

	//timeout_seconds must be finitem and is clipped to a min of 1 ms
	virtual void SetTimeout(TimeoutType type, Float timeout_seconds) = 0;


	
	//connection

	virtual bool Connect(CString::View host, UInt16 port) = 0;

	// Plain TCP only. Use "127.0.0.1" for local IPC. Port zero selects a free port
	// A numeric host is required. Failure leaves the socket closed
	virtual bool Listen(CString::View host, UInt16 port, UInt backlog = 16) = 0;

	// Waits up to kAcceptTimeout; returns null on timeout or error. Accepted sockets
	// own their connection and inherit the listener's read/write timeouts
	[[nodiscard]] virtual Unretained <Socket> Accept() = 0;

	// Empty when unavailable (including Apple TLS client connections)
	virtual Optional <UInt16> GetLocalPort() const = 0;


	
	//io

	// Complete the request unless EOF, timeout, or an error stops progress.
	// Return the transferred prefix; inspect GetLastError() after a short result.
	// Read/write timeouts cover the whole call, including partial transfers.
	using ByteStream::Read;
	using ByteStream::Write;

	// Return up to max_size bytes as soon as any data arrives
	// Zero with kErrorNone means no data is ready
	virtual UInt32 ReadAvailable(void * ptr, UInt32 max_size, bool wait = true) = 0;

	// Status of the last Read/ReadAvailable/Write; each call resets it, including empty calls.
	// Returns the socket error and the native error code (zero if unavailable).
	virtual Pair <Error, Int32> GetLastError() const = 0;

};
