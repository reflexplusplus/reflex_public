#pragma once

#include "instance.h"




//
//declarations

namespace PlateResonator
{

	class View;

}




//
//PlateResonator View

class PlateResonator::View : public Reflex::Bootstrap::View
{
public:

	static Reflex::Unretained <View> Create(Instance & instance);



protected:

	using Reflex::Bootstrap::View::View;

};
