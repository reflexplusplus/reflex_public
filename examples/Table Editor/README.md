# Table Editor

Edit, filter and sort a table of fruit and vegetables. Change the schema
to see how the grid and record editor adapt.

The example shows how to organise a document-based application.

- **Application and view state** — The model owns the records. The view
  saves selection, column widths and scroll position separately. It tracks
  rows by ID so edits reach the right record even after filtering.
- **Background tasks** — Workers handle sorting, filtering, file transfers
  and schema changes. The view shows progress with a busy overlay and
  restores its saved state once the first query finishes.
- **Data-driven UI** — One `Data::Table` schema drives both the grid and
  the edit form. The grid combines resizable columns with virtualised rows.
- **Undo and redo** — `Data::History` records just the changed fields for
  a row edit and lets users undo a batch deletion in one step.

[Read the implementation and build guide](Guide.md)
