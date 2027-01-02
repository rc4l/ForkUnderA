// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>

#include "features/hwrender/computation/planemirror_compute.h"

using namespace zx::hwrender;

// [rc4l] wdiexsec: its reflective floors showed what lies under them on Vulkan, which drew them translucent and reflected nothing.
TEST(PlaneMirror, AFloorReflectsAnEyeAboveItAndACeilingOneBelow)
{
	EXPECT_TRUE(ComputePlaneMirrorFaces(false, -32.f, 18.f));
	EXPECT_TRUE(ComputePlaneMirrorFaces(false, -32.f, -32.f));
	EXPECT_FALSE(ComputePlaneMirrorFaces(false, -32.f, -40.f));
	EXPECT_TRUE(ComputePlaneMirrorFaces(true, 128.f, 41.f));
	EXPECT_FALSE(ComputePlaneMirrorFaces(true, 128.f, 130.f));
}

TEST(PlaneMirror, TheReflectedEyeIsAsFarBehindThePlaneAsTheEyeIsInFront)
{
	EXPECT_FLOAT_EQ(-82.f, ComputePlaneMirrorEyeZ(-32.f, 18.f));
	EXPECT_FLOAT_EQ(215.f, ComputePlaneMirrorEyeZ(128.f, 41.f));
}

// [rc4l] The clip keeps what is above a floor mirror and below a ceiling one, in mesh space where y is up; a plane at zero must not read as "no clip".
TEST(PlaneMirror, TheClipKeepsOnlyWhatTheMirrorFaces)
{
	float c[4];
	ComputePlaneMirrorClip(false, -32.f, c);
	EXPECT_GT(c[1] * 10.f + c[3], 0.f);
	EXPECT_LT(c[1] * -50.f + c[3], 0.f);
	ComputePlaneMirrorClip(true, 128.f, c);
	EXPECT_GT(c[1] * 100.f + c[3], 0.f);
	EXPECT_LT(c[1] * 200.f + c[3], 0.f);
	EXPECT_FLOAT_EQ(0.f, c[0]);
	EXPECT_FLOAT_EQ(0.f, c[2]);
	ComputePlaneMirrorClip(false, 0.f, c);
	EXPECT_NE(0.f, c[3]);
	ComputePlaneMirrorClip(true, 0.f, c);
	EXPECT_NE(0.f, c[3]);
}

TEST(PlaneMirror, OnePlaneIsOneSlotAndTheSlotsAreCapped)
{
	MirrorPlane slots[2];
	int used = 0;
	EXPECT_EQ(0, ComputePlaneMirrorSlot(slots, used, 2, MirrorPlane{ false, -32.f }));
	EXPECT_EQ(0, ComputePlaneMirrorSlot(slots, used, 2, MirrorPlane{ false, -32.f }));
	EXPECT_EQ(1, ComputePlaneMirrorSlot(slots, used, 2, MirrorPlane{ true, -32.f }));
	EXPECT_EQ(-1, ComputePlaneMirrorSlot(slots, used, 2, MirrorPlane{ false, 0.f }));
	EXPECT_EQ(2, used);
}

namespace {

// [rc4l] A plain perspective along -z (column-major, Vulkan depth 0..1), enough to put boxes in and out of view.
void Perspective(float *m)
{
	for (int i = 0; i < 16; i++) m[i] = 0.f;
	const float zn = 1.f, zf = 100.f;
	m[0] = 1.f; m[5] = 1.f; m[10] = zf / (zn - zf); m[11] = -1.f; m[14] = zf * zn / (zn - zf);
}

} // namespace

TEST(PlaneMirror, ABoxOffScreenIsSkippedAndOneOnScreenIsNot)
{
	float m[16];
	Perspective(m);
	const float inMin[3] = { -1.f, -1.f, -10.f }, inMax[3] = { 1.f, 1.f, -5.f };
	EXPECT_TRUE(ComputeBoxMayBeVisible(m, inMin, inMax));
	const float behindMin[3] = { -1.f, -1.f, 5.f }, behindMax[3] = { 1.f, 1.f, 10.f };
	EXPECT_FALSE(ComputeBoxMayBeVisible(m, behindMin, behindMax));
	const float leftMin[3] = { -50.f, -1.f, -10.f }, leftMax[3] = { -40.f, 1.f, -5.f };
	EXPECT_FALSE(ComputeBoxMayBeVisible(m, leftMin, leftMax));
	const float rightMin[3] = { 40.f, -1.f, -10.f }, rightMax[3] = { 50.f, 1.f, -5.f };
	EXPECT_FALSE(ComputeBoxMayBeVisible(m, rightMin, rightMax));
	const float upMin[3] = { -1.f, 40.f, -10.f }, upMax[3] = { 1.f, 50.f, -5.f };
	EXPECT_FALSE(ComputeBoxMayBeVisible(m, upMin, upMax));
	const float downMin[3] = { -1.f, -50.f, -10.f }, downMax[3] = { 1.f, -40.f, -5.f };
	EXPECT_FALSE(ComputeBoxMayBeVisible(m, downMin, downMax));
	const float farMin[3] = { -1.f, -1.f, -500.f }, farMax[3] = { 1.f, 1.f, -400.f };
	EXPECT_FALSE(ComputeBoxMayBeVisible(m, farMin, farMax));
	// [rc4l] A floor the eye stands on spans the screen edge and behind the eye at once, and must stay.
	const float spanMin[3] = { -60.f, -2.f, -60.f }, spanMax[3] = { 60.f, -2.f, 60.f };
	EXPECT_TRUE(ComputeBoxMayBeVisible(m, spanMin, spanMax));
}

static void ExpectRect(int x0, int y0, int x1, int y1, const MirrorPictureRect &r)
{
	EXPECT_EQ(x0, r.x0); EXPECT_EQ(y0, r.y0); EXPECT_EQ(x1, r.x1); EXPECT_EQ(y1, r.y1);
}

// [Doruk-Aksoy] The floor reads its picture upside down, so the rows it covers low on the screen are the picture's high ones; drawing the others alone would leave it black.
TEST(PlaneMirror, AReflectionIsDrawnOnlyWhereItsFloorReadsIt)
{
	float m[16];
	Perspective(m);
	const MirrorPictureRect none = { 0, 0, 0, 0 };
	const float mn[3] = { -1.f, -2.f, -8.f }, mx[3] = { 1.f, -2.f, -4.f };
	ExpectRect(373, 198, 627, 302, ComputePlaneMirrorRect(m, mn, mx, 1000, 800, 1000, 800, { 0, 0, 1000, 800 }, none));
	// [Doruk-Aksoy] Drawn at half size in the picture's top left (features/dynres), it still turns over about the whole picture.
	ExpectRect(185, 498, 315, 552, ComputePlaneMirrorRect(m, mn, mx, 500, 400, 1000, 800, { 0, 0, 500, 400 }, none));
	// [Doruk-Aksoy] A second piece of the same plane adds what it reads.
	ExpectRect(0, 0, 627, 302, ComputePlaneMirrorRect(m, mn, mx, 1000, 800, 1000, 800, { 0, 0, 1000, 800 }, { 0, 0, 10, 10 }));
}

TEST(PlaneMirror, AFloorUnderTheEyeReadsUpToItsHorizonAndOneBehindReadsNothingMore)
{
	float m[16];
	Perspective(m);
	const MirrorPictureRect none = { 0, 0, 0, 0 }, some = { 1, 2, 3, 4 };
	const float spanMin[3] = { -60.f, -2.f, -60.f }, spanMax[3] = { 60.f, -2.f, 60.f };
	ExpectRect(0, 0, 1000, 389, ComputePlaneMirrorRect(m, spanMin, spanMax, 1000, 800, 1000, 800, { 0, 0, 1000, 800 }, none));
	const float behindMin[3] = { -1.f, -2.f, 4.f }, behindMax[3] = { 1.f, -2.f, 8.f };
	ExpectRect(1, 2, 3, 4, ComputePlaneMirrorRect(m, behindMin, behindMax, 1000, 800, 1000, 800, { 0, 0, 1000, 800 }, some));
}

// [Doruk-Aksoy] A floor seen in a mirror is read only where that mirror's face shows it, and one it shows none of needs no picture.
TEST(PlaneMirror, AReflectionInsideAMirrorKeepsToWhatTheMirrorShows)
{
	float m[16];
	Perspective(m);
	const float mn[3] = { -1.f, -2.f, -8.f }, mx[3] = { 1.f, -2.f, -4.f };
	ExpectRect(400, 200, 500, 302, ComputePlaneMirrorRect(m, mn, mx, 1000, 800, 1000, 800, { 400, 0, 500, 600 }, { 0, 0, 0, 0 }));
	EXPECT_TRUE(ComputePlaneMirrorRect(m, mn, mx, 1000, 800, 1000, 800, { 0, 0, 1000, 400 }, { 0, 0, 0, 0 }).Empty());
}

// [Doruk-Aksoy] What stands behind the glass is never in the reflection, and what the glass cuts is.
TEST(PlaneMirror, OnlyABoxWhollyBehindAPlaneIsDropped)
{
	const float mn[3] = { 0.f, 0.f, 0.f }, mx[3] = { 10.f, 20.f, 30.f };
	const float beyond[4] = { 1.f, 0.f, 0.f, -11.f }, across[4] = { 1.f, 0.f, 0.f, -9.f };
	EXPECT_TRUE(ComputeBoxBehindPlane(beyond, mn, mx));
	EXPECT_FALSE(ComputeBoxBehindPlane(across, mn, mx));
	const float under[4] = { 0.f, -1.f, 0.f, -1.f }, below[4] = { 0.f, -1.f, 0.f, 5.f };
	EXPECT_TRUE(ComputeBoxBehindPlane(under, mn, mx));
	EXPECT_FALSE(ComputeBoxBehindPlane(below, mn, mx));
	const float none[4] = { 0.f, 0.f, 0.f, 0.f };
	EXPECT_FALSE(ComputeBoxBehindPlane(none, mn, mx));
}

// [Doruk-Aksoy] A box on the pass's right is off a window over its left half, and one low on it off a window over its top.
// [Doruk-Aksoy] The eye at the origin looking down -z, then the same eye moved as a stack moves it.
TEST(PlaneMirror, ABoxIsJudgedFromTheEyeTheStackMovesItTo)
{
	float m[16];
	Perspective(m);
	const float ahead[6] = { -1.f, -1.f, -9.f, 1.f, 1.f, -8.f };
	EXPECT_TRUE(ComputeBoxShowsFrom(m, ahead, 0.f, 0.f));
	EXPECT_FALSE(ComputeBoxShowsFrom(m, ahead, 0.f, -40.f)) << "the eye moved past it";
	EXPECT_FALSE(ComputeBoxShowsFrom(m, ahead, 300.f, 0.f)) << "and to one side of it";
	const float far[6] = { 299.f, -1.f, -9.f, 301.f, 1.f, -8.f };
	EXPECT_FALSE(ComputeBoxShowsFrom(m, far, 0.f, 0.f));
	EXPECT_TRUE(ComputeBoxShowsFrom(m, far, 300.f, 0.f));
}

TEST(PlaneMirror, ABoxOutsideTheShownPartOfAPassIsSkipped)
{
	const auto seen = [](const MirrorPictureRect &shown, const float mn[3], const float mx[3])
	{
		float m[16];
		Perspective(m);
		ComputeApplyNdcWindow(ComputeShownWindow(shown, 1000, 800), m);
		return ComputeBoxMayBeVisible(m, mn, mx);
	};
	const float rightMin[3] = { 2.f, 2.f, -8.f }, rightMax[3] = { 3.f, 3.f, -8.f };
	EXPECT_TRUE(seen({ 0, 0, 0, 0 }, rightMin, rightMax));
	EXPECT_TRUE(seen({ 500, 0, 1000, 400 }, rightMin, rightMax));
	EXPECT_FALSE(seen({ 0, 0, 500, 800 }, rightMin, rightMax));
	EXPECT_FALSE(seen({ 0, 400, 1000, 800 }, rightMin, rightMax));
	const NdcWindow whole = ComputeShownWindow({ 0, 0, 1000, 800 }, 1000, 800);
	EXPECT_FLOAT_EQ(1.f, whole.sx); EXPECT_FLOAT_EQ(1.f, whole.sy); EXPECT_FLOAT_EQ(0.f, whole.ox); EXPECT_FLOAT_EQ(0.f, whole.oy);
}

// [Doruk-Aksoy] The plane test must leave out just the boxes the corner test does, or a surface would go missing from a reflection.
TEST(PlaneMirror, ThePlaneTestAgreesWithTheCornerTest)
{
	float m[16];
	Perspective(m);
	const float open[4] = { 0.f, 0.f, 0.f, 0.f };
	const PassPlanes planes = ComputePassPlanes(m, open, open);
	int shown = 0, hidden = 0;
	for (int x = -30; x <= 30; x += 3)
		for (int y = -30; y <= 30; y += 6)
			for (int z = -130; z <= 20; z += 7)
			{
				const float mn[3] = { (float)x, (float)y, (float)z }, mx[3] = { x + 5.f, y + 4.f, z + 6.f };
				const bool shows = ComputeBoxMayShow(planes, mn, mx);
				EXPECT_EQ(ComputeBoxMayBeVisible(m, mn, mx), shows);
				(shows ? shown : hidden)++;
			}
	EXPECT_GT(shown, 100);
	EXPECT_GT(hidden, 100);
}

TEST(PlaneMirror, ABoxBehindTheGlassOrTheFloorDoesNotShow)
{
	float m[16];
	Perspective(m);
	const float open[4] = { 0.f, 0.f, 0.f, 0.f }, glass[4] = { 0.f, 0.f, -1.f, -12.f }, floor[4] = { 0.f, 1.f, 0.f, -2.f };
	const float mn[3] = { -1.f, -1.f, -10.f }, mx[3] = { 1.f, 1.f, -5.f };
	EXPECT_TRUE(ComputeBoxMayShow(ComputePassPlanes(m, open, open), mn, mx));
	EXPECT_FALSE(ComputeBoxMayShow(ComputePassPlanes(m, glass, open), mn, mx));
	EXPECT_FALSE(ComputeBoxMayShow(ComputePassPlanes(m, open, floor), mn, mx));
}
