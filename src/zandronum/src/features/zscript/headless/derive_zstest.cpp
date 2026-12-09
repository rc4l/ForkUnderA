// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] A class the engine derives from a script class, as DECORATE derives its actors, takes the script class's type, virtual table, overrides and script values; native actor classes get meta blocks.

#include <gtest/gtest.h>
#include <string>
#include "features/zscript/headless/harness.h"
#include "features/zscript/interface/overrides.h"
#include "features/zscript/core/types.h"
#include "features/zscript/vm/vm.h"
#include "dobject.h"
#include "headless.h"

namespace
{
	const char *const Script =
		"version \"4.15.1\"\n"
		"class DeriveBase : Thinker\n{\n\tString label;\n\tArray<int> list;\n"
		"\toverride void Tick() { Console.Printf(\"%s %d\", label, list.Size()); }\n}\n";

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

	// [rc4l] The class the engine makes for a DECORATE actor of the name, derived as DecoDerivedClass derives it.
	PClass *Derive(PClass *parent, const char *name)
	{
		PClass *cls = PClass::FindClass(name);
		if (cls != nullptr) return cls;
		cls = parent->CreateDerivedClass(name, parent->Size);
		cls->DeriveScriptClass(0);
		return cls;
	}
}

TEST(Derive, AClassDerivedFromAScriptClassTakesItsTypeAndVirtuals)
{
	ASSERT_TRUE(Started());
	PClass *base = PClass::FindClass("DeriveBase");
	PClass *child = Derive(base, "DeriveDecorateChild");
	ASSERT_NE(child->VMType, nullptr);
	EXPECT_EQ(child->VMType->ParentType, base->VMType);
	EXPECT_TRUE(child->Virtuals == base->Virtuals);
	EXPECT_EQ(child->ScriptOverrides, zs::SO_Tick);
	zs::PClassType *type = child->VMType;
	child->DeriveScriptClass(0);
	EXPECT_EQ(child->VMType, type);
}

TEST(Derive, ItsObjectsHoldTheirOwnScriptValues)
{
	ASSERT_TRUE(Started());
	PClass *child = Derive(PClass::FindClass("DeriveBase"), "DeriveDecorateChild");
	DObject *first = child->CreateNew();
	DObject *second = child->CreateNew();
	*(FString *)first->ScriptVar("label", nullptr) = "first";
	((TArray<int> *)first->ScriptVar("list", nullptr))->Push(5);
	zs_headless::TakeOutput();
	zs::RunOverride(first, zs::SO_Tick);
	zs::RunOverride(second, zs::SO_Tick);
	EXPECT_EQ(zs_headless::TakeOutput(), "first 1\n 0\n");
	first->Destroy();
	second->Destroy();
	GC::FullGC();
}

TEST(Derive, AClassWithoutAScriptParentStaysOutOfScripts)
{
	ASSERT_TRUE(Started());
	PClass *plain = nullptr;
	for (unsigned i = 0; i < PClass::m_Types.Size() && plain == nullptr; i++)
	{
		if (PClass::m_Types[i]->VMType == nullptr && PClass::m_Types[i]->Size != ~0u) plain = PClass::m_Types[i];
	}
	ASSERT_NE(plain, nullptr);
	PClass *child = PClass::FindClass("DeriveUnscripted");
	if (child == nullptr) child = plain->CreateDerivedClass("DeriveUnscripted", plain->Size);
	child->DeriveScriptClass(0);
	EXPECT_EQ(child->VMType, nullptr);
}

TEST(Derive, NativeActorClassesGetTheirMetaBlocks)
{
	ASSERT_TRUE(Started());
	PClass *actor = PClass::FindClass("Actor");
	ASSERT_GT(actor->MetaSize, 0u);
	ASSERT_NE(actor->ScriptMeta, nullptr);
	auto field = zs::dyn_cast<zs::PField>(actor->FindSymbol("Obituary", false));
	ASSERT_NE(field, nullptr);
	EXPECT_STREQ(((FString *)(actor->ScriptMeta + field->Offset))->GetChars(), "");
}
