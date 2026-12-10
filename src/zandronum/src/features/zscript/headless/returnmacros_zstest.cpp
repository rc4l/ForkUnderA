// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The natives' return macros hand back the value they are given, whatever the native's own variables are named.

#include <cstdint>
#include <gtest/gtest.h>
#include "dobject.h"
#include "features/zscript/vm/vm.h"

struct FState;

namespace
{
	FState *const Marker = reinterpret_cast<FState *>(uintptr_t(0x1230));

	// [rc4l] ResolveState's shape, whose variable named state the macro's own local of that name hid, so it returned garbage.
	int ReturnState(zs::VMValue *, int, zs::VMReturn *ret, int numret)
	{
		FState *state = Marker;
		ACTION_RETURN_STATE(state);
	}

	int ReturnPointer(zs::VMValue *, int, zs::VMReturn *ret, int numret)
	{
		void *state = Marker;
		ACTION_RETURN_POINTER(state);
	}

	int ReturnConstPointer(zs::VMValue *, int, zs::VMReturn *ret, int numret)
	{
		const void *state = Marker;
		ACTION_RETURN_CONST_POINTER(state);
	}

	int ReturnObject(zs::VMValue *, int, zs::VMReturn *ret, int numret)
	{
		DObject *state = reinterpret_cast<DObject *>(Marker);
		ACTION_RETURN_OBJECT(state);
	}

	void *Returned(int (*native)(zs::VMValue *, int, zs::VMReturn *, int))
	{
		void *out = nullptr;
		zs::VMReturn ret(&out);
		EXPECT_EQ(native(nullptr, 0, &ret, 1), 1);
		return out;
	}
}

TEST(ReturnMacros, AVariableNamedStateIsReturnedAsItIs)
{
	EXPECT_EQ(Returned(ReturnState), Marker);
	EXPECT_EQ(Returned(ReturnPointer), Marker);
	EXPECT_EQ(Returned(ReturnConstPointer), Marker);
	EXPECT_EQ(Returned(ReturnObject), Marker);
}

TEST(ReturnMacros, NoReturnWantedReturnsNothing)
{
	EXPECT_EQ(ReturnState(nullptr, 0, nullptr, 0), 0);
	EXPECT_EQ(ReturnPointer(nullptr, 0, nullptr, 0), 0);
	EXPECT_EQ(ReturnConstPointer(nullptr, 0, nullptr, 0), 0);
	EXPECT_EQ(ReturnObject(nullptr, 0, nullptr, 0), 0);
}
