// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include "features/decorate-uzdoom/computation/stateusage_compute.h"

using namespace zx::decorateuzdoom;

TEST(StateUse, DefaultsAsUZDoomsDefaultStateUsage)
{
	EXPECT_EQ(ComputeDefaultStateUse(false, false), kStateUseActor | kStateUseOverlay);
	EXPECT_EQ(ComputeDefaultStateUse(false, true), kStateUseActor | kStateUseOverlay | kStateUseItem);
	EXPECT_EQ(ComputeDefaultStateUse(true, false), kStateUseActor | kStateUseOverlay | kStateUseWeapon);
	// [Doruk-Aksoy] A weapon is a StateProvider too, and UZDoom's Weapon replaces Item with Weapon rather than adding it.
	EXPECT_EQ(ComputeDefaultStateUse(true, true), kStateUseActor | kStateUseOverlay | kStateUseWeapon);
}

TEST(StateUse, QualifiersCaseIgnoredAndUnknownRefused)
{
	EXPECT_EQ(ComputeStateQualifier("Actor"), kStateUseActor);
	EXPECT_EQ(ComputeStateQualifier("OVERLAY"), kStateUseOverlay);
	EXPECT_EQ(ComputeStateQualifier("weapon"), kStateUseWeapon);
	EXPECT_EQ(ComputeStateQualifier("Item"), kStateUseItem);
	EXPECT_EQ(ComputeStateQualifier("Weapons"), 0);
	EXPECT_EQ(ComputeStateQualifier("Weap"), 0);
	EXPECT_EQ(ComputeStateQualifier("Bctor"), 0);
	EXPECT_EQ(ComputeStateQualifier(""), 0);
}

TEST(StateUse, SelfAmbiguousOnlyForWeaponOrItemUse)
{
	EXPECT_FALSE(ComputeSelfAmbiguous(kStateUseActor));
	EXPECT_FALSE(ComputeSelfAmbiguous(kStateUseActor | kStateUseOverlay));
	EXPECT_TRUE(ComputeSelfAmbiguous(kStateUseWeapon));
	EXPECT_TRUE(ComputeSelfAmbiguous(kStateUseActor | kStateUseItem));
	EXPECT_FALSE(ComputeSelfAmbiguous(0));
}

TEST(StateUse, AmbiguousReadNeverTakesTheOwnersOffsetOnAnotherClass)
{
	EXPECT_EQ(ComputeAmbiguousRead(true, false), kReadDeclared);
	EXPECT_EQ(ComputeAmbiguousRead(true, true), kReadDeclared);
	EXPECT_EQ(ComputeAmbiguousRead(false, true), kReadSelfsOwn);
	EXPECT_EQ(ComputeAmbiguousRead(false, false), kReadZero);
}

TEST(StateUse, SameShapeNeedsTypeElementAndSize)
{
	EXPECT_TRUE(ComputeSameVariableShape(1, 0, 0, 1, 0, 0));
	EXPECT_FALSE(ComputeSameVariableShape(1, 0, 0, 2, 0, 0));
	EXPECT_FALSE(ComputeSameVariableShape(7, 1, 3, 7, 2, 3));
	EXPECT_FALSE(ComputeSameVariableShape(7, 1, 3, 7, 1, 4));
	EXPECT_TRUE(ComputeSameVariableShape(7, 1, 3, 7, 1, 3));
}
