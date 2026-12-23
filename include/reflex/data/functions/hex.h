#pragma once

#include "../[require].h"




//
//Primary API

namespace Reflex::Data
{

	CString BytesToHex(const Archive::View & bytes);

	Archive HexToBytes(const CString::View & hex);

}





//
//impl

REFLEX_NS(Reflex::Data::Detail)

void BytesToHex(const Archive::View & bytes, const CString::Region & output);	//client responsibility to ensure output size is correct

void HexToBytes(const CString::View & hex, const Archive::Region & output);

REFLEX_END

REFLEX_NS(Reflex::Data)

inline CString BytesToHex(const Archive::View & bytes)
{
	CString rtn;

	rtn.SetSize(bytes.size * 2);

	Detail::BytesToHex(bytes, rtn);

	return rtn;
}

inline Archive HexToBytes(const CString::View & hex)
{
	REFLEX_ASSERT((hex.size & 1) == 0);

	Archive rtn;

	rtn.SetSize(hex.size / 2);

	Detail::HexToBytes(hex, rtn);

	return rtn;
}

REFLEX_END
