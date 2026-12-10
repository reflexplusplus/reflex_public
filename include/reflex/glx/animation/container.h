#pragma once

#include "animation.h"




//
//Primary API

namespace Reflex::GLX
{

	class AnimationContainer;

	typedef AnimationContainer ContainerAnimation [[deprecated("use AnimationContainer")]];

}




//
//AnimationContainer

class Reflex::GLX::AnimationContainer : public Animation
{
public:

	REFLEX_OBJECT(AnimationContainer, Animation);

	static AnimationContainer & null;

	

	//types
	
	using Reference = Reflex::Reference <Animation,kReferenceStrictSafeFlags>;



	//access

	void Clear();

	void Add(Animation & scene);



protected:

	//callbacks

	AnimationContainer();

	virtual void OnClear() {}


	ArrayView <Reference> GetScenes() { return m_scenes; }


	void Reset(Animation & scene) { scene.Reset(); }

	bool Process(Animation & scene, Float32 delta) { return scene.Process(delta); }


	void OnSetTarget(GLX::Object & object) override;



private:

	Array <Reference> m_scenes;

	Animation * m_first;

};

REFLEX_SET_TRAIT(Reflex::GLX::AnimationContainer, IsSingleThreadExclusive)
