#pragma once

#include "reflex_ext.h"

namespace TableEditor
{
	using namespace Reflex;

	extern Output output;

	class App : public Bootstrap::App, public Data::History
	{
	public:
		static Unretained<App> Create();

		static constexpr Key32 kUid = "uid";

		virtual WString GetSchema() const = 0;
		virtual WString SetSchema(Data::Archive::View bytes) = 0;
		virtual void TransferCSV(const WString & path, bool save) = 0;
		virtual WString::View GetCSVError() const = 0;

		virtual ConstAlreadyRetained<Data::Table> GetTable() const = 0;
		virtual ConstAlreadyRetained<Data::Table> GetResult() const = 0;
		virtual bool IsBusy() const = 0;
		virtual CString::View GetLabel(Key32 key) const = 0;
		virtual bool HasFilter(UInt column) const = 0;
		virtual UInt GetRevision() const = 0;
		virtual UInt GetTableIdentity() const = 0;

		using Bootstrap::App::Reset;
		using Data::History::Undo;
		using Data::History::Redo;

		virtual void AddRecord(ArrayView<WString> values) = 0;
		virtual void SetCells(UInt32 uid, ArrayView<Pair<Key32, WString::View>> changes) = 0;
		virtual void DeleteRows(ArrayView<UInt> selection) = 0;
		virtual void Sort(UInt column, bool ascending) = 0;
		virtual void AddFilter(UInt column, Data::Archive::View value) = 0;
		virtual void RemoveFilter(UInt column) = 0;

	protected:
		App() : Bootstrap::App(MakeKey32("table_viewer"), 3), Data::History(16 * 1024 * 1024) {}
	};

	Retained<Data::Table> ImportCSV(const WString & path, Data::Archive & schema, WString::View & error);
	bool ExportCSV(const App & app, const WString & path);
}
