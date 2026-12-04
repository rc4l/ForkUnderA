// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include <set>
#include <string>

#include "features/acs-player-fields/computation/playerfields_compute.h"

using namespace zx::playerfields;

namespace {

const Field &Named(const char *name)
{
	return ComputeFieldAt(ComputeFieldIndex(name));
}

} // namespace

TEST(PlayerFields, NamesAreFoundInAnyCaseAndUnique)
{
	EXPECT_EQ(ComputeFieldIndex("jumpz"), ComputeFieldIndex("JumpZ"));
	EXPECT_EQ(ComputeFieldIndex("CROUCHSPRITE"), 0);
	EXPECT_EQ(ComputeFieldIndex("JumpZed"), -1);
	EXPECT_EQ(ComputeFieldIndex("Jump"), -1);
	EXPECT_EQ(ComputeFieldIndex(""), -1);
	EXPECT_EQ(ComputeFieldIndex(nullptr), -1);
	std::set<std::string> seen;
	for (int i = 0; i < ComputeFieldCount(); ++i)
	{
		std::string lower = ComputeFieldAt(i).name;
		for (char &c : lower) c = char(std::tolower(static_cast<unsigned char>(c)));
		EXPECT_TRUE(seen.insert(lower).second) << lower;
		EXPECT_EQ(ComputeFieldIndex(ComputeFieldAt(i).name), i);
	}
}

// [Doruk-Aksoy] The pawn's members come first and the class's values after, which the glue's address table relies on.
TEST(PlayerFields, MembersComeBeforeTheClasssValues)
{
	EXPECT_GT(ComputeMemberFieldCount(), 0);
	EXPECT_LT(ComputeMemberFieldCount(), ComputeFieldCount());
	EXPECT_EQ(ComputeFieldIndex("EffectActors"), ComputeMemberFieldCount() - 1);
	EXPECT_EQ(ComputeFieldIndex("SoundClass"), ComputeMemberFieldCount());
	for (int i = ComputeMemberFieldCount(); i < ComputeFieldCount(); ++i)
		EXPECT_EQ(ComputeFieldAt(i).save, kSaveNone);
}

// [Doruk-Aksoy] ZScript's meta fields and the inventory bar's pointers are read-only; its plain fields are writable.
TEST(PlayerFields, AccessFollowsZScript)
{
	for (const char *name : { "Face", "InvulMode", "HealingRadiusType", "ColorRangeStart", "ColorRangeEnd", "TeleportFreezeTime",
		"Portrait", "Slot", "HexenArmor", "InvFirst", "InvSel" })
		EXPECT_FALSE(Named(name).writable) << name;
	for (const char *name : { "MaxHealth", "JumpZ", "ViewHeight", "SoundClass", "MorphWeapon", "ScoreIcon", "DamageFade", "UseRange",
		"crouchsprite", "FlechetteType", "WaterClimbSpeed", "FullHeight" })
		EXPECT_TRUE(Named(name).writable) << name;
	EXPECT_EQ(ComputeFieldIndex("PlayerFlags"), -1);
	EXPECT_EQ(Named("Slot").count, 10);
	EXPECT_EQ(Named("HexenArmor").count, 5);
	EXPECT_EQ(Named("EffectActors").count, 3);
}

TEST(PlayerFields, TextKindsAreStrings)
{
	for (Kind kind : { kName, kInventoryClass, kActorClass, kTexture, kSprite, kSoundClass, kMetaString, kMetaName })
		EXPECT_TRUE(ComputeIsText(kind));
	for (Kind kind : { kInt, kFixed, kSingle, kBool, kInventory, kMetaFixed, kMetaLowByte, kMetaHighByte })
		EXPECT_FALSE(ComputeIsText(kind));
}

TEST(PlayerFields, NumbersTakeAcsFieldsShapes)
{
	EXPECT_EQ(ComputeNumberShape(Named("MaxHealth")).kind, zx::acsfields::kFieldInt);
	EXPECT_EQ(ComputeNumberShape(Named("JumpZ")).kind, zx::acsfields::kFieldFixed);
	EXPECT_EQ(ComputeNumberShape(Named("GroundFriction")).kind, zx::acsfields::kFieldSingle);
	EXPECT_EQ(ComputeNumberShape(Named("FootstepsEnabled2")).kind, zx::acsfields::kFieldBool);
	EXPECT_TRUE(ComputeNumberShape(Named("JumpZ")).writable);
	EXPECT_FALSE(ComputeNumberShape(Named("TeleportFreezeTime")).writable);
	EXPECT_EQ(ComputeNumberShape(Named("JumpZ")).count, 1);
	const zx::acsfields::FieldShape text = ComputeNumberShape(Named("MorphWeapon"));
	EXPECT_EQ(text.kind, zx::acsfields::kFieldNone);
	EXPECT_EQ(text.count, 0);
	EXPECT_FALSE(text.writable);
}

// [Doruk-Aksoy] A netgame's client never writes, so its prediction never parts from the server.
TEST(PlayerFields, WritesNeedAWritableFieldAnIndexAndNoClient)
{
	EXPECT_TRUE(ComputeWriteAllowed(Named("JumpZ"), 0, false));
	EXPECT_FALSE(ComputeWriteAllowed(Named("JumpZ"), 0, true));
	EXPECT_FALSE(ComputeWriteAllowed(Named("JumpZ"), 1, false));
	EXPECT_FALSE(ComputeWriteAllowed(Named("JumpZ"), -1, false));
	EXPECT_TRUE(ComputeWriteAllowed(Named("EffectActors"), 2, false));
	EXPECT_FALSE(ComputeWriteAllowed(Named("Face"), 0, false));
}

// [Doruk-Aksoy] A property's own path sends its routed fields; this feature's command sends the rest.
TEST(PlayerFields, OnlyUnroutedWritableFieldsAreSentHere)
{
	EXPECT_TRUE(ComputeSends(Named("UseRange")));
	EXPECT_FALSE(ComputeSends(Named("JumpZ")));
	EXPECT_FALSE(ComputeSends(Named("SoundClass")));
	EXPECT_FALSE(ComputeSends(Named("Face")));
	EXPECT_EQ(Named("MaxHealth").route, kRouteMaxHealth);
	EXPECT_EQ(Named("ViewHeight").route, kRouteViewHeight);
	EXPECT_EQ(Named("MvType").route, kRouteMvType);
	EXPECT_EQ(Named("RejumpDelay").route, kRouteRejumpDelay);
}

TEST(PlayerFields, TheNewBlockIsReadFromItsVersionOn)
{
	EXPECT_TRUE(ComputeSavedInBlock(Named("ViewHeight"), 4565, 4565));
	EXPECT_TRUE(ComputeSavedInBlock(Named("ViewHeight"), 4570, 4565));
	EXPECT_FALSE(ComputeSavedInBlock(Named("ViewHeight"), 4564, 4565));
	EXPECT_FALSE(ComputeSavedInBlock(Named("JumpZ"), 4565, 4565));
	EXPECT_FALSE(ComputeSavedInBlock(Named("Face"), 4565, 4565));
}

// [Doruk-Aksoy] A hostile or stale command names a field the command sends, within its length.
TEST(PlayerFields, TheWireTakesOnlySentFieldsInRange)
{
	EXPECT_TRUE(ComputeWireOk(ComputeFieldIndex("UseRange"), 0));
	EXPECT_TRUE(ComputeWireOk(ComputeFieldIndex("EffectActors"), 2));
	EXPECT_FALSE(ComputeWireOk(ComputeFieldIndex("EffectActors"), 3));
	EXPECT_FALSE(ComputeWireOk(ComputeFieldIndex("UseRange"), -1));
	EXPECT_FALSE(ComputeWireOk(ComputeFieldIndex("JumpZ"), 0));
	EXPECT_FALSE(ComputeWireOk(ComputeFieldIndex("Face"), 0));
	EXPECT_FALSE(ComputeWireOk(-1, 0));
	EXPECT_FALSE(ComputeWireOk(ComputeFieldCount(), 0));
}

// [Doruk-Aksoy] A player's body counts, a corpse left behind (no player) never does, and a voodoo doll only when asked.
TEST(PlayerFields, HandlePlayerCountsBodiesAndDollsOnRequest)
{
	EXPECT_EQ(ComputeHandlePlayer(true, true, false, 3), 3);
	EXPECT_EQ(ComputeHandlePlayer(true, true, true, 0), 0);
	EXPECT_EQ(ComputeHandlePlayer(true, false, false, 3), -1);
	EXPECT_EQ(ComputeHandlePlayer(true, false, true, 3), 3);
	EXPECT_EQ(ComputeHandlePlayer(false, false, true, 3), -1);
	EXPECT_EQ(ComputeHandlePlayer(false, true, false, 3), -1);
}

// [Doruk-Aksoy] A field's place in the table is its number on the wire: a new member field goes last among the members, never between them.
TEST(PlayerFields, WireNumbersStayPut)
{
	EXPECT_EQ(ComputeFieldIndex("MorphWeapon"), 21);
	EXPECT_EQ(ComputeFieldIndex("UseRange"), 24);
	EXPECT_EQ(ComputeFieldIndex("ViewBob"), 30);
	EXPECT_EQ(ComputeFieldIndex("GroundFriction"), 38);
	EXPECT_EQ(ComputeFieldIndex("EffectActors"), 69);
	EXPECT_EQ(ComputeMemberFieldCount(), 70);
}
