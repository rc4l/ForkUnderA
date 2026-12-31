// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "fade_compute.h"
#include <gtest/gtest.h>

using namespace zx::netsnapshot;

namespace {

// [Kaori-Chani] AActor::Tick's pulse and stealth fade one tic at a time, as p_mobj.cpp writes them.
void TickOnce(int kind, int & alpha, int & visdir, int floor)
{
	if (kind == kSnapFadePulse)
	{
		if (visdir > 0)
		{
			alpha += 0x800;
			if (alpha >= 0x10000)
			{
				alpha = 0x10000;
				visdir = -1;
			}
		}
		else
		{
			alpha -= 0x800;
			if (alpha <= 0x4000)
			{
				alpha = 0x4000;
				visdir = 1;
			}
		}
	}
	else if (visdir > 0)
	{
		alpha += 2 * 0x10000 / 35;
		if (alpha > 0x10000)
		{
			alpha = 0x10000;
			visdir = 0;
		}
	}
	else if (visdir < 0)
	{
		alpha -= 3 * 0x10000 / 35 / 2;
		if (alpha < floor)
		{
			alpha = floor;
			visdir = 0;
		}
	}
}

SnapFade Anchor(int kind, int dir, int tic, int alpha)
{
	const SnapFade f = { kind, dir, tic, alpha };
	return f;
}

SnapFadeTrack Track()
{
	SnapFadeTrack t = {};
	t.lastTic = -100;
	return t;
}

} // namespace

// [Kaori-Chani] The pulse wins over stealth, as Tick tests it first.
TEST(SnapshotFade, TheKindIsThePulseFirst)
{
	EXPECT_EQ(kSnapFadePulse, ComputeFadeKind(true, true));
	EXPECT_EQ(kSnapFadePulse, ComputeFadeKind(true, false));
	EXPECT_EQ(kSnapFadeStealth, ComputeFadeKind(false, true));
	EXPECT_EQ(kSnapFadeNone, ComputeFadeKind(false, false));
}

// [Kaori-Chani] A pulse at rest falls, as Tick's else does; a fade keeps its sign.
TEST(SnapshotFade, TheDirectionIsTheVisdirAsTheKindReadsIt)
{
	EXPECT_EQ(1, ComputeFadeDir(kSnapFadePulse, 1));
	EXPECT_EQ(-1, ComputeFadeDir(kSnapFadePulse, 0));
	EXPECT_EQ(-1, ComputeFadeDir(kSnapFadePulse, -1));
	EXPECT_EQ(1, ComputeFadeDir(kSnapFadeStealth, 3));
	EXPECT_EQ(0, ComputeFadeDir(kSnapFadeStealth, 0));
	EXPECT_EQ(-1, ComputeFadeDir(kSnapFadeStealth, -2));
}

// [Kaori-Chani] The constants are p_mobj.cpp's, the pulse's period 24 tics down and 24 up.
TEST(SnapshotFade, TheStepsAreTicks)
{
	EXPECT_EQ(3744, kSnapFadeStealthIn);
	EXPECT_EQ(2808, kSnapFadeStealthOut);
	EXPECT_EQ(48, kSnapFadePulsePeriod);
}

// [Kaori-Chani] The pulse at any tic after any anchor in the range is where Tick's loop puts it.
TEST(SnapshotFade, ThePulseFollowsTicksLoop)
{
	const int starts[] = { 0, 1, 0x3FFF, 0x4000, 0x4001, 0x8000, 0xA123, 0xF800, 0xFFFF, 0x10000 };
	for (int s = 0; s < (int)(sizeof(starts) / sizeof(starts[0])); ++s)
	{
		for (int dir = -1; dir <= 1; dir += 2)
		{
			int a = starts[s], v = dir;
			for (int n = 0; n <= 400; ++n)
			{
				int got = 0, gotDir = 0;
				ComputeFadeAt(Anchor(kSnapFadePulse, dir, 1000, starts[s]), n, 0, got, gotDir);
				ASSERT_EQ(a, got) << "start " << starts[s] << " dir " << dir << " n " << n;
				ASSERT_EQ((v > 0) ? 1 : -1, gotDir) << "start " << starts[s] << " n " << n;
				TickOnce(kSnapFadePulse, a, v, 0);
			}
		}
	}
}

// [Kaori-Chani] A pulse anchored an hour back is where 126,000 tics of Tick put it, by its period.
TEST(SnapshotFade, ALongPulseIsTakenByItsPeriod)
{
	int a = 0x6800, v = 1;
	for (int n = 0; n < 126000; ++n)
		TickOnce(kSnapFadePulse, a, v, 0);
	int got = 0, dir = 0;
	ComputeFadeAt(Anchor(kSnapFadePulse, 1, 5, 0x6800), 126000, 0, got, dir);
	EXPECT_EQ(a, got);
	EXPECT_EQ(v, dir);
}

// [Kaori-Chani] The stealth fade in either direction, to its clamp and past it, as Tick's loop.
TEST(SnapshotFade, TheStealthFadeFollowsTicksLoop)
{
	const int starts[] = { 0, 1, 0x1000, 0x8000, 0x10000 - 3744 * 3, 0xFFFF, 0x10000 };
	const int floors[] = { 0, 0x2000, 0x9000 };
	for (int s = 0; s < (int)(sizeof(starts) / sizeof(starts[0])); ++s)
	{
		for (int fl = 0; fl < (int)(sizeof(floors) / sizeof(floors[0])); ++fl)
		{
			for (int dir = -1; dir <= 1; ++dir)
			{
				int a = starts[s], v = dir;
				for (int n = 0; n <= 60; ++n)
				{
					int got = 0, gotDir = 0;
					ComputeFadeAt(Anchor(kSnapFadeStealth, dir, 7, starts[s]), n, floors[fl], got,
						gotDir);
					ASSERT_EQ(a, got) << "start " << starts[s] << " floor " << floors[fl]
						<< " dir " << dir << " n " << n;
					ASSERT_EQ(v, gotDir) << "start " << starts[s] << " n " << n;
					TickOnce(kSnapFadeStealth, a, v, floors[fl]);
				}
			}
		}
	}
}

// [Kaori-Chani] A rise landing on opaque stays rising one more tic, as Tick clamps only past it.
TEST(SnapshotFade, ARiseLandingOnOpaqueClampsTheTicAfter)
{
	int got = 0, dir = 0;
	ComputeFadeAt(Anchor(kSnapFadeStealth, 1, 0, 0x10000 - 3744 * 2), 2, 0, got, dir);
	EXPECT_EQ(0x10000, got);
	EXPECT_EQ(1, dir);
	ComputeFadeAt(Anchor(kSnapFadeStealth, 1, 0, 0x10000 - 3744 * 2), 3, 0, got, dir);
	EXPECT_EQ(0x10000, got);
	EXPECT_EQ(0, dir);
}

// [Kaori-Chani] Before its anchor a mirror draws the anchor's alpha, and a bad wire's is clamped.
TEST(SnapshotFade, BeforeTheAnchorAndOffTheRange)
{
	int got = 0, dir = 0;
	ComputeFadeAt(Anchor(kSnapFadePulse, 1, 50, 0x8000), -3, 0, got, dir);
	EXPECT_EQ(0x8000, got);
	EXPECT_EQ(1, dir);
	ComputeFadeAt(Anchor(kSnapFadePulse, -1, 0, 0x7FFFFFFF), 1, 0, got, dir);
	EXPECT_EQ(0x10000 - 0x800, got);
	ComputeFadeAt(Anchor(kSnapFadeStealth, 1, 0, -5), 1, 0, got, dir);
	EXPECT_EQ(3744, got);
	ComputeFadeAt(Anchor(kSnapFadeNone, 1, 0, 0x9000), 30, 0, got, dir);
	EXPECT_EQ(0x9000, got) << "no kind moves nothing";
}

// [Kaori-Chani] A pulse is anchored the tic its alpha moves and kept while Tick follows the anchor.
TEST(SnapshotFade, APulseIsAnchoredOnceAndKept)
{
	SnapFadeTrack t = Track();
	ComputeFadeTrack(t, kSnapFadePulse, 0, 0x10000, 100, 0);
	EXPECT_EQ(kSnapFadeNone, t.held.kind) << "nothing to read a move from on the first tic";
	int a = 0x10000, v = 0;
	TickOnce(kSnapFadePulse, a, v, 0);
	ComputeFadeTrack(t, kSnapFadePulse, v, a, 101, 0);
	ASSERT_EQ(kSnapFadePulse, t.held.kind);
	EXPECT_EQ(101, t.held.tic);
	EXPECT_EQ(0xF800, t.held.alpha);
	EXPECT_EQ(-1, t.held.dir);
	for (int tic = 102; tic < 300; ++tic)
	{
		TickOnce(kSnapFadePulse, a, v, 0);
		ComputeFadeTrack(t, kSnapFadePulse, v, a, tic, 0);
		ASSERT_EQ(101, t.held.tic) << "kept at " << tic;
		EXPECT_EQ(0xF800, ComputeFadeWordAlpha(t, a)) << "the word holds the anchor's";
	}
}

// [Kaori-Chani] An alpha off the anchor's path takes a new anchor where it moved, none where not.
TEST(SnapshotFade, AnAlphaOffThePathReanchorsOrDrops)
{
	SnapFadeTrack t = Track();
	t.held = Anchor(kSnapFadeStealth, -1, 10, 0x10000);
	t.lastAlpha = 0x10000 - 2808;
	t.lastTic = 10;
	ComputeFadeTrack(t, kSnapFadeStealth, -1, 0x10000 - 2808, 11, 0);
	EXPECT_EQ(10, t.held.tic) << "on its path";
	ComputeFadeTrack(t, kSnapFadeStealth, -1, 0x10000, 12, 0);
	ASSERT_EQ(kSnapFadeStealth, t.held.kind) << "a flash back to opaque";
	EXPECT_EQ(12, t.held.tic);
	EXPECT_EQ(0x10000, t.held.alpha);
	ComputeFadeTrack(t, kSnapFadeStealth, -1, 0x10000, 13, 0);
	EXPECT_EQ(kSnapFadeNone, t.held.kind) << "held still, as on a frozen level";
	EXPECT_EQ(0x10000, ComputeFadeWordAlpha(t, 0x10000)) << "the word the live alpha";
}

// [Kaori-Chani] A fade done stays held at its clamp, so nothing travels when it stops.
TEST(SnapshotFade, AFinishedFadeIsKept)
{
	SnapFadeTrack t = Track();
	t.held = Anchor(kSnapFadeStealth, -1, 10, 0x4000);
	t.lastTic = 30;
	t.lastAlpha = 0x2000;
	ComputeFadeTrack(t, kSnapFadeStealth, 0, 0x2000, 31, 0x2000);
	EXPECT_EQ(10, t.held.tic);
}

// [Kaori-Chani] A move since the capture before anchors across a 3-tic catch-up, not past a second
// apart, and a stealth actor at rest has none (c44d10b).
TEST(SnapshotFade, AMoveSinceTheCaptureBeforeAnchorsAcrossACatchUp)
{
	SnapFadeTrack t = Track();
	t.lastTic = 40;
	t.lastAlpha = 0x8000;
	ComputeFadeTrack(t, kSnapFadeStealth, -1, 0x7000, 43, 0);
	EXPECT_EQ(kSnapFadeStealth, t.held.kind);
	EXPECT_EQ(43, t.held.tic);
	EXPECT_EQ(0x7000, t.held.alpha);
	ComputeFadeTrack(t, kSnapFadeStealth, 0, 0x7000, 44, 0);
	EXPECT_EQ(kSnapFadeNone, t.held.kind);
	EXPECT_EQ(44, t.lastTic);
	ComputeFadeTrack(t, kSnapFadeStealth, -1, 0x6000, 44 + kSnapFadeMoveGap + 1, 0);
	EXPECT_EQ(kSnapFadeNone, t.held.kind) << "a move more than a second apart";
	t.lastTic = 200;
	ComputeFadeTrack(t, kSnapFadeStealth, -1, 0x5000, 199, 0);
	EXPECT_EQ(kSnapFadeNone, t.held.kind) << "a capture before the last";
}

// [Kaori-Chani] No kind, or an alpha outside 0 to opaque, drops the anchor whatever it held.
TEST(SnapshotFade, NoKindOrAnAlphaOffTheRangeDrops)
{
	SnapFadeTrack t = Track();
	t.held = Anchor(kSnapFadePulse, 1, 0, 0x8000);
	ComputeFadeTrack(t, kSnapFadeNone, 1, 0x8800, 1, 0);
	EXPECT_EQ(kSnapFadeNone, t.held.kind);
	t.held = Anchor(kSnapFadePulse, 1, 0, 0x8000);
	ComputeFadeTrack(t, kSnapFadePulse, 1, 0x10001, 2, 0);
	EXPECT_EQ(kSnapFadeNone, t.held.kind);
	t.held = Anchor(kSnapFadePulse, 1, 0, 0x8000);
	ComputeFadeTrack(t, kSnapFadePulse, 1, -1, 3, 0);
	EXPECT_EQ(kSnapFadeNone, t.held.kind);
}

// [Kaori-Chani] A pulse's anchor met by a stealth fade is a new kind, anchored where it moved.
TEST(SnapshotFade, AnotherKindReanchors)
{
	SnapFadeTrack t = Track();
	t.held = Anchor(kSnapFadePulse, 1, 0, 0x8000);
	t.lastTic = 4;
	t.lastAlpha = 0x9000;
	ComputeFadeTrack(t, kSnapFadeStealth, -1, 0x9000 - 2808, 5, 0);
	EXPECT_EQ(kSnapFadeStealth, t.held.kind);
	EXPECT_EQ(5, t.held.tic);
}

// [Kaori-Chani] An alpha on the anchor's path heading the other way is a new anchor.
TEST(SnapshotFade, TheRightAlphaTheWrongWayReanchors)
{
	SnapFadeTrack t = Track();
	t.held = Anchor(kSnapFadeStealth, 1, 10, 0x8000);
	t.lastTic = 10;
	t.lastAlpha = 0x8000;
	ComputeFadeTrack(t, kSnapFadeStealth, -1, 0x8000 + 3744, 11, 0);
	ASSERT_EQ(kSnapFadeStealth, t.held.kind);
	EXPECT_EQ(11, t.held.tic) << "the rise's alpha, but falling";
	EXPECT_EQ(-1, t.held.dir);
	EXPECT_EQ(0x8000 + 3744, t.held.alpha);
}

// [Kaori-Chani] A mirror's elapsed tics count to the tic its animation is at, across the low word's
// wrap, which is the clock less the tics it is behind.
TEST(SnapshotFade, TheElapsedTicsAreTheMirrorAnimations)
{
	EXPECT_EQ(8, ComputeFadeElapsed(1000, 1000, 992)) << "at the clock";
	EXPECT_EQ(6, ComputeFadeElapsed(1000, 998, 992)) << "held 2 behind";
	EXPECT_EQ(-2, ComputeFadeElapsed(1000, 990, 992)) << "before the anchor";
	EXPECT_EQ(13, ComputeFadeElapsed(1000, 1005, 992)) << "set 5 past the clock";
	EXPECT_EQ(0xFFFE - 0xFFF0, ComputeFadeElapsed(0x10005, 0xFFFE, 0xFFF0)) << "across the wrap";
}
