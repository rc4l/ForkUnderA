// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/acs-argcount/computation/acsargcount_compute.h"

#include <cstring>
#include <gtest/gtest.h>

using namespace zx::acsargcount;

namespace {

// [Doruk-Aksoy] How many arguments a call must pass to the function, or 0 when it checks every one it reads.
int Needed(int funcIndex)
{
	const FunctionArgs *entry = ComputeFunctionArgs(funcIndex);
	return entry != nullptr ? entry->needed : 0;
}

} // namespace

TEST(AcsArgCount, SpawnForcedNeedsItsClassAndPositionButNotItsTidOrAngle)
{
	const FunctionArgs *shortCall = ComputeShortCall(36, 3);
	ASSERT_NE(shortCall, nullptr);
	EXPECT_EQ(shortCall->needed, 4);
	EXPECT_STREQ(shortCall->name, "SpawnForced");
	EXPECT_EQ(ComputeShortCall(36, 4), nullptr);
	EXPECT_EQ(ComputeShortCall(36, 5), nullptr);
	EXPECT_EQ(ComputeShortCall(36, 6), nullptr);
}

TEST(AcsArgCount, CompatNoAcsArgCheckLetsAShortCallThrough)
{
	EXPECT_NE(ComputeShortCall(36, 3, false), nullptr);
	EXPECT_EQ(ComputeShortCall(36, 3, true), nullptr);
	EXPECT_EQ(ComputeShortCall(36, 0, true), nullptr);
}

TEST(AcsArgCount, SpawnSpotForcedTakesTheTwoArgumentsBccLetsAScriptPass)
{
	// [Doruk-Aksoy] Upstream needs 4 and 3, but BCC declares the TID and angle optional, as DnD is compiled.
	EXPECT_EQ(Needed(20), 2);
	EXPECT_EQ(Needed(21), 2);
	EXPECT_NE(ComputeShortCall(20, 1), nullptr);
	EXPECT_EQ(ComputeShortCall(20, 2), nullptr);
	EXPECT_EQ(ComputeShortCall(21, 2), nullptr);
}

TEST(AcsArgCount, NamedScriptFunctionsNeedOnlyTheName)
{
	for (int index = 39; index <= 45; index++)
	{
		EXPECT_EQ(Needed(index), 1) << index;
		EXPECT_NE(ComputeShortCall(index, 0), nullptr) << index;
		EXPECT_EQ(ComputeShortCall(index, 1), nullptr) << index;
	}
}

TEST(AcsArgCount, ZandronumFunctionsNeedTheirDeclaredMinimum)
{
	EXPECT_EQ(Needed(106), 2);   // [Doruk-Aksoy] ForceToSpectate, zspecial.acs's KickFromGame
	EXPECT_EQ(Needed(162), 3);   // [Doruk-Aksoy] LumpReadArray's four forms, which ACC builds in
	EXPECT_EQ(Needed(165), 3);
	EXPECT_EQ(Needed(177), 2);   // [Doruk-Aksoy] GetPlayerCountry
	EXPECT_EQ(Needed(185), 2);   // [Doruk-Aksoy] IsPlayerContestingControlPoint
}

TEST(AcsArgCount, FunctionsThatCheckEveryArgumentAreNeverShort)
{
	// [Doruk-Aksoy] UniqueTID, SetHUDClipRect, SetHUDWrapWidth, GetWeapon, ResetMap, GetMapPosition, AddBot and a shader function.
	const int indices[] = { 46, 51, 52, 69, 100, 151, 168, 24000 };
	for (int index : indices)
	{
		EXPECT_EQ(ComputeFunctionArgs(index), nullptr) << index;
		EXPECT_EQ(ComputeShortCall(index, 0), nullptr) << index;
	}
}

TEST(AcsArgCount, IndicesNoFunctionHoldsAreNeverShort)
{
	const int indices[] = { -1, 0, 255, 256, 302, 19619, 19622, 23999, 24255, 24256, 30000 };
	for (int index : indices) EXPECT_EQ(ComputeShortCall(index, 0), nullptr) << index;
}

// [Doruk-Aksoy] UZDoom's MIN_ARG_COUNT for the functions features/acs-parity ports, GetLineX and GetLineY past the direct range.
TEST(AcsArgCount, UZDoomParityFunctionsNeedUZDoomsMinimum)
{
	EXPECT_EQ(Needed(93), 2);    // [Doruk-Aksoy] GetMaxInventory
	EXPECT_EQ(Needed(94), 2);    // [Doruk-Aksoy] SetSectorDamage
	EXPECT_EQ(Needed(95), 3);    // [Doruk-Aksoy] SetSectorTerrain
	EXPECT_EQ(Needed(96), 1);    // [Doruk-Aksoy] SpawnParticle
	EXPECT_EQ(Needed(98), 3);    // [Doruk-Aksoy] CheckProximity
	EXPECT_EQ(Needed(201), 6);   // [Doruk-Aksoy] DamageActor
	EXPECT_EQ(Needed(202), 3);   // [Doruk-Aksoy] SetActorFlag
	EXPECT_EQ(Needed(203), 2);   // [Doruk-Aksoy] SetTranslation
	EXPECT_EQ(Needed(212), 2);   // [Doruk-Aksoy] GetSectorHealth
	EXPECT_EQ(Needed(213), 1);   // [Doruk-Aksoy] GetLineHealth
	EXPECT_EQ(Needed(215), 2);   // [Doruk-Aksoy] GetNetID
	EXPECT_EQ(Needed(300), 3);   // [Doruk-Aksoy] GetLineX
	EXPECT_EQ(Needed(301), 3);   // [Doruk-Aksoy] GetLineY
	EXPECT_EQ(Needed(400), 6);   // [Doruk-Aksoy] SetSectorGlow
	EXPECT_EQ(Needed(401), 2);   // [Doruk-Aksoy] SetFogDensity
}

// [Doruk-Aksoy] features/level-geometry: every index, coordinate and property is needed, the wall kind, room and climb are not.
TEST(AcsArgCount, GeometryFunctionsNeedTheirArguments)
{
	const int needs[] = { 1, 2, 3, 4, 2, 2, 1, 1, 3, 2, 4, 1, 1, 2, 2, 5, 3, 0, 0, 0, 2, 3, 1 };
	for (int i = 0; i < 23; i++)
		EXPECT_EQ(Needed(24170 + i), needs[i]) << 24170 + i;
}

// [Doruk-Aksoy] features/acs-handles: each handle function reads its handle, and fua_HandlePointer its pointer too.
TEST(AcsArgCount, HandleFunctionsNeedTheirArguments)
{
	EXPECT_EQ(Needed(24020), 1);
	EXPECT_EQ(Needed(24021), 1);
	EXPECT_EQ(Needed(24022), 2);
	EXPECT_EQ(Needed(24023), 1);
	EXPECT_EQ(Needed(24024), 0);
	EXPECT_EQ(Needed(24025), 1);   // [Doruk-Aksoy] fua_HandlePlayer
	EXPECT_EQ(Needed(24026), 2);   // [Doruk-Aksoy] fua_HandleMatches
	EXPECT_EQ(Needed(24160), 3);   // [Doruk-Aksoy] fua_SetPointer
	EXPECT_EQ(Needed(24030), 2);   // [Doruk-Aksoy] fua_GetField
	EXPECT_EQ(Needed(24031), 3);   // [Doruk-Aksoy] fua_SetField
	EXPECT_EQ(Needed(24032), 3);   // [Doruk-Aksoy] fua_SetActorData
	EXPECT_EQ(Needed(24035), 1);   // [Doruk-Aksoy] fua_ClearActorData
	EXPECT_EQ(Needed(24040), 0);   // [Doruk-Aksoy] fua_QueryCreate
	EXPECT_EQ(Needed(24043), 2);   // [Doruk-Aksoy] fua_QueryFilter
	EXPECT_EQ(Needed(24045), 5);   // [Doruk-Aksoy] fua_FindActors
	EXPECT_EQ(Needed(24046), 2);   // [Doruk-Aksoy] fua_FindActorsOfClass
	EXPECT_EQ(Needed(24048), 1);   // [Doruk-Aksoy] fua_FoundCount
	EXPECT_EQ(Needed(24049), 1);   // [Doruk-Aksoy] fua_FoundTotal
	EXPECT_EQ(Needed(24050), 0);   // [Doruk-Aksoy] fua_TracerCreate
	EXPECT_EQ(Needed(24053), 3);   // [Doruk-Aksoy] fua_TraceRule
	EXPECT_EQ(Needed(24054), 2);   // [Doruk-Aksoy] fua_TraceCallback
	EXPECT_EQ(Needed(24055), 5);   // [Doruk-Aksoy] fua_LineTrace
	EXPECT_EQ(Needed(24056), 8);   // [Doruk-Aksoy] fua_Trace
	EXPECT_EQ(Needed(24058), 2);   // [Doruk-Aksoy] fua_TraceResult
	EXPECT_EQ(Needed(24061), 2);   // [Doruk-Aksoy] fua_SectorInfo
	EXPECT_EQ(Needed(24062), 2);   // [Doruk-Aksoy] fua_TracerSize
	EXPECT_EQ(Needed(24080), 1);   // [Doruk-Aksoy] fua_SetHudHidden
	EXPECT_EQ(Needed(24090), 2);   // [MGOOOOOO] fua_BurrowProbe
	EXPECT_EQ(Needed(24091), 2);   // [MGOOOOOO] fua_BurrowTexture
	EXPECT_EQ(Needed(24092), 1);   // [MGOOOOOO] fua_BurrowAbort
	EXPECT_EQ(Needed(24100), 2);   // [MGOOOOOO] fua_Stick
	EXPECT_EQ(Needed(24101), 1);   // [MGOOOOOO] fua_Unstick
	EXPECT_EQ(Needed(24102), 1);   // [MGOOOOOO] fua_StickHost
	EXPECT_EQ(Needed(24103), 2);   // [MGOOOOOO] fua_StickInfo
	EXPECT_EQ(Needed(24110), 1);   // [Doruk-Aksoy] CheckSolidFooting
	EXPECT_EQ(Needed(24111), 0);   // [Doruk-Aksoy] GetNetworkState
	EXPECT_EQ(Needed(24113), 0);   // [Doruk-Aksoy] UnlaggedRestore reads none
	EXPECT_EQ(Needed(24116), 3);   // [Doruk-Aksoy] VelIntercept
	EXPECT_EQ(Needed(24130), 0);   // [Doruk-Aksoy] fua_KeyEventCount reads none
	EXPECT_EQ(Needed(24131), 2);   // [Doruk-Aksoy] fua_KeyEvent
	EXPECT_EQ(Needed(24132), 1);   // [Doruk-Aksoy] fua_KeyHeld
	EXPECT_EQ(Needed(24133), 1);   // [Doruk-Aksoy] fua_CaptureKeys
	EXPECT_EQ(Needed(24134), 2);   // [Doruk-Aksoy] fua_CaptureKey
	EXPECT_EQ(Needed(24135), 1);   // [Doruk-Aksoy] fua_KeyName
	EXPECT_EQ(Needed(24136), 1);   // [Doruk-Aksoy] fua_KeyFromName
	EXPECT_EQ(Needed(24137), 1);   // [Doruk-Aksoy] fua_KeyForCommand, its nth optional
	EXPECT_EQ(Needed(24138), 1);   // [Doruk-Aksoy] fua_SetUiMode
	EXPECT_EQ(Needed(24139), 1);   // [Doruk-Aksoy] fua_UiCursor
	EXPECT_EQ(Needed(24140), 3);   // [Doruk-Aksoy] fua_SetUiCursorFrame
	EXPECT_EQ(Needed(24141), 4);   // [Doruk-Aksoy] fua_SetUiCursor
	EXPECT_EQ(Needed(24142), 1);   // [Doruk-Aksoy] fua_GetActorMove
	EXPECT_EQ(Needed(24143), 1);   // [Doruk-Aksoy] fua_GetActorMoveTic
	EXPECT_EQ(Needed(24144), 1);   // [Doruk-Aksoy] fua_InterruptActorMove, its state optional
	EXPECT_EQ(Needed(24223), 2);   // [Doruk-Aksoy] fua_HoldActor, its pose optional
	EXPECT_EQ(Needed(24224), 1);   // [Doruk-Aksoy] fua_GetActorHold
	EXPECT_EQ(Needed(24225), 2);   // [Doruk-Aksoy] fua_GetStateSprite
	EXPECT_EQ(Needed(24226), 2);   // [Doruk-Aksoy] fua_GetStateFrame
	EXPECT_EQ(Needed(24145), 0);   // [Doruk-Aksoy] fua_ActivatorRef reads none
	EXPECT_EQ(Needed(24146), 1);   // [Doruk-Aksoy] fua_IsRef
	EXPECT_EQ(Needed(24013), 3);   // [Doruk-Aksoy] fua_InterceptTime
	EXPECT_EQ(Needed(24014), 4);   // [Doruk-Aksoy] fua_SpawnIntercept
	EXPECT_EQ(Needed(24015), 1);   // [Doruk-Aksoy] fua_GetActorMotion, its channel optional
	EXPECT_EQ(Needed(24120), 2);   // [Doruk-Aksoy] fua_SetAnimSpeed, its id and flags optional
	EXPECT_EQ(Needed(24121), 1);   // [Doruk-Aksoy] fua_GetAnimSpeed
	EXPECT_EQ(Needed(24122), 2);   // [Doruk-Aksoy] fua_SetMinAnimTics
	EXPECT_EQ(Needed(24123), 1);   // [Doruk-Aksoy] fua_GetMinAnimTics
}

TEST(AcsArgCount, ZDaemonsGetTeamScoreIsFoundPastTheDirectRange)
{
	const FunctionArgs *shortCall = ComputeShortCall(19620, 0);
	ASSERT_NE(shortCall, nullptr);
	EXPECT_EQ(shortCall->needed, 1);
	EXPECT_STREQ(shortCall->name, "GetTeamScore");
	EXPECT_EQ(ComputeShortCall(19620, 1), nullptr);
}

TEST(AcsArgCount, ZDaemonsSetTeamScoreTakesATeamAndAScore)
{
	const FunctionArgs *shortCall = ComputeShortCall(19621, 1);
	ASSERT_NE(shortCall, nullptr);
	EXPECT_STREQ(shortCall->name, "SetTeamScore");
	EXPECT_EQ(ComputeShortCall(19621, 2), nullptr);
}

TEST(AcsArgCount, TableAscendsAndEveryEntryIsFoundAndJudgedAtItsCount)
{
	ASSERT_GT(kFunctionArgsCount, 0);
	for (int i = 0; i < kFunctionArgsCount; i++)
	{
		const FunctionArgs &entry = kFunctionArgs[i];
		if (i > 0) EXPECT_LT(kFunctionArgs[i - 1].index, entry.index) << entry.name;
		// [Doruk-Aksoy] QuakeEx's 8 is the most any function needs.
		EXPECT_GE(entry.needed, 1) << entry.name;
		EXPECT_LE(entry.needed, 8) << entry.name;
		ASSERT_NE(entry.name, nullptr);
		EXPECT_GT(std::strlen(entry.name), 0u);
		EXPECT_EQ(ComputeFunctionArgs(entry.index), &entry) << entry.name;
		EXPECT_EQ(ComputeShortCall(entry.index, entry.needed - 1), &entry) << entry.name;
		EXPECT_EQ(ComputeShortCall(entry.index, entry.needed), nullptr) << entry.name;
	}
}
