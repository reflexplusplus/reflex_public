#pragma once

#include "reflex_ext.h"

namespace Examples
{
	using namespace Reflex;

	class FileDialog : public GLX::Object
	{
	public:
		// Return false to leave the dialog open after a failed read or write.
		using Action = Function<bool(const WString &)>;

		static void Show(GLX::Object & owner, bool save, WString::View extension,
			WString::View suggested, const Action & action);

		FileDialog(bool save, WString::View extension, const Action & action);

	private:
		void Browse(const WString & path, bool forward, WString::View select = {});
		void Arrange();
		void Back();
		void Confirm();
		void Prompt(bool folder, const WString & path);
		void Finish(const WString & path);
		void Close();
		void OnSetStyle(const GLX::Style & style) override;
		bool OnEvent(GLX::Object & source, GLX::Event & event) override;

		const bool m_save;
		const WString m_extension;
		const Action m_action;
		GLX::Core::WeakReference m_previous;
		Array<Pair<WString>> m_places;
		WString m_path;
		Array<WString> m_entries;

		GLX::Scrollable<GLX::Object> m_sidebar;
		GLX::Object m_frame, m_panel, m_navigation, m_body, m_footer;
		GLX::Button m_up, m_home, m_newFolder, m_cancel, m_confirm;
		GLX::Object m_location, m_message;
		GLX::TextArea m_name;
		GLX::List * m_list = nullptr;
		GLX::Object m_prompt, m_promptPanel, m_actions;
		GLX::TextArea m_folderName;
		GLX::Button m_no, m_yes;
		GLX::Object m_question;
		WString m_replace;
	};
}
