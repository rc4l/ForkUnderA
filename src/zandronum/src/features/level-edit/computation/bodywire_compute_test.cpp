// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/level-edit/computation/bodywire_compute.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

using namespace zx::leveledit;

namespace {

const int64_t kUnit = 65536;
const uint32_t kQuarter = uint32_t(1) << 30;

// [Doruk-Aksoy] A body going round a circle once every so many tics.
BodyPlace OnCircle(double radius, int tics, int tic)
{
	const double way = 6.283185307179586 * tic / tics;
	return BodyPlace{ llround(std::sin(way) * radius * 65536), llround((1 - std::cos(way)) * radius * 65536), uint32_t(int64_t(llround(double(tic) / tics * 4294967296.0))) };
}

BodyRecord Sent(const BodyRecord &record)
{
	uint8_t bytes[kBodyRecordMost];
	const size_t size = ComputeBodyBytes(record, bytes);
	BodyRecord read;
	EXPECT_EQ(ComputeBodyRead(bytes, size, read), size);
	for (size_t less = 0; less < size; less++)
	{
		BodyRecord none;
		EXPECT_EQ(ComputeBodyRead(bytes, less, none), 0u);
	}
	return read;
}

} // namespace

TEST(BodyWire, ABodyGoesOnByItsLastStep)
{
	BodyTrack track;
	track.tic = 100;
	track.at = BodyPlace{ 5 * kUnit, -kUnit, 7 };
	track.step = BodyStep{ 3 * kUnit, -2 * kUnit, 0 };
	track.at.turn = 0;
	EXPECT_EQ(ComputeBodyAhead(track, 100), track.at);
	EXPECT_EQ(ComputeBodyAhead(track, 104), (BodyPlace{ 17 * kUnit, -9 * kUnit, 0 }));
	EXPECT_EQ(ComputeBodyAhead(track, 99), track.at) << "never back";
	EXPECT_EQ(ComputeBodyAhead(track, 100 + 1000), ComputeBodyAhead(track, 100 + kBodyCoast)) << "and stops when nothing is heard of it";
	track.gain = BodyStep{ kUnit, 0, 0 };
	EXPECT_EQ(ComputeBodyAhead(track, 103).x, (5 + 4 + 5 + 6) * kUnit);
	EXPECT_EQ(ComputeBodyAhead(track, 100 + kBodyGain + 2).x - ComputeBodyAhead(track, 100 + kBodyGain + 1).x, (3 + kBodyGain) * kUnit) << "its step doesn't change for ever";
}

TEST(BodyWire, AStepTurnsWithTheBody)
{
	BodyTrack track;
	track.step = BodyStep{ 10 * kUnit, 0, int32_t(kQuarter) };
	const std::vector<std::pair<int64_t, int64_t>> round = { { 0, 0 }, { 0, 10 }, { -10, 10 }, { -10, 0 }, { 0, 0 } };
	for (size_t tic = 0; tic < round.size(); tic++)
	{
		const BodyPlace at = ComputeBodyAhead(track, int(tic));
		EXPECT_LE(std::abs(at.x - round[tic].first * kUnit), 2) << tic;
		EXPECT_LE(std::abs(at.y - round[tic].second * kUnit), 2) << tic;
		EXPECT_EQ(at.turn, uint32_t(kQuarter * tic)) << tic;
	}
	track.step.turn = -int32_t(kQuarter);
	EXPECT_LE(std::abs(ComputeBodyAhead(track, 1).y + 10 * kUnit), 2);
}

TEST(BodyWire, AStraightAndABendNeedNothingOnceTheClientHasTheirStep)
{
	for (int tics : { 0, 280, -90 })
	{
		const auto at = [tics](int tic) { return tics == 0 ? BodyPlace{ 14 * kUnit * tic, 3 * kUnit * tic, 0 } : OnCircle(14.0 * std::abs(tics) / 6.283185307179586, tics, tic); };
		const BodyTrack track = ComputeBodyTrack(ComputeBodyTrack(ComputeBodyTrack(BodyTrack(), at(0), 0), at(4), 4), at(8), 8);
		for (int tic = 9; tic < 20; tic++)
			EXPECT_TRUE(ComputeBodyLed(track, at(tic), tic, false)) << tics << " " << tic;
		EXPECT_FALSE(ComputeBodyLed(track, at(20), 20, true)) << "one that stops is told where";
	}
}

TEST(BodyWire, SpeedingUpAndGoingIntoABendAreFollowedToo)
{
	// [Doruk-Aksoy] From rest, an eighth of a unit a tic faster each tic, and turning more each tic.
	const auto at = [](int tic) {
		BodyPlace p;
		for (int i = 1; i <= tic; i++)
		{
			p.turn += uint32_t(i * 20000);
			const double way = p.turn / 4294967296.0 * 6.283185307179586;
			p.x += llround(std::cos(way) * i * 8192);
			p.y += llround(std::sin(way) * i * 8192);
		}
		return p;
	};
	const BodyTrack rest, track = ComputeBodyTrack(rest, at(6), 6);
	for (int tic = 7; tic < 16; tic++)
		EXPECT_TRUE(ComputeBodyLed(track, at(tic), tic, false)) << tic;
}

TEST(BodyWire, ARecordBringsAClientWithinItsStep)
{
	BodyTrack track;
	for (int tic = 1; tic < 200; tic++)
	{
		// [Doruk-Aksoy] Faster and faster round a bend, so every tic is off from the last step.
		const BodyPlace at = OnCircle(500, 4000, tic * tic / 4);
		const BodyRecord record = Sent(ComputeBodyRecord(track, at, tic, false));
		track = ComputeBodyTaken(track, record, tic);
		ASSERT_LE(std::abs(track.at.x - at.x), 128) << tic;
		ASSERT_LE(std::abs(track.at.y - at.y), 128) << tic;
		ASSERT_LE(std::abs(int32_t(track.at.turn - at.turn)), 32768) << tic;
		ASSERT_EQ(track.tic, tic);
	}
}

TEST(BodyWire, ABodyThatStopsIsExactAndGoesNoFurther)
{
	BodyTrack track;
	track.tic = 10;
	track.step = BodyStep{ 14 * kUnit, 0, 12345 };
	const BodyPlace at = { 14 * kUnit + 77, 13, 12345 + 6 };
	EXPECT_FALSE(ComputeBodyLed(track, at, 11, true));
	EXPECT_TRUE(ComputeBodyLed(track, at, 11, false)) << "near enough while it moves";
	const BodyRecord record = Sent(ComputeBodyRecord(track, at, 11, true));
	EXPECT_TRUE(record.exact);
	const BodyTrack still = ComputeBodyTaken(track, record, 11);
	EXPECT_EQ(still.at, at);
	EXPECT_EQ(ComputeBodyAhead(still, 500), at);
	EXPECT_TRUE(ComputeBodyLed(still, at, 500, true));
	for (int which = 0; which < 3; which++)
	{
		BodyTrack drifts = still;
		(which == 0 ? drifts.step.x : drifts.step.y) = which < 2 ? 4 : 0;
		drifts.step.turn = which == 2 ? 1 : 0;
		EXPECT_FALSE(ComputeBodyLed(drifts, at, 11, true)) << which;
	}
}

TEST(BodyWire, FarFromItsPlaceItIsToldInCoarseSteps)
{
	const int64_t far = int64_t(60000) * kUnit;
	for (const BodyPlace &at : { BodyPlace{ far, 0, 0 }, BodyPlace{ -far, 0, 0 }, BodyPlace{ 0, far, 0 }, BodyPlace{ 0, -far, 0 } })
	{
		BodyTrack track;
		const BodyRecord first = Sent(ComputeBodyRecord(track, at, 1, true));
		EXPECT_FALSE(first.exact) << "too far for the last digit";
		track = ComputeBodyTaken(track, first, 1);
		// [Doruk-Aksoy] It goes on as if it moved, so the next ones bring it back.
		for (int tic = 2; tic < 8; tic++)
			track = ComputeBodyTaken(track, Sent(ComputeBodyRecord(track, at, tic, true)), tic);
		EXPECT_EQ(track.at, at);
		EXPECT_TRUE(ComputeBodyLed(track, at, 100, true));
	}
}

TEST(BodyWire, NearIsJudgedOnEachSide)
{
	const BodyTrack track;
	EXPECT_TRUE(ComputeBodyLed(track, BodyPlace{ kBodyNear, -kBodyNear, uint32_t(kBodyNearTurn) }, 1, false));
	EXPECT_FALSE(ComputeBodyLed(track, BodyPlace{ kBodyNear + 1, 0, 0 }, 1, false));
	EXPECT_FALSE(ComputeBodyLed(track, BodyPlace{ 0, -kBodyNear - 1, 0 }, 1, false));
	EXPECT_FALSE(ComputeBodyLed(track, BodyPlace{ 0, 0, uint32_t(kBodyNearTurn + 1) }, 1, false));
	EXPECT_FALSE(ComputeBodyLed(track, BodyPlace{ 0, 0, uint32_t(-kBodyNearTurn - 1) }, 1, false));
}

TEST(BodyWire, ANumberTakesNoMoreBytesThanItNeeds)
{
	const std::vector<std::pair<int32_t, size_t>> sizes = { { 0, 0 }, { 1, 1 }, { 127, 1 }, { -128, 1 }, { 128, 2 }, { -129, 2 }, { 32767, 2 }, { -32768, 2 }, { 32768, 4 }, { -32769, 4 }, { INT32_MIN, 4 } };
	for (const auto &s : sizes)
	{
		for (int which = 0; which < 3; which++)
		{
			BodyRecord record;
			record.base = 200;
			record.exact = which == 1;
			(which == 0 ? record.x : which == 1 ? record.y : record.turn) = s.first;
			uint8_t bytes[kBodyRecordMost];
			EXPECT_EQ(ComputeBodyBytes(record, bytes), 2 + s.second) << s.first;
			const BodyRecord read = Sent(record);
			EXPECT_EQ(read.base, record.base);
			EXPECT_EQ(read.exact, record.exact);
			EXPECT_EQ(read.x, record.x);
			EXPECT_EQ(read.y, record.y);
			EXPECT_EQ(read.turn, record.turn);
		}
	}
	const uint8_t unknown[2] = { 0x80, 0 };
	BodyRecord read;
	EXPECT_EQ(ComputeBodyRead(unknown, sizeof(unknown), read), 0u) << "a bit nothing uses";
}
