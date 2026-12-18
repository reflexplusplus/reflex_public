#include "session.h"
#include "reflex_ext/file/searchpath.h"




//
//entry

using namespace Reflex;

Output _PRODUCT-NAME-SYMBOL_::output("_PRODUCT-NAME_");

_PRODUCT-NAME-SYMBOL_::ConsoleSession::ConsoleSession(ArrayView <CString::View> cmdline)
	: m_standard_in(System::FileHandle::Create(System::FileHandle::kStandardStreamIn))
	, m_standard_out(System::FileHandle::Create(System::FileHandle::kStandardStreamOut))
	, m_lock(Bootstrap::global->filesystem)
	, m_cmdline(MakeArray(cmdline, [](CString::View i) -> CString { return i; }))
{
	m_lock.Attach(File::SearchPath::Create(System::GetCurrentDirectory()));

	::_PRODUCT-NAME-SYMBOL_::Main(*this, m_lock);
}

CString::View _PRODUCT-NAME-SYMBOL_::ConsoleSession::GetInput(CString::View prompt)
{
	Print(prompt);

	auto n = m_standard_in->Read(m_buffer, 128);

	CString::View cbuffer = { m_buffer, n };

	return Data::Detail::ReadLine(cbuffer);
}

UInt8 System::OnStart(const ArrayView <CString::View> & cmdline)
{
	auto global = AutoRelease(Bootstrap::Global::Acquire(
		"_VENDOR-NAME_", "_PRODUCT-NAME_", Bootstrap::Detail::ExtractProjectDir(__FILE__), {}, cmdline));

	_PRODUCT-NAME-SYMBOL_::ConsoleSession session(cmdline);

	return 0;
}
