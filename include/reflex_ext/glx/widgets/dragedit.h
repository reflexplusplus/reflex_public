#pragma once

#include "rotaryslider.h"




//
//Addon API

namespace Reflex::GLX
{

	class DragEdit;

}




//
//DragEdit

class Reflex::GLX::DragEdit : public RotarySlider
{
public:

	REFLEX_OBJECT(GLX::DragEdit, RotarySlider);



	//lifetime

	DragEdit();

	~DragEdit();



	//setup

	void SetTextConverter(const Function <WString(Float)> & value2text, const Function <Float(WString::View)> & text2value);

	void SetSensitivity(Float factor) override;

	void SetPrecision(UInt precision);

	bool SetRange(Float min, Float max, Float step = 0.0f) override;



	//value

	bool SetValue(Float value) override;



protected:

	void OnUpdate() override;



private:

	Function <WString(Float)> m_value2text;

	Function <Float(WString::View)> m_text2value;


	Float32 m_sensitivity_factor;

};

REFLEX_SET_TRAIT(Reflex::GLX::DragEdit, IsSingleThreadExclusive);
