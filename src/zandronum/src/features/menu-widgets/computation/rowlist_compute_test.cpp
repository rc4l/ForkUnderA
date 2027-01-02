// [rc4l] Tests for rowlist_compute: how far a list scrolls, what a page, a drag and the keyboard bring to its top, and which row a pixel is on.

#include "gtest/gtest.h"
#include "features/menu-widgets/computation/rowlist_compute.h"

using namespace zx;

namespace
{

// [rc4l] Rows ten high, five of them in view.
RowList Plain(int rows)
{
	return ComputeRowList(std::vector<int>(rows, 0), 10, 50);
}

// [rc4l] The same with a gap of eight above rows 0 and 4, as search results have above each menu's name.
RowList Gapped()
{
	std::vector<int> gaps(9, 0);
	gaps[0] = gaps[4] = 8;
	return ComputeRowList(gaps, 10, 50);
}

} // namespace

TEST(RowList, PlacesRowsWithTheirGaps)
{
	EXPECT_EQ(20, Plain(20).tops[2]);
	EXPECT_EQ(200, Plain(20).tops[20]);
	EXPECT_EQ(0, Gapped().tops[0]);
	EXPECT_EQ(48, Gapped().tops[4]);
	EXPECT_EQ(98, Gapped().tops[9]);
	EXPECT_EQ(9, Gapped().Rows());
	EXPECT_EQ(0, RowList().Rows());
}

TEST(RowList, ScrollsUntilTheLastRowIsAtTheBottom)
{
	EXPECT_EQ(150, ComputeListMaxOffset(Plain(20)));
	EXPECT_EQ(15, ComputeListMaxFirst(Plain(20)));
	EXPECT_EQ(0, ComputeListMaxFirst(Plain(5)));
	EXPECT_EQ(0, ComputeListMaxFirst(Plain(0)));

	EXPECT_EQ(48, ComputeListMaxOffset(Gapped()));
	EXPECT_EQ(4, ComputeListMaxFirst(Gapped()));
}

TEST(RowList, OffsetsAndRowsAgree)
{
	EXPECT_EQ(30, ComputeListOffset(Plain(20), 3));
	EXPECT_EQ(150, ComputeListOffset(Plain(20), 99));
	EXPECT_EQ(0, ComputeListOffset(Plain(20), -4));
	EXPECT_EQ(3, ComputeListFirstAt(Plain(20), 30));
	EXPECT_EQ(3, ComputeListFirstAt(Plain(20), 34));
	EXPECT_EQ(4, ComputeListFirstAt(Plain(20), 35));
	EXPECT_EQ(15, ComputeListFirstAt(Plain(20), 900));
	EXPECT_EQ(0, ComputeListFirstAt(Plain(20), -5));
}

TEST(RowList, RevealsByTheLeastItCan)
{
	EXPECT_EQ(3, ComputeListReveal(Plain(20), 3, 4, 5));
	EXPECT_EQ(4, ComputeListReveal(Plain(20), 3, 7, 8));
	EXPECT_EQ(2, ComputeListReveal(Plain(20), 9, 2, 3));
	EXPECT_EQ(0, ComputeListReveal(Plain(20), 9, -1, 0));
	EXPECT_EQ(15, ComputeListReveal(Plain(20), 0, 18, 19));
	EXPECT_EQ(3, ComputeListReveal(Plain(20), 3, 0, 99));
	EXPECT_EQ(3, ComputeListReveal(Plain(20), 3, -2, -1));
}

TEST(RowList, TheRowWinsOverWhatIsAboveIt)
{
	// [rc4l] Ten rows of text above the row, and only four of them fit with it.
	EXPECT_EQ(6, ComputeListReveal(Plain(20), 0, 0, 10));
	EXPECT_EQ(6, ComputeListReveal(Plain(20), 15, 0, 10));
}

TEST(RowList, PagesKeepARow)
{
	EXPECT_EQ(4, ComputeListPage(Plain(20), 0, 1));
	EXPECT_EQ(15, ComputeListPage(Plain(20), 13, 1));
	EXPECT_EQ(9, ComputeListPage(Plain(20), 13, -1));
	EXPECT_EQ(0, ComputeListPage(Plain(20), 2, -1));
}

TEST(RowList, FindsTheRowUnderAPixel)
{
	EXPECT_EQ(0, ComputeListRowAt(Plain(20), 0, 0));
	EXPECT_EQ(3, ComputeListRowAt(Plain(20), 25, 14));
	EXPECT_EQ(-1, ComputeListRowAt(Plain(20), 0, -1));
	EXPECT_EQ(-1, ComputeListRowAt(Plain(20), 0, 50));
	EXPECT_EQ(-1, ComputeListRowAt(Plain(2), 0, 30));
	// [rc4l] In the gap above row 4.
	EXPECT_EQ(-1, ComputeListRowAt(Gapped(), 0, 44));
	EXPECT_EQ(4, ComputeListRowAt(Gapped(), 0, 48));
}

TEST(RowList, LeavesABoxClearOfTheRowsBesideIt)
{
	EXPECT_EQ(9, zx::ComputeMenuBoxHeight({5, 6}));
	EXPECT_EQ(9, zx::ComputeMenuBoxHeight({7, 7}));
	EXPECT_EQ(9, zx::ComputeMenuBoxHeight({7, 8}));
	EXPECT_EQ(14, zx::ComputeMenuBoxHeight({12, 12}));
	// [rc4l] A letter that hangs lower than the rest stays inside the frame.
	EXPECT_EQ(16, zx::ComputeMenuBoxHeight({12, 15}));
	EXPECT_EQ(9, zx::ComputeOptionRowHeight(8, {7, 8}));
	EXPECT_EQ(14, zx::ComputeOptionRowHeight(8, {12, 12}));
	// [rc4l] A mod that spaces its rows further apart keeps its own spacing.
	EXPECT_EQ(16, zx::ComputeOptionRowHeight(16, {7, 8}));
}
