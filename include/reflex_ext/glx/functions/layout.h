#pragma once

#include "reflex/glx.h"




//
//Experimental API

namespace Reflex::GLX
{

	void SetOnUpdate(Object & object, Key32 delegate_id, const Function <void()> & callback);

	void UnsetOnUpdate(Object & object, Key32 delegate_id);


	void SetOnAlign(Object & object, const Function <void(Object & object, bool isresponsive, Float & contenth, Detail::LayoutModel::AlignFn std_align)> & callback);

}




//
//impl

inline void Reflex::GLX::UnsetOnUpdate(Object & object, Key32 delegate_id)
{
	object.ClearDelegate(Reflex::Detail::MergeHashes(delegate_id.value, K32("OnUpdate")));
}
