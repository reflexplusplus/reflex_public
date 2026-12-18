# Table Editor

Table Editor shows how to build a data-driven Reflex++ application around
`Data::Table`. The example starts with 100 fruit and vegetable records and
uses the table schema to build both the grid and the record editor.

## What this example demonstrates

- **Application model and view.** The [App interface](code/app.h) separates
  document operations from the UI. Follow an edit from the view into the
  model, then back through `Notify()` and `OnUpdate()`.
- **Table layout in GLX.** The [view](code/view.cpp) combines a resizable
  `GLX::Split` header with virtualised rows, synchronised scrolling,
  inline cell editing and column context menus.
- **Dialogs and keyboard focus.** The [dialogs](code/dialog.cpp) share a
  base class for focus, Tab navigation, Enter and Escape. The record form
  builds its fields from the schema and returns focus to an invalid field.
- **Queries and background work.** The [model](code/app.cpp) combines
  case-insensitive substring searches on text with exact matches on numbers
  and keys. A worker builds a separate result table while the view displays
  a busy overlay.
- **Granular undo and redo.** [Edit history](#edit-history) shows how to
  record only the changed fields in a row and undo a batch deletion in
  one step.
- **Persistent view state.** Selection follows row UIDs and widths follow
  column IDs. The view restores both, along with the scroll position, once
  the first query finishes.

## Build and run

With the Reflex++ CLI and SDK installed, run `reflex generate` from this
directory. On Windows, open `projects/windows/Table Editor.sln` in Visual Studio
and build **Debug | x64**. To launch from PowerShell, run

```powershell
& '.\output\windows\Debug\x64\Table Editor\Table Editor.exe' --terminate-on-assert
```

See [build instructions](build_instructions.txt) for the CMake alternative.

## Edit the schema

Choose **Edit Schema** to edit the PropertySheet definition. For example,
add this entry to the `structure` array to give each record a supplier.

```text
{ uid: supplier; type: CString; }
```

Keep the `uid` column as `UInt32`. Column IDs must be unique. The other
supported types are `Int32`, `Float32`, `Key32` (a label), `CString` (ASCII)
and `WString` (UCS-2). Reordering columns preserves values by ID. Removing or
renaming a column drops its old values. Changing a type requires a new ID.
Applying a schema clears filters.

## Save and exchange data

**Save** and **Open** preserve the schema, labels, typed values, row order
and active filters in the native `.table` format. The view also saves the
selected records, column widths and horizontal and vertical scroll positions.
Reset and Open start a new undo history.

Sorting changes row positions but preserves selection by UID. Filtering a
record out of the result removes it from the selection, so a batch deletion
only affects records in the current result.

**Export CSV** writes the complete source table, including `uid` and rows
hidden by filters. It writes labels for `Key32` values and UTF-8 for
`WString` values.

**Import CSV** replaces the table. Use a comma-separated ASCII file with
1–254 named columns and the same field count in every record. The first
record supplies the headers. Quote fields containing commas, quotes or line
breaks and double any quotes inside a quoted field.

Each imported column becomes a `CString`, including numbers. Each CSV import
starts a new table with UIDs beginning at 1 and renames an incoming `uid` to `csv_uid`
or a numbered alternative. Use `.table` to round-trip column types, row
identities or non-ASCII text.

## How the example works

- [app.h](code/app.h) defines the interface between the model and the view.
  [app.cpp](code/app.cpp) owns the source table and publishes a separate
  result for display. Edits and deletions use UIDs so filtered row positions
  always refer back to the correct records.
  The result revision changes after each query. The table identity changes
  when the dataset is replaced. Importing a CSV, undoing an import or redoing
  it clears selection, scroll position and column widths. Schema edits keep
  the same identity so matching rows and columns retain their view state.
- [view.cpp](code/view.cpp) combines a resizable `GLX::Split` header with a
  `GLX::VirtualList` and synchronised scrolling. `OnUpdate` shows a busy overlay
  while a worker runs and updates the rows when the result revision changes.
  `OnStoreState` saves selection by row UID and widths by column ID.
  `OnRestoreState` reads the view state before the first query may have
  finished. The view reapplies it once the result and scroll range are ready.
- [dialog.cpp](code/dialog.cpp) implements the filter, schema and record
  dialogs behind `CreateDialog`. Each applies its styles in `OnSetStyle`.
  Adding and editing a record share the same form.
- [csv.cpp](code/csv.cpp) reads and writes quoted CSV records. File transfers,
  sorting, filtering and schema migration run on background workers.
- [styles.glx](resources/styles.glx) defines the table and toolbar. It includes
  [dialog.glx](resources/dialog.glx) for shared controls and the three dialogs.
  Their rounded background is defined in `Dialog > Base`.

## Edit history

In [app.cpp](code/app.cpp), `SubmitHistory` commits a `Key32` action ID and
two binary payloads to `Data::History`. `OnRestoreHistory` selects one payload
and dispatches by action. Replay updates the source table and runs the query
again without committing another edit.

| Action | Undo data | Redo data |
| --- | --- | --- |
| Edit cell or row | Row UID and changed column IDs with old values | Row UID and changed column IDs with new values |
| Add record | New UID | Record and position |
| Delete selection | Deleted records and their source positions | Deleted UIDs |
| Sort | Previous UID order | New UID order |
| Change schema or import CSV | Previous schema and table | Replacement schema and table |

Cell values use their native bits or string contents, so display rounding
doesn't affect undo. A batch deletion is one edit. Sort history keeps the
exact order of tied values. Filtering leaves history untouched.

Only operations that can replace the entire document use full snapshots.
If one edit exceeds the 16 MiB history budget, the viewer keeps the change
and clears history. Saving a document writes the current schema and table
independently of the undo stack.
