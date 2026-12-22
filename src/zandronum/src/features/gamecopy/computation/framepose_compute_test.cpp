// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/gamecopy/computation/framepose_compute.h"

#include <cstdint>

#include <gtest/gtest.h>

using namespace zx::gamecopy;

namespace {

// [Doruk-Aksoy] The members a pose writes, at the widths an actor record holds them.
struct PosedRecord
{
	int64_t x = 1, y = 2, z = 3, PrevX = 4, PrevY = 5, PrevZ = 6;
	uint32_t angle = 7, PrevAngle = 8;
	int sprite = 9;
};

}

TEST(PoseAccepted, InsideThePoseCallForARecordTheFillStillHolds)
{
	EXPECT_TRUE(ComputePoseAccepted(true, 0, 10, 42, 42));
	EXPECT_TRUE(ComputePoseAccepted(true, 9, 10, 42, 42));
}

TEST(PoseAccepted, OutsideTheCallOrForAnotherRecordRefused)
{
	EXPECT_FALSE(ComputePoseAccepted(false, 3, 10, 42, 42)) << "outside the frame's pose call";
	EXPECT_FALSE(ComputePoseAccepted(true, -1, 10, 42, 42));
	EXPECT_FALSE(ComputePoseAccepted(true, 10, 10, 42, 42)) << "past the last fill's records";
	EXPECT_FALSE(ComputePoseAccepted(true, 3, 10, 41, 42)) << "the record at that index is another actor's now";
}

TEST(ParsePoseSpec, AClassAndAPoint)
{
	std::string name;
	double x = -1, y = -1;
	EXPECT_TRUE(ComputeParsePoseSpec("Column 384 300", name, x, y));
	EXPECT_EQ(name, "Column");
	EXPECT_DOUBLE_EQ(x, 384);
	EXPECT_DOUBLE_EQ(y, 300);
	EXPECT_TRUE(ComputeParsePoseSpec("  ZombieMan -12.5 7 ", name, x, y));
	EXPECT_EQ(name, "ZombieMan");
	EXPECT_DOUBLE_EQ(x, -12.5);
}

TEST(ParsePoseSpec, AnythingElsePosesNothing)
{
	std::string name = "kept";
	double x = 5, y = 5;
	for (const char *text : { "", "Column", "Column 384", "Column 384 y", "Column 384 300 9", "384 300" })
	{
		EXPECT_FALSE(ComputeParsePoseSpec(text, name, x, y)) << text;
		EXPECT_TRUE(name.empty()) << text;
		EXPECT_EQ(x, 0) << text;
		EXPECT_EQ(y, 0) << text;
	}
	EXPECT_FALSE(ComputeParsePoseSpec(nullptr, name, x, y));
}

TEST(Pose, PlacesTheRecordWithItsTicStartTheSameSoTheBlendKeepsIt)
{
	PosedRecord r;
	const int64_t far = int64_t(1) << 40;   // [Doruk-Aksoy] a 48.16 position past 32 bits stays whole
	ComputePose(r, far, int64_t(-20), int64_t(30), uint32_t(0x80000000u));
	EXPECT_EQ(r.x, far);
	EXPECT_EQ(r.PrevX, far);
	EXPECT_EQ(r.y, -20);
	EXPECT_EQ(r.PrevY, -20);
	EXPECT_EQ(r.z, 30);
	EXPECT_EQ(r.PrevZ, 30);
	EXPECT_EQ(r.angle, 0x80000000u);
	EXPECT_EQ(r.PrevAngle, 0x80000000u);
	EXPECT_EQ(r.sprite, 9) << "the animation stays the fill's";
}
