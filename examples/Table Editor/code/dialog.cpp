#include "dialog.h"

namespace TableEditor { namespace {

using Table = Data::Table;

struct Dialog : public GLX::Object
{
	Dialog(App & app, WString::View title, WString::View action)
		: m_app(app)
		, m_cancel(L"Cancel")
		, m_ok(action)
	{
		GLX::SetFlow(*this, GLX::kFlowY);
		EnableOnAttachDetachWindow();
		GLX::EnableTabNavigation(*this);

		GLX::SetText(m_title, WString(title));
		GLX::AddInline(*this, m_title);
		GLX::AddInlineFlex(*this, m_body);
		GLX::SetFlow(m_body, GLX::kFlowY);
		GLX::AddInline(*this, m_message);
		GLX::AddInline(*this, m_footer);
		GLX::AddFloat(m_footer, m_cancel, GLX::kAlignmentLeft);
		GLX::AddFloat(m_footer, m_ok, GLX::kAlignmentRight);
		GLX::BindClick(m_cancel, [this]() { GLX::EmitCloseRequest(*this); });
		GLX::BindClick(m_ok, [this]() { Submit(); });
	}

	void OnSetStyle(const GLX::Style & style) override
	{
		GLX::Object::OnSetStyle(style);
		m_title.SetStyle(style["Title"]);
		m_message.SetStyle(style["Message"]);
		m_footer.SetStyle(style["Footer"]);
		m_cancel.SetStyle(style["Cancel"]);
		m_ok.SetStyle(style["OK"]);
	}

	void OnAttachWindow() override
	{
		GLX::Object::OnAttachWindow();
		if (m_focus) m_focus->Focus();
		else Focus();
	}

	bool OnEvent(GLX::Object & source, GLX::Event & event) override
	{
		// A focused single-line TextArea consumes Escape and cancels its edit.
		if (event.id == GLX::kTransaction && GLX::GetIndex(event) == GLX::TextEditBehaviour::kTextEdit
			&& GLX::GetTransactionStage(event) == GLX::kTransactionStageCancel)
		{
			GLX::EmitCloseRequest(*this);
			return true;
		}
		if (event.id == GLX::kKeyDown)
		{
			switch (GLX::GetKeyCode(event))
			{
			case System::kKeyCodeEscape: GLX::EmitCloseRequest(*this); return true;
			case System::kKeyCodeEnter: Submit(); return true;
			}
		}
		return GLX::Object::OnEvent(source, event);
	}

	virtual void Submit() = 0;

	AlreadyRetained<GLX::TextArea> AddField(GLX::Object & form, UInt column)
	{
		auto row = GLX::AddInline(form, New<GLX::Object>());
		auto label = GLX::AddInline(row, New<GLX::Object>());
		GLX::SetText(label, ColumnName(m_app, column));
		auto field = GLX::AddInlineFlex(row, New<GLX::TextArea>());
		Data::SetBool(field, GLX::kfocusable, true);
		if (!m_focus) m_focus = field;
		return field;
	}

	void StyleField(GLX::TextArea & field, const GLX::Style & style)
	{
		auto row = field.GetParent();
		row->SetStyle(style["Row"]);
		row->GetFirst()->SetStyle(style["Label"]);
		field.SetStyle(style["Field"]);
	}

	bool ValidateField(GLX::TextArea & field, Table::ColumnType type)
	{
		if (auto error = Validate(type, field.GetText()))
		{
			GLX::SetText(m_message, error);
			field.Focus();
			return false;
		}
		return true;
	}

	App & m_app;
	GLX::Object m_title, m_body, m_message, m_footer;
	GLX::Button m_cancel, m_ok;
	AlreadyRetained<GLX::Object> m_focus;
};

struct FilterDialog : public Dialog
{
	FilterDialog(App & app, UInt column)
		: Dialog(app, L"Filter", L"Apply")
		, m_column(column)
		, m_field(AddField(m_body, column))
	{
	}

	void OnSetStyle(const GLX::Style & style) override
	{
		Dialog::OnSetStyle(style);
		StyleField(m_field, style);
	}

	void Submit() override
	{
		auto type = m_app.GetTable()->GetColumns()[m_column].type;
		if (!ValidateField(m_field, type)) return;

		auto text = m_field->GetText();
		switch (type)
		{
		case Table::kColumnTypeUInt32: m_app.AddFilter(m_column, Data::Pack(ToUInt32(text))); break;
		case Table::kColumnTypeKey32: m_app.AddFilter(m_column, Data::Pack(Key32(ToCString(text)))); break;
		case Table::kColumnTypeStringASCII: m_app.AddFilter(m_column, Data::Pack(ToCString(text))); break;
		case Table::kColumnTypeStringUCS2: m_app.AddFilter(m_column, Data::EncodeUCS2(text)); break;
		case Table::kColumnTypeInt32: m_app.AddFilter(m_column, Data::Pack(ToInt32(ToCString(text)))); break;
		case Table::kColumnTypeFloat32: m_app.AddFilter(m_column, Data::Pack(ToFloat32(text))); break;
		}
		GLX::EmitCloseRequest(*this);
	}

	UInt m_column;
	AlreadyRetained<GLX::TextArea> m_field;
};

struct SchemaDialog : public Dialog
{
	explicit SchemaDialog(App & app)
		: Dialog(app, L"Edit Schema", L"Apply")
	{
		GLX::SetText(m_hint, L"Column types   UInt32, Key32, CString, WString, Int32, Float32");
		GLX::AddInline(m_body, m_hint);
		GLX::AddInlineFlex(m_body, m_editor);
		m_editor.SetText(app.GetSchema());
		m_focus = m_editor;
		GLX::SetText(m_message, L"Removing or renaming a column discards its values. Keep uid as UInt32.");
	}

	void OnSetStyle(const GLX::Style & style) override
	{
		Dialog::OnSetStyle(style);
		m_hint.SetStyle(style["Hint"]);
		m_editor.SetStyle(style["Editor"]);
	}

	void Submit() override
	{
		if (auto error = m_app.SetSchema(Data::EncodeUTF8(m_editor.GetText())))
		{
			GLX::SetText(m_message, error);
			m_editor.Focus();
			return;
		}
		GLX::EmitCloseRequest(*this);
	}

	GLX::Object m_hint;
	GLX::TextArea m_editor{ true };
};

struct EditDialog : public Dialog
{
	EditDialog(App & app, Optional<UInt32> uid = {})
		: Dialog(app, uid ? L"Edit Record" : L"Add Record", uid ? L"Apply" : L"Add"), m_uid(uid)
	{
		auto form = New<GLX::Object>();
		GLX::SetFlow(form, GLX::kFlowY);
		GLX::EnableAutoFit(form, false, true);
		m_scroll.SetContent(form);
		GLX::AddInlineFlex(m_body, m_scroll);

		auto table = app.GetTable();
		auto columns = table->GetColumns();
		auto record = uid ? Data::FindFirst(table, { Data::Equals(App::kUid, uid.value) }) : Table::ConstRowCursor();
		REFLEX_ASSERT(!uid || record);
		if (uid) m_original.SetSize(columns.size);
		else GLX::SetText(m_message, L"The uid is assigned automatically.");

		for (UInt i = 0; i < columns.size; ++i)
		{
			auto & column = columns[i];
			if (column.id == App::kUid) continue;

			auto field = AddField(form, i);
			m_fields.Push({ i, field.Adr() });
			if (uid)
			{
				m_original[i] = CellText(app, record, column);
				field->SetText(m_original[i]);
			}
			else
			{
				if (column.type == Table::kColumnTypeUInt32 || column.type == Table::kColumnTypeInt32) field->SetText(L"0");
				if (column.type == Table::kColumnTypeFloat32) field->SetText(L"0.00");
				if (column.type == Table::kColumnTypeKey32 && column.id == K32("type")) field->SetText(L"Fruit");
			}
		}
	}

	void OnSetStyle(const GLX::Style & style) override
	{
		Dialog::OnSetStyle(style);
		m_scroll.SetStyle(style["Form"]);
		for (auto & field : m_fields) StyleField(*field.b, style);
	}

	void Submit() override
	{
		auto columns = m_app.GetTable()->GetColumns();
		if (m_uid)
		{
			Array<Pair<Key32, WString::View>> changes;
			for (auto & [i, field] : m_fields)
			{
				// Preserve the exact stored value when the displayed text was untouched.
				if (field->GetText() == m_original[i]) continue;
				if (!ValidateField(*field, columns[i].type)) return;
				changes.Push({ columns[i].id, field->GetText() });
			}
			if (changes) m_app.SetCells(m_uid.value, changes);
		}
		else
		{
			Array<WString> values(columns.size);
			for (auto & [i, field] : m_fields)
			{
				if (!ValidateField(*field, columns[i].type)) return;
				values[i] = field->GetText();
			}
			m_app.AddRecord(values);
		}
		GLX::EmitCloseRequest(*this);
	}

	Optional<UInt32> m_uid;
	Array<WString> m_original;
	Array<Pair<UInt, GLX::TextArea *>> m_fields; // The form owns the fields.
	GLX::ScrollArea m_scroll;
}; 

} }

Reflex::Unretained<Reflex::GLX::Object> TableEditor::CreateDialog(App & app, Key32 type, UInt32 target)
{
	switch (type.value)
	{
	case K32("Filter"): return New<FilterDialog>(app, target);
	case K32("Schema"): return New<SchemaDialog>(app);
	case K32("Edit"): return New<EditDialog>(app, target);
	default:
		REFLEX_ASSERT(type == K32("Add"));
		return New<EditDialog>(app);
	}
}

Reflex::WString TableEditor::CellText(const App & app, const Table::ConstRowCursor & row, const Table::ColumnInfo & column)
{
	switch (column.type)
	{
	case Table::kColumnTypeUInt32: return ToWString(row.ReadValue<UInt32>(column));
	case Table::kColumnTypeKey32: return ToWString(app.GetLabel(row.ReadValue<Key32>(column)));
	case Table::kColumnTypeStringASCII: return ToWString(row.ReadArray<char>(column));
	case Table::kColumnTypeStringUCS2: return Data::ToWString(row.ReadArray<char16_t>(column));
	case Table::kColumnTypeInt32: return ToWString(row.ReadValue<Int32>(column));
	case Table::kColumnTypeFloat32: return ToWString(row.ReadValue<Float32>(column), 2, false);
	default: return {};
	}
}

Reflex::WString TableEditor::ColumnName(const App & app, UInt column)
{
	return ToWString(app.GetLabel(app.GetTable()->GetColumns()[column].id));
}

Reflex::WString::View TableEditor::Validate(Table::ColumnType type, WString::View text)
{
	switch (type)
	{
	case Table::kColumnTypeKey32:
	case Table::kColumnTypeStringASCII:
		for (auto c : text) if (c > 127) return L"Use ASCII or choose a WString column.";
		break;

	case Table::kColumnTypeUInt32:
	case Table::kColumnTypeInt32:
	{
		UInt start = type == Table::kColumnTypeInt32 && text && text[0] == L'-' ? 1 : 0;
		if (text.size <= start || text.size > start + 10) return L"Enter a whole number.";
		for (UInt i = start; i < text.size; ++i)
			if (text[i] < L'0' || text[i] > L'9') return L"Enter a whole number.";
		auto n = ToInt64(ToCString(text));
		if (type == Table::kColumnTypeUInt32 ? n > kMaxUInt32 : n < kMinInt32 || n > kMaxInt32) return L"Number out of range.";
		break;
	}

	case Table::kColumnTypeFloat32:
	{
		UInt start = text && text[0] == L'-' ? 1 : 0;
		if (text.size <= start || text.size > 16 || text[start] == L'.') return L"Enter a decimal number.";
		bool point = false;
		for (UInt i = start; i < text.size; ++i)
		{
			if (text[i] == L'.' && !point) point = true;
			else if (text[i] < L'0' || text[i] > L'9') return L"Enter a decimal number.";
		}
		break;
	}
	}
	return {};
}
