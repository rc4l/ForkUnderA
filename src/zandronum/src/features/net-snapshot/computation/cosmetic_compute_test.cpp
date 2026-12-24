// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "cosmetic_compute.h"
#include <gtest/gtest.h>

#include <set>
#include <string>

using namespace zx::netsnapshot;

// [Kaori-Chani] An unflagged class the classifier finds inert, spawned by an actor at events 2,
// takes a NetID as stock gave it: no flag asked for the route.
TEST(SnapshotCosmetic, AnUnflaggedInertClassStaysNetworked)
{
	EXPECT_EQ(ComputeCosRow(true, false, false, false), SNAPCOS_ROW_NONE);
	EXPECT_EQ(ComputeCosRow(true, false, false, true), SNAPCOS_ROW_NONE) << "ACS-named too";
	EXPECT_EQ(ComputeCosRow(false, false, false, false), SNAPCOS_ROW_NONE);
}

// [Kaori-Chani] A +NONETID class takes the inert row when inert and the plain copy's when not.
TEST(SnapshotCosmetic, ANoNetIDClassIsInertOrAPlainCopy)
{
	EXPECT_EQ(ComputeCosRow(true, false, true, false), SNAPCOS_ROW_INERT);
	EXPECT_EQ(ComputeCosRow(false, false, true, false), SNAPCOS_ROW_PLAIN);
}

// [Kaori-Chani] A +CLIENTSIDEONLY class loses its server copy only when inert and named by no
// ACS string, whatever +NONETID says.
TEST(SnapshotCosmetic, AClientSideClassIsGoneOrKept)
{
	EXPECT_EQ(ComputeCosRow(true, true, false, false), SNAPCOS_ROW_GONE);
	EXPECT_EQ(ComputeCosRow(true, true, true, false), SNAPCOS_ROW_GONE);
	EXPECT_EQ(ComputeCosRow(true, true, false, true), SNAPCOS_ROW_KEPT) << "ACS-named";
	EXPECT_EQ(ComputeCosRow(false, true, true, false), SNAPCOS_ROW_KEPT);
}

// [Kaori-Chani] A_Tracer's smoke from a networked tracer: its mirror makes the same smoke, so the
// server's copy would be a second one.
TEST(SnapshotCosmetic, AFixedActionOfANetworkedActorIsTheClientsAlone)
{
	EXPECT_TRUE(ComputeCosClientMakes(true, true));
}

// [Kaori-Chani] With no client copy running the action, or any other action, the server's copy is
// what the client sees, so it keeps its NetID or its event.
TEST(SnapshotCosmetic, AnythingElseStaysTheServers)
{
	EXPECT_FALSE(ComputeCosClientMakes(true, false)) << "no client copy runs the action";
	EXPECT_FALSE(ComputeCosClientMakes(false, true)) << "an action whose spawns travel";
	EXPECT_FALSE(ComputeCosClientMakes(false, false));
}

// [Kaori-Chani] Every user-variable setter is safe, the array ones as the scalar ones, and no name
// is listed twice.
TEST(SnapshotCosmetic, TheUserVariableSettersAreSafe)
{
	unsigned int count = 0;
	const char* const* names = ComputeCosSafeNames(count);
	const std::set<std::string> listed(names, names + count);
	for (const char* setter : { "A_SetUserVar", "A_SetUserVarFloat", "A_SetUserArray",
		"A_SetUserArrayFloat" })
		EXPECT_EQ(1u, listed.count(setter)) << setter;
	EXPECT_EQ((size_t)count, listed.size());
}

// [Kaori-Chani] A copy on its class's material with no uniforms is undressed, whatever that
// material is.
TEST(SnapshotCosmetic, ACopyIsDressedOffItsClassMaterialOrWithUniforms)
{
	EXPECT_EQ(0, ComputeCosDress(0, 0, false));
	EXPECT_EQ(0, ComputeCosDress(3, 3, false));
	EXPECT_EQ(SNAPCOSD_MATERIAL, ComputeCosDress(2, 3, false));
	EXPECT_EQ(SNAPCOSD_MATERIAL, ComputeCosDress(0, 3, false)) << "a script cleared it";
	EXPECT_EQ(SNAPCOSD_UNIFORMS, ComputeCosDress(3, 3, true));
	EXPECT_EQ(SNAPCOSD_MATERIAL | SNAPCOSD_UNIFORMS, ComputeCosDress(1, 0, true));
}

// [Doruk-Aksoy] An exempt copy takes no reason; otherwise the first that holds, a script's reference and index last.
TEST(SnapshotCosmetic, TheTidRuleTakesTheFirstReasonThatHolds)
{
	EXPECT_EQ(ComputeCosTidRule(true, true, true, true, true, true), SNAPCOSR_NONE);
	EXPECT_EQ(ComputeCosTidRule(false, false, false, false, false, false), SNAPCOSR_NONE);
	EXPECT_EQ(ComputeCosTidRule(false, true, true, true, true, true), SNAPCOSR_TID);
	EXPECT_EQ(ComputeCosTidRule(false, false, true, true, true, true), SNAPCOSR_SPECIAL);
	EXPECT_EQ(ComputeCosTidRule(false, false, false, true, true, true), SNAPCOSR_ARGS);
	EXPECT_EQ(ComputeCosTidRule(false, false, false, false, true, true), SNAPCOSR_REFERENCED);
	EXPECT_EQ(ComputeCosTidRule(false, false, false, false, false, true), SNAPCOSR_INDEXED);
}

// [Doruk-Aksoy] Each exemption alone passes a copy by, and a child of a refused spawner is no longer its spawner's copy.
TEST(SnapshotCosmetic, TheTidRuleExemptsClientSideChildAndPlainCopies)
{
	EXPECT_FALSE(ComputeCosTidExempt(false, false, false, false));
	EXPECT_TRUE(ComputeCosTidExempt(true, false, false, false));
	EXPECT_TRUE(ComputeCosTidExempt(false, true, false, false));
	EXPECT_FALSE(ComputeCosTidExempt(false, true, true, false));
	EXPECT_TRUE(ComputeCosTidExempt(false, false, true, true));
}

// [Doruk-Aksoy] A ref takes the NetID only for an unflushed, non-blood copy the rule does not exempt.
TEST(SnapshotCosmetic, ARefBeforeTheFlushTakesTheNetIDUnlessFlushedBloodOrExempt)
{
	EXPECT_TRUE(ComputeCosRefTakesNetID(false, false, false));
	EXPECT_FALSE(ComputeCosRefTakesNetID(true, false, false));
	EXPECT_FALSE(ComputeCosRefTakesNetID(false, true, false));
	EXPECT_FALSE(ComputeCosRefTakesNetID(false, false, true));
}
