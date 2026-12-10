// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>
#include "features/zscript/computation/decorateactions_compute.h"

using namespace zs;

TEST(DecorateActions, EachActionIsReadUnderItsActorWithDecoratesCodes)
{
	const std::string lump =
		"ACTOR Actor native // the base\n"
		"{\n"
		"\taction native A_Look();\n"
		"\taction native A_Chase(state melee = \"*\", state missile = \"none\", int flags = 0);\n"
		"\taction native A_Jump(int chance = 256, state label, ...);\n"
		"}\n"
		"/* a comment\n spanning lines */ACTOR \"Inventory\" : Actor native\n"
		"{\n"
		"\taction native A_FireBullets(float spread_xy, double spread_z, coerce sound s, native string t, name n, color c, class<Actor> p = \"BulletPuff\", bool b = (1|2));\n"
		"\tstates { Spawn: TNT1 A 0 A_Print(\"actor \\\"x\\\", y\") stop }\n"
		"\taction A_NotNative(int x);\n"
		"}\n";
	const std::vector<DecorateActionDecl> actions = ComputeDecorateActions(lump);
	ASSERT_EQ(actions.size(), 4u);
	EXPECT_EQ(actions[0].Class, "Actor");
	EXPECT_EQ(actions[0].Name, "A_Look");
	EXPECT_EQ(actions[0].Codes, "");
	EXPECT_EQ(actions[1].Codes, "llx");
	EXPECT_EQ(actions[2].Codes, "xL+");
	EXPECT_EQ(actions[3].Class, "Inventory");
	EXPECT_EQ(actions[3].Name, "A_FireBullets");
	EXPECT_EQ(actions[3].Codes, "YYSTTCmx");
}

TEST(DecorateActions, AnActorWordInsideALineDoesNotStartAClass)
{
	const std::vector<DecorateActionDecl> actions = ComputeDecorateActions("actor Base\n x actor Other\naction native A_X(int a, );\naction native A_Y(");
	ASSERT_EQ(actions.size(), 2u);
	EXPECT_EQ(actions[0].Class, "Base");
	EXPECT_EQ(actions[0].Codes, "X");
	EXPECT_EQ(actions[1].Codes, "");
}

TEST(DecorateActions, EachCodeTakesTheKindsDecorateReadsItAs)
{
	EXPECT_TRUE(ComputeDecorateArgFits(ScriptArg::Bool, 'X'));
	EXPECT_TRUE(ComputeDecorateArgFits(ScriptArg::Float, 'x'));
	EXPECT_TRUE(ComputeDecorateArgFits(ScriptArg::Int, 'y'));
	EXPECT_FALSE(ComputeDecorateArgFits(ScriptArg::Name, 'y'));
	EXPECT_TRUE(ComputeDecorateArgFits(ScriptArg::String, 's'));
	EXPECT_TRUE(ComputeDecorateArgFits(ScriptArg::Name, 't'));
	EXPECT_FALSE(ComputeDecorateArgFits(ScriptArg::Sound, 't'));
	EXPECT_TRUE(ComputeDecorateArgFits(ScriptArg::State, 'L'));
	EXPECT_FALSE(ComputeDecorateArgFits(ScriptArg::Int, 'l'));
	EXPECT_TRUE(ComputeDecorateArgFits(ScriptArg::Int, 'c'));
	EXPECT_FALSE(ComputeDecorateArgFits(ScriptArg::Float, 'c'));
	EXPECT_TRUE(ComputeDecorateArgFits(ScriptArg::Name, 'm'));
	EXPECT_FALSE(ComputeDecorateArgFits(ScriptArg::Other, 'm'));
	EXPECT_FALSE(ComputeDecorateArgFits(ScriptArg::Int, '+'));
}

TEST(DecorateActions, APlanFillsEachArgumentAndDefaultsTheRest)
{
	const DecorateCallPlan plan = ComputeDecorateCallPlan({ ScriptArg::StateLabel, ScriptArg::StateLabel }, false, ScriptResult::None, "llx");
	ASSERT_TRUE(plan.Ok);
	EXPECT_EQ(plan.Codes, "llx");
	EXPECT_EQ(plan.Source, (std::vector<int>{ 0, 1, -1 }));
	EXPECT_FALSE(plan.VarArgs);
}

TEST(DecorateActions, AResultOfObjectsHasAPlanOnlyFromAnActionThatHandsThemBack)
{
	EXPECT_TRUE(ComputeDecorateCallPlan({ ScriptArg::Class }, false, ScriptResult::Objects, "Mx", true).Ok);
	EXPECT_EQ(ComputeDecorateCallPlan({ ScriptArg::Class }, false, ScriptResult::Objects, "Mx").Why, "its result is objects, which FUA's action does not hand back");
	EXPECT_TRUE(ComputeActionHandsBackActors("A_FireProjectile"));
	EXPECT_TRUE(ComputeActionHandsBackActors("a_firecustommissile"));
	EXPECT_FALSE(ComputeActionHandsBackActors("A_SpawnProjectile"));
}

TEST(DecorateActions, AVarArgsPlanTakesTheFixedArgumentsAndRepeatsTheLast)
{
	const DecorateCallPlan plan = ComputeDecorateCallPlan({ ScriptArg::Int, ScriptArg::StateLabel }, true, ScriptResult::State, "xL+");
	ASSERT_TRUE(plan.Ok);
	EXPECT_EQ(plan.Codes, "xl");
	EXPECT_TRUE(plan.VarArgs);
}

TEST(DecorateActions, AnArgumentLeftOutTakesADefault)
{
	EXPECT_EQ(ComputeDecorateArgSource(-1, false, true, true, false), ArgSource::DecorateDefault);
	EXPECT_EQ(ComputeDecorateArgSource(0, false, true, true, false), ArgSource::DecorateDefault);
	EXPECT_EQ(ComputeDecorateArgSource(0, true, true, true, true), ArgSource::DecorateDefault);
	EXPECT_EQ(ComputeDecorateArgSource(0, true, true, true, false), ArgSource::Script);
	EXPECT_EQ(ComputeDecorateArgSource(0, true, false, true, true), ArgSource::Script);
	EXPECT_EQ(ComputeDecorateArgSource(0, true, true, false, true), ArgSource::Script);
	EXPECT_EQ(ComputeDecorateArgSource(1, false, false, true, false), ArgSource::ScriptDefault);
	EXPECT_EQ(ComputeDecorateArgSource(1, false, true, false, false), ArgSource::ScriptDefault);
}

TEST(DecorateActions, NoPlanWhenTheCallsDisagree)
{
	EXPECT_EQ(ComputeDecorateCallPlan({}, false, ScriptResult::Other, "").Why, "its result is neither a value, a state nor objects");
	EXPECT_EQ(ComputeDecorateCallPlan({ ScriptArg::Int }, false, ScriptResult::Value, "X+").Why, "one of them takes more arguments after its last");
	EXPECT_EQ(ComputeDecorateCallPlan({ ScriptArg::Int }, true, ScriptResult::Value, "X").Why, "one of them takes more arguments after its last");
	EXPECT_EQ(ComputeDecorateCallPlan({}, true, ScriptResult::Value, "+").Why, "one of them takes more arguments after its last");
	EXPECT_EQ(ComputeDecorateCallPlan({ ScriptArg::Int }, true, ScriptResult::Value, "xL+").Why, "one of them takes more arguments after its last");
	EXPECT_EQ(ComputeDecorateCallPlan({ ScriptArg::Int, ScriptArg::Int }, false, ScriptResult::None, "x").Why, "FUA's takes fewer arguments");
	EXPECT_EQ(ComputeDecorateCallPlan({ ScriptArg::Int }, false, ScriptResult::None, "xY").Why, "FUA's needs an argument the script's lacks");
	EXPECT_EQ(ComputeDecorateCallPlan({ ScriptArg::Int, ScriptArg::Name }, false, ScriptResult::None, "xy").Why, "argument 2 is of another kind");
}
