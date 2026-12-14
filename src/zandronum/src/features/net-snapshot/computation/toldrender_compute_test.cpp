// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: toldrender_compute_test.cpp
//
// Description: Tests for toldrender_compute: each render field moved alone,
// a new mirror taking every one, an exact alpha told with no 63rd moved, and
// an owed alpha paid at once or at the tic a blend holds it.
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
