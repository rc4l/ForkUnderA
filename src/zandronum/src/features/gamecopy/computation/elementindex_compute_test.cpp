// [Doruk-Aksoy] Tests for elementindex_compute: an address inside an array is its element, and one outside, or between elements, is none.
#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>

#include "features/gamecopy/computation/elementindex_compute.h"

using namespace zx::gamecopy;

namespace {

// [Doruk-Aksoy] An 88-byte element, as vertex_t is on Linux, so a byte offset from the array is rarely a whole number of them.
struct Vert { char bytes[88]; };

} // namespace

TEST(ElementIndex, EachElementIsItsIndex)
{
	Vert verts[23];
	for (int i = 0; i < 23; i++) EXPECT_EQ(ComputeIndexIn(&verts[i], verts, 23), i);
}

TEST(ElementIndex, PastTheEndIsNone)
{
	Vert verts[24];
	EXPECT_EQ(ComputeIndexIn(&verts[23], verts, 23), -1);
}

TEST(ElementIndex, BeforeTheStartIsNone)
{
	Vert verts[24];
	EXPECT_EQ(ComputeIndexIn(&verts[0], &verts[1], 23), -1);
}

// [Doruk-Aksoy] lineautomap's crash: a polyobject's split vertex 622,464 bytes from the map's, which GCC's exact division of p - first made a negative index that passed the range check.
TEST(ElementIndex, AnAddressBetweenElementsIsNone)
{
	const uintptr_t first = 0x55555a63c1d0, split = 0x55555a6d4150;
	EXPECT_NE((split - first) % sizeof(Vert), 0u);
	EXPECT_EQ(ComputeElementIndex(split, first, sizeof(Vert), 23), -1);
	EXPECT_EQ(ComputeElementIndex(first + 5 * sizeof(Vert) + 1, first, sizeof(Vert), 23), -1);
}

TEST(ElementIndex, NoElementsOrNoStrideIsNone)
{
	EXPECT_EQ(ComputeElementIndex(0x1000, 0x1000, 8, 0), -1);
	EXPECT_EQ(ComputeElementIndex(0x1000, 0x1000, 8, -3), -1);
	EXPECT_EQ(ComputeElementIndex(0x1000, 0x1000, 0, 4), -1);
}

TEST(ElementIndex, AWholeNumberOfStridesInRangeIsThatIndex)
{
	EXPECT_EQ(ComputeElementIndex(0x1000 + 3 * 8, 0x1000, 8, 4), 3);
	EXPECT_EQ(ComputeElementIndex(0x1000 + 4 * 8, 0x1000, 8, 4), -1);
}
