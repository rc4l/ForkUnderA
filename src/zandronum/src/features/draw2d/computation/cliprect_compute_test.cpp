// [rc4l] Tests for cliprect_compute: a clip stays on its canvas, cuts what crosses it, drops what is outside it and cuts nothing until set.

#include "gtest/gtest.h"
#include "features/draw2d/computation/cliprect_compute.h"

using namespace zx;

namespace
{

struct Box
{
	int left, top, right, bottom;
	bool drawn;

	Box(const ClipRect &clip, int l, int t, int r, int b) : left(l), top(t), right(r), bottom(b), drawn(CutToClip(clip, left, top, right, bottom)) {}
};

} // namespace

TEST(ClipRect, CutsNothingUntilSet)
{
	const Box box(ClipRect(), -5, -5, 900, 900);
	EXPECT_TRUE(box.drawn);
	EXPECT_EQ(-5, box.left);
	EXPECT_EQ(900, box.bottom);
}

TEST(ClipRect, CutsWhatCrossesIt)
{
	const Box box(ComputeClipRect(10, 20, 30, 40, 640, 480), 0, 50, 25, 90);
	EXPECT_TRUE(box.drawn);
	EXPECT_EQ(10, box.left);
	EXPECT_EQ(50, box.top);
	EXPECT_EQ(25, box.right);
	EXPECT_EQ(60, box.bottom);
}

TEST(ClipRect, DropsWhatIsOutsideIt)
{
	const ClipRect clip = ComputeClipRect(10, 20, 30, 40, 640, 480);
	EXPECT_FALSE(Box(clip, 0, 0, 10, 100).drawn);
	EXPECT_FALSE(Box(clip, 15, 60, 20, 70).drawn);
	EXPECT_FALSE(Box(ComputeClipRect(5, 5, 0, 5, 640, 480), 0, 0, 100, 100).drawn);
}

TEST(ClipRect, StaysOnItsCanvas)
{
	const ClipRect clip = ComputeClipRect(-10, -10, 2000, 30, 640, 480);
	EXPECT_EQ(0, clip.left);
	EXPECT_EQ(0, clip.top);
	EXPECT_EQ(640, clip.right);
	EXPECT_EQ(20, clip.bottom);

	const ClipRect outside = ComputeClipRect(700, 500, 10, 10, 640, 480);
	EXPECT_EQ(outside.left, outside.right);
	EXPECT_EQ(outside.top, outside.bottom);
	EXPECT_EQ(0, ComputeClipRect(-20, -20, 5, 5, 640, 480).right);
}

TEST(ClipRect, OneInsideAnother)
{
	const ClipRect outer = ComputeClipRect(10, 10, 100, 50, 640, 480);
	const ClipRect both = ComputeClipWithin(outer, ComputeClipRect(0, 30, 50, 100, 640, 480));
	EXPECT_EQ(10, both.left);
	EXPECT_EQ(30, both.top);
	EXPECT_EQ(50, both.right);
	EXPECT_EQ(60, both.bottom);

	const ClipRect alone = ComputeClipWithin(ClipRect(), outer);
	EXPECT_TRUE(alone.set);
	EXPECT_EQ(110, alone.right);

	int left = 0, top = 0, right = 640, bottom = 480;
	EXPECT_FALSE(CutToClip(ComputeClipWithin(outer, ComputeClipRect(300, 300, 9, 9, 640, 480)), left, top, right, bottom));
}

TEST(ClipRect, MovesAFillBeforeCuttingIt)
{
	ClipRect clip = ComputeClipRect(0, 100, 640, 100, 640, 480);
	clip.shift = -15;
	int left = 10, top = 110, right = 20, bottom = 130;
	EXPECT_TRUE(CutFillToClip(clip, left, top, right, bottom));
	EXPECT_EQ(100, top);
	EXPECT_EQ(115, bottom);

	top = 200, bottom = 210;
	EXPECT_TRUE(CutFillToClip(clip, left, top, right, bottom));
	EXPECT_EQ(185, top);
	EXPECT_EQ(195, bottom);

	top = 100, bottom = 110;
	EXPECT_FALSE(CutFillToClip(clip, left, top, right, bottom));
}

TEST(ClipRect, MovesOnlyThePictureEdgesACallerGave)
{
	ClipRect clip = ComputeClipRect(0, 100, 640, 100, 640, 480);
	clip.shift = 150;
	int left = 0, top = 0, right = 640, bottom = 480;
	EXPECT_TRUE(CutPictureToClip(clip, 480, left, top, right, bottom));
	EXPECT_EQ(100, top);
	EXPECT_EQ(200, bottom);

	top = 10, bottom = 30;
	EXPECT_TRUE(CutPictureToClip(clip, 480, left, top, right, bottom));
	EXPECT_EQ(160, top);
	EXPECT_EQ(180, bottom);
}

TEST(ClipRect, KeepsTheInnerShift)
{
	ClipRect inner = ComputeClipRect(0, 0, 10, 10, 640, 480);
	inner.shift = 4;
	EXPECT_EQ(4, ComputeClipWithin(ComputeClipRect(5, 5, 50, 50, 640, 480), inner).shift);
}
