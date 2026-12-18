#include "file_dialog.h"

namespace Examples
{
namespace
{
	constexpr Key32 kFileDialogOverlay = K32("FileDialogOverlay");

	bool ValidName(WString::View name)
	{
		if (!name || name.GetLast() == L'.' || name.GetLast() == L' ') return false;
		for (auto c : name)
		{
			if (c < 32 || Search(ToView(L"\\/:*?\"<>|"), c)) return false;
		}
		return true;
	}
}

void FileDialog::Show(GLX::Object & owner, bool save, WString::View extension,
	WString::View suggested, const Action & action)
{
	auto overlay = GLX::AcquireOverlay(owner, kFileDialogOverlay, true, true, "Overlay", [](GLX::Object & layer)
	{
		GLX::Detail::EnableEnterExitRenderToTexture(layer);
	});
	auto dialog = GLX::AddStretch(overlay, New<FileDialog>(save, extension, action));
	Bootstrap::SetStyleSheet(dialog, L":res:Common/file_dialog.glx");
	GLX::BeginEventForwarding(owner.GetWindow()->GetContent(), GLX::WindowClient::kWindowResize, dialog);
	dialog->Arrange();

	auto [folder, name] = File::SplitFilename(suggested);
	WString initial = System::GetPath(System::kPathUserDocuments);
	if (folder && File::IsDirectory(folder)) initial = folder;
	if (save) dialog->m_name.SetText(name ? WString(name) : WString(L"Untitled"));
	dialog->Browse(File::IsDirectory(initial) ? initial : WString(), true, suggested);
}

FileDialog::FileDialog(bool save, WString::View extension, const Action & action)
	: m_save(save), m_extension(extension), m_action(action), m_previous(*GLX::GetFocus()),
	  m_cancel(L"Cancel"), m_confirm(save ? L"Save" : L"Open"), m_no(L"Cancel")
{
	auto add = [this](System::Path id, WString::View label)
	{
		auto path = System::GetPath(id);
		if (!path) return;
#ifdef REFLEX_ARCH_WEBASM
		File::MakePath(path);
#endif
		if (File::IsDirectory(path)) m_places.Push({File::CorrectTrailingStroke(path), WString(label)});
	};
	add(System::kPathUserDocuments, L"Documents");
	add(System::kPathDesktop, L"Desktop");
#ifndef REFLEX_ARCH_WEBASM
	add(System::kPathUserHome, L"Home");
#endif
	for (auto & volume : File::GetVolumes())
	{
		m_places.Push({File::CorrectTrailingStroke(volume.a), volume.b ? volume.b : volume.a});
	}

	GLX::AddStretch(*this, m_frame);
	GLX::SetBounds(m_frame, "dialog", {}, { 780, 560 });
	GLX::SetFlow(m_frame, GLX::kFlowX);
	GLX::AddInlineFlex(m_frame, m_panel);
	GLX::EnableAutoFit(m_panel, false, false);
	auto shortcuts = m_sidebar.GetContent();
	GLX::SetFlow(shortcuts, GLX::kFlowY);
	for (auto & place : m_places)
	{
		auto item = GLX::AddInline(shortcuts, New<GLX::Button>(place.b));
		GLX::BindClick(item, [this, path = place.a]() { Browse(path, true); });
	}
	GLX::SetFlow(m_panel, GLX::kFlowY);
	GLX::AddInline(m_panel, m_navigation);
	GLX::AddInline(m_navigation, m_home);
	GLX::AddInline(m_navigation, m_up);
	GLX::AddInlineFlex(m_navigation, m_location);
	GLX::EnableAutoFit(m_location, false, true);
	GLX::AddInline(m_navigation, m_newFolder);
	GLX::AddInlineFlex(m_panel, m_body);
	GLX::EnableAutoFit(m_body, false, false);
	GLX::SetClip(m_body);
	if (save) GLX::AddInline(m_panel, m_name);
	GLX::AddInline(m_panel, m_footer);
	GLX::AddInline(m_footer, m_cancel);
	GLX::AddInlineFlex(m_footer, m_message);
	GLX::EnableAutoFit(m_message, false, true);
	GLX::AddInline(m_footer, m_confirm);
	GLX::EnableTabNavigation(m_panel);

	GLX::AddStretch(m_prompt, m_promptPanel);
	GLX::SetBounds(m_promptPanel, "prompt", {}, { 382, 164 });
	GLX::SetFlow(m_promptPanel, GLX::kFlowY);
	GLX::AddInlineFlex(m_promptPanel, m_question);
	GLX::EnableAutoFit(m_question, false, false);
	GLX::EnableInline<false>(m_folderName);
	GLX::AddInline(m_promptPanel, m_actions);
	GLX::AddInlineFlex(m_actions, New<GLX::Object>());
	GLX::AddInline(m_actions, m_no);
	GLX::AddInline(m_actions, m_yes);
}

void FileDialog::OnSetStyle(const GLX::Style & style)
{
	m_frame.SetStyle(style["Panel"]);
	m_sidebar.SetStyle(style["Sidebar"]);
	for (auto & item : *m_sidebar.GetContent())
		item.SetStyle(style["Shortcut"]);
	m_navigation.SetStyle(style["Navigation"]);
	m_up.SetStyle(style["Up"]);
	m_home.SetStyle(style["Locations"]);
	m_location.SetStyle(style["Location"]);
	m_newFolder.SetStyle(style["NewFolder"]);
	m_body.SetStyle(style["FileFrame"]);
	m_name.SetStyle(style["Name"]);
	m_footer.SetStyle(style["Footer"]);
	m_message.SetStyle(style["Message"]);
	m_cancel.SetStyle(style["Cancel"]);
	m_confirm.SetStyle(style["Primary"]);
	m_prompt.SetStyle(style["Shade"]);
	m_promptPanel.SetStyle(style["Prompt"]);
	m_actions.SetStyle(style["Footer"]);
	m_question.SetStyle(style["Question"]);
	m_folderName.SetStyle(style["Name"]);
	m_no.SetStyle(style["Button"]);
	m_yes.SetStyle(style["Primary"]);

	// The first style assignment precedes Browse(). Restyle the live page on reload.
	if (m_list)
	{
		auto page = GLX::GetContainingViewPort(*m_list);
		page->SetStyle(style["Files"]);
		if (!m_entries) page->GetLast()->SetStyle(style["Empty"]);
		auto folder = style["Folder"];
		auto document = style["Document"];
		auto place = style["Place"];
		UInt idx = 0;
		for (auto & item : *m_list)
		{
			auto & path = m_entries[idx++];
			if (!m_path) item.SetStyle(place);
			else item.SetStyle(path.GetLast() == File::kStroke ? folder : document);
		}
	}
}

void FileDialog::Arrange()
{
	bool wide = GetWindow()->GetRect().size.w >= 600;
	if (wide && !m_sidebar.GetParent())
	{
		m_sidebar.InsertBefore(m_panel);
		m_home.Detach();
	}
	else if (!wide && m_sidebar.GetParent())
	{
		m_sidebar.Detach();
		m_home.InsertBefore(m_up);
	}
}

void FileDialog::Browse(const WString & path, bool forward, WString::View select)
{
	if (path && !File::IsDirectory(path))
	{
		GLX::SetText(m_message, L"Folder unavailable");
		return;
	}

	// Each level owns a fresh list. FlowDialog uses the same horizontal exchange.
	auto page = New<GLX::ListScroller>();
	auto style = GetStyle();
	page->SetStyle(style["Files"]);
	auto list = page->GetContent();
	Data::SetBool(list, GLX::kfocusable, true);
	m_entries.Clear();
	Idx restore;
	auto row = [&](const WString & target, WString::View label, Key32 type)
	{
		UInt idx = m_entries.GetSize();
		if (select == target) restore = idx;
		m_entries.Push(target);
		auto item = GLX::AddInline(list, GLX::Init(New<GLX::Button>(label), style[type]));
		if (type == K32("Folder"))
		{
			GLX::BindEvent(item, GLX::kPointerDown, [this, idx](GLX::Object &, GLX::Event & e)
			{
				if (!GLX::IsLeftClick(e)) return false;
				// Web can receive both mouse (slot zero) and touch input.
				if (GLX::IsMobile() || GLX::GetPointerSlot(e) != 0 || GLX::IsDoubleClick(e))
				{
					auto folder = m_entries[idx];
					Browse(folder, true);
				}
				else
				{
					m_list->Focus();
					m_list->Select(idx);
				}
				return true;
			});
		}
		else if (type == K32("Place"))
		{
			GLX::BindClick(item, [this, target]() { Browse(target, true); });
		}
	};

	if (path)
	{
		auto [folders, files] = File::List(path);
		for (auto & folder : folders)
			row(Join(path, folder.key), File::RemoveTrailingStroke(folder.key), "Folder");
		for (auto & file : files)
			if (File::CheckExtension(file.key, m_extension)) row(Join(path, file.key), file.key, "Document");
	}
	else
	{
		for (auto & place : m_places) row(place.a, place.b, "Place");
	}

	m_path = path;
	m_list = list.Adr();
	GLX::SetText(m_location, path ? File::SplitFilename(File::RemoveTrailingStroke(path)).b : ToView(L"Locations"));
	UInt selected = kMaxUInt32, length = 0;
	for (UInt idx = 0; idx < m_places.GetSize(); ++idx)
	{
		auto & place = m_places[idx];
		if (place.a == path) GLX::SetText(m_location, place.b);
		if (place.a.GetSize() > length && path.GetSize() >= place.a.GetSize() && Left(path, place.a.GetSize()) == place.a)
		{
			selected = idx;
			length = place.a.GetSize();
		}
	}
	for (UInt idx = 0; idx < m_places.GetSize(); ++idx)
		GLX::Select(GLX::LookupChildAtIndex(m_sidebar.GetContent(), idx), idx == selected);
	GLX::Activate(m_up, True(path));
	GLX::Activate(m_newFolder, True(path));
	GLX::Activate(m_confirm, m_save && path);
	GLX::ClearText(m_message);
	if (!m_entries)
	{
		auto empty = GLX::AddStretch(page, New<GLX::Object>());
		empty->SetStyle(style["Empty"]);
		GLX::SetText(empty, Join(L"No .", m_extension, L" files here"));
	}
	GLX::Detail::SetContent(m_body, page, false, forward);
	list->Focus();
	if (restore)
	{
		list->Select(restore.value);
		list->Reveal(restore.value);
	}
}

void FileDialog::Back()
{
	if (!m_path) return;
	WString previous = m_path;
	for (auto & place : m_places)
	{
		if (place.a == previous)
		{
			Browse({}, false, previous);
			return;
		}
	}
	Browse(WString(File::SplitFilename(File::RemoveTrailingStroke(previous)).a), false, previous);
}

void FileDialog::Finish(const WString & path)
{
	if (m_action(path)) Close();
	else GLX::SetText(m_message, m_save ? L"Save failed" : L"Open failed");
}

void FileDialog::Confirm()
{
	if (!m_save)
	{
		if (auto idx = GLX::GetListFocus(*m_list))
		{
			auto path = m_entries[idx.value];
			if (path.GetLast() == File::kStroke) Browse(path, true);
			else Finish(path);
		}
		return;
	}

	auto name = m_name.GetText();
	if (!ValidName(name))
	{
		GLX::SetText(m_message, L"Invalid file name");
		return;
	}
	auto path = Join(m_path, name);
	if (!File::CheckExtension(name, m_extension)) path = Join(path, L".", m_extension);
	if (File::IsDirectory(path)) GLX::SetText(m_message, L"Name is a folder");
	else if (File::Exists(path)) Prompt(false, path);
	else Finish(path);
}

void FileDialog::Close()
{
	if (m_previous) m_previous->Focus();
	GLX::Discard(*GetParent()->GetParent(), kFileDialogOverlay);
}

void FileDialog::Prompt(bool folder, const WString & path)
{
	m_replace = path;
	GLX::SetText(m_yes, folder ? L"Create" : L"Replace");
	GLX::SetText(m_question, folder ? WString(L"New folder") : Join(L"Replace ", File::SplitFilename(path).b, L"?"));
	if (folder)
	{
		m_folderName.ClearText();
		if (!m_folderName.GetParent()) m_folderName.InsertBefore(m_actions);
	}
	else if (m_folderName.GetParent()) m_folderName.Detach();
	GLX::AddStretch(*this, m_prompt);
	if (folder) m_folderName.GetContent()->Focus();
	else m_no.Focus();
}

bool FileDialog::OnEvent(GLX::Object & source, GLX::Event & e)
{
	// Keep file list and filename edits local to the dialog.
	if (e.id == GLX::List::kListRequestRemove || e.id == GLX::kTransaction) return true;

	if (e.id == GLX::WindowClient::kWindowResize)
	{
		Arrange();
		return false;
	}
	bool click = e.id == GLX::kMouseDown;
	bool key = e.id == GLX::kKeyDown;
	bool escape = key && GLX::GetKeyCode(e) == GLX::kKeyCodeEscape;
	bool enter = e.id == GLX::kComplete || (key && GLX::GetKeyCode(e) == GLX::kKeyCodeEnter);

	if (m_prompt.GetParent())
	{
		if (escape || (click && source == m_no))
		{
			m_prompt.Detach();
			m_list->Focus();
		}
		else if (enter || (click && source == m_yes))
		{
			if (m_replace)
			{
				m_prompt.Detach();
				m_list->Focus();
				Finish(m_replace);
			}
			else
			{
				auto name = m_folderName.GetText();
				auto path = Join(m_path, name, File::kStroke);
				if (!ValidName(name)) GLX::SetText(m_question, L"Invalid folder name");
				else if (File::Exists(path)) GLX::SetText(m_question, L"Folder already exists");
				else if (!File::MakeDirectory(path)) GLX::SetText(m_question, L"Could not create folder");
				else
				{
					m_prompt.Detach();
					Browse(path, true);
				}
			}
		}
		return click || key || enter;
	}

	if (e.id == GLX::List::kListSelect)
	{
		auto & path = m_entries[GLX::GetIndex(e)];
		bool file = Data::GetBool(e, GLX::kstate) && path.GetLast() != File::kStroke;
		if (!m_save) GLX::Activate(m_confirm, file);
		else if (file) m_name.SetText(WString(File::SplitFilename(path).b));
		return true;
	}
	if (e.id == GLX::List::kListLoad || (key && GLX::GetKeyCode(e) == GLX::kKeyCodeRight))
	{
		if (auto idx = GLX::GetListFocus(*m_list))
		{
			auto path = m_entries[idx.value];
			if (path.GetLast() == File::kStroke) Browse(path, true);
			else if (e.id == GLX::List::kListLoad) Confirm();
		}
		return true;
	}
	if (escape || (click && source == m_cancel)) Close();
	else if (click && source == m_home) Browse({}, false, m_path);
	else if (click && source == m_newFolder) Prompt(true, {});
	else if ((click && source == m_up) || (key && (GLX::GetKeyCode(e) == GLX::kKeyCodeLeft || GLX::GetKeyCode(e) == GLX::kKeyCodeBackspace)))
	{
		if (key && (GLX::GetModifierKeys(e) & GLX::kModifierKeyPrimary)) Browse({}, false, m_path);
		else Back();
	}
	else if ((enter || (click && source == m_confirm)) && GLX::IsActive(m_confirm)) Confirm();
	else if (!click && !key) return GLX::Object::OnEvent(source, e);
	return true;
}
}
