// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] FUA's DObject with what the ported ZScript code takes from UZDoom's dobject.h: its class macros, dyn_cast and Create.
#pragma once

#include <utility>
#include "dobject.h"
#include "memarena.h"

// [rc4l] UZDoom's three-argument IMPLEMENT_CLASS, which only the ported files see.
#undef IMPLEMENT_CLASS
#define IMPLEMENT_CLASS(cls, isabstract, ptrs) \
	ZS_CONSTRUCTOR_##isabstract(cls) \
	_IMP_PCLASS(cls, ZS_POINTERS_##ptrs(cls), ZS_ABSTRACT_##isabstract(cls))
#define IMPLEMENT_POINTERS_START(cls)	const size_t cls::PointerOffsets[] = {
#define IMPLEMENT_POINTER(field)		DECLARE_POINTER(field)
#define IMPLEMENT_POINTERS_END			END_POINTERS

#define ZS_POINTERS_true(cls)		cls::PointerOffsets
#define ZS_POINTERS_false(cls)		NULL
#define ZS_CONSTRUCTOR_true(cls)
#define ZS_CONSTRUCTOR_false(cls)	void cls::InPlaceConstructor(void *mem) { new((EInPlace *)mem) cls; }
#define ZS_ABSTRACT_true(cls)		NULL
#define ZS_ABSTRACT_false(cls)		cls::InPlaceConstructor

#define RUNTIME_CLASS_CASTLESS(cls)	RUNTIME_CLASS(cls)

namespace zs {

extern FMemArena ClassDataAllocator;

// [rc4l] Runs before a script's Destroy destroys an object, where the engine tells its clients of an actor; null in the headless binary.
extern void (*BeforeScriptDestroy)(DObject *obj);

template<class T> T *dyn_cast(DObject *p)
{
	if (p != nullptr && p->IsKindOf(RUNTIME_CLASS_CASTLESS(T)))
	{
		return static_cast<T *>(p);
	}
	return nullptr;
}

template<class T> const T *dyn_cast(const DObject *p)
{
	return dyn_cast<T>(const_cast<DObject *>(p));
}

// [rc4l] UZDoom's way to make a DObject; FUA's objects find their class from their C++ type, so a plain new does it.
template<typename T, typename... Args>
T *Create(Args &&...args)
{
	return new T(std::forward<Args>(args)...);
}

} // namespace zs
