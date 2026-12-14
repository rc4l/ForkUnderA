// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/net-snapshot/computation/clientscript_compute.h"

#include <gtest/gtest.h>

using zx::netsnapshot::ComputeCosScriptCall;

TEST(CosScriptCall, AConstantClientSideNameIsCosmeticWithOrWithoutAMap)
{
	EXPECT_EQ(SNAPSCRIPT_OK, ComputeCosScriptCall(true, true, true, true));
	EXPECT_EQ(SNAPSCRIPT_OK, ComputeCosScriptCall(false, false, true, true));
}

TEST(CosScriptCall, AnotherOrComputedMapFailsFirst)
{
	EXPECT_EQ(SNAPSCRIPT_OTHERMAP, ComputeCosScriptCall(true, false, true, true));
	EXPECT_EQ(SNAPSCRIPT_OTHERMAP, ComputeCosScriptCall(true, false, false, false));
}

TEST(CosScriptCall, AComputedNameFailsBeforeTheScriptIsLookedAt)
{
	EXPECT_EQ(SNAPSCRIPT_COMPUTED, ComputeCosScriptCall(true, true, false, true));
	EXPECT_EQ(SNAPSCRIPT_COMPUTED, ComputeCosScriptCall(false, false, false, false));
}

TEST(CosScriptCall, AServerScriptFails)
{
	EXPECT_EQ(SNAPSCRIPT_SERVER, ComputeCosScriptCall(true, true, true, false));
	EXPECT_EQ(SNAPSCRIPT_SERVER, ComputeCosScriptCall(false, true, true, false));
}
