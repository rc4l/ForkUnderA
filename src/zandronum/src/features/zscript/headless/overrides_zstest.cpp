// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] A script class's overrides of the engine virtuals are marked on its class, and running one calls the script.

#include <gtest/gtest.h>
#include <string>
#include "features/zscript/headless/harness.h"
#include "features/zscript/interface/overrides.h"
#include "features/zscript/interface/loader.h"
#include "features/zscript/compat/filesystem.h"
#include "features/zscript/vm/vm.h"
#include "dobject.h"
#include "doomerrors.h"
#include "headless.h"

namespace
{
	const char *const Script =
		"version \"4.15.1\"\n"
		"class OverrideTicker : Thinker\n{\n\toverride void Tick() { Console.Printf(\"ticked\"); }\n}\n"
		"class OverridePlain : Thinker\n{\n}\n"
		"class OverrideChild : OverrideTicker\n{\n\toverride void PostBeginPlay() { Super.PostBeginPlay(); }\n}\n"
		"class OverrideBroken : Thinker\n{\n\toverride void Tick() { int z = 0; Console.Printf(\"%d\", 1 / z); }\n}\n"
		"class OverrideCollider : Actor\n{\n\toverride bool CanCollideWith(Actor other, bool passive) { Console.Printf(\"asked %d\", passive); return passive; }\n}\n"
		"class OverrideBlock : Actor\n{\n}\n"
		"class OverrideItem : Inventory\n{\n"
		"\toverride void ModifyDamage(int damage, Name damageType, out int newdamage, bool passive, Actor inflictor, Actor source, int flags, double angle) { newdamage = damage / 2; }\n"
		"\toverride bool TryPickup(in out Actor toucher) { return false; }\n}\n"
		"class OverrideGun : Weapon\n{\n"
		"\toverride State GetAtkState(bool hold) { return Super.GetAtkState(hold); }\n"
		"\toverride bool DepleteAmmo(bool altFire, bool checkEnough, int ammouse, bool forceammouse) { return true; }\n"
		"\toverride void DoEffect() {}\n}\n"
		"class OverrideMenu : GenericMenu\n{\n"
		"\toverride bool OnInputEvent(InputEvent e) { return true; }\n"
		"\toverride bool OnUIEvent(UIEvent e) { return true; }\n}\n";

	// [rc4l] Compiles the script once per process and marks its overrides, as a load does once it builds.
	::testing::AssertionResult Started()
	{
		static int started = -1;
		static std::string output;
		if (started < 0)
		{
			started = zs_harness::Start() && zs_harness::Compile({ { "zscript.zs", Script } }, { "zscript.zs" }) == 0;
			output = zs_headless::TakeOutput();
			zs::FindScriptOverrides();
		}
		if (started == 1) return ::testing::AssertionSuccess();
		return ::testing::AssertionFailure() << output;
	}

	// [rc4l] A lump source of one library lump, for a library that lacks the engine virtuals.
	struct LibraryOnly : zs::LumpSource
	{
		std::string Text;
		int FindFullName(const char *name) const override { return std::string(name) == "zscript.zs" ? 0 : -1; }
		int Container(int lump) const override { return 0; }
		int Length(int lump) const override { return int(Text.size()); }
		void Read(int lump, void *dest) const override { memcpy(dest, Text.data(), Text.size()); }
		FString FullName(int lump) const override { return "fua_core:zscript.zs"; }
		FString ContainerName(int container) const override { return "fua_core"; }
		std::vector<int> ScriptRoots() const override { return { 0 }; }
		void Included(int lump) const override {}
	};
}

TEST(Overrides, EachClassMarksTheVirtualsItsScriptReplaces)
{
	ASSERT_TRUE(Started());
	EXPECT_EQ(PClass::FindClass("OverrideTicker")->ScriptOverrides, zs::SO_Tick);
	EXPECT_EQ(PClass::FindClass("OverridePlain")->ScriptOverrides, 0);
	EXPECT_EQ(PClass::FindClass("OverrideChild")->ScriptOverrides, zs::SO_Tick | zs::SO_PostBeginPlay);
	EXPECT_EQ(PClass::FindClass("Thinker")->ScriptOverrides, 0);
	EXPECT_EQ(PClass::FindClass("Actor")->ScriptOverrides, 0);
}

// [rc4l] trial_inventory's ModifyDamage and TryPickup overrides failed to compile: a native's VM object lacked its out flags, so no override matched it.
TEST(Overrides, AnOverrideOfANativeVirtualWithAnOutParameterIsMarked)
{
	ASSERT_TRUE(Started());
	EXPECT_EQ(PClass::FindClass("OverrideItem")->ScriptOverrides, zs::SO_InvModifyDamage | zs::SO_InvTryPickup);
}

TEST(Overrides, AWeaponsOverridesOfInventoryAndWeaponVirtualsAreMarked)
{
	ASSERT_TRUE(Started());
	EXPECT_EQ(PClass::FindClass("OverrideGun")->ScriptOverrides, zs::SO_WeapGetAtkState | zs::SO_WeapDepleteAmmo | zs::SO_InvDoEffect);
}

TEST(Overrides, AMenusOverridesOfItsInputEventsAreMarked)
{
	ASSERT_TRUE(Started());
	EXPECT_EQ(PClass::FindClass("OverrideMenu")->ScriptOverrides & (zs::SO_MenuInputEvent | zs::SO_MenuUiEvent), zs::SO_MenuInputEvent | zs::SO_MenuUiEvent);
}

TEST(Overrides, RunningOneCallsTheScript)
{
	ASSERT_TRUE(Started());
	PClass *cls = PClass::FindClass("OverrideTicker");
	EXPECT_EQ(zs::ScriptOverride(cls, zs::SO_Tick), cls->Virtuals[zs::ScriptOverride(cls, zs::SO_Tick)->VirtualIndex]);
	DObject *obj = cls->CreateNew();
	zs_headless::TakeOutput();
	zs::RunOverride(obj, zs::SO_Tick);
	EXPECT_EQ(zs_headless::TakeOutput(), "ticked\n");
	obj->Destroy();
}

TEST(Overrides, AnAbortInOneEndsTheGameWithAnError)
{
	ASSERT_TRUE(Started());
	DObject *obj = PClass::FindClass("OverrideBroken")->CreateNew();
	zs_headless::TakeOutput();
	try
	{
		zs::RunOverride(obj, zs::SO_Tick);
		ADD_FAILURE() << "the abort did not end the game";
	}
	catch (CRecoverableError &err)
	{
		EXPECT_STREQ(err.GetMessage(), "Script error in OverrideBroken");
	}
	EXPECT_NE(zs_headless::TakeOutput().find("division by zero"), std::string::npos);
	obj->Destroy();
}

TEST(Overrides, EachSideOfACollisionAsksItsOwnOverride)
{
	ASSERT_TRUE(Started());
	PClass *collider = PClass::FindClass("OverrideCollider");
	EXPECT_EQ(collider->ScriptOverrides, zs::SO_CanCollideWith);
	DObject *mover = collider->CreateNew();
	DObject *block = PClass::FindClass("OverrideBlock")->CreateNew();
	zs_headless::TakeOutput();
	EXPECT_FALSE(zs::CallCanCollideWith(mover, block));
	EXPECT_EQ(zs_headless::TakeOutput(), "asked 0\n");
	EXPECT_TRUE(zs::CallCanCollideWith(block, mover));
	EXPECT_EQ(zs_headless::TakeOutput(), "asked 1\n");
	EXPECT_TRUE(zs::CallCanCollideWith(block, block));
	EXPECT_EQ(zs_headless::TakeOutput(), "");
	mover->Destroy();
	block->Destroy();
}

TEST(Overrides, ALibraryWithoutTheVirtualsMarksNothing)
{
	ASSERT_TRUE(zs_harness::Start());
	LibraryOnly library;
	library.Text = "version \"4.15.1\"\nclass Object native\n{\n}\nclass Thinker native\n{\n}\nclass Actor : Thinker native\n{\n\tnative void BeginPlay();\n}\nclass Mine : Actor\n{\n}\n";
	const zs::LumpSource *saved = zs::GetLumpSource();
	GC::FullGC();
	zs::UnloadScripts();
	PClass::ClearRuntimeData();
	zs::SetLumpSource(&library);
	const bool loaded = zs::LoadScripts();
	zs::SetLumpSource(saved);
	ASSERT_TRUE(loaded) << zs_headless::TakeOutput();
	EXPECT_EQ(PClass::FindClass("Mine")->ScriptOverrides, 0);
	ASSERT_TRUE(zs_harness::Reload({})) << zs_headless::TakeOutput();
}
