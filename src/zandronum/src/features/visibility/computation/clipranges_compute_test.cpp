// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/visibility/computation/clipranges_compute.h"

#include <gtest/gtest.h>

#include <random>
#include <vector>

using namespace zx::visibility;

namespace {

void Expect(const ClipRanges &c, std::initializer_list<std::pair<unsigned, unsigned>> want)
{
	ASSERT_EQ(c.Count(), (int)want.size());
	int i = 0;
	for (auto &w : want)
	{
		EXPECT_EQ(c.Start(i), w.first) << "range " << i;
		EXPECT_EQ(c.End(i), w.second) << "range " << i;
		i++;
	}
}

} // namespace

// [Doruk-Aksoy] GL's list clipper scanned from its start every time, which ClipRanges must answer as.
struct ScannedRanges
{
	struct Range { unsigned start, end; };
	std::vector<Range> m_ranges, m_silhouette;

	bool IsRangeVisible(unsigned start, unsigned end)
	{
		if (end == 0 && !m_ranges.empty() && m_ranges[0].start == 0) return false;
		for (size_t i = 0; i < m_ranges.size() && m_ranges[i].start < end; i++)
			if (start >= m_ranges[i].start && end <= m_ranges[i].end) return false;
		return true;
	}

	bool SafeCheckRange(unsigned start, unsigned end)
	{
		if (start > end) return IsRangeVisible(start, 0xffffffffu) || IsRangeVisible(0, end);
		return IsRangeVisible(start, end);
	}

	void AddClipRange(unsigned start, unsigned end)
	{
		if (m_ranges.empty())
		{
			m_ranges.push_back({ start, end });
			return;
		}
		for (size_t i = 0; i < m_ranges.size() && m_ranges[i].start < end; )
		{
			if (m_ranges[i].start >= start && m_ranges[i].end <= end) m_ranges.erase(m_ranges.begin() + i);
			else if (m_ranges[i].start <= start && m_ranges[i].end >= end) return;
			else i++;
		}
		size_t i = 0;
		while (i < m_ranges.size() && m_ranges[i].start <= end && m_ranges[i].end < start) i++;
		if (i < m_ranges.size() && m_ranges[i].start <= end)
		{
			if (m_ranges[i].start > start) m_ranges[i].start = start;
			if (m_ranges[i].end < end) m_ranges[i].end = end;
			while (i + 1 < m_ranges.size() && m_ranges[i + 1].start <= m_ranges[i].end)
			{
				if (m_ranges[i + 1].end > m_ranges[i].end) m_ranges[i].end = m_ranges[i + 1].end;
				m_ranges.erase(m_ranges.begin() + i + 1);
			}
			return;
		}
		size_t pos = 0;
		while (pos < m_ranges.size() && m_ranges[pos].start < end) pos++;
		m_ranges.insert(m_ranges.begin() + pos, { start, end });
	}

	void SafeAddClipRange(unsigned start, unsigned end)
	{
		if (start > end)
		{
			AddClipRange(start, 0xffffffffu);
			AddClipRange(0, end);
		}
		else AddClipRange(start, end);
	}

	void DoRemoveClipRange(unsigned start, unsigned end)
	{
		if (m_ranges.empty()) return;
		for (size_t i = 0; i < m_ranges.size() && m_ranges[i].start < end; )
		{
			if (m_ranges[i].start >= start && m_ranges[i].end <= end) m_ranges.erase(m_ranges.begin() + i);
			else i++;
		}
		bool done = false;
		for (size_t i = 0; !done && i < m_ranges.size(); i++)
		{
			Range &r = m_ranges[i];
			if (r.start >= start && r.start <= end)
			{
				r.start = end;
				done = true;
			}
			else if (r.end >= start && r.end <= end) r.end = start;
			else if (r.start < start && r.end > end)
			{
				const Range tail = { end, r.end };
				r.end = start;
				m_ranges.insert(m_ranges.begin() + i + 1, tail);
				done = true;
			}
		}
	}

	void RemoveClipRange(unsigned start, unsigned end)
	{
		if (!m_silhouette.empty())
		{
			size_t k = 0;
			while (k < m_silhouette.size() && m_silhouette[k].end <= start) k++;
			if (k < m_silhouette.size() && m_silhouette[k].start <= start)
			{
				if (m_silhouette[k].end >= end) return;
				start = m_silhouette[k].end;
				k++;
			}
			while (k < m_silhouette.size() && m_silhouette[k].start < end)
			{
				DoRemoveClipRange(start, m_silhouette[k].start);
				start = m_silhouette[k].end;
				k++;
			}
			if (start >= end) return;
		}
		DoRemoveClipRange(start, end);
	}

	void SafeRemoveClipRange(unsigned start, unsigned end)
	{
		if (start > end)
		{
			RemoveClipRange(start, 0xffffffffu);
			RemoveClipRange(0, end);
		}
		else RemoveClipRange(start, end);
	}
};

TEST(ClipRanges, AnswersAsTheListScannedFromItsStart)
{
	std::mt19937 rng(5);
	for (int trial = 0; trial < 400; trial++)
	{
		ClipRanges fast;
		ScannedRanges slow;
		// [Doruk-Aksoy] Coarse angles on odd trials, so ends meet, ranges collapse and the ends of the circle are hit.
		const unsigned coarse = trial % 2 ? 0xfc000000u : 0xffffffffu;
		const auto angle = [&] { const unsigned a = (unsigned)rng() & coarse; return coarse != 0xffffffffu && rng() % 64 == 0 ? 0xffffffffu : a; };
		for (int step = 0; step < 300; step++)
		{
			const unsigned start = angle(), end = rng() % 8 == 0 ? angle() : start + ((unsigned)rng() >> (4 + rng() % 12) & coarse);
			const unsigned what = rng() % 8;
			if (what < 4) { fast.SafeAddClipRange(start, end); slow.SafeAddClipRange(start, end); }
			else if (what < 6) { fast.SafeRemoveClipRange(start, end); slow.SafeRemoveClipRange(start, end); }
			else if (what == 6 && step == 20 + trial % 50) { fast.SetSilhouette(); if (slow.m_silhouette.empty()) slow.m_silhouette = slow.m_ranges; }
			ASSERT_EQ(slow.SafeCheckRange(start, end), fast.SafeCheckRange(start, end)) << trial << " " << step;
			const unsigned a = angle(), b = angle();
			ASSERT_EQ(slow.SafeCheckRange(a, b), fast.SafeCheckRange(a, b)) << trial << " " << step;
			ASSERT_EQ(slow.SafeCheckRange(a, a), fast.SafeCheckRange(a, a)) << trial << " " << step;
			ASSERT_EQ((int)slow.m_ranges.size(), fast.Count()) << trial << " " << step;
			for (int i = 0; i < fast.Count(); i++)
			{
				ASSERT_EQ(slow.m_ranges[i].start, fast.Start(i)) << trial << " " << step;
				ASSERT_EQ(slow.m_ranges[i].end, fast.End(i)) << trial << " " << step;
			}
		}
	}
}

TEST(ClipRanges, ARangeIsKeptOutOnlyWhereNoRemovalOpensIt)
{
	ClipRanges c;
	EXPECT_FALSE(c.KeptOut(10, 20));
	c.SafeAddClipRange(100, 200);
	EXPECT_FALSE(c.KeptOut(110, 120));
	c.KeepOut(0xf0000000u, 50);
	EXPECT_TRUE(c.KeptOut(0xf0000000u, 50));
	EXPECT_TRUE(c.KeptOut(0xf8000000u, 10));
	EXPECT_TRUE(c.KeptOut(5, 50));
	EXPECT_FALSE(c.KeptOut(5, 51));
	EXPECT_FALSE(c.KeptOut(0xe0000000u, 10));
}

TEST(ClipRanges, OpenedEndsTheBlockWithoutOpeningAnything)
{
	ClipRanges c;
	c.Block();
	c.Opened();
	EXPECT_FALSE(c.Blocked());
	EXPECT_FALSE(c.SafeCheckRange(10, 20));
}

TEST(ClipRanges, ABoxSpansTheAnglesItsCornersDoUnlessTheEyeIsInIt)
{
	const long long box[4] = { 10 << 16, -10 * 65536, 20 << 16, 40 << 16 };
	unsigned start = 1, end = 1;
	ASSERT_TRUE(ComputeBoxAngles(0, 0, box, start, end));
	EXPECT_EQ(ComputePseudoAngle(20, -10), start);
	EXPECT_EQ(ComputePseudoAngle(20, 10), end);
	EXPECT_FALSE(ComputeBoxAngles(30 << 16, 0, box, start, end));
}

TEST(ClipRanges, ACoveredRangeIsEnteredByTheSlicesItReachesAndOneOutOfViewByOne)
{
	ClipRanges seed;
	seed.KeepOut(1000, 2000);
	ClipRanges share = seed;
	share.KeepOut(2000, 3000);
	EXPECT_TRUE(ComputeCoveredEntered(share, seed, 2500, 3500, 7, 0, 4));
	EXPECT_FALSE(ComputeCoveredEntered(share, seed, 2100, 2900, 4, 0, 4));
	EXPECT_FALSE(ComputeCoveredEntered(share, seed, 1900, 2100, 4, 0, 4));
	EXPECT_TRUE(ComputeCoveredEntered(share, seed, 1100, 1900, 7, 3, 4));
	EXPECT_FALSE(ComputeCoveredEntered(share, seed, 1100, 1900, 7, 2, 4));
	EXPECT_TRUE(ComputeCoveredEntered(seed, seed, 1100, 1900, 7, 0, 1));
}

TEST(ClipRanges, AnEmptyClipperSeesEverything)
{
	ClipRanges c;
	EXPECT_TRUE(c.SafeCheckRange(10, 20));
	EXPECT_TRUE(c.SafeCheckRange(0xF0000000u, 0x10u));   // [rc4l] a range across the wrap
}

TEST(ClipRanges, BlockedRangesMergeAndHideWhatTheyCover)
{
	ClipRanges c;
	c.SafeAddClipRange(100, 200);
	c.SafeAddClipRange(300, 400);
	Expect(c, { { 100, 200 }, { 300, 400 } });
	EXPECT_FALSE(c.SafeCheckRange(120, 180));
	EXPECT_TRUE(c.SafeCheckRange(150, 250));   // [rc4l] partly open
	c.SafeAddClipRange(50, 60);                 // [rc4l] before the first
	c.SafeAddClipRange(150, 350);               // [rc4l] bridging two
	Expect(c, { { 50, 60 }, { 100, 400 } });
	c.SafeAddClipRange(10, 500);                // [rc4l] covering everything
	Expect(c, { { 10, 500 } });
	c.SafeAddClipRange(20, 30);                 // [rc4l] already covered
	Expect(c, { { 10, 500 } });
	c.SafeAddClipRange(500, 600);               // [rc4l] touching grows it
	c.SafeAddClipRange(5, 10);
	Expect(c, { { 5, 600 } });
	c.SafeAddClipRange(700, 800);
	c.SafeAddClipRange(650, 900);               // [rc4l] swallowing one it overlaps
	Expect(c, { { 5, 600 }, { 650, 900 } });
	c.SafeAddClipRange(620, 640);               // [rc4l] between two
	Expect(c, { { 5, 600 }, { 620, 640 }, { 650, 900 } });
	c.SafeAddClipRange(610, 660);               // [rc4l] its growth reaching the next, which outlasts it
	Expect(c, { { 5, 600 }, { 610, 900 } });
}

TEST(ClipRanges, ARangeAcrossTheWrapSplitsInTwo)
{
	ClipRanges c;
	c.SafeAddClipRange(0xF0000000u, 0x10u);
	Expect(c, { { 0, 0x10u }, { 0xF0000000u, 0xFFFFFFFFu } });
	EXPECT_FALSE(c.SafeCheckRange(0xF8000000u, 0x8u));
	EXPECT_FALSE(c.SafeCheckRange(0u, 0u));   // [rc4l] an empty range at zero, against a range starting there
	c.SafeRemoveClipRange(0xF8000000u, 0x8u);
	Expect(c, { { 0x8u, 0x10u }, { 0xF0000000u, 0xF8000000u } });
}

TEST(ClipRanges, RemovingTrimsSplitsAndDrops)
{
	ClipRanges c;
	c.SafeAddClipRange(100, 400);
	c.SafeRemoveClipRange(200, 300);   // [rc4l] out of the middle
	Expect(c, { { 100, 200 }, { 300, 400 } });
	c.SafeRemoveClipRange(50, 150);    // [rc4l] the front of one
	Expect(c, { { 150, 200 }, { 300, 400 } });
	c.SafeRemoveClipRange(350, 450);   // [rc4l] the back of one
	Expect(c, { { 150, 200 }, { 300, 350 } });
	c.SafeRemoveClipRange(100, 250);   // [rc4l] all of one
	Expect(c, { { 300, 350 } });
	c.Clear();
	c.SafeRemoveClipRange(1, 2);       // [rc4l] nothing to remove
	Expect(c, {});
}

TEST(ClipRanges, ASilhouetteSurvivesRemoval)
{
	ClipRanges c;
	c.SafeAddClipRange(100, 200);
	c.SafeAddClipRange(300, 400);
	c.SetSilhouette();
	c.SetSilhouette();   // [rc4l] a second call keeps the first, as GL's does
	c.SafeAddClipRange(500, 600);
	c.SafeRemoveClipRange(0, 1000);
	Expect(c, { { 100, 200 }, { 300, 400 } });
	c.SafeRemoveClipRange(150, 180);   // [rc4l] wholly inside the silhouette: nothing happens
	Expect(c, { { 100, 200 }, { 300, 400 } });
	c.SafeAddClipRange(200, 300);
	c.SafeRemoveClipRange(150, 350);   // [rc4l] starting inside it, only the gap between goes
	Expect(c, { { 100, 200 }, { 300, 400 } });
	c.SafeAddClipRange(450, 460);
	c.SafeRemoveClipRange(390, 405);   // [rc4l] ending inside the silhouette leaves the rest alone
	Expect(c, { { 100, 200 }, { 300, 400 }, { 450, 460 } });
	c.Clear();
	EXPECT_EQ(c.Count(), 0);
}

TEST(ClipRanges, PseudoAnglesOrderTheCompass)
{
	EXPECT_EQ(ComputePseudoAngle(0, 0), 0u);
	EXPECT_EQ(ComputePseudoAngle(1, 0), 0u);              // [rc4l] east
	EXPECT_EQ(ComputePseudoAngle(0, 1), 0x40000000u);     // [rc4l] north: 1 of 4
	EXPECT_EQ(ComputePseudoAngle(-1, 0), 0x80000000u);    // [rc4l] west: 2
	EXPECT_EQ(ComputePseudoAngle(0, -1), 0xC0000000u);    // [rc4l] south: 3
	EXPECT_EQ(ComputePseudoAngle(1, -1), 0xE0000000u);    // [rc4l] south-east wraps from below zero
	EXPECT_LT(ComputePseudoAngle(10, 1), ComputePseudoAngle(10, 2));
}

TEST(ClipRanges, TrueAnglesMapOntoTheSameCompass)
{
	EXPECT_EQ(ComputeAngleToPseudo(0), 0u);
	EXPECT_EQ(ComputeAngleToPseudo(0x40000000u), 0x40000000u);   // [rc4l] 90 degrees
	EXPECT_EQ(ComputeAngleToPseudo(0x80000000u), 0x80000000u);
	EXPECT_LT(ComputeAngleToPseudo(0x10000000u), ComputeAngleToPseudo(0x20000000u));
}

TEST(ClipRanges, TheFrustumBlocksEverythingBehindTheView)
{
	ClipRanges c;
	ComputeSeedFrustum(c, 0x40000000u, 0x15555555u);   // [rc4l] looking north, 30 degrees either side
	EXPECT_TRUE(c.SafeCheckRange(ComputeAngleToPseudo(0x38000000u), ComputeAngleToPseudo(0x48000000u)));
	EXPECT_FALSE(c.SafeCheckRange(ComputeAngleToPseudo(0xB8000000u), ComputeAngleToPseudo(0xC8000000u)));   // [rc4l] south
	ClipRanges all;
	ComputeSeedFrustum(all, 0x40000000u, 0xFFFFFFFFu);   // [rc4l] pitched far enough to see all round
	EXPECT_TRUE(all.SafeCheckRange(ComputeAngleToPseudo(0xB8000000u), ComputeAngleToPseudo(0xC8000000u)));
}

TEST(ClipRanges, ABoxIsVisibleUnlessItsSpanIsBlocked)
{
	ClipRanges c;
	const long long box[4] = { 200, 100, 100, 200 };   // [rc4l] top, bottom, left, right
	EXPECT_TRUE(ComputeBoxVisible(c, 150, 150, box));   // [rc4l] standing inside it
	EXPECT_TRUE(ComputeBoxVisible(c, 0, 150, box));
	// [rc4l] Seen from the west the box spans about 14 degrees either side of east; block east and it is gone.
	c.SafeAddClipRange(0xE0000000u, 0x20000000u);
	EXPECT_FALSE(ComputeBoxVisible(c, 0, 150, box));
	EXPECT_TRUE(ComputeBoxVisible(c, 150, 400, box));   // [rc4l] from the north it lies south, which is open
	EXPECT_TRUE(ComputeBoxVisible(c, 400, 0, box));     // [rc4l] from the south-east corner
}

TEST(ClipRanges, PreciseAnglesRoundToTheNearestBam)
{
	EXPECT_EQ(ComputePointToAnglePrecise(1, 0), 0u);
	EXPECT_EQ(ComputePointToAnglePrecise(0, 1), 0x40000000u);
	EXPECT_EQ(ComputePointToAnglePrecise(-1, 0), 0x80000000u);
	EXPECT_EQ(ComputePointToAnglePrecise(0, -1), 0xC0000000u);   // [rc4l] below zero, the word wraps as an int's would
	EXPECT_EQ(ComputePointToAnglePrecise(1, 1), 0x20000000u);
}

TEST(ClipRanges, APortalSeesOnlyThroughItsLines)
{
	ClipRanges c;
	// [rc4l] One line north of the eye, from north-west to north-east and facing it, so only that arc stays open.
	const long long line[4] = { -(100LL << 16), 100LL << 16, 100LL << 16, 100LL << 16 };
	ComputeSeedPortal(c, 0, 0, line, 1, 0, 0x40000000u, 0xFFFFFFFFu);
	EXPECT_TRUE(c.SafeCheckRange(ComputeAngleToPseudo(0x38000000u), ComputeAngleToPseudo(0x48000000u)));
	EXPECT_FALSE(c.SafeCheckRange(ComputeAngleToPseudo(0xB8000000u), ComputeAngleToPseudo(0xC8000000u)));
	// [rc4l] The outline is the silhouette: a later removal cannot open what it blocks.
	c.SafeRemoveClipRange(ComputeAngleToPseudo(0xB8000000u), ComputeAngleToPseudo(0xC8000000u));
	EXPECT_FALSE(c.SafeCheckRange(ComputeAngleToPseudo(0xB8000000u), ComputeAngleToPseudo(0xC8000000u)));
}

TEST(ClipRanges, APortalsOutlineTurnsWithItsViewAndNarrowsToTheFrustum)
{
	const long long line[4] = { -(100LL << 16), 100LL << 16, 100LL << 16, 100LL << 16 };
	ClipRanges turned;
	ComputeSeedPortal(turned, 0, 0, line, 1, 0x80000000u, 0xC0000000u, 0xFFFFFFFFu);   // [rc4l] a skybox turned half round sees it to the south
	EXPECT_TRUE(turned.SafeCheckRange(ComputeAngleToPseudo(0xB8000000u), ComputeAngleToPseudo(0xC8000000u)));
	EXPECT_FALSE(turned.SafeCheckRange(ComputeAngleToPseudo(0x38000000u), ComputeAngleToPseudo(0x48000000u)));
	ClipRanges narrow;
	ComputeSeedPortal(narrow, 0, 0, line, 1, 0, 0x40000000u, 0x08000000u);   // [rc4l] 11 degrees either side of north
	EXPECT_TRUE(narrow.SafeCheckRange(ComputeAngleToPseudo(0x3C000000u), ComputeAngleToPseudo(0x44000000u)));
	EXPECT_FALSE(narrow.SafeCheckRange(ComputeAngleToPseudo(0x2C000000u), ComputeAngleToPseudo(0x30000000u)));
	ClipRanges point;
	const long long dot[4] = { 100LL << 16, 100LL << 16, 100LL << 16, 100LL << 16 };   // [rc4l] a line of no length opens nothing
	ComputeSeedPortal(point, 0, 0, dot, 1, 0, 0x40000000u, 0xFFFFFFFFu);
	EXPECT_FALSE(point.SafeCheckRange(ComputeAngleToPseudo(0x10000000u), ComputeAngleToPseudo(0x30000000u)));
}

TEST(ClipRanges, ABlockedViewOpensOnlyWhereItIsReopenedInsideItsOutline)
{
	ClipRanges c;
	c.SafeAddClipRange(0, 100);
	c.SetSilhouette();
	EXPECT_FALSE(c.Blocked());
	c.Block();
	EXPECT_TRUE(c.Blocked());
	EXPECT_FALSE(c.SafeCheckRange(200, 300));
	c.SafeRemoveClipRange(50, 250);
	EXPECT_FALSE(c.Blocked());
	EXPECT_TRUE(c.SafeCheckRange(200, 240));
	EXPECT_FALSE(c.SafeCheckRange(50, 90));
	EXPECT_FALSE(c.SafeCheckRange(260, 300));
	c.Block();
	c.Clear();
	EXPECT_FALSE(c.Blocked());
}

TEST(ClipRanges, AGrowingRangeSwallowsTheNextAndKeepsItsFarEnd)
{
	ClipRanges c;
	c.SafeAddClipRange(100, 200);
	c.SafeAddClipRange(300, 400);
	c.SafeAddClipRange(150, 350);   // [rc4l] grows the first over the gap, then takes the second's end
	Expect(c, { { 100, 400 } });
}

TEST(ClipRanges, RemovingOverARangesEndTrimsIt)
{
	ClipRanges c;
	c.SafeAddClipRange(10, 20);   // [rc4l] passed over untouched on the way
	c.SafeAddClipRange(100, 300);
	c.SafeRemoveClipRange(200, 400);
	Expect(c, { { 10, 20 }, { 100, 200 } });
}

TEST(ClipRanges, AddingPastAnEarlierRangeGrowsTheOneItTouches)
{
	ClipRanges c;
	c.SafeAddClipRange(100, 200);
	c.SafeAddClipRange(300, 400);
	c.SafeAddClipRange(350, 450);
	Expect(c, { { 100, 200 }, { 300, 450 } });
}
