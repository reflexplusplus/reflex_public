#pragma once

#include "../../types.h"




//
//macros

#define REFLEX_DATA_SET_STREAM_INDEX_TYPE(TYPE, INDEX) namespace Reflex::Data::Detail { template <> struct IndexType <TYPE> { typedef INDEX Type; }; }




//
//impl

REFLEX_NS(Reflex::Data::Detail)

template <class TYPE> struct IsRawPackable { static constexpr bool value = kIsRawCopyable<TYPE>; };

REFLEX_PUBLISH_TRAIT_VALUE(IsRawPackable);

template <> struct IsRawPackable <bool> { static constexpr bool value = false; };	//XCODE

template <> struct IsRawPackable <WChar> { static constexpr bool value = false; };	//variable size

template <class TYPE> struct IsRawPackable < Array <TYPE> > { static constexpr bool value = kIsRawPackable<TYPE>; };

template <class TYPE> struct IsRawPackable < ArrayRegion <TYPE> > { static constexpr bool value = kIsRawPackable<TYPE>; };

template <class TYPE> struct IsRawPackable < TRef <TYPE> > { static constexpr bool value = false; };	//XCODE


template <class TYPE> concept IsSerializable = requires(const TYPE & value, Archive & stream)
{
	value.Serialize(stream);
};

template <class TYPE> constexpr bool kIsSerializable = IsSerializable<TYPE>;

template <class TYPE> concept IsDeserializable = requires(TYPE & value, Archive::View & stream)
{
	value.Deserialize(stream);
};

template <class TYPE> constexpr bool kIsDeserializable = IsDeserializable<TYPE>;


template <class TYPE> struct IsRawSerializable
{
	static constexpr bool value = kIsRawCopyable<TYPE> && !kIsSerializable<TYPE> && !kIsDeserializable<TYPE>;
};

REFLEX_PUBLISH_TRAIT_VALUE(IsRawSerializable);

template <> struct IsRawSerializable <bool> { static constexpr bool value = false; };

template <> struct IsRawSerializable <WChar> { static constexpr bool value = false; };

template <> struct IsRawSerializable <NullType> { static constexpr bool value = false; };

template <class TYPE> struct IsRawSerializable < ArrayRegion <TYPE> > { static constexpr bool value = false; };

template <class TYPE> struct IsRawSerializable < TRef <TYPE> > { static constexpr bool value = false; };

template <class TYPE> struct IsRawSerializable <const TYPE> : IsRawSerializable<TYPE> {};

template <class TYPE, UInt SIZE> struct IsRawSerializable <TYPE[SIZE]> : IsRawSerializable<TYPE> {};

template <class TYPE, UInt SIZE> struct IsRawSerializable <const TYPE[SIZE]> : IsRawSerializable<TYPE> {};

template <class ... VARGS> struct IsRawSerializable < Tuple <VARGS...> >
{
	static constexpr bool value = kIsRawCopyable<Tuple<VARGS...>> && AndTraits<IsRawSerializable, VARGS...>::value;
};


template <class TYPE> struct IndexType { typedef UInt32 Type; };

REFLEX_END

REFLEX_DATA_SET_STREAM_INDEX_TYPE(Array<char>,UInt16);

REFLEX_DATA_SET_STREAM_INDEX_TYPE(Array<WChar>,UInt16);
