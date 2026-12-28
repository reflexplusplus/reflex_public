#pragma once

#include "countable.h"




//
//declarations

REFLEX_NS(Reflex::GLX::Detail)

class Layer;

template <class IMPL> class LayerImpl;

REFLEX_END



//
//layer

REFLEX_SET_TRAIT(Reflex::GLX::Detail::Layer, IsSingleThreadExclusive)

class Reflex::GLX::Detail::Layer :
	public Reflex::Object,
	public Countable <MakeKey32("Layer")>
{
public:

	static Layer & null;



	//types

	class Class;

	struct ObjectState : public Reflex::Object
	{
		ObjectState(GLX::Object & object) : owner(object) {}

		const AlreadyRetained <GLX::Object> owner;

		UInt8 redraw_mask = kRedrawLocal;
	};

	using Factory = Sequence <Key32,const Class*>;


	using InitSchema = FunctionPointer <Unretained<Reflex::Object>(Key32 uid)>;

	using Ctr = FunctionPointer <Unretained<Layer>(const Style &, const Reflex::Object & schema, const Data::PropertySet & properties)>;


	enum OptimisationFlags : UInt8
	{
		kOptimisationFlagNotResponsive = 1,
		kOptimisationFlagVector = 2,
	};

	

	//global

	[[nodiscard]] static Unretained <Layer> Create(const Class & cls, const Style & style, const Data::PropertySet & params);



	//data

	[[nodiscard]] REFLEX_INLINE Unretained <ObjectState> CreateState(GLX::Object & object) const
	{
		return OnCreateState(*this, object);
	}

	REFLEX_INLINE void Accommodate(ObjectState & object_data, Size & contentsize) const
	{
		OnAccommodate(*this, object_data, contentsize);
	}

	REFLEX_INLINE void Align(ObjectState & object_data, Size size, Float & contenth) const
	{
		OnAlign(*this, object_data, size, contenth);
	}

	REFLEX_INLINE Unretained <System::Renderer::Graphic> Redraw(ObjectState & object_data, Size pixelsize, UInt8 flags) const
	{
		return OnRedraw(*this, object_data, pixelsize, flags);
	}



	//info

	const UInt8 flags;



protected:

	Layer(UInt8 flags = 0) : flags(flags) {}
	
	
	FunctionPointer <Unretained<ObjectState>(const Layer & self, GLX::Object & object)> OnCreateState = [](const Layer & self, GLX::Object & owner) -> Unretained<ObjectState> { return New<ObjectState>(owner); };

	FunctionPointer <void(const Layer & self, ObjectState & object_data, Size & contentsize)> OnAccommodate = [](const Layer & self, ObjectState & object_data, Size & contentsize) {};

	FunctionPointer <void(const Layer & self, ObjectState & object_data, Size size, Float & contentheight)> OnAlign = [](const Layer & self, ObjectState & object_data, Size size, Float & contentheight) {};

	FunctionPointer <Unretained <System::Renderer::Graphic>(const Layer & self, ObjectState & object_data, Size pixelsize, UInt8 flags)> OnRedraw = 0;

};




//
//typed

template <class IMPL>
class Reflex::GLX::Detail::LayerImpl : public Layer
{
protected:

	using Layer::Layer;


	void SetOnCreateState(FunctionPointer <Unretained<ObjectState>(const IMPL & self, GLX::Object & object)> callback);

	template <class STATE> void SetOnAccommodate(FunctionPointer <void(const IMPL & self, STATE & state, Size & contentsize)> callback);

	template <class STATE> void SetOnAlign(FunctionPointer <void(const IMPL & self, STATE & state, Size size, Float & contenth)> callback);

	template <class STATE> void SetOnRedraw(FunctionPointer <Unretained<System::Renderer::Graphic>(const IMPL & self, STATE & state, Size pixelsize, UInt8 flags)> callback);

};



//
//class

class Reflex::GLX::Detail::Layer::Class : public Reflex::Detail::StaticItem <Class>
{
public:

	static Class & null;


	static const Class * Query(Key32 key, const Class * fallback = nullptr);


	Class(const CString::View & id, InitSchema initschema, Ctr ctr, bool enable = true)
		: id(id),
		initschema(initschema),
		ctr(ctr),
		enabled(enable)
	{
	}

	const CString::View id;

	const InitSchema initschema;

	const Ctr ctr;

	ConstAlreadyRetained <Reflex::Object> schema;

	bool enabled;
};




//
//impl

Reflex::Unretained <Reflex::GLX::Detail::Layer> inline Reflex::GLX::Detail::Layer::Create(const Class & cls, const Style & style, const Data::PropertySet & params)
{
	return cls.ctr(style, cls.schema, params);
}

template <class IMPL> inline void Reflex::GLX::Detail::LayerImpl<IMPL>::SetOnCreateState(FunctionPointer<Unretained<ObjectState>(const IMPL & self, GLX::Object & object)> callback)
{
	Layer::OnCreateState = Reflex::Detail::CastFunctionPointer<decltype(Layer::OnCreateState)>(callback);
}

template <class IMPL> template <class STATE> inline void Reflex::GLX::Detail::LayerImpl<IMPL>::SetOnAccommodate(FunctionPointer<void(const IMPL & self, STATE & state, Size & contentsize)> callback)
{
	static_assert(InheritsFrom<STATE, ObjectState>::value);
	Layer::OnAccommodate = Reflex::Detail::CastFunctionPointer<decltype(Layer::OnAccommodate)>(callback);
}

template <class IMPL> template <class STATE> inline void Reflex::GLX::Detail::LayerImpl<IMPL>::SetOnAlign(FunctionPointer<void(const IMPL & self, STATE & state, Size size, Float & contenth)> callback)
{
	static_assert(InheritsFrom<STATE, ObjectState>::value);
	Layer::OnAlign = Reflex::Detail::CastFunctionPointer<decltype(Layer::OnAlign)>(callback);
}

template <class IMPL> template <class STATE> inline void Reflex::GLX::Detail::LayerImpl<IMPL>::SetOnRedraw(FunctionPointer<Unretained<System::Renderer::Graphic>(const IMPL & self, STATE & state, Size pixelsize, UInt8 flags)> callback)
{
	static_assert(InheritsFrom<STATE, ObjectState>::value);
	Layer::OnRedraw = Reflex::Detail::CastFunctionPointer<decltype(Layer::OnRedraw)>(callback);
}
