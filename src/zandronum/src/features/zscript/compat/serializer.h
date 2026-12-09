// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] An inert FSerializer, so the ported types keep UZDoom's save code compiled while no save reaches it; script fields join saves through FArchive in phase 3.
#pragma once

#include <cstdint>
#include "zstring.h"

namespace zs {

struct NumericValue
{
	enum EType
	{
		NM_invalid,
		NM_signed,
		NM_unsigned,
		NM_float
	} type = NM_invalid;

	union
	{
		int64_t signedval;
		uint64_t unsignedval;
		double floatval;
	};

	bool operator !=(const NumericValue &other)
	{
		return type != other.type || signedval != other.signedval;
	}
};

struct FunctionPointerValue
{
	FString ClassName;
	FString FunctionName;
};

class FSerializer
{
public:
	int mErrors = 0;

	bool isReading() const { return false; }
	bool isWriting() const { return false; }
	bool IsRollback() const { return false; }
	bool BeginObject(const char *) { return false; }
	void EndObject() {}
	bool BeginArray(const char *) { return false; }
	void EndArray() {}
	unsigned ArraySize() { return 0; }
	const char *GetKey() { return nullptr; }

	template<class... A> FSerializer &StringPtr(A &&...) { return *this; }
	template<class... A> FSerializer &StatePointer(A &&...) { return *this; }
	template<class... A> FSerializer &Sprite(A &&...) { return *this; }
	template<class... A> FSerializer &operator()(A &&...) { return *this; }
};

inline void SerializeFunctionPointer(FSerializer &, const char *, FunctionPointerValue *&) {}

template<class T, class... A>
inline FSerializer &Serialize(FSerializer &arc, const char *, T *&, A &&...)
{
	return arc;
}

template<class... A>
inline FSerializer &Serialize(FSerializer &arc, A &&...)
{
	return arc;
}

} // namespace zs
