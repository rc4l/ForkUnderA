// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

#include "features/net-client/computation/ownstop_compute.h"

#include "gtest/gtest.h"

using namespace zx::netclient;

// [MGOOOOOO] Whether a stop told at `now` is the word of one run here at `ran`.
static bool Repeats(int ran, int now)
{
	OwnStops stops;
	ComputeNoteOwnStop(stops, ran);
	return ComputeTakeOwnStop(stops, now);
}

// [MGOOOOOO] A stop told a ping after this client's own repeats it; one told where none was run here, as a script's, does not.
TEST(ComputeTakeOwnStop, OnlyWithinTheRoundTripOfOneRunHere)
{
	EXPECT_TRUE(Repeats(1000, 1000));
	EXPECT_TRUE(Repeats(1000, 1007));
	EXPECT_TRUE(Repeats(1000, 1000 + kOwnStopTics));
	EXPECT_FALSE(Repeats(1000, 1001 + kOwnStopTics));
	OwnStops none;
	EXPECT_FALSE(ComputeTakeOwnStop(none, 7));
}

// [MGOOOOOO] A clock set back, as by a demo's jump, leaves a note from the future, which says nothing of now.
TEST(ComputeTakeOwnStop, NotWithANoteFromTheFuture)
{
	EXPECT_FALSE(Repeats(1000, 999));
}

// [MGOOOOOO] Each stop run here answers for one told, so a script's own that follows, however soon, ends what plays.
TEST(ComputeTakeOwnStop, UsesEachUpOnce)
{
	OwnStops stops;
	ComputeNoteOwnStop(stops, 1000);
	ComputeNoteOwnStop(stops, 1005);
	EXPECT_TRUE(ComputeTakeOwnStop(stops, 1007));
	EXPECT_TRUE(ComputeTakeOwnStop(stops, 1012));
	EXPECT_FALSE(ComputeTakeOwnStop(stops, 1013));
}

// [MGOOOOOO] One the server never answered is forgotten with its time, and answers for none after the next.
TEST(ComputeTakeOwnStop, ForgetsAnUnansweredOne)
{
	OwnStops stops;
	ComputeNoteOwnStop(stops, 1000);
	ComputeNoteOwnStop(stops, 1100);
	EXPECT_TRUE(ComputeTakeOwnStop(stops, 1101));
	EXPECT_FALSE(ComputeTakeOwnStop(stops, 1102));
}
