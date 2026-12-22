// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-methods/computation/methodsig_compute.h"

#include <gtest/gtest.h>

using namespace zx::decoratemethods;

TEST(MethodSignature, ReadsResultNameAndParameters)
{
	const MethodSignature s = ComputeMethodSignature("bool GiveInventory(Class<Inventory> type, int amount, bool givecheat = false)");
	ASSERT_TRUE(s.ok);
	EXPECT_EQ(kKindBool, s.result);
	EXPECT_EQ("GiveInventory", s.name);
	ASSERT_EQ(3u, s.params.size());
	EXPECT_EQ(kKindClass, s.params[0].kind);
	EXPECT_EQ("Inventory", s.params[0].typeName);
	EXPECT_EQ("type", s.params[0].name);
	EXPECT_EQ(kDefaultNone, s.params[0].defaultKind);
	EXPECT_EQ(kKindInt, s.params[1].kind);
	EXPECT_EQ(kKindBool, s.params[2].kind);
	EXPECT_EQ(kDefaultNumber, s.params[2].defaultKind);
	EXPECT_EQ(0, s.params[2].number);
}

TEST(MethodSignature, TakesTheFirstOfSeveralResults)
{
	const MethodSignature s = ComputeMethodSignature("bool, Actor TestMobjZ(bool quick = false)");
	ASSERT_TRUE(s.ok);
	EXPECT_EQ(kKindBool, s.result);
	EXPECT_EQ("TestMobjZ", s.name);
}

TEST(MethodSignature, ObjectAndClassResultsKeepTheirClass)
{
	const MethodSignature a = ComputeMethodSignature("Inventory FindInventory(class<Inventory> itemtype, bool subclass = false)");
	EXPECT_EQ(kKindObject, a.result);
	EXPECT_EQ("Inventory", a.resultType);
	const MethodSignature c = ComputeMethodSignature("class<Actor> GetReplacement(class<Actor> cls)");
	EXPECT_EQ(kKindClass, c.result);
	EXPECT_EQ("Actor", c.resultType);
	const MethodSignature v = ComputeMethodSignature("void Howl()");
	EXPECT_EQ(kKindVoid, v.result);
	EXPECT_EQ("void", v.resultType);
}

TEST(MethodSignature, AVoidParameterListIsEmpty)
{
	const MethodSignature s = ComputeMethodSignature("int GetStatNum(void)");
	ASSERT_TRUE(s.ok);
	EXPECT_TRUE(s.params.empty());
	EXPECT_TRUE(ComputeMethodSignature("Actor AimTarget()").params.empty());
}

TEST(MethodSignature, ReadsEveryDefaultKind)
{
	const MethodSignature s = ComputeMethodSignature(
		"void F(double a = 1e37, bool b = true, string c = \"x, y\", name d = 'n', Actor e = null, float f = ATTN_NORM, vector3 g = (0,0,0), int h = -1)");
	ASSERT_TRUE(s.ok);
	ASSERT_EQ(8u, s.params.size());
	EXPECT_EQ(kDefaultNumber, s.params[0].defaultKind);
	EXPECT_DOUBLE_EQ(1e37, s.params[0].number);
	EXPECT_EQ(kDefaultNumber, s.params[1].defaultKind);
	EXPECT_EQ(1, s.params[1].number);
	EXPECT_EQ(kDefaultText, s.params[2].defaultKind);
	EXPECT_EQ("x, y", s.params[2].text);
	EXPECT_EQ(kDefaultText, s.params[3].defaultKind);
	EXPECT_EQ("n", s.params[3].text);
	EXPECT_EQ(kDefaultNull, s.params[4].defaultKind);
	EXPECT_EQ(kDefaultConstant, s.params[5].defaultKind);
	EXPECT_EQ("ATTN_NORM", s.params[5].text);
	EXPECT_EQ(kDefaultOther, s.params[6].defaultKind);
	EXPECT_EQ("(0,0,0)", s.params[6].text);
	EXPECT_EQ(kDefaultNumber, s.params[7].defaultKind);
	EXPECT_EQ(-1, s.params[7].number);
}

TEST(MethodSignature, ANumberFollowedByLettersIsNoConstant)
{
	const MethodSignature s = ComputeMethodSignature("void F(int a = 3x)");
	ASSERT_TRUE(s.ok);
	EXPECT_EQ(kDefaultOther, s.params[0].defaultKind);
}

TEST(MethodSignature, MarksOutParameters)
{
	const MethodSignature s = ComputeMethodSignature("bool F(out int a, ref int b)");
	ASSERT_TRUE(s.ok);
	EXPECT_TRUE(s.params[0].out);
	EXPECT_TRUE(s.params[1].out);
	EXPECT_EQ(kKindInt, s.params[1].kind);
}

TEST(MethodSignature, RefusesBadText)
{
	EXPECT_EQ("no parameter list", ComputeMethodSignature("int NoList").error);
	EXPECT_EQ("no parameter list", ComputeMethodSignature("int F)(").error);
	EXPECT_EQ("no result type", ComputeMethodSignature("int (int a)").error);
	EXPECT_EQ("no result type", ComputeMethodSignature("F(int a)").error);
	EXPECT_EQ("no name", ComputeMethodSignature("(int a)").error);
	EXPECT_EQ("no name", ComputeMethodSignature("int *(int a)").error);
	EXPECT_EQ("a parameter has no type or name: x", ComputeMethodSignature("int F(x)").error);
	EXPECT_FALSE(ComputeMethodSignature("int F(int )").ok);
}

TEST(MethodKind, NamesEveryKind)
{
	std::string type;
	EXPECT_EQ(kKindVoid, ComputeMethodKind("void", &type));
	EXPECT_EQ(kKindInt, ComputeMethodKind(" int ", &type));
	EXPECT_EQ(kKindFloat, ComputeMethodKind("double", &type));
	EXPECT_EQ(kKindFloat, ComputeMethodKind("float", &type));
	EXPECT_EQ(kKindName, ComputeMethodKind("Name", &type));
	EXPECT_EQ(kKindString, ComputeMethodKind("String", &type));
	EXPECT_EQ(kKindSound, ComputeMethodKind("Sound", &type));
	EXPECT_EQ(kKindColor, ComputeMethodKind("color", &type));
	EXPECT_EQ(kKindStateLabel, ComputeMethodKind("statelabel", &type));
	EXPECT_EQ(kKindState, ComputeMethodKind("state", &type));
	EXPECT_EQ(kKindVector, ComputeMethodKind("vector2", &type));
	EXPECT_EQ(kKindVector, ComputeMethodKind("Vector3", &type));
	EXPECT_EQ(kKindClass, ComputeMethodKind("class<Ammo>", &type));
	EXPECT_EQ("Ammo", type);
	EXPECT_EQ(kKindClass, ComputeMethodKind("class", &type));
	EXPECT_EQ("Object", type);
	EXPECT_EQ(kKindObject, ComputeMethodKind("PlayerPawn", &type));
	EXPECT_EQ("PlayerPawn", type);
	EXPECT_EQ(kKindOther, ComputeMethodKind("uint", &type));
	EXPECT_EQ("", type);
	EXPECT_EQ(kKindOther, ComputeMethodKind("Line", nullptr));
	EXPECT_EQ(kKindObject, ComputeMethodKind("actor", nullptr));
}

TEST(MethodKind, PlainIsWhatUZDoomsParameterParserReads)
{
	for (MethodKind k : { kKindBool, kKindInt, kKindFloat, kKindName, kKindString, kKindSound, kKindColor, kKindStateLabel, kKindClass })
		EXPECT_TRUE(ComputeKindIsPlain(k)) << k;
	for (MethodKind k : { kKindVoid, kKindObject, kKindState, kKindVector, kKindOther })
		EXPECT_FALSE(ComputeKindIsPlain(k)) << k;
}

TEST(CallableFromDecorate, NeedsEveryRequiredParameterPlain)
{
	EXPECT_TRUE(ComputeCallableFromDecorate(ComputeMethodSignature("Actor Spawn(class<Actor> type, vector3 pos = (0,0,0), int replace = NO_REPLACE)")));
	EXPECT_FALSE(ComputeCallableFromDecorate(ComputeMethodSignature("double Distance3D(Actor other)")));
	EXPECT_FALSE(ComputeCallableFromDecorate(ComputeMethodSignature("bool F(out int a = 0)")));
	EXPECT_FALSE(ComputeCallableFromDecorate(ComputeMethodSignature("bad")));
}

TEST(MethodArgs, StopAtTheFirstUnreadableParameter)
{
	const MethodSignature s = ComputeMethodSignature("Actor SpawnMissileAngleZ(double z, class<Actor> type, double angle, double vz, Actor owner = null)");
	EXPECT_EQ(4u, ComputeMethodMinArgs(s));
	EXPECT_EQ(4u, ComputeMethodMaxArgs(s));
	const MethodSignature t = ComputeMethodSignature("void F(int a = 0, out int b = 0)");
	EXPECT_EQ(0u, ComputeMethodMinArgs(t));
	EXPECT_EQ(1u, ComputeMethodMaxArgs(t));
	EXPECT_EQ(0u, ComputeMethodMaxArgs(ComputeMethodSignature("void G()")));
	// [Doruk-Aksoy] A call stops passing arguments at Spawn's vector, as UZDoom's parser does.
	const MethodSignature spawn = ComputeMethodSignature("Actor Spawn(class<Actor> type, vector3 pos = (0,0,0), int replace = NO_REPLACE)");
	EXPECT_EQ(kKindObject, spawn.result);
	EXPECT_EQ(1u, ComputeMethodMaxArgs(spawn));
}

TEST(MethodArgs, WordsAreNamesStringsSoundsColoursAndClasses)
{
	const MethodSignature s = ComputeMethodSignature("void F(name a, string b, sound c, color d, class<Actor> e, int f, statelabel g)");
	for (size_t i = 0; i < 5; i++)
		EXPECT_TRUE(ComputeArgumentIsWord(s, i)) << i;
	EXPECT_FALSE(ComputeArgumentIsWord(s, 5));
	EXPECT_FALSE(ComputeArgumentIsWord(s, 6));
	EXPECT_FALSE(ComputeArgumentIsWord(s, 7));
}
