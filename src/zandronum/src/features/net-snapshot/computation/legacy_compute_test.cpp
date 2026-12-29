// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>
#include "legacy_compute.h"

using namespace zx::netsnapshot;

// [Doruk-Aksoy] A drop that stops in the tic it spawns was never carried, so its client copy is told its frame as stock tells it.
TEST(SnapshotLegacy, AnUncarriedActorWhoseSpawnWentLegacyIsToldItsAnimation)
{
	EXPECT_TRUE(ComputeAnimGoesBeforeCarry(true, false));
}

// [Doruk-Aksoy] Once a capture carried it, its mirror shows the animation and the command stays suppressed.
TEST(SnapshotLegacy, ACarriedActorsAnimationStaysSuppressed)
{
	EXPECT_FALSE(ComputeAnimGoesBeforeCarry(true, true));
}

// [Doruk-Aksoy] At level 3 the client has no copy to tell, so nothing goes whether carried or not.
TEST(SnapshotLegacy, AnActorWhoseSpawnWasSuppressedIsToldNothing)
{
	EXPECT_FALSE(ComputeAnimGoesBeforeCarry(false, false));
	EXPECT_FALSE(ComputeAnimGoesBeforeCarry(false, true));
}


// [Doruk-Aksoy] A rocket fired point-blank dies before any capture carries it, so its client explodes it and played the sound the server also sent, twice as loud.
TEST(SnapshotLegacy, AnActorToldItsAnimationPlaysItsOwnSounds)
{
	EXPECT_FALSE(ComputeSoundsGoAsEvents(true, true, false));
}

// [Doruk-Aksoy] Once its animation goes in the snapshot, its sounds go as events.
TEST(SnapshotLegacy, ACarriedActorsSoundsGoAsEvents)
{
	EXPECT_TRUE(ComputeSoundsGoAsEvents(true, true, true));
}

// [Doruk-Aksoy] Sound events off, or an actor with no net id, leaves stock's sends.
TEST(SnapshotLegacy, NoEventsOffOrWithoutANetID)
{
	EXPECT_FALSE(ComputeSoundsGoAsEvents(false, true, true));
	EXPECT_FALSE(ComputeSoundsGoAsEvents(true, false, true));
}

// [rc4l] A rocket's launch sound went unheard online: the server left it to the client, as no capture had carried the rocket, and the client left it to the server.
TEST(SnapshotLegacy, ALaunchSoundTheServerDoesNotSendPlaysAtTheLaunchPoint)
{
	const bool serverPlays = ComputeSoundsGoAsEvents(true, true, ComputeAnimGoesBeforeCarry(true, false) == false);
	const bool serverPlaysLater = ComputeSoundsGoAsEvents(true, true, ComputeAnimGoesBeforeCarry(true, true) == false);
	EXPECT_EQ(LaunchSound::AtLaunchPoint, ComputeLaunchSound(true, false, serverPlays, serverPlaysLater));
}

// [rc4l] At level 3 the server sends a missile's first sound too, and a client that played it as well would double it.
TEST(SnapshotLegacy, ALaunchSoundTheServerSendsIsLeftToIt)
{
	EXPECT_EQ(LaunchSound::Leave, ComputeLaunchSound(true, false, true, true));
	EXPECT_EQ(LaunchSound::Leave, ComputeLaunchSound(true, true, true, true));
}

// [rc4l] Without snapshots the client's own missile makes every one of its sounds.
TEST(SnapshotLegacy, ALaunchSoundPlaysOnTheMissileWhenTheServerPlaysNone)
{
	EXPECT_EQ(LaunchSound::OnMissile, ComputeLaunchSound(true, false, false, false));
}

// [rc4l] MF_SPAWNSOUNDSOURCE: a player's sounds are never the server's, so the shooter makes it here whatever plays the missile's.
TEST(SnapshotLegacy, ALaunchSoundTheShooterMakesPlaysOnTheShooter)
{
	EXPECT_EQ(LaunchSound::OnShooter, ComputeLaunchSound(true, true, false, false));
	EXPECT_EQ(LaunchSound::OnShooter, ComputeLaunchSound(true, true, false, true));
}

// [rc4l] A missile with no launch sound plays nothing, whoever would.
TEST(SnapshotLegacy, NoLaunchSoundIsLeft)
{
	EXPECT_EQ(LaunchSound::Leave, ComputeLaunchSound(false, false, false, true));
	EXPECT_EQ(LaunchSound::Leave, ComputeLaunchSound(false, true, false, false));
}
