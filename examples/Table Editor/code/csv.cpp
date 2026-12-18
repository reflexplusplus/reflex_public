#include "app.h"

namespace TableEditor { namespace {

using Table = Data::Table;

bool ReadRecord(CString::View text, UInt & pos, Array<CString> & fields)
{
	fields.Clear();
	for (;;)
	{
		auto & field = fields.Push(CString());
		if (pos < text.size && text[pos] == '"')
		{
			++pos;
			for (;;)
			{
				if (pos == text.size) return false;
				char c = text[pos++];
				if (c == '"')
				{
					if (pos == text.size || text[pos] != '"') break;
					++pos;
				}
				field.Push(c);
			}
		}
		else
		{
			UInt start = pos;
			while (pos < text.size && text[pos] != ',' && text[pos] != '\r' && text[pos] != '\n')
			{
				if (text[pos] == '"') return false;
				++pos;
			}
			field = Mid<true>(text, start, pos - start);
		}
		if (pos == text.size) return true;
		char delimiter = text[pos++];
		if (delimiter == ',') continue;
		if (delimiter == '\r' && pos < text.size && text[pos] == '\n') ++pos;
		return delimiter == '\r' || delimiter == '\n';
	}
}

void WriteField(Data::Archive & bytes, CString::View field)
{
	bool quote = false;
	for (char c : field) if (c == ',' || c == '"' || c == '\r' || c == '\n') quote = true;
	if (!quote)
	{
		bytes.Append(Data::Pack(field));
		return;
	}
	bytes.Push('"');
	for (char c : field)
	{
		if (c == '"') bytes.Push('"');
		bytes.Push(UInt8(c));
	}
	bytes.Push('"');
}

} }

Reflex::Retained<Reflex::Data::Table> TableEditor::ImportCSV(const WString & path, Data::Archive & schema, WString::View & error)
{
	error = L"Could not read the CSV file.";
	auto file = Make<System::FileHandle>(path);
	if (!file) return {};
	auto size = file->GetSize();
	if (size > kMaxUInt32) return {};
	auto bytes = File::ReadBytes(file, UInt(size));
	if (bytes.GetSize() != size) return {};
	auto text = Data::Unpack<CString::View>(bytes);
	if (text.size >= 3 && bytes[0] == 0xef && bytes[1] == 0xbb && bytes[2] == 0xbf) text = Mid<true>(text, 3);
	error = L"CSV requires ASCII text for CString columns.";
	for (char c : text) if (!c || UInt8(c) > 127) return {};

	UInt pos = 0;
	Array<CString> fields;
	error = L"Expected a CSV header with 1 to 254 columns.";
	if (!text || !ReadRecord(text, pos, fields) || fields.GetSize() >= kMaxUInt8) return {};

	// Keep the generated row identity separate from all CSV fields.
	Data::PropertySet definition;
	auto keys = Data::AcquireKeyMap(definition);
	auto structure = Data::AcquirePropertySetArray(definition, Data::RegisterKey(keys, "structure"));
	auto uid = Data::RegisterKey(keys, "uid");
	auto type = Data::RegisterKey(keys, "type");
	auto string_type = Data::RegisterKey(keys, "CString");
	Array<Table::ColumnInfo> columns;
	auto add = [&](Key32 id, Key32 datatype, Table::ColumnType storage)
	{
		auto field = Data::AddPropertySet(structure);
		Data::SetKey32(field, uid, id);
		Data::SetKey32(field, type, datatype);
		columns.Push({ id, storage });
	};
	add(uid, Data::RegisterKey(keys, "UInt32"), Table::kColumnTypeUInt32);
	error = L"CSV headers must be non-empty and unique.";
	for (auto & name : fields)
	{
		if (name == "uid" || name == "UID")
		{
			CString alias = "csv_uid";
			UInt suffix = 2;
			while (Search(fields, alias)) alias = Join("csv_uid_", ToCString(suffix++));
			name = std::move(alias);
		}
		if (!name || !IsSet(Key32(name)) || Data::QueryColumn(columns, Key32(name))) return {};
		add(Data::RegisterKey(keys, name), string_type, Table::kColumnTypeStringASCII);
	}

	Retained<Table> table = Table::Create(columns);
	auto cols = table->GetColumns();
	error = L"Invalid CSV quoting or field count.";
	while (pos < text.size)
	{
		if (!ReadRecord(text, pos, fields) || fields.GetSize() + 1 != cols.size) return {};
		auto row = table->AddRow();
		row.WriteValue(cols[0], UInt32(table->GetNumRow()));
		for (UInt i = 0; i < fields.GetSize(); ++i) row.WriteArray<char>(cols[i + 1], fields[i]);
	}
	schema = Data::EncodePropertySet(Data::kPropertySetFormat, definition);
	error = {};
	return table;
}

bool TableEditor::ExportCSV(const App & app, const WString & path)
{
	Data::Archive bytes;
	const Table & table = app.GetTable();
	auto columns = table.GetColumns();
	for (UInt i = 0; i < columns.size; ++i)
	{
		if (i) bytes.Push(',');
		WriteField(bytes, app.GetLabel(columns[i].id));
	}
	bytes.Append(Data::Pack(CString::View("\r\n")));
	for (auto & row : table)
	{
		for (UInt i = 0; i < columns.size; ++i)
		{
			if (i) bytes.Push(',');
			auto & column = columns[i];
			switch (column.type)
			{
			case Table::kColumnTypeUInt32: WriteField(bytes, ToCString(row.ReadValue<UInt32>(column))); break;
			case Table::kColumnTypeInt32: WriteField(bytes, ToCString(row.ReadValue<Int32>(column))); break;
			case Table::kColumnTypeFloat32: WriteField(bytes, ToCString(row.ReadValue<Float32>(column), 8)); break;
			case Table::kColumnTypeKey32: WriteField(bytes, app.GetLabel(row.ReadValue<Key32>(column))); break;
			case Table::kColumnTypeStringASCII: WriteField(bytes, row.ReadArray<char>(column)); break;
			case Table::kColumnTypeStringUCS2:
				WriteField(bytes, Data::Unpack<CString::View>(Data::EncodeUTF8(Data::ToWString(row.ReadArray<char16_t>(column)))));
				break;
			}
		}
		bytes.Append(Data::Pack(CString::View("\r\n")));
	}
	return File::Save(path, bytes);
}
