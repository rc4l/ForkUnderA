// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include "features/decorate-uzdoom/computation/clientside_compute.h"

using namespace zx::decorateuzdoom;

TEST(ClientSide, AClientSideActorIsNeverSaved)
{
	EXPECT_TRUE(ComputeSpawnIsTransient(false, true));
	EXPECT_TRUE(ComputeSpawnIsTransient(true, false));
	EXPECT_TRUE(ComputeSpawnIsTransient(true, true));
	EXPECT_FALSE(ComputeSpawnIsTransient(false, false));
}

TEST(ClientSide, AClientSideClassIsNeverSentByTheServer)
{
	EXPECT_TRUE(ComputeClassClientSideOnly(true, false, false));
	EXPECT_TRUE(ComputeClassClientSideOnly(true, true, true));
}

TEST(ClientSide, MinusClientSideUnderAClientSideParentIsSentAgain)
{
	EXPECT_FALSE(ComputeClassClientSideOnly(false, true, true));
	EXPECT_FALSE(ComputeClassClientSideOnly(false, true, false));
}

TEST(ClientSide, AWorldClassKeepsItsOwnClientSideOnly)
{
	EXPECT_TRUE(ComputeClassClientSideOnly(false, false, true));
	EXPECT_FALSE(ComputeClassClientSideOnly(false, false, false));
}

TEST(ClientSide, AReplacementMustMatchTheReplacedClassSide)
{
	EXPECT_TRUE(ComputeReplacementAllowed(false, false));
	EXPECT_TRUE(ComputeReplacementAllowed(true, true));
	EXPECT_FALSE(ComputeReplacementAllowed(false, true));
	EXPECT_FALSE(ComputeReplacementAllowed(true, false));
}

TEST(ClientSide, AWorldCallerNeverFindsAClientSideActor)
{
	EXPECT_TRUE(ComputeOnCallersSide(false, false));
	EXPECT_FALSE(ComputeOnCallersSide(true, false));
}

TEST(ClientSide, AClientSideCallerFindsOnlyClientSideActors)
{
	EXPECT_TRUE(ComputeOnCallersSide(true, true));
	EXPECT_FALSE(ComputeOnCallersSide(false, true));
}

TEST(ClientSide, AClientSideThingSplashesOnlyClientSideClasses)
{
	EXPECT_TRUE(ComputeSplashSpawns(false, false));
	EXPECT_TRUE(ComputeSplashSpawns(false, true));
	EXPECT_TRUE(ComputeSplashSpawns(true, true));
	EXPECT_FALSE(ComputeSplashSpawns(true, false));
}
