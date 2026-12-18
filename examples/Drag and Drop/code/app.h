#pragma once

#include "reflex_ext.h"




//
//declarations

namespace DragAndDrop
{
	
	using namespace Reflex;

	class App;

	extern Output output;
	
}




//
//Drag & Drop Demo App

class DragAndDrop::App : public Reflex::Bootstrap::App
{
public:

	static constexpr WString::View kFileExt = L"dragdropdemo";



	//ctr for abstract class

	static Unretained <App> Create();



	//put your app interface here



protected:

	using Bootstrap::App::App;

};
