#pragma once

#include "file_handle.h"




//
//Secondary API

namespace Reflex::System
{

	UInt32 ShowMessageBox(UInt32 type, const WString & title, const ArrayView <WString> & text, UInt32 button_flags);

	WString GetOpenPath(const WString & title, const ArrayView <WString> & filters, const WString & dir = {}, const WString & filename = {});

	WString GetSavePath(const WString & title, const WString & filter, const WString & dir = {}, const WString & filename = {});

	WString GetFolder(const WString & title, const WString & dir = {}, bool can_create = true);


	Reference <Task> ShowMessageBox(UInt32 type, const WString & title, const ArrayView <WString> & text, UInt32 button_flags, const Function<void(UInt32 clicked_button)> & callback);

	
	Reference <Task> SelectExternalResource(const ArrayView <WString> & mime_types, bool writable, bool allow_multiple, const Function<void(const Array<Array<UInt8>> & tokens)> & callback);

	Reference <Task> CreateExternalResource(const WString::View & mime_type, const WString::View & suggested_name, const Function<void(const Array<UInt8> & token)> & callback);

	[[nodiscard]] Unretained <FileHandle> OpenExternalResource(ArrayView <UInt8> token, FileHandle::Mode mode = FileHandle::kModeRead);

	WString GetExternalResourceName(ArrayView <UInt8> token);


	enum VirtualKeyboardInputType : UInt8
	{
		kVirtualKeyboardInputNormal,
		kVirtualKeyboardInputEmail,
		kVirtualKeyboardInputPassword,
		kVirtualKeyboardInputNumber,
		kVirtualKeyboardInputPhoneNumber,
		kVirtualKeyboardInputURL,
		kVirtualKeyboardInputMultiLine,
	};

	enum VirtualKeyboardStage : UInt8
	{
		kVirtualKeyboardUpdate,
		kVirtualKeyboardComplete,
		kVirtualKeyboardCancel,
	};

	// Update and Complete carry the current text and selection. Cancel discards the draft.
	using VirtualKeyboardCallback = Function<void(VirtualKeyboardStage, const WString &, Pair<UInt>)>;

	bool ShowVirtualKeyboard(VirtualKeyboardInputType type, const WString & textbuffer, Pair <UInt> selection, const VirtualKeyboardCallback & callback, WString::View label = {});

	void DismissVirtualKeyboard();

}
