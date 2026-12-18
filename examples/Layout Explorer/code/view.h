#pragma once

#include "app.h"




//
//declarations

namespace LayoutExplorer
{

	class View;			// Main view. Root user interface container that responds to model notifications
}




//
//LayoutExplorer View

class LayoutExplorer::View : public Reflex::Bootstrap::View
{
public:

	static Unretained <View> Create(App & app);



protected:

	using Bootstrap::View::View;

};
