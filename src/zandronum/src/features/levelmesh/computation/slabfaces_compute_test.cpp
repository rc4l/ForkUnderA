// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include <string>

#include "features/levelmesh/computation/slabfaces_compute.h"

using namespace zx::levelmesh;

namespace {

const long long U = 65536;

SlabPlanes Slab(long long bottom, long long top)
{
	SlabPlanes s = {};
	s.bottom = bottom * U; s.top = top * U;
	s.draws = true;
	return s;
}

SlabPlanes Both(long long bottom, long long top)
{
	SlabPlanes s = Slab(bottom, top);
	s.both = true;
	return s;
}

// [Doruk-Aksoy] The faces drawn, in capitals for the way up: T and t the top, B and b the bottom.
std::string Faces(const SlabFaces &f)
{
	return std::string(f.topUp ? "T" : "") + (f.topDown ? "t" : "") + (f.bottomUp ? "B" : "") + (f.bottomDown ? "b" : "");
}

std::string One(const SlabPlanes &s, long long floor = 0, long long ceiling = 256)
{
	SlabFaces f;
	ComputeSlabFaces(floor * U, ceiling * U, &s, 1, &f);
	return Faces(f);
}

} // namespace

TEST(SlabFaces, ASlabInTheAirShowsItsOutsideAndWaterBothSides)
{
	EXPECT_EQ("Tb", One(Slab(64, 96)));
	EXPECT_EQ("TtBb", One(Both(64, 96)));
	SlabPlanes inverted = Slab(64, 96);
	inverted.invert = true;
	EXPECT_EQ("tB", One(inverted));
}

// [Doruk-Aksoy] SSNX MAP01's waterfall stands on its sector's floor, where its bottom was drawn over the floor or under it as the order fell.
TEST(SlabFaces, APlaneOnTheSectorsOwnIsNotDrawn)
{
	EXPECT_EQ("Ttb", One(Both(0, 96)));
	EXPECT_EQ("TBb", One(Both(64, 256)));
	EXPECT_EQ("Tb", One(Both(0, 256)));
}

TEST(SlabFaces, OnePastTheSectorIsNotDrawn)
{
	EXPECT_EQ("tb", One(Both(-64, -32)));
	EXPECT_EQ("TB", One(Both(300, 400)));
}

TEST(SlabFaces, AFixSlabDrawsItsBottomWhereverItIs)
{
	SlabPlanes s = Slab(-8, 0);
	s.invert = true; s.fix = true;
	EXPECT_EQ("tB", One(s));
}

TEST(SlabFaces, OneThatDrawsNothingTakesNoPart)
{
	SlabPlanes s[2] = { Both(64, 128), Both(32, 100) };
	s[0].draws = false;
	SlabFaces f[2];
	ComputeSlabFaces(0, 256 * U, s, 2, f);
	EXPECT_EQ("", Faces(f[0]));
	EXPECT_EQ("TtBb", Faces(f[1]));
}

TEST(SlabFaces, ACopiedPlaneIsLeftToTheSlabThatDrawsIt)
{
	SlabPlanes s = Both(64, 96);
	s.topCopied = true;
	EXPECT_EQ("Bb", One(s));
	s.topCopied = false; s.bottomCopied = true;
	EXPECT_EQ("Tt", One(s));
}

// [Doruk-Aksoy] Two slabs touching: solid ones show no plane between them past the first met, translucent ones show both.
TEST(SlabFaces, TouchingSlabs)
{
	SlabPlanes s[2] = { Both(64, 128), Both(32, 64) };
	SlabFaces f[2];
	ComputeSlabFaces(0, 256 * U, s, 2, f);
	EXPECT_EQ("Ttb", Faces(f[0]));
	EXPECT_EQ("TBb", Faces(f[1]));
	s[0].translucent = s[1].translucent = true;
	ComputeSlabFaces(0, 256 * U, s, 2, f);
	EXPECT_EQ("TtBb", Faces(f[0]));
	EXPECT_EQ("TtBb", Faces(f[1]));
}

// [Doruk-Aksoy] A thin slab's two planes are one, drawn once each way.
TEST(SlabFaces, AThinSlabDrawsEachWayOnce)
{
	EXPECT_EQ("tB", One(Both(64, 64)));
	EXPECT_EQ("Tb", One(Slab(64, 64)));
}
