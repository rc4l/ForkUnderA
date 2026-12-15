// [Doruk-Aksoy] Tests for a script UI mode's own pointer: frame timing, size, hot spot, scaling, when it shows, and the two ACS calls.

#include "uicursor_compute.h"

#include <cstdint>
#include <vector>

#include <gtest/gtest.h>

using namespace zx::keyinput;

namespace {

TEST(UiCursor, NumbersAreFixed)
{
	EXPECT_EQ(kSetUiCursorFrame, 24140);
	EXPECT_EQ(kSetUiCursor, 24141);
	EXPECT_EQ(kUiCursorFrames, 16);
	EXPECT_EQ(kUiCursorMaxPixels, 128);
	EXPECT_EQ(kUiCursorTicRate, 35);
}

TEST(UiCursor, FramesLoopOnTheirTics)
{
	// [Doruk-Aksoy] DnD's: the fifth image for 8 tics, then the first four for 4 each, a 24-tic loop.
	const int tics[5] = { 8, 4, 4, 4, 4 };
	EXPECT_EQ(ComputeUiCursorFrameAt(tics, 5, 0), 0);
	EXPECT_EQ(ComputeUiCursorFrameAt(tics, 5, 7), 0);
	EXPECT_EQ(ComputeUiCursorFrameAt(tics, 5, 8), 1);
	EXPECT_EQ(ComputeUiCursorFrameAt(tics, 5, 11), 1);
	EXPECT_EQ(ComputeUiCursorFrameAt(tics, 5, 12), 2);
	EXPECT_EQ(ComputeUiCursorFrameAt(tics, 5, 20), 4);
	EXPECT_EQ(ComputeUiCursorFrameAt(tics, 5, 23), 4);
	EXPECT_EQ(ComputeUiCursorFrameAt(tics, 5, 24), 0);
	EXPECT_EQ(ComputeUiCursorFrameAt(tics, 5, 24 * 1000 + 9), 1);
	EXPECT_EQ(ComputeUiCursorFrameAt(tics, 5, -1), 4);
	EXPECT_EQ(ComputeUiCursorFrameAt(tics, 1, 100), 0);
	EXPECT_EQ(ComputeUiCursorFrameAt(tics, 0, 3), 0);
}

TEST(UiCursor, TicsRunOnRealTimeAtTheTicRate)
{
	EXPECT_EQ(ComputeUiCursorTic(1000, 1000), 0);
	EXPECT_EQ(ComputeUiCursorTic(1028, 1000), 0);
	EXPECT_EQ(ComputeUiCursorTic(1029, 1000), 1);
	EXPECT_EQ(ComputeUiCursorTic(2000, 1000), 35);
	EXPECT_EQ(ComputeUiCursorTic(500, 1000), 0);
}

TEST(UiCursor, SizeFollowsTheScreensHeightUpToTheCap)
{
	// [Doruk-Aksoy] DnD's 20x21 image at 21/320 of the screen: about 71 pixels tall at 1080, 42 at 640.
	const int dnd = 21 * 65536 / 320;
	UiCursorSize s = ComputeUiCursorSize(20, 21, 1080, dnd);
	EXPECT_EQ(s.h, 71);
	EXPECT_EQ(s.w, 68);
	s = ComputeUiCursorSize(20, 21, 640, dnd);
	EXPECT_EQ(s.h, 42);
	EXPECT_EQ(s.w, 40);
	// [Doruk-Aksoy] Without a height it is its own size, and a large one is capped with its shape kept.
	s = ComputeUiCursorSize(20, 21, 1080, 0);
	EXPECT_EQ(s.w, 20);
	EXPECT_EQ(s.h, 21);
	s = ComputeUiCursorSize(20, 21, 4320, dnd);
	EXPECT_EQ(s.h, 128);
	EXPECT_EQ(s.w, 122);
	s = ComputeUiCursorSize(256, 64, 1080, 0);
	EXPECT_EQ(s.w, 128);
	EXPECT_EQ(s.h, 32);
	s = ComputeUiCursorSize(20, 21, 0, dnd);
	EXPECT_EQ(s.h, 21);
	s = ComputeUiCursorSize(1, 100, 100, 65536 / 200);
	EXPECT_EQ(s.w, 1);
	EXPECT_EQ(s.h, 1);
	s = ComputeUiCursorSize(0, 21, 1080, dnd);
	EXPECT_EQ(s.w, 0);
	EXPECT_EQ(s.h, 0);
	EXPECT_EQ(ComputeUiCursorSize(20, 0, 1080, dnd).h, 0);
}

TEST(UiCursor, TheHotSpotScalesWithTheImage)
{
	EXPECT_EQ(ComputeUiCursorHot(0, 20, 68), 0);
	EXPECT_EQ(ComputeUiCursorHot(10, 20, 68), 34);
	EXPECT_EQ(ComputeUiCursorHot(25, 20, 68), 67);
	EXPECT_EQ(ComputeUiCursorHot(-3, 20, 68), 0);
	EXPECT_EQ(ComputeUiCursorHot(5, 0, 68), 0);
	EXPECT_EQ(ComputeUiCursorHot(5, 20, 0), 0);
}

TEST(UiCursor, ScalingTakesTheNearestPixel)
{
	// [Doruk-Aksoy] A 2x2 image, its rows padded to 12 bytes, doubled: each pixel becomes a 2x2 block.
	const uint8_t src[24] = { 1, 1, 1, 1, 2, 2, 2, 2, 9, 9, 9, 9, 3, 3, 3, 3, 4, 4, 4, 4, 9, 9, 9, 9 };
	std::vector<uint8_t> dst(4 * 4 * 4);
	ComputeScaleNearest(src, 2, 2, 12, dst.data(), 4, 4);
	const int want[16] = { 1, 1, 2, 2, 1, 1, 2, 2, 3, 3, 4, 4, 3, 3, 4, 4 };
	for (int i = 0; i < 16; i++)
		EXPECT_EQ(dst[i * 4], want[i]) << i;
	EXPECT_EQ(dst[3], 1);
}

TEST(UiCursor, ItShowsOnlyOverItsModeWithFocus)
{
	EXPECT_TRUE(ComputeUiCursorShown(true, true, true));
	EXPECT_FALSE(ComputeUiCursorShown(false, true, true));
	// [Doruk-Aksoy] A menu, the console or chat over the mode take the cursor, as does the mode ending.
	EXPECT_FALSE(ComputeUiCursorShown(true, false, true));
	EXPECT_FALSE(ComputeUiCursorShown(true, true, false));
}

TEST(UiCursor, AnApplyTakesTheFramesListedUpToOneWithoutTics)
{
	UiCursorState s;
	EXPECT_EQ(s.SetFrame(0, "DND_CUR5", 8), 1);
	EXPECT_EQ(s.SetFrame(1, "DND_CUR1", 4), 1);
	EXPECT_EQ(s.SetFrame(2, "DND_CUR2", 0), 1);
	EXPECT_EQ(s.SetFrame(16, "X", 4), 0);
	EXPECT_EQ(s.SetFrame(-1, "X", 4), 0);
	const int before = s.Generation();
	EXPECT_EQ(s.Apply(5, 21 * 65536 / 320, 2, 3), 2);
	EXPECT_EQ(s.Generation(), before + 1);
	EXPECT_EQ(s.Count(), 2);
	EXPECT_EQ(s.Texture(0), "DND_CUR5");
	EXPECT_EQ(s.Texture(1), "DND_CUR1");
	EXPECT_EQ(s.Tics()[0], 8);
	EXPECT_EQ(s.Height(), 21 * 65536 / 320);
	EXPECT_EQ(s.HotX(), 2);
	EXPECT_EQ(s.HotY(), 3);
	// [Doruk-Aksoy] Asking for fewer takes fewer; a later list changes nothing until applied.
	s.SetFrame(0, "OTHER", 4);
	EXPECT_EQ(s.Texture(0), "DND_CUR5");
	EXPECT_EQ(s.Apply(1, -5, -1, -1), 1);
	EXPECT_EQ(s.Texture(0), "OTHER");
	EXPECT_EQ(s.Height(), 0);
	EXPECT_EQ(s.HotX(), 0);
	EXPECT_EQ(s.HotY(), 0);
}

TEST(UiCursor, AllSixteenFramesAndNoMore)
{
	UiCursorState s;
	for (int i = 0; i < kUiCursorFrames; i++)
		s.SetFrame(i, "F", 1);
	EXPECT_EQ(s.Apply(40, 0, 0, 0), kUiCursorFrames);
}

TEST(UiCursor, NoFramesOrAClearGiveTheEnginesPointerBack)
{
	UiCursorState s;
	s.SetFrame(0, "A", 4);
	s.Apply(1, 0, 0, 0);
	EXPECT_EQ(s.Apply(0, 0, 0, 0), 0);
	EXPECT_EQ(s.Count(), 0);
	s.Apply(1, 0, 0, 0);
	const int before = s.Generation();
	s.Clear();
	EXPECT_EQ(s.Count(), 0);
	EXPECT_EQ(s.Generation(), before + 1);
	// [Doruk-Aksoy] Clearing what is clear changes nothing, so the glue builds nothing again each frame.
	s.Clear();
	EXPECT_EQ(s.Generation(), before + 1);
}

TEST(UiCursor, CallsSetFramesAndApplyForAllowedScriptsOnly)
{
	UiCursorState s;
	const int frame[3] = { 0, 0, 8 };
	const int apply[4] = { 1, 0, 0, 0 };
	EXPECT_EQ(ComputeUiCursorCall(s, kSetUiCursorFrame, frame, 3, "DND_CUR5", false), 0);
	EXPECT_EQ(ComputeUiCursorCall(s, kSetUiCursor, apply, 4, nullptr, false), 0);
	EXPECT_EQ(s.Count(), 0);
	EXPECT_EQ(ComputeUiCursorCall(s, kSetUiCursorFrame, frame, 2, "DND_CUR5", true), 0);
	EXPECT_EQ(ComputeUiCursorCall(s, kSetUiCursorFrame, frame, 3, nullptr, true), 1);
	EXPECT_EQ(ComputeUiCursorCall(s, kSetUiCursor, apply, 4, nullptr, true), 1);
	EXPECT_EQ(s.Texture(0), "");
	EXPECT_EQ(ComputeUiCursorCall(s, kSetUiCursorFrame, frame, 3, "DND_CUR5", true), 1);
	EXPECT_EQ(ComputeUiCursorCall(s, kSetUiCursor, apply, 3, nullptr, true), 0);
	EXPECT_EQ(ComputeUiCursorCall(s, kSetUiCursor, apply, 4, nullptr, true), 1);
	EXPECT_EQ(s.Texture(0), "DND_CUR5");
	EXPECT_EQ(ComputeUiCursorCall(s, 24139, apply, 4, nullptr, true), 0);
}

} // namespace
