// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>

#include "features/net-replication/computation/staterows_compute.h"

using namespace zx::netreplication;

namespace {

const unsigned AllLevel = (1u << LF_Count) - 1;
const unsigned AllPlayer = (1u << PF_Count) - 1;

// [rc4l] A level row with every field set apart from a default one.
LevelRow ChangedLevel()
{
	LevelRow r;
	r.gravity = 400;
	r.airControl = 1;
	r.totalMonsters = 1;
	r.killedMonsters = 2;
	r.totalItems = 3;
	r.foundItems = 4;
	r.totalSecrets = 5;
	r.foundSecrets = 6;
	return r;
}

// [rc4l] A player in the game with every other field set apart from a default one.
PlayerRow ChangedPlayer()
{
	PlayerRow r;
	r.inGame = true;
	r.health = 1;
	r.bodyHealth = 2;
	r.frags = 3;
	r.kills = 4;
	return r;
}

// [rc4l] A player in the game with the default fields.
PlayerRow InGame()
{
	PlayerRow r;
	r.inGame = true;
	return r;
}

} // namespace

TEST(StateRowsLevel, AnUnchangedLevelSendsNothing)
{
	const LevelRow row = ChangedLevel();
	EXPECT_EQ(ComputeLevelChanges(row, row), 0u);
}

TEST(StateRowsLevel, GravityOrAirControlSendsTheLimits)
{
	const LevelRow sent;
	LevelRow now;
	now.gravity = 400;
	EXPECT_EQ(ComputeLevelChanges(sent, now), unsigned(LF_Limits));
	now = sent;
	now.airControl = 1;
	EXPECT_EQ(ComputeLevelChanges(sent, now), unsigned(LF_Limits));
}

TEST(StateRowsLevel, EachChangedCountSendsItsFamily)
{
	LevelRow now = ChangedLevel();
	now.gravity = 0;
	now.airControl = 0;
	EXPECT_EQ(ComputeLevelChanges(LevelRow(), now), unsigned(LF_Counts));
	EXPECT_EQ(unsigned(LF_Counts | LF_Limits), AllLevel);
}

TEST(StateRowsLevel, TakingFamiliesCopiesThoseAlone)
{
	const LevelRow now = ChangedLevel();
	EXPECT_EQ(ComputeLevelChanges(ComputeTakeFamilies(LevelRow(), now, 0), LevelRow()), 0u);
	const LevelRow some = ComputeTakeFamilies(LevelRow(), now, LF_Limits | LF_KilledMonsters);
	EXPECT_EQ(ComputeLevelChanges(some, now), unsigned(LF_TotalMonsters | LF_TotalItems | LF_FoundItems | LF_TotalSecrets | LF_FoundSecrets));
	EXPECT_EQ(ComputeLevelChanges(ComputeTakeFamilies(LevelRow(), now, AllLevel), now), 0u);
}

TEST(StateRowsPlayer, APlayerWhoEnteredSendsEveryFamily)
{
	EXPECT_EQ(ComputePlayerChanges(PlayerRow(), InGame()), AllPlayer);
	EXPECT_EQ(ComputePlayerChanges(PlayerRow(), ChangedPlayer()), AllPlayer);
}

TEST(StateRowsPlayer, APlayerWhoLeftChangesPresenceAlone)
{
	EXPECT_EQ(ComputePlayerChanges(ChangedPlayer(), PlayerRow()), unsigned(PF_Presence));
	PlayerRow gone = ChangedPlayer();
	gone.inGame = false;
	EXPECT_EQ(ComputePlayerChanges(gone, PlayerRow()), 0u);
}

TEST(StateRowsPlayer, EachChangedFieldSendsItsFamily)
{
	const PlayerRow sent = InGame();
	EXPECT_EQ(ComputePlayerChanges(sent, sent), 0u);
	PlayerRow now = sent;
	now.health = 1;
	EXPECT_EQ(ComputePlayerChanges(sent, now), unsigned(PF_Health));
	now = sent;
	now.bodyHealth = 1;
	EXPECT_EQ(ComputePlayerChanges(sent, now), unsigned(PF_Health));
	now = ChangedPlayer();
	now.health = now.bodyHealth = 0;
	EXPECT_EQ(ComputePlayerChanges(sent, now), unsigned(PF_Frags | PF_Kills));
	EXPECT_EQ(unsigned(PF_Sent | PF_Presence), AllPlayer);
}

TEST(StateRowsPlayer, TakingFamiliesCopiesThoseAlone)
{
	const PlayerRow now = ChangedPlayer();
	EXPECT_EQ(ComputePlayerChanges(ComputeTakeFamilies(PlayerRow(), now, 0), now), AllPlayer);
	EXPECT_EQ(ComputePlayerChanges(ComputeTakeFamilies(PlayerRow(), now, PF_Presence | PF_Health), now), unsigned(PF_Frags | PF_Kills));
	EXPECT_EQ(ComputePlayerChanges(ComputeTakeFamilies(PlayerRow(), now, PF_Presence | PF_Frags | PF_Kills), now), unsigned(PF_Health));
	EXPECT_EQ(ComputePlayerChanges(ComputeTakeFamilies(PlayerRow(), now, AllPlayer), now), 0u);
}
