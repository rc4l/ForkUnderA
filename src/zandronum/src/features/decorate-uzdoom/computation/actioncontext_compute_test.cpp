// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include "features/decorate-uzdoom/computation/actioncontext_compute.h"

using namespace zx::decorateuzdoom;

TEST(ImplicitPointer, InvokerAndStateInfoWithCaseIgnored)
{
	EXPECT_EQ(kImplicitInvoker, ComputeImplicitPointer("invoker"));
	EXPECT_EQ(kImplicitInvoker, ComputeImplicitPointer("Invoker"));
	EXPECT_EQ(kImplicitStateInfo, ComputeImplicitPointer("stateinfo"));
	EXPECT_EQ(kImplicitStateInfo, ComputeImplicitPointer("StateInfo"));
}

TEST(ImplicitPointer, OtherNamesPrefixesAndNullAreNone)
{
	EXPECT_EQ(kImplicitNone, ComputeImplicitPointer("user_invoker"));
	EXPECT_EQ(kImplicitNone, ComputeImplicitPointer("invoke"));
	EXPECT_EQ(kImplicitNone, ComputeImplicitPointer("invokers"));
	EXPECT_EQ(kImplicitNone, ComputeImplicitPointer("self"));
	EXPECT_EQ(kImplicitNone, ComputeImplicitPointer(""));
	EXPECT_EQ(kImplicitNone, ComputeImplicitPointer(nullptr));
}

TEST(StateInfoField, TheTwoNumericFieldsWithCaseIgnored)
{
	EXPECT_EQ(kStateInfoStateType, ComputeStateInfoField("mStateType"));
	EXPECT_EQ(kStateInfoStateType, ComputeStateInfoField("MSTATETYPE"));
	EXPECT_EQ(kStateInfoPSPIndex, ComputeStateInfoField("mPSPIndex"));
	EXPECT_EQ(kStateInfoNone, ComputeStateInfoField("mCallingState"));
	EXPECT_EQ(kStateInfoNone, ComputeStateInfoField(nullptr));
}

TEST(StateCallType, ChainBeatsLayerAndAnActorStateIsTheRest)
{
	EXPECT_EQ(kStateCallActor, ComputeStateCallType(false, false));
	EXPECT_EQ(kStateCallPsprite, ComputeStateCallType(true, false));
	EXPECT_EQ(kStateCallChain, ComputeStateCallType(false, true));
	EXPECT_EQ(kStateCallChain, ComputeStateCallType(true, true));
	// [Doruk-Aksoy] UZDoom's EStateType numbers, which a mod compares mStateType with.
	EXPECT_EQ(0, kStateCallActor);
	EXPECT_EQ(1, kStateCallPsprite);
	EXPECT_EQ(2, kStateCallChain);
}

TEST(ContextFor, TheRunningActionsContextWhenItRunsOnSelf)
{
	int player = 0, weapon = 0, state = 0;
	const ActionContext running = { &player, &weapon, &state, kStateCallPsprite, 1000 };
	const ActionContext got = ComputeContextFor(running, &player);
	EXPECT_EQ(&weapon, got.invoker);
	EXPECT_EQ(&state, got.state);
	EXPECT_EQ(kStateCallPsprite, got.stateType);
	EXPECT_EQ(1000, got.pspIndex);
}

TEST(ContextFor, AnotherActorIsItsOwnInvokerWithNoState)
{
	int player = 0, weapon = 0, state = 0, missile = 0;
	const ActionContext running = { &player, &weapon, &state, kStateCallPsprite, 1 };
	const ActionContext got = ComputeContextFor(running, &missile);
	EXPECT_EQ(&missile, got.self);
	EXPECT_EQ(&missile, got.invoker);
	EXPECT_EQ(nullptr, got.state);
	EXPECT_EQ(kStateCallActor, got.stateType);
	EXPECT_EQ(0, got.pspIndex);
}

TEST(ContextFor, NoActionRunningAndNoSelf)
{
	const ActionContext none = { nullptr, nullptr, nullptr, kStateCallActor, 0 };
	int actor = 0;
	EXPECT_EQ(&actor, ComputeContextFor(none, &actor).invoker);
	EXPECT_EQ(nullptr, ComputeContextFor(none, nullptr).invoker);
	EXPECT_EQ(nullptr, ComputeContextFor(none, nullptr).state);
}
