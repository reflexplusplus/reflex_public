#pragma once

#include "app.h"

namespace TableEditor
{
	Unretained<GLX::Object> CreateDialog(App & app, Key32 type, UInt32 target = 0);

	// Shared by the record form and the inline cell editor.
	WString CellText(const App & app, const Data::Table::ConstRowCursor & row, const Data::Table::ColumnInfo & column);
	WString ColumnName(const App & app, UInt column);
	WString::View Validate(Data::Table::ColumnType type, WString::View text);
}
