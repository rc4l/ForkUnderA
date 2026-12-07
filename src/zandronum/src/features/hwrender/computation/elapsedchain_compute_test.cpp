// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/hwrender/computation/elapsedchain_compute.h"

#include <gtest/gtest.h>

#include <vector>

using zx::hwrender::ElapsedChain;

namespace {

// [Doruk-Aksoy] A read that finds every segment in, each taking its slot number plus one in ms, and counts the reads.
struct Reads
{
	int count = 0;
	bool operator()(int slot, double &ms) { count++; ms = slot + 1.0; return true; }
};

} // namespace

// [Doruk-Aksoy] The frame, the world inside it and the 2D after it, as dgscene.cpp times them on GL.
TEST(ElapsedChain, NestedPassesAreTheSegmentsBetweenTheirBoundaries)
{
	ElapsedChain chain;
	const ElapsedChain::Step frame = chain.Mark(+1);
	EXPECT_EQ(frame.end, -1);
	EXPECT_EQ(frame.begin, 0);
	const ElapsedChain::Step world = chain.Mark(+1);
	EXPECT_EQ(world.end, 0);
	EXPECT_EQ(world.begin, 1);
	const ElapsedChain::Step worldEnd = chain.Mark(-1);
	EXPECT_EQ(worldEnd.end, 1);
	EXPECT_EQ(worldEnd.begin, 2);
	const ElapsedChain::Step twoD = chain.Mark(+1);
	const ElapsedChain::Step twoDEnd = chain.Mark(-1);
	const ElapsedChain::Step frameEnd = chain.Mark(-1);
	EXPECT_EQ(frameEnd.end, 4);
	EXPECT_EQ(frameEnd.begin, -1);

	Reads reads;
	double ms = -1.0;
	EXPECT_EQ(chain.SpanMs(world.mark, worldEnd.mark, ms, reads), ElapsedChain::kRead);
	EXPECT_DOUBLE_EQ(ms, 2.0);
	EXPECT_EQ(chain.SpanMs(twoD.mark, twoDEnd.mark, ms, reads), ElapsedChain::kRead);
	EXPECT_DOUBLE_EQ(ms, 4.0);
	EXPECT_EQ(chain.SpanMs(frame.mark, frameEnd.mark, ms, reads), ElapsedChain::kRead);
	EXPECT_DOUBLE_EQ(ms, 1.0 + 2.0 + 3.0 + 4.0 + 5.0);
	// [Doruk-Aksoy] GL's query is spent once read, so the frame reads only the segments the passes did not.
	EXPECT_EQ(reads.count, 5);
}

// [Doruk-Aksoy] Nothing runs between frames, so the next frame's first segment starts at its own boundary.
TEST(ElapsedChain, NoSegmentRunsWhileNoPassIsOpen)
{
	ElapsedChain chain;
	chain.Mark(+1);
	chain.Mark(-1);
	const ElapsedChain::Step next = chain.Mark(+1);
	EXPECT_EQ(next.end, -1);
	EXPECT_EQ(next.begin, 2);
	// [Doruk-Aksoy] An end without a begin leaves the chain closed rather than below zero.
	ElapsedChain stray;
	EXPECT_EQ(stray.Mark(-1).begin, -1);
	EXPECT_EQ(stray.Mark(+1).end, -1);
}

TEST(ElapsedChain, ASpanWaitsWhileASegmentIsOutAndKeepsWhatItRead)
{
	ElapsedChain chain;
	const long long begin = chain.Mark(+1).mark;
	chain.Mark(+1);
	chain.Mark(-1);
	const long long end = chain.Mark(-1).mark;
	int asked = 0;
	double ms = -1.0;
	EXPECT_EQ(chain.SpanMs(begin, end, ms, [&](int slot, double &v) { asked++; v = 0.5; return slot != 1; }), ElapsedChain::kWaiting);
	EXPECT_EQ(asked, 2);
	EXPECT_EQ(chain.SpanMs(begin, end, ms, [&](int, double &v) { asked++; v = 0.25; return true; }), ElapsedChain::kRead);
	EXPECT_EQ(asked, 4);
	EXPECT_DOUBLE_EQ(ms, 0.5 + 0.25 + 0.25);
	// [Doruk-Aksoy] A pass still open has no end yet.
	EXPECT_EQ(chain.SpanMs(begin, -1, ms, Reads()), ElapsedChain::kWaiting);
}

// [Doruk-Aksoy] A segment begun again holds the newer time, so a span reaching back that far is lost, never misread.
TEST(ElapsedChain, ASpanWhoseSegmentsWereBegunAgainIsLost)
{
	ElapsedChain chain;
	const long long begin = chain.Mark(+1).mark;
	const long long end = chain.Mark(-1).mark;
	double ms = -1.0;
	Reads reads;
	for (int i = 0; i < ElapsedChain::kSegments - 2; i += 2) { chain.Mark(+1); chain.Mark(-1); }
	EXPECT_EQ(chain.SpanMs(begin, end, ms, reads), ElapsedChain::kRead);
	const int before = reads.count;
	const ElapsedChain::Step reused = chain.Mark(+1);
	EXPECT_EQ(reused.begin, ElapsedChain::Slot(begin));
	const long long reusedEnd = chain.Mark(-1).mark;
	EXPECT_EQ(chain.SpanMs(begin, end, ms, reads), ElapsedChain::kLost);
	// [Doruk-Aksoy] A slot begun again forgets the time read from its last use.
	EXPECT_EQ(chain.SpanMs(reused.mark, reusedEnd, ms, reads), ElapsedChain::kRead);
	EXPECT_EQ(reads.count, before + 1);
}
