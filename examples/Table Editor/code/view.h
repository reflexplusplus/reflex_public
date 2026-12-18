#pragma once

#include "app.h"




//
//View

namespace TableEditor
{

	class View : public Bootstrap::View
	{
	public:

		static Unretained <View> Create(App & app);



	protected:

		using Bootstrap::View::View;

	};

}

REFLEX_SET_TRAIT(TableEditor::View,IsAbstract);
