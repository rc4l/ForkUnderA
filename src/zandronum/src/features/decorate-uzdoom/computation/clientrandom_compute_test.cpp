// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-uzdoom/computation/clientrandom_compute.h"

#include <gtest/gtest.h>

using namespace zx::decorateuzdoom;

namespace {

void ExpectFunction(const char *name, RandomKind kind, bool client)
{
	const RandomFunction f = ComputeRandomFunction(name);
	EXPECT_EQ(f.kind, kind) << name;
	EXPECT_EQ(f.client, client) << name;
}

} // namespace

TEST(ClientRandom, EachPlaysimFunctionHasItsClientTwin)
{
	ExpectFunction("random", kRandomInt, false);
	ExpectFunction("frandom", kRandomFloat, false);
	ExpectFunction("random2", kRandom2, false);
	ExpectFunction("randompick", kRandomPick, false);
	ExpectFunction("frandompick", kRandomFloatPick, false);
	ExpectFunction("crandom", kRandomInt, true);
	ExpectFunction("cfrandom", kRandomFloat, true);
	ExpectFunction("crandom2", kRandom2, true);
	ExpectFunction("crandompick", kRandomPick, true);
	ExpectFunction("cfrandompick", kRandomFloatPick, true);
}

TEST(ClientRandom, NamesMatchRegardlessOfCaseAndOnlyWhole)
{
	ExpectFunction("CRandom", kRandomInt, true);
	ExpectFunction("CFRANDOMPICK", kRandomFloatPick, true);
	ExpectFunction("crandomx", kRandomNone, false);
	ExpectFunction("crand", kRandomNone, false);
	ExpectFunction("", kRandomNone, false);
	ExpectFunction(nullptr, kRandomNone, false);
}

TEST(ClientRandom, OnlyAPlaysimStreamDrawsOnDoomsTableUnderOldRandom)
{
	EXPECT_TRUE(ComputeDrawsOnDoomTable(true, false));
	EXPECT_FALSE(ComputeDrawsOnDoomTable(true, true));
	EXPECT_FALSE(ComputeDrawsOnDoomTable(false, false));
	EXPECT_FALSE(ComputeDrawsOnDoomTable(false, true));
}
