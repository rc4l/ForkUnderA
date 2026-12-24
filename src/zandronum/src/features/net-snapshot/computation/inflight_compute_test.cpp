// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/net-snapshot/computation/inflight_compute.h"

#include <gtest/gtest.h>

#include <vector>

using zx::netsnapshot::ComputeEnterInFlight;

namespace {

struct Record
{
	unsigned int id;
	bool left;
	bool entered;
};

// [Doruk-Aksoy] A pending frame's shape as clienttrack keeps it, with TArray's Size.
struct Records
{
	std::vector<Record> list;
	unsigned int Size() const { return static_cast<unsigned int>(list.size()); }
	const Record &operator[](unsigned int i) const { return list[i]; }
};

struct Frame
{
	bool lost;
	Records records;
};

Frame FrameOf(bool lost, std::vector<Record> records)
{
	return Frame{ lost, Records{ records } };
}

} // namespace

TEST(SnapshotEnterInFlight, NoFramesHoldNothing)
{
	EXPECT_FALSE(ComputeEnterInFlight<Frame>(nullptr, 0, 7));
}

TEST(SnapshotEnterInFlight, AnEnterForTheIdIsInFlight)
{
	const Frame frames[] = { FrameOf(false, { { 3, false, false }, { 7, false, true } }) };
	EXPECT_TRUE(ComputeEnterInFlight(frames, 1, 7));
	EXPECT_FALSE(ComputeEnterInFlight(frames, 1, 8));
}

// [Doruk-Aksoy] A delta for the id is not an enter, so an older frame is looked at.
TEST(SnapshotEnterInFlight, ADeltaLooksOlder)
{
	const Frame frames[] = { FrameOf(false, { { 7, false, true } }), FrameOf(false, { { 7, false, false } }) };
	EXPECT_TRUE(ComputeEnterInFlight(frames, 2, 7));
	EXPECT_FALSE(ComputeEnterInFlight(frames + 1, 1, 7));
}

// [Doruk-Aksoy] A leave sent after the enter wins, and an enter after a leave wins.
TEST(SnapshotEnterInFlight, TheNewestOfAnEnterAndALeaveDecides)
{
	const Frame leaveLast[] = { FrameOf(false, { { 7, false, true } }), FrameOf(false, { { 7, true, false } }) };
	EXPECT_FALSE(ComputeEnterInFlight(leaveLast, 2, 7));
	const Frame enterLast[] = { FrameOf(false, { { 7, true, false } }), FrameOf(false, { { 7, false, true } }) };
	EXPECT_TRUE(ComputeEnterInFlight(enterLast, 2, 7));
}

// [Doruk-Aksoy] A frame proven lost never reaches the client, so its enter counts for nothing.
TEST(SnapshotEnterInFlight, AProvenLostFrameIsSkipped)
{
	const Frame lostOnly[] = { FrameOf(true, { { 7, false, true } }) };
	EXPECT_FALSE(ComputeEnterInFlight(lostOnly, 1, 7));
	const Frame lostLeave[] = { FrameOf(false, { { 7, false, true } }), FrameOf(true, { { 7, true, false } }) };
	EXPECT_TRUE(ComputeEnterInFlight(lostLeave, 2, 7));
}
