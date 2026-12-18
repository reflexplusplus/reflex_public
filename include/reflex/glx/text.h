#pragma once

#include "[require].h"




//
//Secondary API (Primary: SetText)

namespace Reflex::GLX
{

	class Text;

}




//
//Text

class Reflex::GLX::Text : public Reflex::Object
{
public:

	REFLEX_OBJECT(Text, Reflex::Object);

	static Text & null;



	//lifetime

	static Unretained<Text> Create(bool multi_line = false);

	static Unretained<Text> Create(WString && value, bool multi_line = false);

	static Unretained<Text> Create(const WString::View & value, bool multi_line = false);



	//content

	void ClearValue() { SetValue(WString()); }

	virtual void SetValue(WString && value) = 0;

	void SetValue(const WString::View & value) { SetValue(WString(value)); }

	virtual WString::View GetView() const = 0;



	//logical lines, excluding line endings

	virtual bool IsMultiLine() const = 0;

	virtual UInt GetNumLine() const = 0;

	virtual WString::View GetLine(UInt idx) const = 0;

	virtual UInt GetLineIndex(UInt offset) const = 0;
};

REFLEX_SET_TRAIT(Reflex::GLX::Text, IsSingleThreadExclusive);
