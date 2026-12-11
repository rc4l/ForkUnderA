// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "features/net-client/computation/reliablehold_compute.h"

#include <gtest/gtest.h>

#include <vector>

using namespace zx::netclient;

namespace
{
const int kLoop = 256;
}

// [Kaori-Chani] A start is a loop's by its loop flag alone, whatever else the channel carries.
TEST(ReliableHold, AStartIsALoopsByItsFlag)
{
	EXPECT_EQ(kHeldOneShot, ComputeStartSoundKind(2, kLoop));
	EXPECT_EQ(kHeldOneShot, ComputeStartSoundKind(2 | 4096, kLoop));
	EXPECT_EQ(kHeldLoopStart, ComputeStartSoundKind(2 | kLoop, kLoop));
}

// [Kaori-Chani] Only a packet past the next one waits, and only a waiting packet has a wait.
TEST(ReliableHold, APacketPastTheNextWaits)
{
	EXPECT_FALSE(ComputeReliableWaits(10, 9));
	EXPECT_FALSE(ComputeReliableWaits(5, 9));
	EXPECT_TRUE(ComputeReliableWaits(11, 9));
	EXPECT_TRUE(ComputeReliableWaits(0, -2));
	EXPECT_EQ(0u, ComputeWaitedMS(false, 100, 400));
	EXPECT_EQ(300u, ComputeWaitedMS(true, 100, 400));
	EXPECT_EQ(20u, ComputeWaitedMS(true, 0xFFFFFFF6u, 10));
}

// [Kaori-Chani] Every parsed packet counts, a waiting one into the holds, the wait and longest too.
TEST(ReliableHold, PacketsCountAndHoldsAddTheirWait)
{
	ReliableHoldWindow w;
	ComputeNotePacketParsed(w, false, 0);
	ComputeNotePacketParsed(w, true, 120);
	ComputeNotePacketParsed(w, true, 80);
	EXPECT_EQ(3u, w.packets);
	EXPECT_EQ(2u, w.holds);
	EXPECT_EQ(200u, w.heldMS);
	EXPECT_EQ(120u, w.longestMS);
}

// [Kaori-Chani] A sound counts only from a reliable packet, its wait only when that packet waited.
TEST(ReliableHold, SoundsCountFromReliablePacketsAlone)
{
	ReliableHoldWindow w;
	ComputeNoteHeldSound(w, kHeldOneShot, false, true, 50);
	EXPECT_EQ(0u, w.sounds[kHeldOneShot]);
	EXPECT_TRUE(w.soundHeldMS[kHeldOneShot].empty());
	ComputeNoteHeldSound(w, kHeldOneShot, true, false, 0);
	ComputeNoteHeldSound(w, kHeldOneShot, true, true, 50);
	ComputeNoteHeldSound(w, kHeldStop, true, true, 70);
	EXPECT_EQ(2u, w.sounds[kHeldOneShot]);
	EXPECT_EQ(std::vector<unsigned int>({ 50u }), w.soundHeldMS[kHeldOneShot]);
	EXPECT_EQ(1u, w.sounds[kHeldStop]);
	EXPECT_EQ(0u, w.sounds[kHeldLoopStart]);
}

// [Kaori-Chani] The window starts at the first drain; a hold runs from the drain that leaves a
// packet waiting to the one that leaves none.
TEST(ReliableHold, AHoldRunsWhileAPacketWaits)
{
	ReliableHoldWindow w;
	ComputeNoteWaiting(w, 1000, false);
	EXPECT_TRUE(w.bStarted);
	EXPECT_EQ(1000u, w.startMS);
	EXPECT_FALSE(w.bHolding);
	ComputeNoteWaiting(w, 1100, true);
	ComputeNoteWaiting(w, 1150, true);
	EXPECT_TRUE(w.bHolding);
	EXPECT_EQ(1100u, w.holdingSinceMS);
	ComputeNoteWaiting(w, 1300, false);
	ComputeNoteWaiting(w, 1400, false);
	EXPECT_FALSE(w.bHolding);
	EXPECT_EQ(200u, w.holdingMS);
	EXPECT_EQ(1000u, w.startMS);
}

// [Kaori-Chani] The nearest rank: none is 0, the first at 0%, the last at 100%, sorted first.
TEST(ReliableHold, TheNearestRank)
{
	std::vector<unsigned int> none;
	EXPECT_EQ(0u, ComputeNearestRank(none, 50));
	std::vector<unsigned int> one = { 7 };
	EXPECT_EQ(7u, ComputeNearestRank(one, 95));
	std::vector<unsigned int> v = { 50, 10, 40, 20, 30, 60, 70, 80, 90, 100 };
	EXPECT_EQ(10u, ComputeNearestRank(v, 0));
	EXPECT_EQ(50u, ComputeNearestRank(v, 50));
	EXPECT_EQ(100u, ComputeNearestRank(v, 95));
	EXPECT_EQ(100u, ComputeNearestRank(v, 100));
	EXPECT_EQ(10u, v.front());
}

// [Kaori-Chani] A window not started reports nothing held over no time.
TEST(ReliableHold, AWindowNotStartedReportsNothing)
{
	ReliableHoldWindow w;
	ReliableHoldReport r;
	ComputeHoldReport(w, 5000, false, r);
	EXPECT_EQ(0u, r.windowMS);
	EXPECT_EQ(0u, r.holdingMS);
	EXPECT_EQ(0.0, r.holdingShare);
	EXPECT_EQ(0u, r.sounds[kHeldOneShot].max);
}

// [Kaori-Chani] A report gives each figure, a running hold counted to now, and each kind's wait.
TEST(ReliableHold, AReportGivesTheWindowsFigures)
{
	ReliableHoldWindow w;
	ComputeNoteWaiting(w, 0, false);
	ComputeNotePacketParsed(w, false, 0);
	ComputeNotePacketParsed(w, true, 300);
	ComputeNoteWaiting(w, 100, true);
	ComputeNoteWaiting(w, 400, false);
	ComputeNoteWaiting(w, 800, true);
	for (unsigned int ms : { 300u, 100u, 200u })
		ComputeNoteHeldSound(w, kHeldOneShot, true, true, ms);
	ComputeNoteHeldSound(w, kHeldLevel, true, false, 0);
	ReliableHoldReport r;
	ComputeHoldReport(w, 1000, false, r);
	EXPECT_EQ(1000u, r.windowMS);
	EXPECT_EQ(2u, r.packets);
	EXPECT_EQ(1u, r.holds);
	EXPECT_EQ(300u, r.heldMS);
	EXPECT_EQ(300u, r.longestMS);
	EXPECT_EQ(500u, r.holdingMS);
	EXPECT_DOUBLE_EQ(50.0, r.holdingShare);
	const HeldSoundFigures &shot = r.sounds[kHeldOneShot];
	EXPECT_EQ(3u, shot.parsed);
	EXPECT_EQ(3u, shot.held);
	EXPECT_EQ(200u, shot.p50);
	EXPECT_EQ(300u, shot.p95);
	EXPECT_EQ(300u, shot.max);
	EXPECT_EQ(1u, r.sounds[kHeldLevel].parsed);
	EXPECT_EQ(0u, r.sounds[kHeldLevel].held);
	EXPECT_EQ(2u, w.packets);
}

// [Kaori-Chani] A reset starts the next window at now, empty, with a running hold carried from now.
TEST(ReliableHold, AResetCarriesARunningHold)
{
	ReliableHoldWindow w;
	ComputeNoteWaiting(w, 0, false);
	ComputeNotePacketParsed(w, true, 40);
	ComputeNoteHeldSound(w, kHeldStop, true, true, 40);
	ComputeNoteWaiting(w, 900, true);
	ReliableHoldReport r;
	ComputeHoldReport(w, 1000, true, r);
	EXPECT_EQ(100u, r.holdingMS);
	EXPECT_EQ(1u, r.sounds[kHeldStop].held);
	EXPECT_TRUE(w.bStarted);
	EXPECT_EQ(1000u, w.startMS);
	EXPECT_EQ(0u, w.packets);
	EXPECT_TRUE(w.soundHeldMS[kHeldStop].empty());
	EXPECT_TRUE(w.bHolding);
	EXPECT_EQ(1000u, w.holdingSinceMS);
	ComputeNoteWaiting(w, 1250, false);
	ComputeHoldReport(w, 2000, true, r);
	EXPECT_EQ(250u, r.holdingMS);
	EXPECT_EQ(1000u, r.windowMS);
	EXPECT_FALSE(w.bHolding);
}
