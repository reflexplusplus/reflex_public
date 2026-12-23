#include "app.h"

namespace TableEditor{ namespace {

using Table = Data::Table;

constexpr CString::View kDefaultSchema = R"(structure:
[
	{ uid: uid;   type: UInt32; },
	{ uid: type;  type: Key32; },
	{ uid: name;  type: CString; },
	{ uid: note;  type: WString; },
	{ uid: stock; type: Int32; },
	{ uid: price; type: Float32; }
];)";

Data::PropertySet DefaultSchema()
{
	auto schema = Data::DecodePropertySet(Data::kPropertySheetFormat, Data::Pack(kDefaultSchema));
	auto keys = Data::AcquireKeyMap(schema);
	Data::RegisterKey(keys, "Fruit");
	Data::RegisterKey(keys, "Vegetable");
	return schema;
}

WString ReadColumns(const Data::PropertySet & schema, Array<Table::ColumnInfo> & columns)
{
	auto structure = Data::GetPropertySetArray(schema, "structure");
	if (!structure) return L"Expected a non-empty structure array.";
	if (structure.size > kMaxUInt8) return L"Tables support up to 255 columns.";

	for (auto & field : structure)
	{
		auto id = Data::GetKey32(field, "uid");
		if (!Data::GetKey(Data::GetKeyMap(schema), id)) return L"Each column needs a uid.";
		if (Data::QueryColumn(columns, id)) return L"Column IDs must be unique.";

		Table::ColumnType type;
		switch (Data::GetKey32(field, "type").value)
		{
		case K32("UInt32"): type = Table::kColumnTypeUInt32; break;
		case K32("Key32"): type = Table::kColumnTypeKey32; break;
		case K32("CString"): type = Table::kColumnTypeStringASCII; break;
		case K32("WString"): type = Table::kColumnTypeStringUCS2; break;
		case K32("Int32"): type = Table::kColumnTypeInt32; break;
		case K32("Float32"): type = Table::kColumnTypeFloat32; break;
		default: return L"Missing or unsupported column type.";
		}
		columns.Push({ id, type });
	}
	auto uid = Data::QueryColumn(columns, App::kUid);
	if (!uid || uid->type != Table::kColumnTypeUInt32) return L"Keep the uid column with type UInt32.";
	return {};
}

struct AppImpl : public App
{
	using Data::History::Lock;

	~AppImpl() override { CancelQuery(); }

	ConstAlreadyRetained<Table> GetTable() const override { return m_table; }
	ConstAlreadyRetained<Table> GetResult() const override { return m_result; }
	bool IsBusy() const override { return bool(m_query); }
	CString::View GetLabel(Key32 key) const override { return Data::GetKey(Data::GetKeyMap(m_schema), key); }
	UInt GetRevision() const override { return m_revision; }
	UInt GetTableIdentity() const override { return m_table_identity; }
	WString::View GetCSVError() const override { return m_csv_error; }

	bool FinishQuery(Reference<Table> & result)
	{
		if (!m_query->Completed()) return false;
		m_query->Wait();
		// CSV exports and failed imports have no result table.
		if (auto data = m_query->GetResult()) result = Cast<Table>(data);
		m_clock.Clear();
		m_query.Clear();
		m_history_lock.Clear();
		return true;
	}

	void TransferCSV(const WString & path, bool save) override
	{
		REFLEX_ASSERT(!IsBusy());
		m_csv_error = {};
		m_history_lock = New<ObjectOf<History::Lock>>(*this);
		m_query = Async::Worker::Create([this, path, save](Async::Worker::Context &) -> Async::Worker::Result
		{
			if (save)
			{
				if (!ExportCSV(*this, path)) m_csv_error = L"Could not export CSV.";
				return { !m_csv_error, {} };
			}
			auto table = ImportCSV(path, m_pending_schema, m_csv_error);
			return { bool(table), table };
		});
		m_clock = Async::CreateClock(this, [](AppImpl & self)
		{
			if (!self.FinishQuery(self.m_migrated)) return;
			if (self.m_migrated)
			{
				self.m_filters.Clear();
				++self.m_table_identity;
				self.m_next_uid = self.m_migrated->GetNumRow() + 1;
				self.m_pending_action = "ImportCSV";
				self.RunQuery(true);
			}
			else self.Notify(false);
		});
		Notify(false);
	}

	void SubmitHistory(Key32 action, Data::Archive::View undo, Data::Archive::View redo)
	{
		if ((action == K32("SetCells") || action == K32("Sort")) && undo == redo) return;

		Data::Archive edit;
		Data::Serialize(edit, action, undo, redo);
		History::Commit(edit);
	}

	// Store string contents, never their offsets in the table heap.
	void StoreCell(Data::Archive & data, const Table::ConstRowCursor & row, const Table::ColumnInfo & column) const
	{
		switch (column.type)
		{
		case Table::kColumnTypeKey32:
		{
			// Redo may follow a schema restore whose key map predates this label.
			auto key = row.ReadValue<Key32>(column);
			Data::Serialize(data, key, Data::Pack(GetLabel(key)));
			break;
		}
		case Table::kColumnTypeStringASCII: 
			Data::Serialize(data, Data::Pack(row.ReadArray<char>(column))); 
			break;
		
		case Table::kColumnTypeStringUCS2: 
			Data::Serialize(data, Data::Pack(row.ReadArray<char16_t>(column)));
			break;

		default: 
			Data::Serialize(data, row.ReadValue<UInt32>(column));
			break; // All supported scalars are 32 bits.
		}
	}

	void RestoreCell(Data::Archive::View & data, const Table::RowCursor & row, const Table::ColumnInfo & column)
	{
		switch (column.type)
		{
		case Table::kColumnTypeKey32:
		{
			auto [key, label] = Data::Deserialize<Key32, Data::Archive::View>(data);
			if (label && !GetLabel(key)) Data::RegisterKey(Data::AcquireKeyMap(m_schema), Data::Unpack<CString::View>(label));
			row.WriteValue(column, key);
			break;
		}
		case Table::kColumnTypeStringASCII:
			row.WriteArray<char>(column, Data::Unpack<CString::View>(Data::Deserialize<Data::Archive::View>(data)));
			break;

		case Table::kColumnTypeStringUCS2:
			row.WriteArray<char16_t>(column, Data::Unpack<ArrayView<char16_t>>(Data::Deserialize<Data::Archive::View>(data)));
			break;

		default: 
			row.WriteValue(column, Data::Deserialize<UInt32>(data)); 
			break;
		}
	}

	void StoreRow(Data::Archive & data, UInt index) const
	{
		Data::Serialize(data, index);
		auto row = (*GetTable())[index];
		for (auto & column : m_table->GetColumns()) StoreCell(data, row, column);
	}

	void RestoreRows(Data::Archive::View data)
	{
		// Records are stored in source order. Append them, then interleave with the surviving rows.
		auto first = m_table->GetNumRow();
		Array<UInt> order;
		UInt next = 0;
		while (data)
		{
			auto index = Data::Deserialize<UInt>(data);
			auto row = m_table->AddRow();
			if (order || index != row.GetIndex())
			{
				while (order.GetSize() < index) order.Push(next++);
				order.Push(row.GetIndex());
			}
			for (auto & column : m_table->GetColumns()) RestoreCell(data, row, column);
		}
		if (order)
		{
			while (next < first) order.Push(next++);
			m_table = Data::Slice(m_table, {}, order);
		}
	}

	void RemoveRows(ArrayView<UInt32> ids, Data::Archive * undo = nullptr)
	{
		auto & uid = Data::AssumeColumn(m_table, kUid, Table::kColumnTypeUInt32);

		Map<UInt32> selected;
		for (auto id : ids) selected.Set(id);
	
		Array<UInt> indices;
		for (auto & row : *m_table)
		{
			if (selected.Search(row.ReadValue<UInt32>(uid))) indices.Push(row.GetIndex());
		}

		if (undo) for (auto index : indices) StoreRow(*undo, index);
		
		for (auto index : ReverseIterate(indices)) m_table->RemoveRow(index);
	}

	void StoreOrder(Data::Archive & data) const
	{
		auto & uid = Data::AssumeColumn(m_table, kUid, Table::kColumnTypeUInt32);
		for (auto & row : *GetTable()) Data::Serialize(data, row.ReadValue<UInt32>(uid));
	}

	void OnRestoreHistory(Data::Archive::View stream, bool redo) override
	{
		Key32 action;
		Data::Archive::View before, after;
		Data::Deserialize(stream, action, before, after);
		auto data = redo ? after : before;
		switch (action.value)
		{
		case K32("SetCells"):
		{
			auto uid = Data::Deserialize<UInt32>(data);
			auto row = Data::FindFirst(m_table, { Data::Equals(kUid, uid) });
			while (data)
			{
				auto id = Data::Deserialize<Key32>(data);
				RestoreCell(data, (*m_table)[row.GetIndex()], *Data::QueryColumn(m_table, id));
			}
			break;
		}
		case K32("AddRecord"):
			if (redo)
			{
				RestoreRows(data);
			}
			else
			{
				RemoveRows({ Data::Deserialize<UInt32>(data) });
			}
			break;

		case K32("DeleteRows"):
			if (redo)
			{
				RemoveRows(Data::Deserialize<Array<UInt32>>(data));
			}
			else
			{
				RestoreRows(data);
			}
			break;

		case K32("Sort"):
		{
			auto & uid = Data::AssumeColumn(m_table, kUid, Table::kColumnTypeUInt32);
			Map<UInt32, UInt> indices;
			for (auto & row : *m_table) indices.Set(row.ReadValue<UInt32>(uid), row.GetIndex());
			Array<UInt> order(m_table->GetNumRow());
			for (auto & index : order) index = *indices.Search(Data::Deserialize<UInt32>(data));
			m_table = Data::Slice(m_table, {}, order);
			break;
		}
		case K32("SetSchema"):
		case K32("ImportCSV"):
			m_filters.Clear();
			RestoreDocument(data, action == K32("ImportCSV"));
			break;
		}

		RunQuery(true);
	}

	WString GetSchema() const override
	{
		return Data::DecodeUTF8(Data::EncodePropertySet(Data::kPropertySheetFormat, m_schema));
	}

	WString SetSchema(Data::Archive::View bytes) override
	{
		Data::PropertySet schema;
		if (!Data::kPropertySheetFormat->Decode(bytes, schema))
		{
			if (auto error = Data::GetError(schema))
				return Join(L"Line ", ToWString(error.value.a), L"  ", ToWString(error.value.c));
			return L"Invalid PropertySheet syntax.";
		}

		Array<Table::ColumnInfo> columns;
		if (auto error = ReadColumns(schema, columns)) return error;
		for (auto & column : columns)
		{
			if (auto old = Data::QueryColumn(m_table, column.id); old && old->type != column.type)
			{
				return Join(L"Use a new ID to change the type of ", ToWString(GetLabel(column.id)), L".");
			}
		}

		// Preserve the labels for Key32 cell values alongside the schema.
		Data::Assimilate(Data::AcquireKeyMap(schema), Data::GetKeyMap(m_schema));
		m_pending_schema = Data::EncodePropertySet(Data::kPropertySetFormat, schema);
		m_filters.Clear();
		m_pending_action = "SetSchema";
		
		RunQuery(true, std::move(columns));
		return {};
	}

	bool HasFilter(UInt column) const override
	{
		return bool(Search<FieldCompare<&Data::QueryData::a>>(m_filters, m_table->GetColumns()[column].id));
	}

	void RunQuery(bool edited, Array<Table::ColumnInfo> columns = {}, Key32 sort = {}, bool ascending = true)
	{
		REFLEX_ASSERT(!IsBusy());
		m_csv_error = {};
		m_history_lock = New<ObjectOf<History::Lock>>(*this);
		m_query = Async::Worker::Create([this, columns = std::move(columns), sort, ascending](Async::Worker::Context &) -> Async::Worker::Result
		{
			if (columns)
			{
				// ImportRow matches fields by ID. New columns retain their default values.
				m_migrated = Table::Create(columns);
				m_migrated->Allocate(m_table->GetNumRow());
				for (auto & row : *GetTable()) Data::ImportRow(Data::ExportRow(row), m_migrated->AddRow());
			}
			else if (IsSet(sort))
			{
				StoreOrder(m_undo);
				Data::SortBy(m_table, sort, ascending, Data::GetKeyMap(m_schema).Adr());
				StoreOrder(m_redo);
			}

			// Schema changes and imports can replace every field in the document.
			if (m_migrated)
			{
				StoreDocument(m_undo, Data::EncodePropertySet(Data::kPropertySetFormat, m_schema), m_table);
				StoreDocument(m_redo, m_pending_schema, m_migrated);
			}
			const Table & table = m_migrated ? m_migrated : m_table;
			if (m_filters) return { true, Data::Select(table, m_filters) };
			return { true, Table::Clone(table) };
		});
		m_clock = Async::CreateClock(this, [](AppImpl & self)
		{
			if (!self.FinishQuery(self.m_result)) return;
			if (IsSet(self.m_pending_action))
			{
				self.SubmitHistory(self.m_pending_action, self.m_undo, self.m_redo);
				self.m_pending_action = {};
				self.m_undo = Data::Archive();
				self.m_redo = Data::Archive();
			}
			if (self.m_pending_schema)
			{
				self.m_schema = Data::DecodePropertySet(Data::kPropertySetFormat, self.m_pending_schema);
				self.m_pending_schema.Clear();
				self.m_table = std::move(self.m_migrated);
				self.m_migrated.Clear();
			}
			++self.m_revision;
			self.Notify(false);
		});
		Notify(edited);
	}

	void CancelQuery()
	{
		m_clock.Clear();
		m_query.Clear(); // Joins the worker before replacing the source.
		m_history_lock.Clear();
		History::Reset();
		m_pending_action = {};
		m_undo = Data::Archive();
		m_redo = Data::Archive();
		m_migrated.Clear();
		m_pending_schema.Clear();
	}

	void WriteCell(const Table::RowCursor & row, const Table::ColumnInfo & column, WString::View text)
	{
		switch (column.type)
		{
		case Table::kColumnTypeUInt32: row.WriteValue(column, ToUInt32(text)); break;
		case Table::kColumnTypeKey32: row.WriteValue(column, Data::RegisterKey(Data::AcquireKeyMap(m_schema), ToCString(text))); break;
		case Table::kColumnTypeStringASCII: row.WriteArray<char>(column, ToCString(text)); break;
		case Table::kColumnTypeStringUCS2: row.WriteArray<char16_t>(column, Data::ToWString16(text)); break;
		case Table::kColumnTypeInt32: row.WriteValue(column, ToInt32(ToCString(text))); break;
		case Table::kColumnTypeFloat32: row.WriteValue(column, ToFloat32(text)); break;
		}
	}

	void AddRecord(ArrayView<WString> values) override
	{
		auto uid = m_next_uid++;
		auto row = m_table->AddRow();
		auto columns = m_table->GetColumns();
		for (UInt i = 0; i < columns.size; ++i)
		{
			auto & column = columns[i];
			if (column.id == kUid)
			{
				row.WriteValue(column, uid);
			}
			else
			{
				WriteCell(row, column, values[i]);
			}
		}
		Data::Archive undo, redo;
		Data::Serialize(undo, uid);
		StoreRow(redo, row.GetIndex());
		SubmitHistory("AddRecord", undo, redo);
		RunQuery(true);
	}

	void SetCells(UInt32 uid, ArrayView<Pair<Key32, WString::View>> changes) override
	{
		auto row = Data::FindFirst(m_table, { Data::Equals(kUid, uid) });
		REFLEX_ASSERT(row && changes);
		Data::Archive undo;
		Data::Serialize(undo, uid);
		Data::Archive redo = undo;
		for (auto & [id, text] : changes)
		{
			auto column = Data::QueryColumn(m_table, id);
			REFLEX_ASSERT(column && id != kUid);
			Data::Serialize(undo, id);
			Data::Serialize(redo, id);
			StoreCell(undo, row, *column);
			WriteCell((*m_table)[row.GetIndex()], *column, text);
			StoreCell(redo, row, *column);
		}
		SubmitHistory("SetCells", undo, redo);
		RunQuery(true);
	}

	void DeleteRows(ArrayView<UInt> selection) override
	{
		// Row indices belong to the filtered result. Match the source records by UID.
		const Table & result = m_result;
		auto & uid = Data::AssumeColumn(result, kUid, Table::kColumnTypeUInt32);
		Array<UInt32> ids;
		for (auto index : selection) ids.Push(result[index].ReadValue<UInt32>(uid));

		Data::Archive undo, redo;
		RemoveRows(ids, &undo);
		Data::Serialize(redo, ids);
		SubmitHistory("DeleteRows", undo, redo);
		RunQuery(true);
	}

	void Sort(UInt column, bool ascending) override
	{
		m_pending_action = "Sort";
		RunQuery(true, {}, m_table->GetColumns()[column].id, ascending);
	}

	void AddFilter(UInt column, Data::Archive::View value) override
	{
		REFLEX_ASSERT(!HasFilter(column));
		
		auto & col = m_table->GetColumns()[column];
	
		if (col.type == Table::kColumnTypeStringASCII || col.type == Table::kColumnTypeStringUCS2)
		{
			m_filters.Push(Data::MakeQuery<Data::kQueryContains>(col.id, value));
		}
		else
		{
			m_filters.Push(Data::Equals(col.id, value));
		}

		RunQuery(false);
	}

	void RemoveFilter(UInt column) override
	{
		if (auto idx = Search<FieldCompare<&Data::QueryData::a>>(m_filters, m_table->GetColumns()[column].id))
		{
			m_filters.Remove(idx.value);
		}

		RunQuery(false);
	}

	void OnReset(Key32 context) override
	{
		constexpr CString::View fruit[] = { "Apple", "Pear", "Orange", "Mango", "Plum", "Banana" };
		constexpr CString::View vegetables[] = { "Carrot", "Onion", "Pea", "Squash", "Leek", "Radish" };
		constexpr WString::View notes[] = { L"Local", L"Organic", L"Imported", L"Seasonal" };

		CancelQuery();
		++m_table_identity;
		m_schema = DefaultSchema();
		Array<Table::ColumnInfo> columns;
		auto error = ReadColumns(m_schema, columns);
		REFLEX_ASSERT(!error);
		m_table = Table::Create(columns);
		auto cols = m_table->GetColumns();
		m_next_uid = 1;
		UInt8 random[400] = {};
		System::GenerateRandomBytes(random);
		for (UInt i = 0; i < 100; ++i)
		{
			auto bytes = random + 4 * i;
			bool is_fruit = (bytes[0] & 1) != 0;
			auto name = is_fruit ? fruit[bytes[1] % GetArraySize(fruit)] : vegetables[bytes[1] % GetArraySize(vegetables)];
			auto row = m_table->AddRow();
			row.WriteValue(cols[0], m_next_uid++);
			row.WriteValue<Key32>(cols[1], is_fruit ? K32("Fruit") : K32("Vegetable"));
			row.WriteArray<char>(cols[2], name);
			row.WriteArray<char16_t>(cols[3], Data::ToWString16(notes[(bytes[0] >> 1) % GetArraySize(notes)]));
			row.WriteValue<Int32>(cols[4], bytes[2]);
			row.WriteValue(cols[5], (50 + bytes[3]) / 100.0f);
		}
		m_filters.Clear();
		RunQuery(false);
	}

	void RestoreDocument(Data::Archive::View & stream, bool new_table)
	{
		Data::Archive schema;
		Data::Deserialize(stream, schema);
		m_schema = Data::DecodePropertySet(Data::kPropertySetFormat, schema);
		auto reader = AutoRelease(File::Detail::CreateMemoryReader(stream));
		m_table = Table::Deserialize(reader);
		stream = {};
		if (new_table)
		{
			++m_table_identity;
			m_next_uid = 1;
			auto & uid = Data::AssumeColumn(m_table, kUid, Table::kColumnTypeUInt32);
			for (auto & row : *m_table) m_next_uid = Max(m_next_uid, row.ReadValue<UInt32>(uid) + 1);
		}
	}

	void RestoreTable(Data::Archive::View & stream, bool has_filters)
	{
		CancelQuery();
		if (has_filters) Data::Deserialize(stream, m_filters);
		else m_filters.Clear();
		RestoreDocument(stream, true);
		RunQuery(false);
	}

	void OnRestore(Data::Archive::View & stream, Key32 context) override
	{
		RestoreTable(stream, true);
	}

	bool OnImport(UInt16 version, Data::Archive::View & stream, Key32 context) override
	{
		if (version != 2) return false;
		RestoreTable(stream, false);
		return true;
	}

	void StoreDocument(Data::Archive & stream, Data::Archive::View schema, const Table & table) const
	{
		Data::Serialize(stream, schema);
		auto data = Make<Data::ArchiveObject>();
		auto writer = AutoRelease(File::CreateMemoryWriter(data));
		table.Serialize(writer);
		stream.Append(data->value);
	}

	// Normally the app would store a path to a table on disk. This demo keeps the table in memory.
	void OnStore(Data::Archive & stream) const override
	{
		if (m_query) m_query->Wait();
		
		if (m_migrated)
		{
			Data::Serialize(stream, Array<Data::QueryData>());
			StoreDocument(stream, m_pending_schema, m_migrated);
		}
		else
		{
			Data::Serialize(stream, m_filters);
			StoreDocument(stream, Data::EncodePropertySet(Data::kPropertySetFormat, m_schema), m_table);
		}
	}

	Key32 m_pending_action = {};
	Data::Archive m_undo, m_redo;
	WString::View m_csv_error;
	Data::PropertySet m_schema;
	Data::Archive m_pending_schema;
	Reference<Table> m_migrated;
	Reference<Table> m_table;
	Reference<Table> m_result;
	Array<Data::QueryData> m_filters;
	UInt m_revision = 0;
	UInt m_table_identity = 0;
	UInt32 m_next_uid = 1;
	Reference<Async::Task> m_query;
	Reference<Object> m_history_lock;
	Reference<Object> m_clock;
};

} }

Reflex::Unretained<TableEditor::App> TableEditor::App::Create()
{
	return New<AppImpl>();
}

Reflex::Output TableEditor::output("TableEditor");
