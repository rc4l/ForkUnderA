// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/acs-queries/computation/queries_compute.h"
#include "features/decorate-uzdoom/computation/radiusgive_compute.h"

#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

using namespace zx::acsqueries;

TEST(AcsQueries, EachFilterKindNamesWhatItTakes)
{
	EXPECT_EQ(ComputeFilterArg(kFqClass), kArgName);
	EXPECT_EQ(ComputeFilterArg(kFqNotClass), kArgName);
	EXPECT_EQ(ComputeFilterArg(kFqFlag), kArgName);
	for (int kind : { kFqFriendly, kFqHostile, kFqSight, kFqExclude, kFqFuaStuckTo })
		EXPECT_EQ(ComputeFilterArg(kind), kArgHandle) << kind;
	EXPECT_EQ(ComputeFilterArg(kFqTid), kArgNumber);
	EXPECT_EQ(ComputeFilterArg(kFqIndex), kArgNumber);
	EXPECT_EQ(kFqIndex, 18) << "zcommon.bcs's FQ_INDEX";
	EXPECT_EQ(ComputeFilterDefaultB(kFqIndex), 0) << "hi left out means lo alone";
	EXPECT_EQ(ComputeFilterArg(kFqData), kArgName);
	EXPECT_EQ(ComputeFilterArg(kFqHasData), kArgName);
	EXPECT_EQ(kFqData, 19) << "zcommon.bcs's FQ_DATA";
	EXPECT_EQ(kFqHasData, 20) << "zcommon.bcs's FQ_HASDATA";
	for (int kind : { kFqAlive, kFqDead, kFqMonster, kFqPlayer, kFqMissile, kFqShootable, kFq2D, kFqEdges, kFqCentre })
		EXPECT_EQ(ComputeFilterArg(kind), kArgNone) << kind;
	// [Doruk-Aksoy] zcommon.bcs's FQ_CENTRE is 17.
	EXPECT_EQ(kFqCentre, 17);
	EXPECT_EQ(ComputeFilterArg(0), kArgInvalid);
	EXPECT_EQ(ComputeFilterArg(kFqLastKind + 1), kArgInvalid);
	EXPECT_EQ(ComputeFilterArg(kFqNearest), kArgInvalid);
	// [MGOOOOOO] Ours stand apart from zcommon.bcs's kinds and the sort modes.
	EXPECT_EQ(ComputeFilterArg(kFqFuaStuckTo - 1), kArgInvalid);
	EXPECT_EQ(ComputeFilterArg(kFqFuaStuckTo + 1), kArgInvalid);
}

TEST(AcsQueries, ClassAndFlagFiltersDefaultToSubclassesAndSet)
{
	EXPECT_EQ(ComputeFilterDefaultB(kFqClass), 1);
	EXPECT_EQ(ComputeFilterDefaultB(kFqFlag), 1);
	EXPECT_EQ(ComputeFilterDefaultB(kFqTid), 0);
	EXPECT_TRUE(ComputeIsShapeFilter(kFq2D));
	EXPECT_TRUE(ComputeIsShapeFilter(kFqEdges));
	EXPECT_TRUE(ComputeIsShapeFilter(kFqCentre));
	EXPECT_FALSE(ComputeIsShapeFilter(kFqSight));
}

TEST(AcsQueries, OnlyADataValueFilterNeedsTwoArguments)
{
	EXPECT_EQ(ComputeFilterNeeds(kFqData), 2);
	for (int kind : { kFqHasData, kFqClass, kFqFlag, kFqTid, kFqIndex, kFqSight, kFqFuaStuckTo })
		EXPECT_EQ(ComputeFilterNeeds(kind), 1) << kind;
	EXPECT_EQ(ComputeFilterNeeds(kFqAlive), 0);
	EXPECT_EQ(ComputeFilterNeeds(0), 0);
	EXPECT_EQ(ComputeFilterDefaultB(kFqHasData), 1) << "the key set";
}

TEST(AcsQueries, DataFiltersRunWithTheFlagLookups)
{
	const std::vector<Filter> filters = { { kFqSight, 1, 0 }, { kFqData, 2, 7 }, { kFqClass, 3, 1 }, { kFqHasData, 2, 1 }, { kFqTid, 5, 0 } };
	EXPECT_EQ(ComputeQueryFilterOrder(filters), (std::vector<size_t>{ 4, 2, 1, 3, 0 }));
}

TEST(AcsQueries, SortModesAreTheirOwnNumbers)
{
	EXPECT_TRUE(ComputeSortModeValid(kFqNone));
	EXPECT_TRUE(ComputeSortModeValid(kFqNearest));
	EXPECT_TRUE(ComputeSortModeValid(kFqFarthest));
	EXPECT_FALSE(ComputeSortModeValid(kFqClass));
}

TEST(AcsQueries, CheapFiltersRunFirstAndSightLast)
{
	const std::vector<Filter> filters = { { kFqSight, 1, 0 }, { kFqFlag, 2, 1 }, { kFq2D, 0, 0 }, { kFqFriendly, 1, 0 },
		{ kFqClass, 3, 1 }, { kFqAlive, 0, 0 }, { kFqTid, 5, 0 }, { kFqEdges, 0, 0 }, { kFqCentre, 0, 0 } };
	EXPECT_EQ(ComputeQueryFilterOrder(filters), (std::vector<size_t>{ 5, 6, 4, 1, 3, 0 }));
}

TEST(AcsQueries, AMatchStopsAtTheFirstFailingFilter)
{
	const std::vector<Filter> filters = { { kFqSight, 0, 0 }, { kFqAlive, 0, 0 }, { kFqTid, 0, 0 } };
	std::vector<int> tested;
	const auto test = [&](const Filter &f) { tested.push_back(f.kind); return f.kind != kFqTid; };
	EXPECT_FALSE(ComputeQueryMatch(filters, ComputeQueryFilterOrder(filters), test));
	EXPECT_EQ(tested, (std::vector<int>{ kFqAlive, kFqTid }));
	tested.clear();
	EXPECT_TRUE(ComputeQueryMatch(filters, { 1, 0 }, test));
	EXPECT_EQ(tested, (std::vector<int>{ kFqAlive, kFqSight }));
}

TEST(AcsQueries, TheRangeIsASphereACylinderOrTheActorsEdges)
{
	EXPECT_FALSE(ComputeQueryShape({ { kFqAlive, 0, 0 } }).flat);
	const RangeShape both = ComputeQueryShape({ { kFq2D, 0, 0 }, { kFqEdges, 0, 0 } });
	EXPECT_TRUE(both.flat && both.edges);
	const double centre[3] = { 0, 0, 0 };
	const double origin[3] = { 30, 40, 120 };
	EXPECT_DOUBLE_EQ(ComputeQueryDistance(centre, origin, 20, 56, { false, false }), std::sqrt(50.0 * 50 + 120 * 120));
	EXPECT_DOUBLE_EQ(ComputeQueryDistance(centre, origin, 20, 56, { true, false }), 50);
	EXPECT_DOUBLE_EQ(ComputeQueryDistance(centre, origin, 20, 56, { true, true }), 30);
	// [Doruk-Aksoy] Edges measure height to the nearest of the actor's feet and top: below, inside and above.
	EXPECT_DOUBLE_EQ(ComputeQueryDistance(centre, origin, 20, 56, { false, true }), std::sqrt(30.0 * 30 + 120 * 120));
	const double inside[3] = { 0, 0, 130 };
	EXPECT_DOUBLE_EQ(ComputeQueryDistance(inside, origin, 20, 56, { false, true }), 30);
	const double above[3] = { 30, 40, 200 };
	EXPECT_DOUBLE_EQ(ComputeQueryDistance(above, origin, 20, 56, { false, true }), 24);
	// [Doruk-Aksoy] An actor whose radius covers the centre is at distance 0.
	const double near[3] = { 35, 40, 120 };
	EXPECT_DOUBLE_EQ(ComputeQueryDistance(near, origin, 20, 56, { true, true }), 0);
}

TEST(AcsQueries, CentreMeasuresToTheActorsMiddle)
{
	EXPECT_TRUE(ComputeQueryShape({ { kFqCentre, 0, 0 } }).centre);
	EXPECT_FALSE(ComputeQueryShape({ { kFqEdges, 0, 0 } }).centre);
	const RangeShape centre = { false, false, true };
	// [Doruk-Aksoy] A tall and a short actor on the same floor, 100 across from a centre at height 30.
	const double from[3] = { 0, 0, 30 };
	const double feet[3] = { 100, 0, 0 };
	const double tallMiddle = std::sqrt(100.0 * 100 + 30 * 30);   // [Doruk-Aksoy] height 120, middle 60
	const double shortMiddle = std::sqrt(100.0 * 100 + 14 * 14);  // [Doruk-Aksoy] height 32, middle 16
	EXPECT_DOUBLE_EQ(ComputeQueryDistance(from, feet, 20, 120, centre), tallMiddle);
	EXPECT_DOUBLE_EQ(ComputeQueryDistance(from, feet, 20, 32, centre), shortMiddle);
	const double step = 1.0 / 65536;
	for (double height : { 120.0, 32.0 })
	{
		const double middle = ComputeQueryDistance(from, feet, 20, height, centre);
		EXPECT_TRUE(ComputeQueryInRange(from, feet, 20, height, centre, middle + step)) << height;
		EXPECT_FALSE(ComputeQueryInRange(from, feet, 20, height, centre, middle - step)) << height;
	}
	// [Doruk-Aksoy] Between the two middles only the short actor is in range, where feet would keep neither apart.
	const double between = (tallMiddle + shortMiddle) / 2;
	EXPECT_TRUE(ComputeQueryInRange(from, feet, 20, 32, centre, between));
	EXPECT_FALSE(ComputeQueryInRange(from, feet, 20, 120, centre, between));
	EXPECT_EQ(ComputeQueryInRange(from, feet, 20, 32, { false, false, false }, between),
		ComputeQueryInRange(from, feet, 20, 120, { false, false, false }, between));
}

TEST(AcsQueries, CentreChangesNothingFlatAndEdgesWin)
{
	const double from[3] = { 3, -4, 70 };
	const double origin[3] = { 40, 25, 0 };
	for (double range : { 10.0, 46.0, 47.0, 200.0 })
	{
		EXPECT_EQ(ComputeQueryInRange(from, origin, 16, 56, { true, false, true }, range), ComputeQueryInRange(from, origin, 16, 56, { true, false, false }, range)) << range;
		EXPECT_EQ(ComputeQueryInRange(from, origin, 16, 56, { false, true, true }, range), ComputeQueryInRange(from, origin, 16, 56, { false, true, false }, range)) << range;
	}
	EXPECT_DOUBLE_EQ(ComputeQueryDistance(from, origin, 16, 56, { true, false, true }), ComputeQueryDistance(from, origin, 16, 56, { true, false, false }));
	EXPECT_DOUBLE_EQ(ComputeQueryDistance(from, origin, 16, 56, { false, true, true }), ComputeQueryDistance(from, origin, 16, 56, { false, true, false }));
	EXPECT_DOUBLE_EQ(ComputeQueryDistance(from, origin, 16, 56, { true, true, true }), ComputeQueryDistance(from, origin, 16, 56, { true, true, false }));
}

TEST(AcsQueries, CentreSortsByTheMiddle)
{
	// [Doruk-Aksoy] Feet first the tall one is nearer; by the middles, the short one.
	const double from[3] = { 0, 0, 0 };
	const double tallFeet[3] = { 50, 0, 0 };
	const double shortFeet[3] = { 52, 0, 0 };
	int tall, little;
	std::vector<Candidate> byFeet = { { &tall, ComputeQueryDistance(from, tallFeet, 20, 120, { false, false, false }), 0 },
		{ &little, ComputeQueryDistance(from, shortFeet, 20, 8, { false, false, false }), 1 } };
	std::vector<Candidate> byMiddle = { { &tall, ComputeQueryDistance(from, tallFeet, 20, 120, { false, false, true }), 0 },
		{ &little, ComputeQueryDistance(from, shortFeet, 20, 8, { false, false, true }), 1 } };
	ComputeQuerySort(byFeet, kFqNearest, 0);
	ComputeQuerySort(byMiddle, kFqNearest, 0);
	EXPECT_EQ(byFeet[0].actor, &tall);
	EXPECT_EQ(byMiddle[0].actor, &little);
}

TEST(AcsQueries, CentreKeepsWhatARadiusGiveWould)
{
	// [Doruk-Aksoy] A_RadiusGive measures between both middles, in fixed point first; the caller passes its own middle.
	const double step = 1.0 / 65536;
	const double self[3] = { 64, -32, 0 + 56.0 / 2 };
	struct Thing { double x, y, z, height; } things[] = {
		{ 64 + 3 * 16, -32 + 4 * 16, 0, 56 },          // [Doruk-Aksoy] 80 across, level middles
		{ 10.5, 7.25, 40, 41 + step },                 // [Doruk-Aksoy] an odd raw height, whose halving drops a bit
		{ 300.125, -500.75, -96.5, 110 },
	};
	for (const Thing &t : things)
	{
		const double origin[3] = { t.x, t.y, t.z };
		const double dx = t.x - self[0], dy = t.y - self[1];
		const double dz = (t.z + std::trunc(t.height * 32768) / 65536) - self[2];
		const double exact = std::sqrt(dx * dx + dy * dy + dz * dz);
		for (double range : { exact, exact - step, exact + step, std::floor(exact * 65536) / 65536, std::ceil(exact * 65536) / 65536 })
			EXPECT_EQ(ComputeQueryInRange(self, origin, 20, t.height, { false, false, true }, range), ComputeRadiusGiveInRange(0, dx, dy, dz, range, 0)) << t.x << " " << range;
	}
	// [Doruk-Aksoy] Exactly on the range counts, as A_RadiusGive's does.
	const double onRange[3] = { 64 + 48, -32 + 64, 0 };
	EXPECT_TRUE(ComputeQueryInRange(self, onRange, 20, 56, { false, false, true }, 80));
	EXPECT_FALSE(ComputeQueryInRange(self, onRange, 20, 56, { false, false, true }, 80 - step));
}

TEST(AcsQueries, SortsAreStableAndCapped)
{
	int a, b, c, d;
	std::vector<Candidate> found = { { &a, 5, 0 }, { &b, 1, 1 }, { &c, 5, 2 }, { &d, 3, 3 } };
	std::vector<Candidate> nearest = found;
	ComputeQuerySort(nearest, kFqNearest, 0);
	EXPECT_EQ(nearest[0].actor, &b);
	EXPECT_EQ(nearest[1].actor, &d);
	EXPECT_EQ(nearest[2].actor, &a);
	EXPECT_EQ(nearest[3].actor, &c);
	std::vector<Candidate> farthest = found;
	ComputeQuerySort(farthest, kFqFarthest, 2);
	ASSERT_EQ(farthest.size(), 2u);
	EXPECT_EQ(farthest[0].actor, &a);
	EXPECT_EQ(farthest[1].actor, &c);
	std::vector<Candidate> walk = found;
	ComputeQuerySort(walk, kFqNone, 3);
	ASSERT_EQ(walk.size(), 3u);
	EXPECT_EQ(walk[2].actor, &c);
}

TEST(AcsQueries, ResultsStopAtTenTwentyFour)
{
	EXPECT_EQ(ComputeResultCap(0), kMaxResults);
	EXPECT_EQ(ComputeResultCap(5000), kMaxResults);
	EXPECT_EQ(ComputeResultCap(7), 7u);
	std::vector<Candidate> many(1500, Candidate{ nullptr, 0, 0 });
	ComputeQuerySort(many, kFqNone, 0);
	EXPECT_EQ(many.size(), kMaxResults);
}

TEST(AcsQueries, IdsRunUpAndWrapToOne)
{
	EXPECT_EQ(ComputeNextQueryId(0), 1);
	EXPECT_EQ(ComputeNextQueryId(-4), 1);
	EXPECT_EQ(ComputeNextQueryId(41), 42);
	EXPECT_EQ(ComputeNextQueryId(INT32_MAX), 1);
}

TEST(AcsQueries, AScriptHoldsSixteenQueriesFoundByTheirIds)
{
	ScriptQueries qs;
	for (int32_t id = 1; id <= 16; ++id)
		EXPECT_TRUE(qs.Create(id * 10));
	EXPECT_FALSE(qs.Create(500));
	EXPECT_EQ(qs.Count(), 16u);
	EXPECT_TRUE(qs.Free(30));
	EXPECT_FALSE(qs.Free(30));
	EXPECT_EQ(qs.Find(30), nullptr);
	EXPECT_FALSE(qs.Create(40));
	EXPECT_FALSE(qs.Create(0));
	EXPECT_TRUE(qs.Create(500));
	const ScriptQueries &view = qs;
	ASSERT_NE(view.Find(500), nullptr);
	EXPECT_EQ(view.Find(500)->sort, kFqNone);
	EXPECT_EQ(ComputeHighestId(qs), 500);
	EXPECT_EQ(ComputeHighestId(ScriptQueries()), 0);
}

TEST(AcsQueries, FiltersAndSortsStayUntilCleared)
{
	ScriptQueries qs;
	ASSERT_TRUE(qs.Create(1));
	EXPECT_TRUE(qs.AddFilter(1, { kFqTid, 5, 0 }));
	EXPECT_TRUE(qs.AddFilter(1, { kFqAlive, 0, 0 }));
	EXPECT_TRUE(qs.AddFilter(1, { kFqTid, 6, 0 }));
	EXPECT_FALSE(qs.AddFilter(1, { 99, 0, 0 }));
	EXPECT_FALSE(qs.AddFilter(2, { kFqAlive, 0, 0 }));
	EXPECT_TRUE(qs.SetSort(1, kFqNearest, 4));
	EXPECT_FALSE(qs.SetSort(1, kFqTid, 4));
	EXPECT_FALSE(qs.SetSort(2, kFqNearest, 4));
	EXPECT_TRUE(qs.Clear(1, kFqTid));
	ASSERT_EQ(qs.Find(1)->filters.size(), 1u);
	EXPECT_EQ(qs.Find(1)->sort, kFqNearest);
	EXPECT_TRUE(qs.Clear(1, 0));
	EXPECT_TRUE(qs.Find(1)->filters.empty());
	EXPECT_EQ(qs.Find(1)->sort, kFqNone);
	EXPECT_EQ(qs.Find(1)->max, 0u);
	EXPECT_FALSE(qs.Clear(2, 0));
	for (size_t i = 0; i < kMaxFilters; ++i)
		EXPECT_TRUE(qs.AddFilter(1, { kFqAlive, 0, 0 }));
	EXPECT_FALSE(qs.AddFilter(1, { kFqAlive, 0, 0 }));
}

TEST(AcsQueries, QueriesSaveWithTheirResultsAndNamesRemap)
{
	ScriptQueries qs;
	ASSERT_TRUE(qs.Create(7) && qs.Create(9));
	qs.AddFilter(7, { kFqClass, 300, 1 });
	qs.AddFilter(7, { kFqTid, 300, 0 });
	qs.AddFilter(7, { kFqFlag, 301, 0 });
	qs.SetSort(7, kFqFarthest, 3);
	qs.Find(7)->results = { 1048577, 2, 3 };
	qs.Find(7)->total = 1500;
	const std::vector<int32_t> flat = ComputeFlattenQueries(qs);
	ScriptQueries back;
	ASSERT_TRUE(ComputeUnflattenQueries(flat.data(), flat.size(), back));
	ASSERT_EQ(back.Count(), 2u);
	EXPECT_EQ(back.Find(7)->results, (std::vector<int32_t>{ 1048577, 2, 3 }));
	EXPECT_EQ(back.Find(7)->total, 1500);
	EXPECT_EQ(back.Find(9)->total, 0);
	EXPECT_EQ(back.Find(7)->sort, kFqFarthest);
	EXPECT_EQ(back.Find(7)->max, 3u);
	EXPECT_TRUE(back.Find(9)->filters.empty());
	ComputeRemapQueryNames(back, [](int32_t name) { return name - 299; });
	EXPECT_EQ(back.Find(7)->filters[0].a, 1);
	EXPECT_EQ(back.Find(7)->filters[1].a, 300);
	EXPECT_EQ(back.Find(7)->filters[2].a, 2);
}

TEST(AcsQueries, ADamagedSaveLoadsNothing)
{
	ScriptQueries qs;
	ASSERT_TRUE(qs.Create(7));
	qs.AddFilter(7, { kFqTid, 5, 0 });
	qs.Find(7)->results = { 4 };
	qs.Find(7)->total = 1;
	const std::vector<int32_t> good = ComputeFlattenQueries(qs);
	ASSERT_EQ(good, (std::vector<int32_t>{ 1, 7, kFqNone, 0, 1, kFqTid, 5, 0, 1, 4, 1 }));
	// [Doruk-Aksoy] Each damage, at the index it changes: too many queries, a bad id, a bad sort, too many filters, a bad kind, too many results, a total below them.
	const struct { size_t at; int32_t value; } damage[] = { { 0, 17 }, { 1, 0 }, { 2, 5 }, { 4, 33 }, { 5, 99 }, { 8, 1025 }, { 8, 2 }, { 0, -1 }, { 10, 0 }, { 10, -1 } };
	for (const auto &d : damage)
	{
		std::vector<int32_t> bad = good;
		bad[d.at] = d.value;
		ScriptQueries out;
		out.Create(3);
		EXPECT_FALSE(ComputeUnflattenQueries(bad.data(), bad.size(), out)) << d.at << " " << d.value;
		EXPECT_NE(out.Find(3), nullptr);
	}
	for (size_t cut = 0; cut < good.size(); ++cut)
	{
		ScriptQueries out;
		EXPECT_FALSE(ComputeUnflattenQueries(good.data(), cut, out)) << cut;
	}
	std::vector<int32_t> extra = good;
	extra.push_back(0);
	ScriptQueries out;
	EXPECT_FALSE(ComputeUnflattenQueries(extra.data(), extra.size(), out));
	const std::vector<int32_t> twice = { 2, 7, 0, 0, 0, 0, 0, 7, 0, 0, 0, 0, 0 };
	EXPECT_FALSE(ComputeUnflattenQueries(twice.data(), twice.size(), out));
}

TEST(AcsQueries, SavesFromBeforeTotalsTakeTheResultCount)
{
	// [Doruk-Aksoy] A run as saves before 4579 wrote it, no total after the results.
	const std::vector<int32_t> old = { 2, 7, kFqNone, 0, 1, kFqTid, 5, 0, 2, 4, 9, 8, kFqNone, 0, 0, 0 };
	ScriptQueries out;
	ASSERT_TRUE(ComputeUnflattenQueries(old.data(), old.size(), out, false));
	EXPECT_EQ(out.Find(7)->total, 2);
	EXPECT_EQ(out.Find(8)->total, 0);
	ScriptQueries refused;
	EXPECT_FALSE(ComputeUnflattenQueries(old.data(), old.size(), refused, true));
}

TEST(AcsQueries, SavedNamesKeepOnePlaceEachAndNoneStaysNone)
{
	std::vector<int32_t> names;
	EXPECT_EQ(ComputeInternName(names, 40), 1);
	EXPECT_EQ(ComputeInternName(names, 7), 2);
	EXPECT_EQ(ComputeInternName(names, 40), 1);
	EXPECT_EQ(ComputeInternName(names, 0), 0);
	EXPECT_EQ(names, (std::vector<int32_t>{ 40, 7 }));
	EXPECT_EQ(ComputeNameAt(names, 2), 7);
	EXPECT_EQ(ComputeNameAt(names, 0), 0);
	EXPECT_EQ(ComputeNameAt(names, 3), 0);
}
