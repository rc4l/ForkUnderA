// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/subtic/computation/timeline_compute.h"
#include "features/subtic/computation/subtic_compute.h"

#include <gtest/gtest.h>
#include <cstdint>
#include <vector>

using namespace zx::subtic;

namespace {

const int32_t kTic = 65536;

Timeline Empty()
{
	Timeline t = {};
	return t;
}

// [Doruk-Aksoy] A loop of frames of duration each (in 1/65536 tic) run for tics tics as a layer runs them: each tic the frames entered,
// each with the carry it was entered with; returns, per tic, the frame index shown at each of steps evenly spaced render fractions, the
// layer's own frame where no entry is picked.
std::vector<std::vector<int>> Shown(int frames, int64_t duration, int tics, int steps)
{
	std::vector<std::vector<int>> out;
	int carry = 0, frame = 0, left = 0, current = 0;
	const int states[16] = {};
	for (int tic = 0; tic < tics; tic++)
	{
		Timeline t = Empty();
		if (left > 0) left--;
		while (left == 0)
		{
			const int entering = frame;
			const FrameTics ft = ComputeFrameTics(duration, kTic, carry);
			ComputeTimelinePush(t, &states[entering], 0, entering, carry);
			current = entering;
			carry = ft.carry;
			left = ft.tics;
			frame = (frame + 1) % frames;
		}
		std::vector<int> row;
		for (int s = 0; s < steps; s++)
		{
			const int at = ComputeTimelineEntry(t, s * kTic / steps);
			row.push_back(at < 0 ? current : t.entries[at].frame);
		}
		out.push_back(row);
	}
	return out;
}

} // namespace

TEST(SubTicTimeline, StartIsTheTimeSpentSinceTheFirstFrame)
{
	EXPECT_EQ(0, ComputeTimelineStart(kTic / 2, kTic / 2, 0));
	EXPECT_EQ(kTic / 2, ComputeTimelineStart(kTic / 2, 0, 0));
	EXPECT_EQ(kTic / 4, ComputeTimelineStart(kTic * 3 / 4, kTic / 2, 0));
}

TEST(SubTicTimeline, StartNeverGoesBackOrPastTheTic)
{
	// [Doruk-Aksoy] A frame entered with more carry than the first, as after a fire check, starts where the last did.
	EXPECT_EQ(100, ComputeTimelineStart(kTic / 4, kTic / 2, 100));
	EXPECT_EQ(65535, ComputeTimelineStart(kTic * 2, 0, 0));
}

TEST(SubTicTimeline, PushKeepsTheFirstCarryAndOrder)
{
	Timeline t = Empty();
	int a = 0, b = 0;
	ComputeTimelinePush(t, &a, 3, 1, kTic / 2);
	ComputeTimelinePush(t, &b, 3, 2, 0);
	EXPECT_EQ(2, t.count);
	EXPECT_EQ(kTic / 2, t.firstCarry);
	EXPECT_EQ(0, t.entries[0].start);
	EXPECT_EQ(kTic / 2, t.entries[1].start);
	EXPECT_EQ(&b, t.entries[1].state);
	EXPECT_EQ(3, t.entries[1].sprite);
	EXPECT_EQ(2, t.entries[1].frame);
}

TEST(SubTicTimeline, AFullTimelineKeepsTheNewestLast)
{
	Timeline t = Empty();
	int s = 0;
	for (int i = 0; i < kTimelineCap + 3; i++)
		ComputeTimelinePush(t, &s, 0, i, kTic - 1 - i * 1000);
	EXPECT_EQ(kTimelineCap, t.count);
	EXPECT_EQ(kTimelineCap + 2, t.entries[kTimelineCap - 1].frame);
	EXPECT_EQ(kTimelineCap - 2, t.entries[kTimelineCap - 2].frame);
	EXPECT_EQ((kTimelineCap + 2) * 1000, t.entries[kTimelineCap - 1].start);
}

TEST(SubTicTimeline, EntryShownIsTheLastStartedOrNone)
{
	Timeline t = Empty();
	EXPECT_EQ(-1, ComputeTimelineEntry(t, 0));
	int s = 0;
	ComputeTimelinePush(t, &s, 0, 0, kTic * 3 / 4);
	EXPECT_EQ(-1, ComputeTimelineEntry(t, kTic / 2));
	ComputeTimelinePush(t, &s, 0, 1, kTic / 2);
	ComputeTimelinePush(t, &s, 0, 2, 0);
	EXPECT_EQ(0, ComputeTimelineEntry(t, 0));
	EXPECT_EQ(0, ComputeTimelineEntry(t, kTic / 4 - 1));
	EXPECT_EQ(1, ComputeTimelineEntry(t, kTic / 4));
	EXPECT_EQ(-1, ComputeTimelineEntry(t, kTic * 3 / 4));
	EXPECT_EQ(-1, ComputeTimelineEntry(t, kTic));
}

TEST(SubTicTimeline, HalfTicPairShowsBothHalves)
{
	// [Doruk-Aksoy] Two 0.5-tic frames: after the first tic each tic shows the one passed through, then the one it rests on, half a tic each.
	const std::vector<std::vector<int>> shown = Shown(2, kTic / 2, 6, 4);
	for (int tic = 1; tic < 6; tic++)
		EXPECT_EQ((std::vector<int>{ 1, 1, 0, 0 }), shown[tic]) << "tic " << tic;
}

TEST(SubTicTimeline, QuarterTicFramesShowEachForAQuarter)
{
	const std::vector<std::vector<int>> shown = Shown(4, kTic / 4, 5, 8);
	for (int tic = 1; tic < 5; tic++)
		EXPECT_EQ((std::vector<int>{ 1, 1, 2, 2, 3, 3, 0, 0 }), shown[tic]) << "tic " << tic;
}

TEST(SubTicTimeline, WholeTicFramesShowAsToday)
{
	// [Doruk-Aksoy] Whole frames are entered one a tic with no carry, so each tic shows the frame it rests on throughout.
	const std::vector<std::vector<int>> shown = Shown(3, 2 * kTic, 8, 4);
	for (int tic = 0; tic < 8; tic++)
		for (int f : shown[tic])
			EXPECT_EQ((tic / 2) % 3, f) << "tic " << tic;
}

TEST(SubTicTimeline, ShownOnlyWhenOnAndCurrent)
{
	static const int a = 0, b = 0;
	Timeline t = {};
	ComputeTimelinePush(t, &a, 1, 0, kTic / 2);
	EXPECT_EQ(-1, ComputeTimelineShown(t, &a, true, 0)) << "one frame";
	ComputeTimelinePush(t, &b, 1, 1, 0);
	EXPECT_EQ(0, ComputeTimelineShown(t, &b, true, 0));
	EXPECT_EQ(-1, ComputeTimelineShown(t, &b, true, kTic / 2));
	EXPECT_EQ(-1, ComputeTimelineShown(t, &b, false, 0)) << "off";
	EXPECT_EQ(-1, ComputeTimelineShown(t, &a, true, 0)) << "the layer left the frame it rested on";
}
