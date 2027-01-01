// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: toldrender_compute_test.cpp
//
// Description: Tests for toldrender_compute: each render field moved alone,
// a new mirror taking every one, an exact alpha told with no 63rd moved, an
// owed alpha paid at once or at the tic a blend holds it, and a flagged
// mirror's told looks kept in tic order and shown a tic behind the clock model.
//
//-----------------------------------------------------------------------------

#include "toldrender_compute.h"
#include <gtest/gtest.h>

using namespace zx::netsnapshot;

// [Kaori-Chani] A render word of a translation, a style index and an alpha 63rd, as the wire packs.
static DWORD toldtest_Word(DWORD translation, BYTE style, BYTE alpha63)
{
	return (translation & SNAP_RS_TRANS_MASK)
		| (((translation >> SNAP_RS_TRANS_SHIFT) & SNAP_RS_TRANSTYPE_MASK)
			<< SNAP_RS_TRANSTYPE_SHIFT)
		| (((DWORD)style & SNAP_RS_STYLE_MASK) << SNAP_RS_STYLE_SHIFT)
		| (((DWORD)alpha63 & SNAP_RS_ALPHA_MASK) << SNAP_RS_ALPHA_SHIFT);
}

TEST(SnapshotToldRender, ANewMirrorTakesEveryField)
{
	const DWORD w = toldtest_Word(0, 1, 0);
	EXPECT_EQ((unsigned int)SNAP_TOLD_RENDER, ComputeToldRender(true, w, w, 0, 0));
	EXPECT_EQ(7u, (unsigned int)SNAP_TOLD_RENDER);
}

TEST(SnapshotToldRender, AnUnmovedWordAndAlphaWriteNothing)
{
	const DWORD w = toldtest_Word((3u << 16) | 5u, 4, 32);
	EXPECT_EQ(0u, ComputeToldRender(false, w, w, 900, 900)) << "a client's own write stands";
}

TEST(SnapshotToldRender, EachFieldMovesAlone)
{
	const DWORD w = toldtest_Word((3u << 16) | 5u, 4, 32);
	EXPECT_EQ((unsigned int)SNAP_TOLD_TRANSLATION,
		ComputeToldRender(false, w, toldtest_Word((3u << 16) | 6u, 4, 32), 0, 0)) << "the index";
	EXPECT_EQ((unsigned int)SNAP_TOLD_TRANSLATION,
		ComputeToldRender(false, w, toldtest_Word((2u << 16) | 5u, 4, 32), 0, 0)) << "the type";
	EXPECT_EQ((unsigned int)SNAP_TOLD_STYLE,
		ComputeToldRender(false, w, toldtest_Word((3u << 16) | 5u, 2, 32), 0, 0));
	EXPECT_EQ((unsigned int)SNAP_TOLD_ALPHA,
		ComputeToldRender(false, w, toldtest_Word((3u << 16) | 5u, 4, 63), 0, 0));
	EXPECT_EQ((unsigned int)(SNAP_TOLD_TRANSLATION | SNAP_TOLD_ALPHA),
		ComputeToldRender(false, w, toldtest_Word(0, 4, 0), 0, 0));
}

TEST(SnapshotToldRender, AnExactAlphaToldAloneMovesTheAlpha)
{
	const DWORD w = toldtest_Word(0, 4, 32);
	EXPECT_EQ((unsigned int)SNAP_TOLD_ALPHA, ComputeToldRender(false, w, w, 0, 32768))
		<< "0.5 told exactly, its 63rd unmoved";
	EXPECT_EQ((unsigned int)SNAP_TOLD_ALPHA, ComputeToldRender(false, w, w, 32768, 0))
		<< "the exact alpha let go";
}

TEST(SnapshotToldRender, AnOwedAlphaIsPaidAtOnceOrAtTheBlendsTic)
{
	EXPECT_FALSE(ComputeToldAlphaPaid(false, false, true)) << "nothing owed";
	EXPECT_FALSE(ComputeToldAlphaPaid(false, true, true));
	EXPECT_TRUE(ComputeToldAlphaPaid(true, false, false)) << "unblended, at once";
	EXPECT_TRUE(ComputeToldAlphaPaid(true, true, true)) << "the tic holds the told alpha";
	EXPECT_FALSE(ComputeToldAlphaPaid(true, true, false)) << "mid-tic, the blend waits";
}

// [Kaori-Chani] A told look of `mask` on `tic`, each field `v`.
static SnapToldLook toldtest_Look(int tic, unsigned int mask, int v)
{
	SnapToldLook told = {};
	told.tic = tic;
	told.mask = mask;
	told.angle = (DWORD)v;
	told.roll = (DWORD)v;
	told.pitch = (fixed_t)(long long)v;
	told.alpha = (fixed_t)(long long)v;
	told.scaleX = (fixed_t)(long long)v;
	told.scaleY = (fixed_t)(long long)v;
	return told;
}

// [Kaori-Chani] A ring keeps its tics in order, a late record's between, a props set's onto its
// record's tic, and a full one drops its oldest or a look older than all it keeps (netinterplooks).
TEST(SnapshotToldRender, AFlaggedMirrorsToldLooksAreKeptInTicOrder)
{
	SnapToldLooks r = {};
	ComputeLooksTell(r, toldtest_Look(10, SNAP_LOOK_ANGLE, 100));
	ComputeLooksTell(r, toldtest_Look(12, SNAP_LOOK_ANGLE | SNAP_LOOK_PITCH, 120));
	ComputeLooksTell(r, toldtest_Look(11, SNAP_LOOK_ALPHA, 110));
	ASSERT_EQ(3u, r.count);
	EXPECT_EQ(10, r.e[0].tic);
	EXPECT_EQ(11, r.e[1].tic) << "a late record's tic between";
	EXPECT_EQ(12, r.e[2].tic);
	ComputeLooksTell(r, toldtest_Look(12, SNAP_LOOK_ROLL | SNAP_LOOK_SCALE, 7));
	ComputeLooksTell(r, toldtest_Look(10, SNAP_LOOK_PITCH | SNAP_LOOK_ALPHA, 9));
	ASSERT_EQ(3u, r.count) << "onto the tics kept";
	EXPECT_EQ((unsigned int)(SNAP_LOOK_ANGLE | SNAP_LOOK_PITCH | SNAP_LOOK_ROLL | SNAP_LOOK_SCALE),
		r.e[2].mask);
	EXPECT_EQ(120u, r.e[2].angle) << "the record's angle stands";
	EXPECT_EQ((fixed_t)(long long)120, r.e[2].pitch);
	EXPECT_EQ(7u, r.e[2].roll);
	EXPECT_EQ((fixed_t)(long long)7, r.e[2].scaleX);
	EXPECT_EQ((fixed_t)(long long)7, r.e[2].scaleY);
	EXPECT_EQ(100u, r.e[0].angle);
	EXPECT_EQ((fixed_t)(long long)9, r.e[0].pitch);
	EXPECT_EQ((fixed_t)(long long)9, r.e[0].alpha);
	ComputeLooksTell(r, toldtest_Look(11, SNAP_LOOK_ANGLE, 111));
	EXPECT_EQ(111u, r.e[1].angle) << "a record's angle onto a tic a props set told";
	for (int tic = 13; tic <= 21; tic += 2)
		ComputeLooksTell(r, toldtest_Look(tic, SNAP_LOOK_ANGLE, tic));
	ASSERT_EQ(SNAP_LOOKS_RING, r.count);
	EXPECT_EQ(10, r.e[0].tic);
	EXPECT_EQ(21, r.e[7].tic);
	ComputeLooksTell(r, toldtest_Look(16, SNAP_LOOK_ANGLE, 16));
	ASSERT_EQ(SNAP_LOOKS_RING, r.count);
	EXPECT_EQ(11, r.e[0].tic) << "the oldest dropped";
	EXPECT_EQ(15, r.e[3].tic);
	EXPECT_EQ(16, r.e[4].tic) << "between, in order";
	EXPECT_EQ(17, r.e[5].tic);
	ComputeLooksTell(r, toldtest_Look(5, SNAP_LOOK_ANGLE, 5));
	EXPECT_EQ(11, r.e[0].tic) << "older than all a full ring keeps";
	ComputeLooksTell(r, toldtest_Look(21, SNAP_LOOK_ROLL, 3));
	EXPECT_EQ((unsigned int)(SNAP_LOOK_ANGLE | SNAP_LOOK_ROLL), r.e[7].mask) << "onto, when full";
}

// [Kaori-Chani] A pick is the newest entry telling its field at or before the tic (netinterplooks).
TEST(SnapshotToldRender, APickIsTheNewestTellingItsFieldByTheTic)
{
	SnapToldLooks r = {};
	EXPECT_EQ(-1, ComputeLooksPick(r, 10, SNAP_LOOK_ANGLE)) << "none kept";
	ComputeLooksTell(r, toldtest_Look(10, SNAP_LOOK_ANGLE, 100));
	ComputeLooksTell(r, toldtest_Look(11, SNAP_LOOK_ALPHA, 110));
	ComputeLooksTell(r, toldtest_Look(12, SNAP_LOOK_ANGLE | SNAP_LOOK_ROLL, 120));
	EXPECT_EQ(0, ComputeLooksPick(r, 11, SNAP_LOOK_ANGLE)) << "an alpha-only tic passed over";
	EXPECT_EQ(2, ComputeLooksPick(r, 12, SNAP_LOOK_ANGLE));
	EXPECT_EQ(2, ComputeLooksPick(r, 40, SNAP_LOOK_ANGLE)) << "past the newest, the newest";
	EXPECT_EQ(-1, ComputeLooksPick(r, 9, SNAP_LOOK_ANGLE)) << "before all";
	EXPECT_EQ(1, ComputeLooksPick(r, 12, SNAP_LOOK_ALPHA));
	EXPECT_EQ(-1, ComputeLooksPick(r, 12, SNAP_LOOK_PITCH)) << "a field never told";
}

// [Kaori-Chani] The looks tic steps one a client tic in a band about the model's less one and its
// spread, or the newest's less a lag with no trusted model, however records or the fit wobble.
TEST(SnapshotToldRender, ALooksTicStepsOneATicInABandBehindTheModel)
{
	EXPECT_EQ(99, ComputeLooksTic(0, false, 1, true, 100.6, 0.0, 101)) << "the model less one";
	EXPECT_EQ(98, ComputeLooksTic(0, false, 1, true, 100.6, 0.5, 101)) << "and its spread's lag";
	const double model[4] = { 100.2, 101.2, 102.2, 103.2 };
	const int newest[4] = { 101, 101, 104, 104 };
	int shown = 0;
	for (int k = 0; k < 4; ++k)
	{
		shown = ComputeLooksTic(shown, k > 0, 1, true, model[k], 0.0, newest[k]);
		EXPECT_EQ(99 + k, shown) << "a tic each, as records arrive none or two at a time";
	}
	const double wobble[4] = { 100.95, 102.05, 102.9, 104.1 };
	shown = 0;
	for (int k = 0; k < 4; ++k)
	{
		shown = ComputeLooksTic(shown, k > 0, 1, true, wobble[k], 0.0, 105);
		EXPECT_EQ(99 + k, shown) << "a tic each, as the fit wobbles about a whole tic";
	}
	EXPECT_EQ(100, ComputeLooksTic(100, true, 1, true, 99.9, 0.0, 101)) << "ahead: held";
	EXPECT_EQ(100, ComputeLooksTic(95, true, 1, true, 101.2, 0.0, 105)) << "behind: caught up";
	EXPECT_EQ(207, ComputeLooksTic(206, true, 1, true, 210.36, 0.25, 209))
		<< "a target risen a tic and more as the spread fell: still one on";
	EXPECT_EQ(102, ComputeLooksTic(100, true, 2, true, 103.2, 0.0, 105)) << "a frame of 2 tics";
	EXPECT_EQ(101, ComputeLooksTic(100, true, 0, true, 102.2, 0.0, 105)) << "at least one on";
	EXPECT_EQ(101, ComputeLooksTic(0, false, 1, true, 104.2, 0.0, 101)) << "past the newest: none";
	EXPECT_EQ(94, ComputeLooksTic(0, false, 1, true, 80.0, 0.0, 101)) << "in the ring's reach";
	EXPECT_EQ(99, ComputeLooksTic(0, false, 1, false, 0.0, 0.0, 101)) << "no model: newest - 1.5";
	const int untrusted[5] = { 101, 101, 103, 103, 104 };
	shown = 0;
	for (int k = 0; k < 5; ++k)
	{
		shown = ComputeLooksTic(shown, k > 0, 1, false, 0.0, 0.0, untrusted[k]);
		EXPECT_EQ(99 + k, shown)
			<< "a tic each with no model, as records arrive none or two at once";
	}
	EXPECT_EQ(102, ComputeLooksTic(97, true, 1, false, 0.0, 0.0, 104)) << "no model: caught up";
	EXPECT_EQ(103, ComputeLooksTic(103, true, 1, false, 0.0, 0.0, 101)) << "and still never back";
	shown = ComputeLooksTic(0, false, 1, false, 0.0, 0.0, 383);
	EXPECT_EQ(381, shown);
	EXPECT_EQ(382, ComputeLooksTic(shown, true, 1, true, 384.97, 0.06, 384))
		<< "the tic trust arrives steps one, though the model reads a tic past the newest";
}

// [Kaori-Chani] A client script's look on a player holds till the server's own of it moves, and no
// longer, whatever else the server tells meanwhile.
TEST(SnapshotToldRender, AScriptsLookHoldsTillTheServersMoves)
{
	const unsigned int all = SNAP_OWN_TRANSLATION | SNAP_OWN_STYLE | SNAP_OWN_ALPHA
		| SNAP_OWN_SCALEX | SNAP_OWN_SCALEY | SNAP_OWN_STENCIL;
	const SnapLooksTold was = { 0, 0, 256, 256, 0x102030 };
	const auto left = [&](SnapLooksTold now) { return all & ~ComputeOwnLooksLeft(all, was, now); };
	EXPECT_EQ(0u, left(was));
	SnapLooksTold now = was;
	now.word ^= 1u << SNAP_RS_ALPHA_SHIFT;
	EXPECT_EQ((unsigned int)SNAP_OWN_ALPHA, left(now));
	now = was;
	now.exact = 9;
	EXPECT_EQ((unsigned int)SNAP_OWN_ALPHA, left(now)) << "an exact alpha alone";
	now = was;
	now.word ^= 1u << SNAP_RS_STYLE_SHIFT;
	EXPECT_EQ((unsigned int)SNAP_OWN_STYLE, left(now));
	now = was;
	now.word ^= 1u;
	EXPECT_EQ((unsigned int)SNAP_OWN_TRANSLATION, left(now));
	now = was;
	now.scaleX = 512;
	EXPECT_EQ((unsigned int)SNAP_OWN_SCALEX, left(now));
	now = was;
	now.scaleY = 512;
	EXPECT_EQ((unsigned int)SNAP_OWN_SCALEY, left(now)) << "each axis of its own, as told";
	now = was;
	now.stencil = 0;
	EXPECT_EQ((unsigned int)SNAP_OWN_STENCIL, left(now));
	EXPECT_EQ(0u, ComputeOwnLooksLeft(0, was, now)) << "none written, none kept";
}

// [MGOOOOOO] So does the place and heading a client gave a thing itself, each part for itself.
TEST(SnapshotToldRender, AClientsOwnPoseHoldsTillTheServersMoves)
{
	const unsigned int all = SNAP_OWN_PLACE | SNAP_OWN_ANGLE | SNAP_OWN_PITCH;
	const SnapPoseTold was = { { fixed_t(1), fixed_t(2), fixed_t(3) }, 4, fixed_t(5) };
	const auto lost = [&](const SnapPoseTold& now) { return all & ~ComputeOwnPoseLeft(all, was, now); };
	EXPECT_EQ(0u, lost(was));
	const unsigned int axes[3] = { SNAP_OWN_X, SNAP_OWN_Y, SNAP_OWN_Z };
	for (int k = 0; k < 3; ++k)
	{
		SnapPoseTold now = was;
		now.at[k] = fixed_t(9);
		EXPECT_EQ(axes[k], lost(now));
	}
	SnapPoseTold now = was;
	now.angle = 9;
	EXPECT_EQ((unsigned int)SNAP_OWN_ANGLE, lost(now));
	now = was;
	now.pitch = fixed_t(9);
	EXPECT_EQ((unsigned int)SNAP_OWN_PITCH, lost(now));
	EXPECT_EQ(0u, ComputeOwnPoseLeft(0, was, now)) << "none given, none kept";
}
