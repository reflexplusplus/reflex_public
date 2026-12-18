#include "view.h"
#include "dialog.h"
#include "../../common/code/file_dialog.h"

namespace TableEditor { namespace {

using Table = Data::Table;

constexpr Key32 kTableCell = "table_cell";
constexpr Key32 kBusyOverlay = "BusyOverlay";

void ShowSpinner(GLX::Object & overlay)
{
	auto range = New<GLX::RangeProperty>(0.0f, 1.0f);
	overlay.SetProperty("range", range);
	GLX::AttachAnimationClock(overlay, "progress_clock", [&overlay, &sweep = range->value, time = Make<Data::Float32Property>()](Float32 delta)
	{
		time->value = Modulo(time->value + delta * 0.5f, 1.0f);
		Float32 span = Cos(time->value * k2Pif) * 0.5f + 0.5f;
		sweep = { time->value, LinearInterpolate(span, 0.15f, 0.95f) };
		overlay.Realign();
	});
}

void SetCellWidth(GLX::Object & cell, Float width)
{
	GLX::SetBounds(cell, "column", { width, 0.0f }, { width, GLX::kLarge.h });
}

struct ViewImpl : public View
{
	explicit ViewImpl(App & app);

	void OnResetState(Key32 context) override;
	void OnRestoreState(Data::Archive::View & stream, Key32 context) override;
	void OnStoreState(Data::Archive & stream) const override;

	bool OnEvent(GLX::Object & source, GLX::Event & event) override;
	void OnSetStyle(const GLX::Style & style) override;
	void OnUpdate() override;
	bool CanEdit() const { return !m_app.IsBusy() && m_displayed == m_app.GetResult(); }
	void ClearTableState();
	void EditCell(GLX::Object & cell);
	void ShowDialog(Key32 type, UInt32 target = 0);
	void ShowTableDialog(bool save);
	void ShowCSVDialog(bool save);
	void UpdateColumnWidth(UInt column);
	void UpdateTableWidth();

	App & m_app;
	ConstReference<Data::Table> m_displayed;
	UInt m_revision = kMaxUInt32;
	UInt m_table_identity = 0;
	Map<UInt32> m_selection;
	Map<Key32, Float32> m_column_widths;
	Optional<GLX::Point> m_pending_scroll;
	bool m_restoring_selection = false;
	GLX::Object m_toolbar;
	GLX::Button m_add;
	GLX::Button m_delete;
	GLX::Button m_menu;
	GLX::Button m_undo;
	GLX::Button m_redo;
	GLX::Object m_status;
	GLX::Split m_header_row;
	GLX::ScrollArea m_header;
	GLX::VirtualList m_rows;
	GLX::ScrollArea m_body;
};

ViewImpl::ViewImpl(App & app)
	: View(app, 2, L":res:TableEditor/styles.glx", true)
	, m_app(app)
{
	GLX::SetText(m_add, L"Add");
	GLX::SetText(m_delete, L"Delete");
	// Input can arrive before OnUpdate displays the overlay or replaces the old selection.
	GLX::BindClick(m_add, [this]() { if (CanEdit()) ShowDialog("Add"); });
	GLX::BindClick(m_menu, [this]()
	{
		if (!CanEdit()) return;
		auto menu = GLX::OpenContextMenu(m_menu);
		GLX::BindClick(menu->AddItem(L"Reset"), [this]() { m_app.Reset(); });
		GLX::BindClick(menu->AddItem(L"Open"), [this]() { ShowTableDialog(false); });
		GLX::BindClick(menu->AddItem(L"Save"), [this]() { ShowTableDialog(true); });
		menu->AddSeparator();
		GLX::BindClick(menu->AddItem(L"Edit Schema"), [this]() { ShowDialog("Schema"); });
		menu->AddSeparator();
		GLX::BindClick(menu->AddItem(L"Import CSV"), [this]() { ShowCSVDialog(false); });
		GLX::BindClick(menu->AddItem(L"Export CSV"), [this]() { ShowCSVDialog(true); });
	});
	GLX::BindClick(m_delete, [this]() { if (CanEdit()) m_app.DeleteRows(GLX::GetListSelection(m_rows)); });
	GLX::BindClick(m_undo, [this]() { m_app.Undo(); });
	GLX::BindClick(m_redo, [this]() { m_app.Redo(); });
	GLX::AddInline(m_toolbar, m_menu);
	GLX::AddInline(m_toolbar, m_add);
	GLX::AddInline(m_toolbar, m_delete);
	GLX::AddInlineFlex(m_toolbar, m_status);
	GLX::AddInline(m_toolbar, m_undo);
	GLX::AddInline(m_toolbar, m_redo);
	GLX::AddInline(*this, m_toolbar);

	m_rows.SetSelectionMode(GLX::AbstractList::kSelectionModeMulti);
	GLX::SetFlow(m_header_row, GLX::kFlowX);
	m_header_row.behaviour->EnableBounds(false);
	m_header.EnableViewBars(false, false);
	m_header.SetContent(m_header_row);
	m_rows.SetPopulateCallback([this](UInt index, ArrayRegion<GLX::VirtualList::Reference> items, const GLX::Style & style)
	{
		if (!items.size) return;

		const Data::Table & table = m_displayed;
		auto columns = table.GetColumns();
		auto & uid = Data::AssumeColumn(table, App::kUid, Table::kColumnTypeUInt32);
		auto cell_style = style["Cell"];
		for (auto & item : items)
		{
			auto record = table[index];
			auto row = GLX::Init(New<GLX::Object>(), style);
			if (index % 2) row->SetState("alternate");
			++index;
			GLX::SetFlow(row, GLX::kFlowX);
			Data::SetUInt32(row, App::kUid, record.ReadValue<UInt32>(uid));
			GLX::BindEvent(row, GLX::kMouseDown, [this](GLX::Object & source, GLX::Event & event)
			{
				if (source.id != kTableCell || !GLX::IsLeftClick(event) || !GLX::IsDoubleClick(event)) return false;
				EditCell(source);
				return true;
			});
			for (UInt i = 0; i < columns.size; ++i)
			{
				auto cell = GLX::AddInline(row, GLX::Init(New<GLX::Object>(), cell_style, CellText(m_app, record, columns[i])));
				cell->id = kTableCell;
				SetCellWidth(cell, m_column_widths[columns[i].id]);
			}
			item = row;
		}
	});
	m_body.SetContent(m_rows);
	GLX::BeginEventForwarding(*this, GLX::kKeyDown, m_rows);
	GLX::SyncViewports(m_body, m_header, true, false);
	GLX::AddInline(*this, m_header);
	GLX::AddInlineFlex(*this, m_body);
}

void ViewImpl::ClearTableState()
{
	m_rows.ClearItems();
	m_displayed.Clear();
	m_selection.Clear();
	m_column_widths.Clear();
	m_pending_scroll.Set(GLX::kOrigin);
	m_revision = kMaxUInt32;
}

void ViewImpl::OnResetState(Key32 context)
{
	ClearTableState();
}

void ViewImpl::OnRestoreState(Data::Archive::View & stream, Key32 context)
{
	ClearTableState();
	GLX::Point origin;
	Data::Deserialize(stream, m_selection, m_column_widths, origin.x, origin.y);
	m_pending_scroll.Set(origin);
}

void ViewImpl::OnStoreState(Data::Archive & stream) const
{
	auto origin = m_pending_scroll ? m_pending_scroll.value : m_body.coordinates->GetView().origin;
	Data::Serialize(stream, m_selection, m_column_widths, origin.x, origin.y);
}

void ViewImpl::EditCell(GLX::Object & cell)
{
	if (!CanEdit()) return;
	auto & column = m_displayed->GetColumns()[GLX::LookupIndex(cell).value];
	if (column.id == App::kUid) return;

	auto uid = Data::GetUInt32(cell.GetParent(), App::kUid);
	GLX::Detail::BeginTextEdit(cell, [this, &cell, uid, id = column.id, type = column.type, original = WString(GLX::GetText(cell))]
		(GLX::TransactionStage stage, const WString & value)
	{
		if (stage != GLX::kTransactionStageEnd || value == original || !CanEdit()) return;
		if (auto error = Validate(type, value))
		{
			GLX::SetText(cell, original);
			GLX::SetText(m_status, error);
		}
		else m_app.SetCells(uid, { { id, value } });
	});
}

void ViewImpl::ShowTableDialog(bool save)
{
	Examples::FileDialog::Show(*this, save, L"table", m_app.GetFilename(), [this, save](const WString & path)
	{
		return save ? m_app.Save(path) : m_app.Open(path);
	});
}

void ViewImpl::ShowCSVDialog(bool save)
{
	Examples::FileDialog::Show(*this, save, L"csv", {}, [this, save](const WString & path)
	{
		m_app.TransferCSV(path, save);
		return true; // The background worker reports errors through the status bar.
	});
}

void ViewImpl::ShowDialog(Key32 type, UInt32 target)
{
	auto overlay = GLX::AcquireOverlay(*this, "Overlay", true, true, "Overlay", {});
	auto dialog = CreateDialog(m_app, type, target);
	dialog->SetStyle(GetStyle()["Dialog"][type]);
	GLX::AddFloat(overlay, dialog, GLX::kAlignmentCenter);
}

bool ViewImpl::OnEvent(GLX::Object & source, GLX::Event & event)
{
	if (source.id == kTableCell && (GLX::IsRightClick(event) || (source.GetParent() == m_header_row && GLX::IsLeftClick(event))))
	{
		if (!CanEdit()) return true;
		UInt column = GLX::LookupIndex(source).value;
		auto menu = GLX::OpenContextMenu(*this);
		if (source.GetParent() != m_header_row)
		{
			auto uid = Data::GetUInt32(source.GetParent(), App::kUid);
			GLX::BindClick(menu->AddItem(L"Edit Row"), [this, uid]() { ShowDialog("Edit", uid); });
			if (m_displayed->GetColumns()[column].id != App::kUid)
			{
				auto label = Join(L"Edit \"", GLX::GetText(source), L"\"");
				GLX::BindClick(menu->AddItem(label), [this, cell = GLX::Core::WeakReference(source)]()
				{
					if (cell && GLX::BranchContains(m_rows, *cell)) EditCell(*cell);
				});
			}
			menu->AddSeparator();
		}
		auto sort = menu->AddSubMenu(L"Sort");
		GLX::BindClick(sort->AddItem(L"Ascending"), [this, column]() { m_app.Sort(column, true); });
		GLX::BindClick(sort->AddItem(L"Descending"), [this, column]() { m_app.Sort(column, false); });
		menu->AddSeparator();
		if (m_app.HasFilter(column))
			GLX::BindClick(menu->AddItem(L"Remove Filter"), [this, column]() { m_app.RemoveFilter(column); });
		else
			GLX::BindClick(menu->AddItem(L"Filter"), [this, column]() { ShowDialog("Filter", column); });
		return true;
	}
	else if (source == m_header_row && event.id == GLX::kTransaction)
	{
		if (GLX::GetTransactionStage(event) == GLX::kTransactionStagePerform) UpdateColumnWidth(GLX::GetIndex(event));
		return true;
	}
	else if (source == m_rows && event.id == GLX::AbstractList::kListSelect)
	{
		if (m_restoring_selection) return true;
		const Table & table = m_displayed;
		auto & column = Data::AssumeColumn(table, App::kUid, Table::kColumnTypeUInt32);
		auto uid = table[GLX::GetIndex(event)].ReadValue<UInt32>(column);
		if (Data::GetBool(event, GLX::kstate)) m_selection.Set(uid);
		else m_selection.Unset(uid);
		Update();

		return true;
	}
	else if (source == m_rows && event.id == GLX::AbstractList::kListRequestRemove)
	{
		if (CanEdit() && GLX::CountListSelection(m_rows)) m_app.DeleteRows(GLX::GetListSelection(m_rows));
		return true;
	}
	else if (event.id == GLX::kKeyDown && GLX::GetKeyCode(event) == System::kKeyCodeEnter)
	{
		if (!CanEdit()) return true;

		if (auto idx = GLX::GetListFocus(m_rows))
		{
			const Table & table = m_displayed;
			auto & uid = Data::AssumeColumn(table, App::kUid, Table::kColumnTypeUInt32);
			ShowDialog("Edit", table[idx.value].ReadValue<UInt32>(uid));
			return true;
		}
	}

	return Bootstrap::View::OnEvent(source, event);
}

void ViewImpl::OnSetStyle(const GLX::Style & style)
{
	auto toolbar = style["Toolbar"];
	m_toolbar.SetStyle(toolbar);
	m_add.SetStyle(toolbar["Add"]);
	m_delete.SetStyle(toolbar["Delete"]);
	m_menu.SetStyle(toolbar["MenuButton"]);
	m_undo.SetStyle(toolbar["Undo"]);
	m_redo.SetStyle(toolbar["Redo"]);
	m_status.SetStyle(toolbar["Status"]);
	m_header.SetStyle(style["Header"]);
	m_body.SetStyle(style["Body"]);
	m_revision = kMaxUInt32;
	Update();
}

void ViewImpl::OnUpdate()
{
	// A restored view already has state for the incoming table.
	if (SetFiltered(m_table_identity, m_app.GetTableIdentity()) && m_displayed) ClearTableState();

	GLX::Activate(m_undo, m_app.CanUndo());
	GLX::Activate(m_redo, m_app.CanRedo());
	if (m_app.IsBusy())
	{
		GLX::AcquireOverlay(*this, kBusyOverlay, true, true, kBusyOverlay, ShowSpinner);
		return;
	}
	GLX::DiscardOverlay(*this, kBusyOverlay);
	auto count = m_app.GetResult()->GetNumRow();
	if (auto error = m_app.GetCSVError()) GLX::SetText(m_status, error);
	else GLX::SetText(m_status, Join(ToWString(count), L" of ", ToWString(m_app.GetTable()->GetNumRow()), L" rows"));
	GLX::Activate(m_delete, bool(m_selection));
	bool rebuild = m_revision == kMaxUInt32;
	if (!SetFiltered(m_revision, m_app.GetRevision())) return;

	const Table & table = m_app.GetResult();
	auto columns = table.GetColumns();
	rebuild = rebuild || m_column_widths.GetSize() != columns.size;
	if (!rebuild)
	{
		auto previous = m_displayed->GetColumns();
		for (UInt i = 0; i < columns.size; ++i) if (columns[i].id != previous[i].id) rebuild = true;
	}
	if (rebuild)
	{
		m_header_row.Clear();
		Map<Key32, Float32> previous;
		previous.Swap(m_column_widths);
		auto style = m_header_row.GetStyle()["Cell"];
		for (UInt i = 0; i < columns.size; ++i)
		{
			auto & column = columns[i];
			Float width = column.id == App::kUid ? 88.0f : column.type == Table::kColumnTypeStringUCS2 ? 212.0f : 160.0f;
			if (auto saved = previous.Search(column.id)) width = *saved;
			m_column_widths.Set(column.id, width);
			auto cell = GLX::AddInline(m_header_row, GLX::Init(New<GLX::Object>(), style, ColumnName(m_app, i)));
			cell->id = kTableCell;
			m_header_row.behaviour->EnableSplit(cell);
			m_header_row.SetSplitSize(cell, width);
		}
	}

	m_rows.ClearItems();
	m_displayed = table;
	for (UInt i = 0; i < columns.size; ++i)
	{
		auto cell = GLX::LookupChildAtIndex(m_header_row, i);
		if (m_app.HasFilter(i))
		{
			GLX::Acquire(cell, "Filter", GLX::kEnterAnimationNone, [cell]()
			{
				auto icon = GLX::Init(New<GLX::Object>(), cell->GetStyle()["Filter"]);
				icon->EnablePointer(false);
				GLX::EnableFloat(icon, GLX::kAlignmentRight);
				return icon;
			});
		}
		else GLX::Discard(cell, "Filter");
	}
	m_rows.SetNumItem(count);
	if (m_selection)
	{
		// Selection follows records across sorting and editing. Drop IDs outside the result.
		Map<UInt32> previous;
		previous.Swap(m_selection);
		auto & column = Data::AssumeColumn(table, App::kUid, Table::kColumnTypeUInt32);
		m_restoring_selection = true;
		for (auto & row : table)
		{
			auto uid = row.ReadValue<UInt32>(column);
			if (!previous.Search(uid)) continue;
			m_selection.Set(uid);
			m_rows.Select(row.GetIndex(), true);
			if (m_selection.GetSize() == previous.GetSize()) break;
		}
		m_restoring_selection = false;
		GLX::Activate(m_delete, bool(m_selection));
	}
	UpdateTableWidth();
}

void ViewImpl::UpdateColumnWidth(UInt column)
{
	auto cell = GLX::LookupChildAtIndex(m_header_row, column);
	Float width = m_header_row.GetSplitSize(cell);
	if (!SetFiltered(m_column_widths[m_displayed->GetColumns()[column].id], width)) return;

	for (auto & row : m_rows) SetCellWidth(GLX::LookupChildAtIndex(row, column), width);
	UpdateTableWidth();
}

void ViewImpl::UpdateTableWidth()
{
	auto coordinates = m_body.coordinates;
	auto position = m_pending_scroll ? m_pending_scroll.value : coordinates->GetView().origin;
	Float width = 0.0f;
	for (auto & column : m_column_widths) width += column.value;
	GLX::SetBounds(m_rows, "columns", { width, 0.0f });
	coordinates->SetView({ position, coordinates->GetView().size });
	m_pending_scroll.Unset();
}

} }

Reflex::Unretained<TableEditor::View> TableEditor::View::Create(App & app)
{
	return New<ViewImpl>(app);
}
