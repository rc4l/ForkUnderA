// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: format_test.cpp
//
// Description: Tests for format.h's position frame: the extent rule, every
// position field on both sides of a nonzero origin at the narrow limits and
// one past them, the checksum's narrow pin, and the same again on a frame
// wide in x and y which no 32-bit build ever produced.
//
//-----------------------------------------------------------------------------

#include "format.h"
#include "features/net-snapshot/computation/missilerun_compute.h"
#include "record.h"		// CsnapStreamVersion
#include "computation/anim_compute.h"	// SNAP_MS_CATCHUP
#include <gtest/gtest.h>

#include <string.h>
#include <stdlib.h>		// abs
#include <vector>

#include "doomdef.h"		// TICRATE

using namespace zx::netsnapshot;

// [Kaori-Chani] The checksum block's inputs, the same on every compiler, unlike rand(), whose 15
// bits on MSVC never reached the sign bit or a rounding half.
#define FORMATTEST_SEED		0x9E3779B9u

static DWORD formattest_Next(DWORD& s)
{
	s ^= s << 13;
	s ^= s >> 17;
	s ^= s << 5;
	return s;
}

// [Kaori-Chani] A frame with a nonzero origin, which a 32-bit fixed_t never produced, so only
// this runs the offset paths. x spans [-32668, 32867] and y [-32868, 32667], so each axis has one
// limit a 16.16 fixed_t could reach; a 48.16 one reaches both, and the cases below use the
// reachable ones either way.
static SnapFrame formattest_OffsetFrame(unsigned int* pClamped)
{
	SnapFrame f = FrameNarrow();
	f.origin[0] = 100;
	f.origin[1] = -100;
	f.origin[2] = 7;
	f.pClamped = pClamped;
	return f;
}

// [Kaori-Chani] A frame wide in x and y, narrow in z, placed so each wide axis has one limit a
// 16.16 fixed_t reaches: x spans [-1000, 16776215] and y [-16776216, 999].
static SnapFrame formattest_WideFrame(unsigned int* pClamped)
{
	SnapFrame f = FrameNarrow();
	f.origin[0] = 8387608;
	f.origin[1] = -8387608;
	f.origin[2] = 7;
	f.width[0] = SNAP_FRAME_WIDE;
	f.width[1] = SNAP_FRAME_WIDE;
	f.pClamped = pClamped;
	return f;
}

static const fixed_t FORMATTEST_XLO = -32668 * FRACUNIT;
// [Kaori-Chani] The top of y's 16.16 range from the origin, which a 48.16 fixed_t still holds.
static const fixed_t FORMATTEST_YHI = -100 * FRACUNIT + (fixed_t)0x7FFFFFFF;

// [Kaori-Chani] Origin 0 while the extent and its clamped margin fit plus or minus 32k, else
// centred, wide past 65,535 units and overflowing past 16,777,215.
TEST(SnapshotFormat, TheExtentDecidesTheFramesOriginAndWidth)
{
	const long long lo[3] = { -1000, -30000, 0 }, hi[3] = { 1000, 30000, 100 };
	bool bOver = true;
	const SnapFrame a = FrameFromExtent(lo, hi, -32768, 32767, &bOver);
	EXPECT_EQ(0, a.origin[0]);
	EXPECT_EQ(0, a.origin[1]);
	EXPECT_EQ(0, a.origin[2]);
	EXPECT_FALSE(bOver);
	EXPECT_EQ(SNAP_FRAME_NARROW, a.width[0]);
	EXPECT_EQ(SNAP_FRAME_NARROW, a.width[1]);

	const long long lo2[3] = { 10000, -50000, -5000 }, hi2[3] = { 60000, 100000, 0 };
	bool bOver2 = true;
	const SnapFrame b = FrameFromExtent(lo2, hi2, -0x80000000LL, 0x7FFFFFFFLL, &bOver2);
	EXPECT_EQ(35000, b.origin[0]);
	EXPECT_EQ(25000, b.origin[1]);
	EXPECT_EQ(0, b.origin[2]);
	EXPECT_FALSE(bOver2);
	EXPECT_EQ(SNAP_FRAME_NARROW, b.width[0]);
	EXPECT_EQ(SNAP_FRAME_WIDE, b.width[1]);
	EXPECT_EQ(SNAP_FRAME_NARROW, b.width[2]);
	EXPECT_EQ(NULL, b.pClamped);

	const long long lo3[3] = { -10000000, 0, 0 }, hi3[3] = { 10000000, 0, 0 };
	bool bOver3 = false;
	const SnapFrame c = FrameFromExtent(lo3, hi3, -0x80000000LL, 0x7FFFFFFFLL, &bOver3);
	EXPECT_EQ(0, c.origin[0]);
	EXPECT_EQ(SNAP_FRAME_WIDE, c.width[0]);
	EXPECT_TRUE(bOver3) << "an axis past 16,777,215 units overflows a wide frame";
}

// [Kaori-Chani] Rounded and floored, each clamped at both ends and counted; the floored values
// relative to the origin as the point sound sends them.
TEST(SnapshotFormat, TheFramesQuantizersRoundFloorAndClamp)
{
	unsigned int clamps = 0;
	const SnapFrame f = formattest_OffsetFrame(&clamps);

	EXPECT_EQ(-32668, QuantPosIn(f, 0, FORMATTEST_XLO));
	EXPECT_EQ(-32668, QuantPosIn(f, 0, FORMATTEST_XLO - FRACUNIT / 2 - 1));
	EXPECT_EQ(32667, QuantPosIn(f, 1, 32667 * FRACUNIT + FRACUNIT / 2 - 1));
	EXPECT_EQ(32667, QuantPosIn(f, 1, 32667 * FRACUNIT + FRACUNIT / 2));

	EXPECT_EQ(-32668, FloorPosIn(f, 0, FORMATTEST_XLO));
	EXPECT_EQ(-32668, FloorPosIn(f, 0, FORMATTEST_XLO - 1));
	EXPECT_EQ(32667, FloorPosIn(f, 1, 32668 * FRACUNIT - 1));
	EXPECT_EQ(32667, FloorPosIn(f, 1, 32668 * FRACUNIT));

	// [Kaori-Chani] 99.5 floors to 99, one below the origin; -0.5 to -1; 100.5 to the origin.
	const fixed_t v[3] =
		{ 99 * FRACUNIT + FRACUNIT / 2, -FRACUNIT / 2, 100 * FRACUNIT + FRACUNIT / 2 };
	const int rel[3] = { -1, -101, 0 };
	for (unsigned int i = 0; i < 3; ++i)
	{
		const SDWORD r = PosRel(f, 0, FloorPosIn(f, 0, v[i]));
		EXPECT_EQ(rel[i], r) << "case " << i;
		EXPECT_EQ(v[i] & ~(FRACUNIT - 1), DequantPos(PosAbs(f, 0, r))) << "case " << i;
	}

	EXPECT_EQ(4u, clamps) << "two rounded and two floored values sit past a limit";
}

// [Kaori-Chani] The values are already in the frame, so nothing clamps: the limits, and either
// side of the origin.
TEST(SnapshotFormat, TheFramesGroupsAndBranchEventRoundTrip)
{
	unsigned int clamps = 0;
	const SnapFrame f = formattest_OffsetFrame(&clamps);
	const SDWORD xs[] = { -32668, 99, 100, 101, 32867 };
	const SDWORD ys[] = { -32868, -101, -100, -99, 32667 };
	const SDWORD zs[] = { -32761, 6, 7, 8, 32774 };

	for (unsigned int i = 0; i < sizeof(xs) / sizeof(xs[0]); ++i)
	{
		SnapEntityState e, r;
		memset(&e, 0, sizeof(e));
		memset(&r, 0, sizeof(r));
		e.qx = xs[i];
		e.qy = ys[i];
		e.qz = zs[i];
		BYTE buf[SNAP_MAX_EVENT_BYTES];
		WriteGroups(buf, f, e, (BYTE)(SNAPGRP_POS | SNAPGRP_POSZ));
		ReadGroups(buf, f, r, (BYTE)(SNAPGRP_POS | SNAPGRP_POSZ));
		EXPECT_EQ((WORD)(SWORD)(xs[i] - 100), Read16(buf)) << "case " << i;
		EXPECT_EQ((WORD)(SWORD)(ys[i] + 100), Read16(buf + 2)) << "case " << i;
		EXPECT_EQ(e.qx, r.qx) << "case " << i;
		EXPECT_EQ(e.qy, r.qy) << "case " << i;
		EXPECT_EQ(e.qz, r.qz) << "case " << i;

		memset(&r, 0, sizeof(r));
		WriteEventBody(buf, f, SNAPEV_BRANCH, e, 0);
		ReadEvent(buf + SNAP_EVENT_MASK_BYTES, f, SNAPEV_BRANCH, r);
		EXPECT_EQ(e.qx, r.qx) << "branch, case " << i;
		EXPECT_EQ(e.qy, r.qy) << "branch, case " << i;
		EXPECT_EQ(e.qz, r.qz) << "branch, case " << i;
	}
	EXPECT_EQ(0u, clamps);
}

// [Kaori-Chani] 16.16 relative to the origin: the limits exactly, a fraction either side of the
// origin, and one step past each limit, which clamps to it.
TEST(SnapshotFormat, TheFramesLocalBlockAndPolyobjectClampAtTheirLimits)
{
	unsigned int clamps = 0;
	const SnapFrame f = formattest_OffsetFrame(&clamps);
	BYTE buf[SNAP_MAX_EVENT_BYTES];
	SnapLocalState s, b;
	memset(&s, 0, sizeof(s));
	s.x = FORMATTEST_XLO;
	s.y = FORMATTEST_YHI;
	s.z = 7 * FRACUNIT - 1;
	memset(&b, 0, sizeof(b));

	WriteLocalBody(buf, f, s);
	ReadLocal(buf + SNAP_EVENT_MASK_BYTES, f, b);
	EXPECT_EQ(s.x, b.x);
	EXPECT_EQ(s.y, b.y);
	EXPECT_EQ(s.z, b.z);
	EXPECT_EQ(0u, clamps);

	s.x = FORMATTEST_XLO - 1;
	s.y = FORMATTEST_YHI + 1;
	WriteLocalBody(buf, f, s);
	ReadLocal(buf + SNAP_EVENT_MASK_BYTES, f, b);
	EXPECT_EQ(FORMATTEST_XLO, b.x);
	EXPECT_EQ(FORMATTEST_YHI, b.y);
	EXPECT_EQ(2u, clamps);

	SnapMoverPoly a, p;
	memset(&a, 0, sizeof(a));
	a.x = 99 * FRACUNIT + FRACUNIT / 2;
	a.y = -101 * FRACUNIT;
	a.count = 1;
	a.e[0].kind = SNAPPO_MOVETO;
	a.e[0].xTarget = FORMATTEST_XLO - 1;
	a.e[0].yTarget = 12345;
	BYTE body[SNAPMV_BODY_MAX];
	const unsigned int n = WriteMoverPoly(body, f, a);
	memset(&p, 0, sizeof(p));
	EXPECT_EQ(0xFFFF8000u, Read32(body));
	ASSERT_TRUE(ReadMoverPoly(body, f, n, p));
	EXPECT_EQ(a.x, p.x);
	EXPECT_EQ(a.y, p.y);
	EXPECT_EQ(FORMATTEST_XLO, p.e[0].xTarget);
	EXPECT_EQ(12345, p.e[0].yTarget);
	EXPECT_EQ(3u, clamps);
}

// [Kaori-Chani] Floored before the origin is taken, so a fraction below the origin is -1, and a
// fraction below 0 is the unit under it.
TEST(SnapshotFormat, TheFramesCosmeticEventsFloorBeforeTheOrigin)
{
	unsigned int clamps = 0;
	const SnapFrame f = formattest_OffsetFrame(&clamps);
	BYTE buf[40];
	bool bBig, bSmall;
	SnapCosGeneric g, gr;
	memset(&g, 0, sizeof(g));
	g.x = 99 * FRACUNIT + FRACUNIT / 2;
	g.y = -100 * FRACUNIT - FRACUNIT / 4;
	g.z = 7 * FRACUNIT;
	g.stateCode = -1;
	const unsigned int gn = CosWriteGeneric(buf, f, SNAP_COSE_PLAIN, g, bBig, bSmall);
	SnapCosCursor gc = { buf + 1, buf + gn };
	CosReadGeneric(gc, f, buf[0], gr);
	EXPECT_EQ(0xFFFF, Read16(buf + 3));
	EXPECT_EQ(0xFFFF, Read16(buf + 5));
	EXPECT_EQ(0, Read16(buf + 7));
	EXPECT_EQ(99 * FRACUNIT, gr.x);
	EXPECT_EQ(-101 * FRACUNIT, gr.y);
	EXPECT_EQ(7 * FRACUNIT, gr.z);
	EXPECT_EQ(0u, clamps);

	SnapCosBlood c, cr;
	memset(&c, 0, sizeof(c));
	c.x = FORMATTEST_XLO - 1;
	c.y = 32667 * FRACUNIT + FRACUNIT - 1;
	c.z = -1;
	const unsigned int cn = CosWriteBlood(buf, f, SNAP_COSE_SPLATTER, c);
	SnapCosCursor cc = { buf + 1, buf + cn };
	CosReadBlood(cc, f, buf[0], cr);
	EXPECT_EQ(FORMATTEST_XLO, cr.x);
	EXPECT_EQ(32667 * FRACUNIT, cr.y);
	EXPECT_EQ(-FRACUNIT, cr.z);
	EXPECT_EQ(1u, clamps);
}

// [Kaori-Chani] A narrow position hashes as it did before the frame existed, pinned over 4,096
// drawn states, and a wide one differs from the narrow value sharing its low 16 bits.
TEST(SnapshotFormat, TheStateChecksumKeepsItsNarrowPin)
{
	DWORD seed = FORMATTEST_SEED, acc = 0;
	for (int i = 0; i < 4096; ++i)
	{
		SnapEntityState e;
		memset(&e, 0, sizeof(e));
		e.qx = (SWORD)formattest_Next(seed);
		e.qy = (SWORD)formattest_Next(seed);
		e.qz = (SWORD)formattest_Next(seed);
		e.qangle = (WORD)formattest_Next(seed);
		e.qpitch = (WORD)formattest_Next(seed);
		e.qvx = (SWORD)formattest_Next(seed);
		e.qvy = (SWORD)formattest_Next(seed);
		e.qvz = (SWORD)formattest_Next(seed);
		e.qstate = (WORD)formattest_Next(seed);
		e.renderstate = formattest_Next(seed);
		e.effects = (BYTE)formattest_Next(seed);
		e.misc = (WORD)formattest_Next(seed);
		acc = (acc * 31u) ^ StateChecksum(e);
	}
	EXPECT_EQ(0xEBA815A2u, acc);

	SnapEntityState w, n;
	memset(&w, 0, sizeof(w));
	memset(&n, 0, sizeof(n));
	w.qx = 40000;
	n.qx = 40000 - 65536;
	EXPECT_NE(StateChecksum(w), StateChecksum(n))
		<< "a wide position must not hash as the narrow one sharing its low 16 bits";
}

static const fixed_t FORMATTEST_WIDE_XLO = -1000 * FRACUNIT;
static const fixed_t FORMATTEST_WIDE_YHI = 999 * FRACUNIT + (FRACUNIT - 1);

// [Kaori-Chani] The limits on the wide axes, rounded and floored, and one past each.
TEST(SnapshotFormat, AWideFramesQuantizersRoundFloorAndClamp)
{
	unsigned int clamps = 0;
	const SnapFrame f = formattest_WideFrame(&clamps);

	EXPECT_EQ(-1000, QuantPosIn(f, 0, FORMATTEST_WIDE_XLO));
	EXPECT_EQ(-1000, QuantPosIn(f, 0, FORMATTEST_WIDE_XLO - FRACUNIT / 2 - 1));
	EXPECT_EQ(999, QuantPosIn(f, 1, 999 * FRACUNIT + FRACUNIT / 2 - 1));
	EXPECT_EQ(999, QuantPosIn(f, 1, 999 * FRACUNIT + FRACUNIT / 2));

	EXPECT_EQ(-1000, FloorPosIn(f, 0, FORMATTEST_WIDE_XLO));
	EXPECT_EQ(-1000, FloorPosIn(f, 0, FORMATTEST_WIDE_XLO - 1));
	EXPECT_EQ(999, FloorPosIn(f, 1, FORMATTEST_WIDE_YHI));
	EXPECT_EQ(999, FloorPosIn(f, 1, FORMATTEST_WIDE_YHI + 1));

	EXPECT_EQ(4u, clamps);
}

// [Kaori-Chani] Three bytes an axis on x and y, two on z, at the limits and either side of the
// origin, through the writer, the three length functions and the reader.
TEST(SnapshotFormat, AWideFramesGroupsAndBranchEventRoundTripInThreeBytes)
{
	unsigned int clamps = 0;
	const SnapFrame f = formattest_WideFrame(&clamps);
	const SDWORD xs[] = { -1000, 8387607, 8387608, 8387609, 16776215 };
	const SDWORD ys[] = { -16776216, -8387609, -8387608, -8387607, 999 };
	const SDWORD zs[] = { -32761, 6, 7, 8, 32774 };
	const BYTE mask = (BYTE)(SNAPGRP_POS | SNAPGRP_POSZ);

	EXPECT_EQ(8u, GroupBytes(f, mask));
	EXPECT_EQ(8u, GroupBytesBeforeAppear(f, mask));
	EXPECT_EQ((unsigned int)(SNAP_EVBYTES_BRANCH + 2), EventBytes(f, SNAPEV_BRANCH));

	for (unsigned int i = 0; i < sizeof(xs) / sizeof(xs[0]); ++i)
	{
		SnapEntityState e, r;
		memset(&e, 0, sizeof(e));
		memset(&r, 0, sizeof(r));
		e.qx = xs[i];
		e.qy = ys[i];
		e.qz = zs[i];
		BYTE buf[SNAP_MAX_EVENT_BYTES];
		const unsigned int n = WriteGroups(buf, f, e, mask);
		unsigned int need = 0;
		EXPECT_EQ(8u, n) << "case " << i;
		EXPECT_EQ(8u, GroupBytesFor(f, mask, e)) << "case " << i;
		EXPECT_TRUE(GroupBytesRead(f, mask, buf, n, need)) << "case " << i;
		EXPECT_EQ(8u, need) << "case " << i;
		EXPECT_FALSE(GroupBytesRead(f, mask, buf, n - 1, need)) << "case " << i;
		EXPECT_EQ(xs[i] - 8387608, ReadSigned(buf, 3)) << "case " << i;
		EXPECT_EQ(ys[i] + 8387608, ReadSigned(buf + 3, 3)) << "case " << i;
		EXPECT_EQ(zs[i] - 7, ReadSigned(buf + 6, 2)) << "case " << i;

		ReadGroups(buf, f, r, mask);
		EXPECT_EQ(e.qx, r.qx) << "case " << i;
		EXPECT_EQ(e.qy, r.qy) << "case " << i;
		EXPECT_EQ(e.qz, r.qz) << "case " << i;

		memset(&r, 0, sizeof(r));
		const unsigned int en = WriteEventBody(buf, f, SNAPEV_BRANCH, e, 0);
		ReadEvent(buf + SNAP_EVENT_MASK_BYTES, f, SNAPEV_BRANCH, r);
		EXPECT_EQ(SNAP_EVENT_MASK_BYTES + EventBytes(f, SNAPEV_BRANCH), en) << "case " << i;
		EXPECT_EQ(e.qx, r.qx) << "branch, case " << i;
		EXPECT_EQ(e.qy, r.qy) << "branch, case " << i;
		EXPECT_EQ(e.qz, r.qz) << "branch, case " << i;
	}
	EXPECT_EQ(0u, clamps);
}

// [Kaori-Chani] Five bytes of 16.16 on a wide axis: the limits exactly, then one step past each,
// which clamps to it.
TEST(SnapshotFormat, AWideFramesLocalBlockAndPolyobjectTakeFiveBytesAnAxis)
{
	unsigned int clamps = 0;
	const SnapFrame f = formattest_WideFrame(&clamps);
	BYTE buf[SNAP_MAX_EVENT_BYTES];
	SnapLocalState s, b;
	memset(&s, 0, sizeof(s));
	s.x = FORMATTEST_WIDE_XLO;
	s.y = FORMATTEST_WIDE_YHI;
	s.z = 7 * FRACUNIT - 1;
	s.jumpTics = -2;
	memset(&b, 0, sizeof(b));

	const unsigned int n = WriteLocalBody(buf, f, s);
	ReadLocal(buf + SNAP_EVENT_MASK_BYTES, f, b);
	EXPECT_EQ(SNAP_EVENT_MASK_BYTES + EventBytes(f, SNAPEV_LOCAL), n);
	EXPECT_EQ((unsigned int)(SNAP_EVENT_MASK_BYTES + SNAP_EVBYTES_LOCAL + 2), n);
	EXPECT_EQ(s.x, b.x);
	EXPECT_EQ(s.y, b.y);
	EXPECT_EQ(s.z, b.z);
	EXPECT_EQ(s.jumpTics, b.jumpTics);
	EXPECT_EQ(0u, clamps);

	s.x = FORMATTEST_WIDE_XLO - 1;
	s.y = FORMATTEST_WIDE_YHI + 1;
	WriteLocalBody(buf, f, s);
	ReadLocal(buf + SNAP_EVENT_MASK_BYTES, f, b);
	EXPECT_EQ(FORMATTEST_WIDE_XLO, b.x);
	EXPECT_EQ(FORMATTEST_WIDE_YHI, b.y);
	EXPECT_EQ(2u, clamps);

	SnapMoverPoly a, p;
	memset(&a, 0, sizeof(a));
	a.x = FORMATTEST_WIDE_XLO;
	a.y = FORMATTEST_WIDE_YHI;
	a.angle = 0x40000000u;
	a.count = 2;
	a.e[0].kind = SNAPPO_MOVETO;
	a.e[0].xTarget = FORMATTEST_WIDE_XLO - 1;
	a.e[0].yTarget = 12345;
	a.e[1].kind = SNAPPO_ROTATE;
	a.e[1].speed = -7;
	BYTE body[SNAPMV_BODY_MAX];
	const unsigned int bn = WriteMoverPoly(body, f, a);
	const unsigned int want = PolyHeaderBytes(f) + PolyEntryBytes(f, SNAPPO_MOVETO)
		+ PolyEntryBytes(f, SNAPPO_ROTATE);
	memset(&p, 0, sizeof(p));
	EXPECT_EQ(want, bn);
	EXPECT_EQ((unsigned int)(SNAPPO_HEADER_BYTES + 2 + SNAPPO_MOVETO_BYTES + 2
		+ SNAPPO_ENTRY_BYTES), want);
	EXPECT_EQ(bn, MoverPolyBodyBytes(f, body, bn));
	EXPECT_EQ(0u, MoverPolyBodyBytes(f, body, bn - 1)) << "one byte short reads as no body";
	ASSERT_TRUE(ReadMoverPoly(body, f, bn, p));
	EXPECT_EQ(a.x, p.x);
	EXPECT_EQ(a.y, p.y);
	EXPECT_EQ(a.angle, p.angle);
	EXPECT_EQ(2u, p.count);
	EXPECT_EQ(FORMATTEST_WIDE_XLO, p.e[0].xTarget);
	EXPECT_EQ(12345, p.e[0].yTarget);
	EXPECT_EQ(-7, p.e[1].speed);
	EXPECT_EQ(3u, clamps);
}

// [Kaori-Chani] Floored, then relative in three bytes: the limits exactly, and one past each on a
// blood event, which clamps.
TEST(SnapshotFormat, AWideFramesCosmeticEventsTakeThreeBytesAnAxis)
{
	unsigned int clamps = 0;
	const SnapFrame f = formattest_WideFrame(&clamps);
	BYTE buf[SNAP_COSE_GENERIC_MAX + 8];
	bool bBig, bSmall;
	SnapCosGeneric g, gr;
	memset(&g, 0, sizeof(g));
	g.x = FORMATTEST_WIDE_XLO + FRACUNIT / 2;
	g.y = FORMATTEST_WIDE_YHI;
	g.z = 7 * FRACUNIT;
	g.stateCode = -1;
	const unsigned int gn = CosWriteGeneric(buf, f, SNAP_COSE_PLAIN, g, bBig, bSmall);
	SnapCosCursor gc = { buf + 1, buf + gn };
	CosReadGeneric(gc, f, buf[0], gr);
	EXPECT_EQ(13u + 2u, gn);
	EXPECT_EQ(gc.end, gc.p);
	EXPECT_EQ(-1000 - 8387608, ReadSigned(buf + 3, 3));
	EXPECT_EQ(999 + 8387608, ReadSigned(buf + 6, 3));
	EXPECT_EQ(0, ReadSigned(buf + 9, 2));
	EXPECT_EQ(FORMATTEST_WIDE_XLO, gr.x);
	EXPECT_EQ(999 * FRACUNIT, gr.y);
	EXPECT_EQ(7 * FRACUNIT, gr.z);
	EXPECT_EQ(0u, clamps);

	// [Kaori-Chani] Every generic field, so the longest body is the constant that sizes it.
	g.vel[0] = FRACUNIT / 2;
	g.stateCode = 0x3005;
	g.extras = SNAP_COSX_ACTED | SNAP_COSX_TRANSLATION | SNAP_COSX_ALPHA | SNAP_COSX_SCALE
		| SNAP_COSX_STYLE | SNAP_COSX_TID;
	const SnapFrame widest = FrameWidest();
	EXPECT_EQ((unsigned int)SNAP_COSE_GENERIC_MAX,
		CosWriteGeneric(buf, widest, SNAP_COSE_PLAIN, g, bBig, bSmall));

	SnapCosBlood c, cr;
	memset(&c, 0, sizeof(c));
	c.x = FORMATTEST_WIDE_XLO - 1;
	c.y = FORMATTEST_WIDE_YHI + 1;
	c.z = -1;
	const unsigned int cn = CosWriteBlood(buf, f, SNAP_COSE_SPLATTER, c);
	SnapCosCursor cc = { buf + 1, buf + cn };
	CosReadBlood(cc, f, buf[0], cr);
	EXPECT_EQ(9u + 2u, cn);
	EXPECT_EQ(cc.end, cc.p);
	EXPECT_EQ(FORMATTEST_WIDE_XLO, cr.x);
	EXPECT_EQ(999 * FRACUNIT, cr.y);
	EXPECT_EQ(-FRACUNIT, cr.z);
	EXPECT_EQ(2u, clamps);

	// [Kaori-Chani] One byte short reads past the end, as a truncated event is found.
	SnapCosCursor cut = { buf + 1, buf + cn - 1 };
	CosReadBlood(cut, f, buf[0], cr);
	EXPECT_GT(cut.p, cut.end);
}

//*****************************************************************************
//	THE RECORD AND EVENT CODECS
//
// The runner's remaining blocks: the codecs end to end, the lengths the writer
// and reader must agree on, and the quantizer sweeps over a fixed seed. The
// runner's time base block is not here; it tests i_tictime, which belongs with
// the posix timers rather than this module.

#define FORMATTEST_SAMPLES	200000

namespace
{

const SnapFrame FORMATTEST_NARROW = FrameNarrow();

// [Kaori-Chani] The blocks below run on the narrow frame and the widest.
const SnapFrame FORMATTEST_FRAMES[2] = { FrameNarrow(), FrameWidest() };

// [Kaori-Chani] A random 32-bit pattern read as a signed 16.16 value, which is what a 32-bit
// fixed_t did with it: the sweep must still cover negative positions and velocities.
fixed_t formattest_Sample(DWORD& s)
{
	return fixed_t::FromSignedBits(formattest_Next(s));
}

// [Kaori-Chani] Velocity clamps to plus or minus 8191/8192 steps and rounds to nearest, so the
// error against the clamped input is within half a step either way.
bool formattest_VelBad(fixed_t v)
{
	const fixed_t rt = DequantVel(QuantVel(v));
	if (v > DequantVel(8191)) v = DequantVel(8191);
	if (v < DequantVel(-8192)) v = DequantVel(-8192);
	return ((v - rt) < -(1 << 13)) || ((v - rt) >= (1 << 13));
}

} // namespace

TEST(SnapshotFormat, EffectsPackingRoundTripsOverEveryValue)
{
	for (unsigned int e = 0; e < 256; ++e)
		EXPECT_EQ((BYTE)e, PackEffects(UnpackEffects((BYTE)e))) << "effects 0x" << std::hex << e;
}

// [Kaori-Chani] Position rounds to nearest: within half a step either way, and within one step
// below above 0x7FFF7FFF, where the top step is held.
TEST(SnapshotFormat, PositionRoundsToNearestOverTheSweep)
{
	DWORD seed = FORMATTEST_SEED;
	int bad = 0;
	for (int i = 0; i < FORMATTEST_SAMPLES; ++i)
	{
		const fixed_t v = formattest_Sample(seed);
		const SQWORD d = (SQWORD)v - (SQWORD)DequantPos(QuantPos(v));
		if ((v > fixed_t::FromSignedBits(0x7FFF7FFFu)) ? ((d < 0x8000) || (d > 0xFFFF))
			: ((d < -0x8000) || (d > 0x7FFF)))
			++bad;
	}
	EXPECT_EQ(0, bad) << bad << " of " << FORMATTEST_SAMPLES << " samples (seed 0x"
		<< std::hex << (unsigned int)FORMATTEST_SEED << ")";
}

// [Kaori-Chani] The 32-bit extremes land on the narrow frame's ends, so a precision change that
// broke it shows here. On 48.16 a value past them clamps to the same ends rather than wrapping.
TEST(SnapshotFormat, PositionQuantizationSpansThe32BitRangeAndClampsPastIt)
{
	EXPECT_EQ(32767, QuantPos((fixed_t)0x7FFFFFFF));
	EXPECT_EQ(-32768, QuantPos(fixed_t::FromSignedBits(0x80000000u)));
	EXPECT_EQ(32767, QuantPos(FIXED_MAX)) << "a 48.16 position past the frame clamps to its end";
	EXPECT_EQ(-32768, QuantPos(FIXED_MIN));
}

// [Kaori-Chani] Written, read back, then walked as the decoder walks it, the payload past the
// length byte a self-describing type carries.
TEST(SnapshotFormat, AMoverRecordRoundTripsThroughTheDecodersWalk)
{
	SnapMoverPlat a;
	memset(&a, 0, sizeof(a));
	a.speed = 0x12345678; a.low = -4096; a.high = 0x7FFFFFFF;
	a.planeD = -123456; a.wait = 105; a.count = -3; a.tag = 999;
	a.platID = -1; a.crush = -1; a.status = 2; a.oldStatus = 1; a.type = 9;

	BYTE body[SNAPMV_BODY_MAX];
	const unsigned int bn = WriteMoverPlat(body, a);
	BYTE mrec[SNAP_MAX_EVENT_BYTES];
	const unsigned int rn = WriteMoverBody(mrec, SNAPMV_PLAT, SNAPMVF_BLOCKED, 4242, 0xA5,
		body, bn, SNAPMV_INDEX_NARROW);
	ASSERT_EQ((unsigned int)SNAPMV_PLAT_BYTES, bn);
	ASSERT_LE(rn, (unsigned int)SNAP_MAX_EVENT_BYTES);

	unsigned int n = 0;
	bool bSkip = true;
	const BYTE type = (BYTE)(mrec[0] & SNAPEV_TYPEMASK);
	ASSERT_EQ(SNAPEVLEN_OK,
		EventRecordBytes(FORMATTEST_NARROW, type, mrec + 1, rn - 1, n, bSkip));
	EXPECT_FALSE(bSkip);
	ASSERT_EQ(rn - 1, n);

	const BYTE * const p = mrec + 1 + 1;	// past mask, past length
	BYTE cls = 0, mflags = 0, gen = 0;
	unsigned int index = 0;
	SnapMoverPlat b;
	memset(&b, 0, sizeof(b));
	ReadMoverHeader(p, MoverHeaderBytes(ZSNAP_VERSION, SNAPMV_INDEX_NARROW),
		SNAPMV_INDEX_NARROW, cls, mflags, index, gen);
	ReadMoverPlat(p + SNAPMV_HEADER_BYTES, b);
	EXPECT_EQ(SNAPMV_PLAT, cls);
	EXPECT_EQ(SNAPMVF_BLOCKED, mflags);
	EXPECT_EQ(4242, index);
	EXPECT_EQ(0xA5, gen);
	EXPECT_EQ(n - 1, SNAPMV_HEADER_BYTES + MoverBodyBytes(cls, mflags));
	EXPECT_EQ(0, memcmp(&a, &b, sizeof(a)));
}

// [Kaori-Chani] A sector index past 65,535, which needs the wide envelope: no fixture map has
// that many sectors, so the width the join carries is tested here rather than on a map.
TEST(SnapshotFormat, AWideSectorIndexRoundTripsThroughAWideEnvelope)
{
	SnapMoverPlat a;
	memset(&a, 0, sizeof(a));
	a.speed = 4096; a.low = -4096; a.high = 4096; a.planeD = -1;
	a.wait = 105; a.count = 1; a.tag = 7; a.platID = 3; a.crush = -1;
	a.status = 1; a.oldStatus = 0; a.type = 2;

	BYTE body[SNAPMV_BODY_MAX];
	const unsigned int bn = WriteMoverPlat(body, a);
	BYTE mrec[SNAP_MAX_EVENT_BYTES];
	const unsigned int index = 70000;
	const unsigned int rn = WriteMoverBody(mrec, SNAPMV_PLAT, 0, index, 0x5A,
		body, bn, SNAPMV_INDEX_WIDE);

	// Two bytes more than the narrow envelope, all of them the index's.
	EXPECT_EQ((unsigned int)(SNAPMV_HEADER_BYTES + 2), MoverHeaderBytes(ZSNAP_VERSION,
		SNAPMV_INDEX_WIDE));
	EXPECT_EQ(rn, 2 + MoverHeaderBytes(ZSNAP_VERSION, SNAPMV_INDEX_WIDE) + bn);

	SnapFrame wide = FrameNarrow();
	wide.indexBytes = SNAPMV_INDEX_WIDE;
	unsigned int n = 0;
	bool bSkip = true;
	const BYTE type = (BYTE)(mrec[0] & SNAPEV_TYPEMASK);
	ASSERT_EQ(SNAPEVLEN_OK, EventRecordBytes(wide, type, mrec + 1, rn - 1, n, bSkip));
	ASSERT_EQ(rn - 1, n);

	const BYTE * const p = mrec + 1 + 1;	// past mask, past length
	BYTE cls = 0, mflags = 0, gen = 0;
	unsigned int got = 0;
	ReadMoverHeader(p, MoverHeaderBytes(ZSNAP_VERSION, SNAPMV_INDEX_WIDE),
		SNAPMV_INDEX_WIDE, cls, mflags, got, gen);
	EXPECT_EQ(SNAPMV_PLAT, cls);
	EXPECT_EQ(index, got);
	EXPECT_EQ(0x5A, gen);

	// Read at the narrow width the same bytes give 4,464 -- the index's low two -- which
	// is why the width is carried rather than assumed.
	unsigned int narrow = 0;
	ReadMoverHeader(p, MoverHeaderBytes(ZSNAP_VERSION, SNAPMV_INDEX_NARROW),
		SNAPMV_INDEX_NARROW, cls, mflags, narrow, gen);
	EXPECT_EQ(70000u & 0xFFFFu, narrow);
}

// [Kaori-Chani] A polyobject body with one entry of every shape, walked by the reader's own path:
// 102 bytes narrow, 106 with x and y wide.
TEST(SnapshotFormat, APolyobjectBodyRoundTripsInBothFrames)
{
	for (unsigned int fi = 0; fi < 2; ++fi)
	{
		const SnapFrame& fr = FORMATTEST_FRAMES[fi];
		SnapMoverPoly a;
		memset(&a, 0, sizeof(a));
		a.x = -123456; a.y = 0x7FFF0000; a.angle = 0xC0000000u; a.count = 4;
		a.e[0].kind = SNAPPO_ROTATE | SNAPPO_BLOCKED; a.e[0].gen = 7;
		a.e[0].speed = -5000; a.e[0].dist = -2;
		a.e[1].kind = SNAPPO_MOVE | SNAPPO_NOINTERP; a.e[1].gen = 8;
		a.e[1].dist = 99; a.e[1].angle = 4095; a.e[1].xSpeed = -3; a.e[1].ySpeed = 4;
		a.e[2].kind = SNAPPO_MOVETO | SNAPPO_SPECIAL; a.e[2].gen = 9;
		a.e[2].xTarget = 3; a.e[2].yTarget = -4;
		a.e[3].kind = SNAPPO_SWING; a.e[3].gen = 10; a.e[3].direction = -1;
		a.e[3].totalDist = 64 << FRACBITS; a.e[3].tics = 5;
		a.e[3].waitTics = 70; a.e[3].close = 1;

		BYTE body[SNAPMV_BODY_MAX];
		const unsigned int bn = WriteMoverPoly(body, fr, a);
		BYTE mrec[SNAP_MAX_EVENT_BYTES];
		const unsigned int rn = WriteMoverBody(mrec, SNAPMV_POLY, SNAPMVF_BLOCKED, 17, 0x5A,
			body, bn, fr.indexBytes);
		const BYTE * const p = mrec + 1 + 1;	// past mask, past length
		BYTE cls = 0, mflags = 0, gen = 0;
		unsigned int index = 0;
		ReadMoverHeader(p, SNAPMV_HEADER_BYTES, fr.indexBytes, cls, mflags, index,
			gen);
		const unsigned int want = MoverRecordBodyBytes(fr, cls, mflags,
			p + SNAPMV_HEADER_BYTES, rn - 2 - SNAPMV_HEADER_BYTES);
		SnapMoverPoly b;
		memset(&b, 0, sizeof(b));

		EXPECT_LE(bn, (unsigned int)SNAPMV_BODY_MAX) << "frame " << fi;
		EXPECT_EQ(bn, want) << "frame " << fi;
		EXPECT_EQ((fi == 0) ? 102u : 106u, bn) << "frame " << fi;
		EXPECT_LE(rn, (unsigned int)SNAP_MAX_EVENT_BYTES) << "frame " << fi;
		ASSERT_TRUE(ReadMoverPoly(p + SNAPMV_HEADER_BYTES, fr, want, b)) << "frame " << fi;
		EXPECT_EQ(SNAPMV_POLY, cls) << "frame " << fi;
		EXPECT_EQ(17, index) << "frame " << fi;
		EXPECT_EQ(0x5A, gen) << "frame " << fi;
		EXPECT_EQ(a.x, b.x) << "frame " << fi;
		EXPECT_EQ(a.y, b.y) << "frame " << fi;
		EXPECT_EQ(a.angle, b.angle) << "frame " << fi;
		ASSERT_EQ(a.count, b.count) << "frame " << fi;
		for (unsigned int i = 0; i < a.count; ++i)
		{
			const SnapPolyEntry& x = a.e[i];
			const SnapPolyEntry& y = b.e[i];
			EXPECT_EQ(x.kind, y.kind) << "frame " << fi << ", entry " << i;
			EXPECT_EQ(x.gen, y.gen) << "frame " << fi << ", entry " << i;
			EXPECT_EQ(x.speed, y.speed) << "frame " << fi << ", entry " << i;
			EXPECT_EQ(x.dist, y.dist) << "frame " << fi << ", entry " << i;
			EXPECT_EQ(x.angle, y.angle) << "frame " << fi << ", entry " << i;
			EXPECT_EQ(x.direction, y.direction) << "frame " << fi << ", entry " << i;
			EXPECT_EQ(x.xSpeed, y.xSpeed) << "frame " << fi << ", entry " << i;
			EXPECT_EQ(x.ySpeed, y.ySpeed) << "frame " << fi << ", entry " << i;
			EXPECT_EQ(x.xTarget, y.xTarget) << "frame " << fi << ", entry " << i;
			EXPECT_EQ(x.yTarget, y.yTarget) << "frame " << fi << ", entry " << i;
			EXPECT_EQ(x.totalDist, y.totalDist) << "frame " << fi << ", entry " << i;
			EXPECT_EQ(x.tics, y.tics) << "frame " << fi << ", entry " << i;
			EXPECT_EQ(x.waitTics, y.waitTics) << "frame " << fi << ", entry " << i;
			EXPECT_EQ(x.close, y.close) << "frame " << fi << ", entry " << i;
		}
		// [Kaori-Chani] One byte short must be refused, not read.
		EXPECT_EQ(0u, MoverPolyBodyBytes(fr, p + SNAPMV_HEADER_BYTES, bn - 1)) << "frame " << fi;
	}
}

// [Kaori-Chani] The skip path only a newer peer reaches, in both frames: a fixed type's width
// follows the frame, and a self-describing one's does not.
TEST(SnapshotFormat, EveryEventTypeReportsItsOwnLength)
{
	for (unsigned int fi = 0; fi < 2; ++fi)
	{
		const SnapFrame& fr = FORMATTEST_FRAMES[fi];
		BYTE ev[SNAP_MAX_EVENT_BYTES + 8];
		memset(ev, 0, sizeof(ev));
		for (unsigned int t = 0; t <= SNAPEV_MAX; ++t)
		{
			const BYTE type = (BYTE)t;
			const bool bSelf = EventSelfDescribing(type);
			EXPECT_EQ(t >= (unsigned int)SNAPEV_SELFDESC, bSelf)
				<< "frame " << fi << ", type " << t;

			unsigned int n = 0;
			bool bSkip = false;
			if (bSelf)
			{
				// Length byte then payload, and the reader must skip exactly that far without
				// knowing anything else about the type. Known types are handed over, unknown ones
				// skipped; both are SNAPEVLEN_OK over the same bytes, so the flag alone separates.
				const unsigned int len = 1 + (t % 7);
				const bool bWantSkip = (EventSelfDescKnown(type) == false);
				ev[0] = (BYTE)len;
				EXPECT_EQ(SNAPEVLEN_OK, EventRecordBytes(fr, type, ev, 1 + len, n, bSkip))
					<< "frame " << fi << ", type " << t;
				EXPECT_EQ(1 + len, n) << "frame " << fi << ", type " << t;
				EXPECT_EQ(bWantSkip, bSkip) << "frame " << fi << ", type " << t;

				// A zero length would collide with the unknown sentinel.
				ev[0] = 0;
				EXPECT_EQ(SNAPEVLEN_BAD, EventRecordBytes(fr, type, ev, 8, n, bSkip))
					<< "frame " << fi << ", type " << t << " accepted a zero length";
				ev[0] = (BYTE)len;
				for (unsigned int avail = 0; avail <= len; ++avail)
				{
					ASSERT_EQ(SNAPEVLEN_BAD, EventRecordBytes(fr, type, ev, avail, n, bSkip))
						<< "frame " << fi << ", type " << t << " accepted " << avail
						<< " of " << (1 + len) << " bytes";
				}

				// [Kaori-Chani] A wide length's two bytes follow its 255, cut or zero as a byte's.
				ev[0] = SNAP_EVLEN_WIDE;
				ev[1] = (BYTE)len;
				ev[2] = 0;
				EXPECT_EQ(SNAPEVLEN_OK, EventRecordBytes(fr, type, ev, 3 + len, n, bSkip))
					<< "frame " << fi << ", type " << t;
				EXPECT_EQ(3 + len, n) << "frame " << fi << ", type " << t;
				EXPECT_EQ(bWantSkip, bSkip) << "frame " << fi << ", type " << t;
				for (unsigned int avail = 0; avail < 3 + len; ++avail)
				{
					ASSERT_EQ(SNAPEVLEN_BAD, EventRecordBytes(fr, type, ev, avail, n, bSkip))
						<< "frame " << fi << ", type " << t << " accepted " << avail
						<< " of " << (3 + len) << " bytes, wide";
				}
				ev[1] = 0;
				EXPECT_EQ(SNAPEVLEN_BAD, EventRecordBytes(fr, type, ev, 8, n, bSkip))
					<< "frame " << fi << ", type " << t << " accepted a zero wide length";

				// [Kaori-Chani] 254 is the last length a byte holds, and a wide one passes 255.
				ev[0] = SNAP_EVLEN_MAX;
				EXPECT_EQ(SNAPEVLEN_OK, EventRecordBytes(fr, type, ev, 1 + SNAP_EVLEN_MAX, n,
					bSkip)) << "frame " << fi << ", type " << t;
				EXPECT_EQ(1u + SNAP_EVLEN_MAX, n);
				ev[0] = SNAP_EVLEN_WIDE;
				ev[1] = 0x2C;
				ev[2] = 0x01;
				EXPECT_EQ(SNAPEVLEN_OK, EventRecordBytes(fr, type, ev, 3 + 300, n, bSkip))
					<< "frame " << fi << ", type " << t;
				EXPECT_EQ(3u + 300, n);
				memset(ev, 0, 3);
				continue;
			}

			// Fixed range: a known type reports its own width, an unknown one stops the parse
			// rather than being skipped.
			const unsigned int fixed = EventBytes(fr, type);
			const int r = EventRecordBytes(fr, type, ev, sizeof(ev), n, bSkip);
			if (fixed == 0)
			{
				EXPECT_EQ(SNAPEVLEN_UNKNOWN, r)
					<< "frame " << fi << ", unknown fixed type " << t << " did not stop the parse";
				continue;
			}
			EXPECT_EQ(SNAPEVLEN_OK, r) << "frame " << fi << ", type " << t;
			EXPECT_EQ(fixed, n) << "frame " << fi << ", type " << t;
			EXPECT_FALSE(bSkip) << "frame " << fi << ", type " << t;
			for (unsigned int avail = 0; avail < fixed; ++avail)
			{
				ASSERT_EQ(SNAPEVLEN_BAD, EventRecordBytes(fr, type, ev, avail, n, bSkip))
					<< "frame " << fi << ", type " << t << " accepted " << avail
					<< " of " << fixed << " bytes";
			}
		}
	}
}

// [Kaori-Chani] A zeroed state takes the narrow APPEAR; an unresolvable one is forced wide.
TEST(SnapshotFormat, AppearChoosesItsWidthFromTheState)
{
	SnapEntityState narrowState, wideState;
	memset(&narrowState, 0, sizeof(narrowState));
	memset(&wideState, 0, sizeof(wideState));
	wideState.qstate = SNAP_STATE_UNKNOWN;	// depth 7: forced wide
	wideState.qtics = 255;					// the no-duration sentinel, also wide
	EXPECT_TRUE(AppearIsNarrow(narrowState));
	EXPECT_FALSE(AppearIsNarrow(wideState));
}

// [Kaori-Chani] The three group lengths agree while every group is fixed, and the reader's helper
// refuses every truncation; the values survive the width the writer chose, sentinels included.
TEST(SnapshotFormat, TheThreeGroupLengthsAgreeOverEveryMask)
{
	SnapEntityState states[2];
	memset(&states[0], 0, sizeof(states[0]));
	memset(&states[1], 0, sizeof(states[1]));
	states[1].qstate = SNAP_STATE_UNKNOWN;
	states[1].qtics = 255;

	for (unsigned int s = 0; s < 4; ++s)
	{
		const SnapEntityState& g = states[s & 1];
		const SnapFrame& fr = FORMATTEST_FRAMES[s >> 1];
		BYTE gbuf[SNAP_MAX_RECORD_BYTES];
		for (unsigned int m = 0; m <= SNAPGRP_GROUPMASK; ++m)
		{
			const BYTE mask = (BYTE)(m & SNAPGRP_GROUPMASK);
			if (mask != (BYTE)m)
				continue;
			memset(gbuf, 0, sizeof(gbuf));
			const unsigned int written = WriteGroups(gbuf, fr, g, mask);
			const unsigned int wide = GroupBytes(fr, mask);
			const unsigned int actual = GroupBytesFor(fr, mask, g);
			EXPECT_EQ(actual, written) << "state " << s << ", mask " << (unsigned int)mask;
			EXPECT_LE(actual, wide) << "state " << s << ", mask " << (unsigned int)mask;

			unsigned int need = 0;
			EXPECT_TRUE(GroupBytesRead(fr, mask, gbuf, wide, need))
				<< "state " << s << ", mask " << (unsigned int)mask;
			EXPECT_EQ(actual, need) << "state " << s << ", mask " << (unsigned int)mask;

			for (unsigned int avail = 0; avail < actual; ++avail)
			{
				unsigned int bad = 0;
				ASSERT_FALSE(GroupBytesRead(fr, mask, gbuf, avail, bad))
					<< "state " << s << ", mask " << (unsigned int)mask << " accepted "
					<< avail << " of " << actual << " bytes";
			}

			if (mask & SNAPGRP_APPEAR)
			{
				SnapEntityState back;
				memset(&back, 0, sizeof(back));
				ReadGroups(gbuf, fr, back, mask);
				EXPECT_EQ(g.qtics, back.qtics) << "state " << s << ", mask " << (unsigned int)mask;
				EXPECT_EQ(g.qstate, back.qstate) << "state " << s << ", mask " << (unsigned int)mask;
			}
		}
	}
}

// [Kaori-Chani] The record size constants agree with GroupBytes in the narrow frame and the
// widest, as does the budget's per-frame worst case.
TEST(SnapshotFormat, TheRecordSizeConstantsAgreeWithTheFrames)
{
	for (unsigned int fi = 0; fi < 2; ++fi)
	{
		const unsigned int worst = SNAP_IDGAP_MAXBYTES
			+ RecordMaskBytes((DWORD)(SNAPGRP_ALL | SNAPGRP_ENTER))
			+ EnterHeadBytes(FORMATTEST_FRAMES[fi], true)
			+ SNAP_ENTER_VELFRAC_BYTES + SNAP_ENTER_SPAWNAGE_BYTES + SNAP_ENTER_FLIGHT_BYTES
			+ HeadBytes(SNAP_HEAD_WAY) + SNAP_RECORD_SUBTIC_BYTES
			+ GroupBytes(FORMATTEST_FRAMES[fi], SNAPGRP_ALL);
		EXPECT_LE(worst, (unsigned int)SNAP_MAX_RECORD_BYTES) << "frame " << fi;
		EXPECT_EQ(RecordBytesMax(FORMATTEST_FRAMES[fi]), worst) << "frame " << fi;
	}
	EXPECT_EQ((unsigned int)SNAP_MAX_RECORD_BYTES_NARROW, RecordBytesMax(FORMATTEST_NARROW));
	EXPECT_EQ((unsigned int)SNAP_MAX_RECORD_BYTES, RecordBytesMax(FrameWidest()));
	EXPECT_LE(SNAP_EVENT_HEADER_MAX + EventBytes(FrameWidest(), SNAPEV_BRANCH),
		(unsigned int)SNAP_MAX_EVENT_BYTES);
}

// [Kaori-Chani] An enter with a target: the bit, the field and the length, each id followed by its
// generation from v46 and by none in a frame taken from v45.
TEST(SnapshotFormat, AnEnterCarriesItsShooterAndEachGeneration)
{
	SnapEntityState z;
	memset(&z, 0, sizeof(z));
	z.generation = 9;
	BYTE eb[SNAP_MAX_RECORD_BYTES];
	const unsigned int plain = WriteRecordBody(eb, FORMATTEST_NARROW,
		(DWORD)(SNAPGRP_ALL | SNAPGRP_ENTER), 1234, z);
	const unsigned int withT = WriteRecordBody(eb, FORMATTEST_NARROW,
		(DWORD)(SNAPGRP_ALL | SNAPGRP_ENTER), 1234, z, NULL, 77, NULL, NULL, 5);
	// [Kaori-Chani] Past every mask byte, FADE's third among them.
	const unsigned int mb = RecordMaskBytes((DWORD)(SNAPGRP_ALL | SNAPGRP_ENTER));
	EXPECT_EQ(3u, mb);
	const WORD cls = Read16(eb + mb);
	EXPECT_EQ(plain + 3, withT);
	EXPECT_EQ(withT, RecordBodyBytes(FORMATTEST_NARROW, (DWORD)(SNAPGRP_ALL | SNAPGRP_ENTER), z,
		77));
	EXPECT_NE(0, cls & SNAP_CLASS_TARGET);
	EXPECT_EQ(1234, cls & SNAP_CLASS_MASK);
	EXPECT_EQ(9, eb[mb + 2]) << "the occupant's generation after its class";
	EXPECT_EQ(77, Read16(eb + mb + 3));
	EXPECT_EQ(5, eb[mb + 5]) << "the shooter's after its id";

	SnapFrame v45 = FORMATTEST_NARROW;
	FrameTakeVersion(v45, ZSNAP_VERSION_GEN - 1);
	EXPECT_EQ(0u, (unsigned int)v45.genBytes);
	const unsigned int old = WriteRecordBody(eb, v45, (DWORD)(SNAPGRP_ALL | SNAPGRP_ENTER), 1234, z,
		NULL, 77, NULL, NULL, 5);
	EXPECT_EQ(withT - 3, old) << "the class's, the shooter's and the TARGET group's";
	EXPECT_EQ(77, Read16(eb + mb + 2)) << "the shooter right after the class";
	FrameTakeVersion(v45, ZSNAP_VERSION_GEN);
	EXPECT_EQ((unsigned int)SNAP_GEN_BYTES, (unsigned int)v45.genBytes);
}

// [Kaori-Chani] The mask's second byte: an enter takes it and nothing else does, it reads back from
// v36, a v35 stream's bit 5 is ENTER, and a short or unknown second byte is refused.
TEST(SnapshotFormat, OnlyAnEnterTakesTheSecondMaskByte)
{
	BYTE b[2] = { 0xAB, 0xAB };
	const WORD update = (WORD)(SNAPGRP_POS | SNAPGRP_APPEAR | SNAPGRP_RENDER);
	EXPECT_EQ(1u, WriteRecordMask(b, update));
	EXPECT_EQ(1u, RecordMaskBytes(update));
	EXPECT_EQ((BYTE)update, b[0]) << "a record with no second byte is byte for byte a v35 one";
	EXPECT_EQ(0xAB, b[1]) << "nothing is written past a one-byte mask";

	const WORD low = (WORD)(SNAPGRP_ALL & 0xFF);
	const WORD enter = (WORD)(low | SNAPGRP_ENTER);
	EXPECT_EQ(2u, WriteRecordMask(b, enter));
	EXPECT_EQ(2u, RecordMaskBytes(enter));
	EXPECT_EQ((BYTE)(low | SNAPGRP_EXT), b[0]);
	EXPECT_EQ(1, b[1]);

	DWORD got = 0;
	EXPECT_EQ(1, ReadRecordMask(b[0], b + 1, 1, ZSNAP_VERSION, got));
	EXPECT_EQ(enter, got);
	EXPECT_EQ(0, ReadRecordMask((BYTE)update, b + 1, 1, ZSNAP_VERSION, got));
	EXPECT_EQ(update, got);

	const BYTE old = (BYTE)(low | SNAPGRP_EXT);
	EXPECT_EQ(0, ReadRecordMask(old, NULL, 0, ZSNAP_VERSION_MASKEXT - 1, got))
		<< "a v35 enter has no second byte to read";
	EXPECT_EQ(enter, got);

	EXPECT_EQ(SNAPMASK_TRUNCATED, ReadRecordMask(b[0], b + 1, 0, ZSNAP_VERSION, got));
	const BYTE unknown = 0x80;	// [Kaori-Chani] bit 7, TARGET, which no stream before v40 set
	EXPECT_EQ(SNAPMASK_UNKNOWN, ReadRecordMask(b[0], &unknown, 1, ZSNAP_VERSION_TARGET - 1, got));
	EXPECT_EQ(1, ReadRecordMask(b[0], &unknown, 1, ZSNAP_VERSION_TARGET, got));
	EXPECT_EQ((DWORD)((SNAPGRP_ALL & 0xFF) | SNAPGRP_TARGET), got);
}

// [Kaori-Chani] The third byte: a bit past the second takes it, the second announcing it with bit
// 6, an older stream's bit 6 is EXACTVEL, and a short or unknown third byte is refused.
TEST(SnapshotFormat, ABitPastTheSecondMaskByteTakesTheThird)
{
	BYTE b[3] = { 0xAB, 0xAB, 0xAB };
	const DWORD fade = (DWORD)(SNAPGRP_POS | SNAPGRP_FADE);
	EXPECT_EQ(3u, RecordMaskBytes(fade));
	ASSERT_EQ(3u, WriteRecordMask(b, fade));
	EXPECT_EQ((BYTE)(SNAPGRP_POS | SNAPGRP_EXT), b[0]);
	EXPECT_EQ((BYTE)(SNAPGRP_EXT2 >> 8), b[1]) << "only the announcement in the second byte";
	EXPECT_EQ((BYTE)(SNAPGRP_FADE >> 16), b[2]);

	DWORD got = 0;
	EXPECT_EQ(2, ReadRecordMask(b[0], b + 1, 2, ZSNAP_VERSION, got));
	EXPECT_EQ(fade, got) << "EXT2 itself is not left in the mask";
	EXPECT_EQ(SNAPMASK_TRUNCATED, ReadRecordMask(b[0], b + 1, 1, ZSNAP_VERSION, got));
	// [Doruk-Aksoy] Bit 7, SUBTIC, is unknown to a v53 stream, and this build knows all eight bits.
	const BYTE unknown[2] = { (BYTE)(SNAPGRP_EXT2 >> 8), 0x80 };
	EXPECT_EQ(SNAPMASK_UNKNOWN, ReadRecordMask(b[0], unknown, 2, ZSNAP_VERSION_SUBTIC - 1, got));
	EXPECT_EQ(0xFF0000u, (unsigned int)SNAPGRP_EXT2KNOWN & 0xFF0000u);

	// [Kaori-Chani] A v40 enter's bit 6 is EXACTVEL, with no third byte to read.
	const BYTE old[1] = { (BYTE)((SNAPGRP_ENTER | SNAPGRP_EXT2) >> 8) };
	EXPECT_EQ(1, ReadRecordMask(b[0], old, 1, ZSNAP_VERSION_MASKEXT2 - 1, got));
	EXPECT_EQ((DWORD)(SNAPGRP_POS | SNAPGRP_ENTER | SNAPGRP_EXACTVEL), got);

	// [Kaori-Chani] A second-byte group alone still takes two bytes, with no third.
	const DWORD target = (DWORD)(SNAPGRP_POS | SNAPGRP_TARGET);
	EXPECT_EQ(2u, WriteRecordMask(b, target));
	EXPECT_EQ(1, ReadRecordMask(b[0], b + 1, 1, ZSNAP_VERSION, got));
	EXPECT_EQ(target, got);
}

// [Kaori-Chani] FADE is a group like TARGET: DiffMask flags any of its fields, an enter carries it
// only when held, it round-trips in 9 bytes after TARGET, and the checksum sums it only when held.
TEST(SnapshotFormat, AFadesAnchorIsItsOwnGroup)
{
	const SnapFrame f = FrameNarrow();
	SnapEntityState a, b;
	memset(&a, 0, sizeof(a));
	b = a;
	EXPECT_EQ(0u, (unsigned int)(EnterMask(a) & SNAPGRP_FADE)) << "none held, none sent";
	const BYTE noneSum = StateChecksum(a);
	b.fadeKind = 2;
	b.fadeDir = -1;
	b.fadeTic = 0x12345678;
	b.fadeAlpha = 0x8000;
	EXPECT_EQ((DWORD)SNAPGRP_FADE, DiffMask(a, b));
	EXPECT_NE(0u, (unsigned int)(EnterMask(b) & SNAPGRP_FADE));
	EXPECT_NE(noneSum, StateChecksum(b)) << "a held anchor is summed";
	SnapEntityState c = b;
	c.fadeDir = 1;		EXPECT_EQ((DWORD)SNAPGRP_FADE, DiffMask(b, c)) << "dir";
	c = b; c.fadeTic++;	EXPECT_EQ((DWORD)SNAPGRP_FADE, DiffMask(b, c)) << "tic";
	c = b; c.fadeAlpha++;	EXPECT_EQ((DWORD)SNAPGRP_FADE, DiffMask(b, c)) << "alpha";
	c = b; c.fadeKind = 1;	EXPECT_EQ((DWORD)SNAPGRP_FADE, DiffMask(b, c)) << "kind";

	b.target = 9;
	const DWORD groups = (DWORD)(SNAPGRP_TARGET | SNAPGRP_FADE);
	BYTE rec[SNAP_MAX_RECORD_BYTES];
	const unsigned int n = WriteRecordBody(rec, f, groups, 0, b);
	EXPECT_EQ(3u + (unsigned int)SNAP_GRPB_TARGET + f.genBytes + (unsigned int)SNAP_GRPB_FADE, n);
	EXPECT_EQ(n, RecordBodyBytes(f, groups, b, 0));
	EXPECT_EQ((BYTE)(2 | (0 << 4)), rec[5 + f.genBytes]) << "the kind, and the direction plus one";
	DWORD mask = 0;
	ASSERT_EQ(2, ReadRecordMask(rec[0], rec + 1, n - 1, ZSNAP_VERSION, mask));
	EXPECT_EQ(groups, mask);
	unsigned int need = 0;
	ASSERT_TRUE(GroupBytesRead(f, mask, rec + 3, n - 3, need));
	EXPECT_EQ(n - 3, need);
	EXPECT_FALSE(GroupBytesRead(f, mask, rec + 3, n - 4, need)) << "a byte short";
	EXPECT_EQ(need, GroupBytes(f, groups));
	SnapEntityState got;
	memset(&got, 0, sizeof(got));
	ReadGroups(rec + 3, f, got, mask);
	EXPECT_EQ(0u, DiffMask(b, got));

	// [Kaori-Chani] MergeGroups carries it through the codec too.
	SnapEntityState merged;
	memset(&merged, 0, sizeof(merged));
	MergeGroups(merged, f, b, SNAPGRP_FADE);
	EXPECT_EQ(0u, (unsigned int)(DiffMask(b, merged) & SNAPGRP_FADE));

	// [Kaori-Chani] A dropped anchor goes back to none.
	WriteRecordBody(rec, f, SNAPGRP_FADE, 0, a);
	ReadGroups(rec + 3, f, got, SNAPGRP_FADE);
	EXPECT_EQ(0u, (unsigned int)(DiffMask(a, got) & SNAPGRP_FADE));
}

// [Doruk-Aksoy] SYNCKEYS is told apart by its generation alone, enters only with a key set, writes a
// value only for a key that isn't zero, and is summed by its masks.
TEST(SnapshotFormat, SyncedKeysAreTheirOwnGroup)
{
	const SnapFrame f = FrameNarrow();
	SnapEntityState a, b;
	memset(&a, 0, sizeof(a));
	b = a;
	EXPECT_EQ(0u, (unsigned int)(EnterMask(a) & SNAPGRP_SYNCKEYS)) << "none set, none sent";
	const BYTE noneSum = StateChecksum(a);
	b.syncNonzero = 0x01;
	EXPECT_EQ(noneSum, StateChecksum(b)) << "nor summed";
	b.syncSet = 0x85;
	b.syncNonzero = 0x81;
	EXPECT_EQ(0u, DiffMask(a, b)) << "the generation says what changed";
	b.syncGen = 9;
	EXPECT_EQ((DWORD)SNAPGRP_SYNCKEYS, DiffMask(a, b));
	EXPECT_NE(0u, (unsigned int)(EnterMask(b) & SNAPGRP_SYNCKEYS));
	const BYTE setSum = StateChecksum(b);
	EXPECT_NE(noneSum, setSum);
	SnapEntityState c = b;
	c.syncGen = 1;
	EXPECT_EQ(setSum, StateChecksum(c)) << "a client's generation is its own";
	c.syncNonzero = 0x80;
	EXPECT_NE(setSum, StateChecksum(c));

	SnapSyncValues sv;
	memset(&sv, 0, sizeof(sv));
	sv.v[0] = -7;
	sv.v[7] = 0x12345678;
	const DWORD groups = (DWORD)(SNAPGRP_FADE | SNAPGRP_SYNCKEYS);
	BYTE rec[SNAP_MAX_RECORD_BYTES];
	const unsigned int n = WriteRecordBody(rec, f, groups, 0, b, NULL, 0, NULL, NULL, 0, &sv);
	EXPECT_EQ(3u + (unsigned int)SNAP_GRPB_FADE + 2u + 8u, n);
	EXPECT_EQ(n, RecordBodyBytes(f, groups, b, 0));
	EXPECT_EQ((BYTE)((SNAPGRP_FADE | SNAPGRP_SYNCKEYS) >> 16), rec[2]);
	DWORD mask = 0;
	ASSERT_EQ(2, ReadRecordMask(rec[0], rec + 1, n - 1, ZSNAP_VERSION, mask));
	EXPECT_EQ(groups, mask);
	EXPECT_EQ(SNAPMASK_UNKNOWN, ReadRecordMask(rec[0], rec + 1, n - 1, ZSNAP_VERSION_SYNCKEYS - 1, mask));
	unsigned int need = 0;
	ASSERT_TRUE(GroupBytesRead(f, groups, rec + 3, n - 3, need));
	EXPECT_EQ(n - 3, need);
	EXPECT_FALSE(GroupBytesRead(f, groups, rec + 3, n - 4, need)) << "a value short";
	EXPECT_FALSE(GroupBytesRead(f, groups, rec + 3, SNAP_GRPB_FADE + 1, need)) << "a mask short";
	EXPECT_EQ((unsigned int)(SNAP_GRPB_FADE + SNAP_GRPB_SYNCKEYS), GroupBytes(f, groups));

	SnapEntityState got;
	memset(&got, 0, sizeof(got));
	SnapSyncValues back;
	memset(&back, 0x5A, sizeof(back));
	ReadGroups(rec + 3, f, got, groups, NULL, &back);
	EXPECT_EQ(b.syncSet, got.syncSet);
	EXPECT_EQ(b.syncNonzero, got.syncNonzero);
	EXPECT_EQ(1u, (unsigned int)got.syncGen);
	EXPECT_EQ(0, memcmp(&sv, &back, sizeof(back))) << "one set to zero, and one not set, read as 0";
	EXPECT_EQ(StateChecksum(b), StateChecksum(got));

	// [Doruk-Aksoy] A value bit whose key isn't set takes its bytes and gives nothing.
	rec[3 + SNAP_GRPB_FADE] = 0x80;
	ASSERT_TRUE(GroupBytesRead(f, groups, rec + 3, n - 3, need));
	EXPECT_EQ(n - 3, need);
	ReadGroups(rec + 3, f, got, groups, NULL, &back);
	EXPECT_EQ(0x80, got.syncSet);
	EXPECT_EQ(0x80, got.syncNonzero);
	EXPECT_EQ(0, back.v[0]);
	EXPECT_EQ(0x12345678, back.v[7]);
	ReadGroups(rec + 3, f, got, groups);
	EXPECT_EQ(0x80, got.syncSet) << "read with nowhere for the values";

	// [Doruk-Aksoy] Merged past the codec, the generation as it is.
	SnapEntityState merged;
	memset(&merged, 0, sizeof(merged));
	MergeGroups(merged, f, b, SNAPGRP_SYNCKEYS);
	EXPECT_EQ(0u, DiffMask(b, merged));
	EXPECT_EQ(b.syncSet, merged.syncSet);
	EXPECT_EQ(b.syncNonzero, merged.syncNonzero);

	// [Doruk-Aksoy] Every key cleared is told as two empty masks, and a writer without values writes zeros.
	const unsigned int cleared = WriteRecordBody(rec, f, SNAPGRP_SYNCKEYS, 0, a);
	EXPECT_EQ(5u, cleared);
	ReadGroups(rec + 3, f, got, SNAPGRP_SYNCKEYS, NULL, &back);
	EXPECT_EQ(0, got.syncSet);
	EXPECT_EQ(0u, (unsigned int)got.syncGen);
	EXPECT_EQ(0, back.v[7]);
	WriteRecordBody(rec, f, SNAPGRP_SYNCKEYS, 0, b);
	ReadGroups(rec + 3, f, got, SNAPGRP_SYNCKEYS, NULL, &back);
	EXPECT_EQ(0, back.v[7]);
}

// [Kaori-Chani] An anchor no writer makes reads as none: a kind past the stealth fade's, a
// direction past 1, or an alpha outside 0 to opaque.
TEST(SnapshotFormat, AFadeNoWriterMakesReadsAsNone)
{
	struct Case { BYTE kd; DWORD alpha; bool bKnown; };
	const Case cases[] = {
		{ 0x21, 0x10000, true }, { 0x02, 0, true }, { 0x03, 0x100, false },
		{ 0x31, 0x100, false }, { 0x11, 0x10001, false }, { 0x11, 0xFFFFFFFFu, false },
	};
	for (unsigned int i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
	{
		BYTE p[SNAP_GRPB_FADE];
		p[0] = cases[i].kd;
		Put32(p + 1, 77);
		Put32(p + 5, cases[i].alpha);
		SnapEntityState st;
		memset(&st, 0xCC, sizeof(st));
		ReadFadeGroup(p, st);
		EXPECT_EQ(cases[i].bKnown ? (cases[i].kd & 0x0F) : 0, st.fadeKind) << i;
		EXPECT_EQ(cases[i].bKnown ? (cases[i].kd >> 4) - 1 : 0, st.fadeDir) << i;
		EXPECT_EQ(cases[i].bKnown ? 77 : 0, st.fadeTic) << i;
		EXPECT_EQ(cases[i].bKnown ? (SDWORD)cases[i].alpha : 0, st.fadeAlpha) << i;
	}
}

// [Kaori-Chani] Every group's bit once, in the tallies' order, SYNCKEYS last.
TEST(SnapshotFormat, GroupBitNamesEveryGroupOnce)
{
	DWORD all = 0;
	for (unsigned int g = 0; g < SNAP_GROUP_COUNT; ++g)
	{
		EXPECT_EQ(0u, all & GroupBit(g)) << g;
		all |= GroupBit(g);
	}
	EXPECT_EQ((DWORD)SNAPGRP_ALL, all);
	EXPECT_EQ((DWORD)SNAPGRP_FADE, GroupBit(SNAP_GROUP_COUNT - 3));
	EXPECT_EQ((DWORD)SNAPGRP_FUAINDEX, GroupBit(SNAP_GROUP_COUNT - 2));
	EXPECT_EQ((DWORD)SNAPGRP_SYNCKEYS, GroupBit(SNAP_GROUP_COUNT - 1));
}

// [Doruk-Aksoy] FADE, FUAINDEX and SYNCKEYS together read back in that order, the keys starting past
// whichever of the index's two widths was written.
TEST(SnapshotFormat, SyncedKeysAreReadPastTheIndex)
{
	const SnapFrame f = FrameNarrow();
	const SDWORD indices[] = { 300, SNAP_FUAINDEX_LIMIT - 1 };
	for (unsigned int i = 0; i < sizeof(indices) / sizeof(indices[0]); ++i)
	{
		SnapEntityState e;
		memset(&e, 0, sizeof(e));
		e.fadeKind = 1;
		e.fadeAlpha = 0x4000;
		SetFuaIndex(e, indices[i]);
		e.syncSet = 0x0B;
		e.syncNonzero = 0x09;
		e.syncGen = 1;
		SnapSyncValues sv;
		memset(&sv, 0, sizeof(sv));
		sv.v[0] = -7;
		sv.v[3] = 0x12345678;
		const DWORD groups = (DWORD)(SNAPGRP_FADE | SNAPGRP_FUAINDEX | SNAPGRP_SYNCKEYS);
		BYTE rec[SNAP_MAX_RECORD_BYTES];
		const unsigned int n = WriteRecordBody(rec, f, groups, 0, e, NULL, 0, NULL, NULL, 0, &sv);
		EXPECT_EQ(3u + SNAP_GRPB_FADE + VarBytes(indices[i]) + 2u + 8u, n) << indices[i];
		unsigned int need = 0;
		ASSERT_TRUE(GroupBytesRead(f, groups, rec + 3, n - 3, need)) << indices[i];
		EXPECT_EQ(n - 3, need) << indices[i];
		SnapEntityState got;
		memset(&got, 0, sizeof(got));
		SnapSyncValues back;
		memset(&back, 0x5A, sizeof(back));
		ReadGroups(rec + 3, f, got, groups, NULL, &back);
		EXPECT_EQ(0u, DiffMask(e, got)) << indices[i];
		EXPECT_EQ(0x0B, got.syncSet) << indices[i];
		EXPECT_EQ(0x09, got.syncNonzero) << indices[i];
		EXPECT_EQ(0, memcmp(&sv, &back, sizeof(back))) << indices[i];
	}
}

// [Doruk-Aksoy] An index is stored in the state's padding, 0 for one out of range.
TEST(SnapshotFormat, AnIndexIsKeptWithinItsRange)
{
	SnapEntityState e;
	memset(&e, 0, sizeof(e));
	const SDWORD kept[] = { 1, 0xFFFF, 0x10000, SNAP_FUAINDEX_LIMIT - 1 };
	for (unsigned int i = 0; i < sizeof(kept) / sizeof(kept[0]); ++i)
	{
		SetFuaIndex(e, kept[i]);
		EXPECT_EQ(kept[i], FuaIndexOf(e)) << kept[i];
	}
	const SDWORD dropped[] = { 0, -1, SNAP_FUAINDEX_LIMIT, 0x7FFFFFFF };
	for (unsigned int i = 0; i < sizeof(dropped) / sizeof(dropped[0]); ++i)
	{
		SetFuaIndex(e, 5);
		SetFuaIndex(e, dropped[i]);
		EXPECT_EQ(0, FuaIndexOf(e)) << dropped[i];
	}
}

// [Doruk-Aksoy] FUAINDEX is a group like TID: diffed on change, entered and summed only when set,
// merged by codec, and its bit in the third mask byte, which a v47 reader refuses.
TEST(SnapshotFormat, AnIndexIsDiffedEnteredOnlyWhenSetAndSummedOnlyWhenSet)
{
	const SnapFrame f = FrameNarrow();
	SnapEntityState a, b;
	memset(&a, 0, sizeof(a));
	const BYTE before = StateChecksum(a);
	b = a;
	SetFuaIndex(b, 77);
	EXPECT_EQ((DWORD)SNAPGRP_FUAINDEX, DiffMask(a, b));
	EXPECT_NE(0u, (unsigned int)(EnterMask(b) & SNAPGRP_FUAINDEX));
	EXPECT_EQ(0u, (unsigned int)(EnterMask(a) & SNAPGRP_FUAINDEX)) << "none costs a joiner nothing";
	EXPECT_NE(0u, (unsigned int)(SNAPGRP_EXT2KNOWN & SNAPGRP_FUAINDEX));
	EXPECT_NE(0u, (unsigned int)(SNAPGRP_ALL & SNAPGRP_FUAINDEX));
	unsigned int moved = 0;
	for (SDWORD v = 1; v <= 16; ++v)
	{
		SnapEntityState c = a;
		SetFuaIndex(c, v);
		moved += (StateChecksum(c) != before) ? 1u : 0u;
	}
	EXPECT_GT(moved, 0u) << "the index is summed";
	SnapEntityState dst;
	memset(&dst, 0, sizeof(dst));
	b.qx = 32;
	MergeGroups(dst, f, b, SNAPGRP_POS);
	EXPECT_EQ(0, FuaIndexOf(dst));
	MergeGroups(dst, f, b, (DWORD)(SNAPGRP_POS | SNAPGRP_FUAINDEX));
	EXPECT_EQ(77, FuaIndexOf(dst));
	EXPECT_EQ(0u, DiffMask(dst, b));

	BYTE rec[SNAP_MAX_RECORD_BYTES];
	const unsigned int n = WriteRecordBody(rec, f, SNAPGRP_FUAINDEX, 0, b);
	DWORD mask = 0;
	EXPECT_EQ(SNAPMASK_UNKNOWN, ReadRecordMask(rec[0], rec + 1, n - 1, ZSNAP_VERSION_FUAINDEX - 1,
		mask)) << "an older stream never set it";
	ASSERT_EQ(2, ReadRecordMask(rec[0], rec + 1, n - 1, ZSNAP_VERSION_FUAINDEX, mask));
	EXPECT_EQ((DWORD)SNAPGRP_FUAINDEX, mask & SNAPGRP_GROUPMASK);
}

// [Doruk-Aksoy] An update carrying only an index writes all three mask bytes, then the index in
// HEALTH's narrow or wide form, after the fade when both go, and reads back with nothing else moved.
TEST(SnapshotFormat, AnUpdateCarryingOnlyAnIndexRoundTripsAfterTheFade)
{
	const SnapFrame f = FrameNarrow();
	const SDWORD values[] = { 1, SNAP_HEALTH_NARROW_MAX, SNAP_HEALTH_NARROW_MAX + 1,
		SNAP_FUAINDEX_LIMIT - 1 };
	for (unsigned int i = 0; i < sizeof(values) / sizeof(values[0]); ++i)
	{
		const bool narrow = (values[i] <= SNAP_HEALTH_NARROW_MAX);
		SnapEntityState e;
		memset(&e, 0, sizeof(e));
		SetFuaIndex(e, values[i]);
		BYTE rec[SNAP_MAX_RECORD_BYTES];
		const unsigned int n = WriteRecordBody(rec, f, SNAPGRP_FUAINDEX, 0, e);
		EXPECT_EQ(3u + (narrow ? 2u : 4u), n) << values[i];
		EXPECT_EQ((BYTE)SNAPGRP_EXT, rec[0]) << values[i];
		EXPECT_EQ((BYTE)0x40, rec[1]) << "only the third byte's announcement";
		EXPECT_EQ((BYTE)0x10, rec[2]) << "the third byte's bit 4";
		EXPECT_EQ(narrow ? 0 : SNAP_HEALTH_WIDE_FLAG, rec[3] & SNAP_HEALTH_WIDE_FLAG) << values[i];
		EXPECT_EQ(n, RecordBodyBytes(f, SNAPGRP_FUAINDEX, e, 0)) << values[i];
		EXPECT_EQ(n - 3, GroupBytesFor(f, SNAPGRP_FUAINDEX, e)) << values[i];
		unsigned int need = 0;
		ASSERT_TRUE(GroupBytesRead(f, SNAPGRP_FUAINDEX, rec + 3, n - 3, need)) << values[i];
		EXPECT_EQ(n - 3, need) << values[i];
		for (unsigned int cut = 0; cut < n - 3; ++cut)
			EXPECT_FALSE(GroupBytesRead(f, SNAPGRP_FUAINDEX, rec + 3, cut, need)) << "cut at " << cut;
		SnapEntityState back;
		memset(&back, 0x5A, sizeof(back));
		SnapEntityState want;
		memcpy(&want, &back, sizeof(want));
		ReadGroups(rec + 3, f, back, SNAPGRP_FUAINDEX);
		SetFuaIndex(want, values[i]);
		EXPECT_EQ(0, memcmp(&want, &back, sizeof(back))) << "only the index moved";
	}

	SnapEntityState e;
	memset(&e, 0, sizeof(e));
	e.fadeKind = 1;
	e.fadeDir = 1;
	e.fadeTic = 40;
	e.fadeAlpha = 0x4000;
	SetFuaIndex(e, 300);
	const DWORD groups = (DWORD)(SNAPGRP_FADE | SNAPGRP_FUAINDEX);
	BYTE rec[SNAP_MAX_RECORD_BYTES];
	const unsigned int n = WriteRecordBody(rec, f, groups, 0, e);
	EXPECT_EQ(3u + (unsigned int)SNAP_GRPB_FADE + 2u, n);
	EXPECT_EQ((BYTE)0x12, rec[2]) << "bits 1 and 4";
	EXPECT_EQ((BYTE)(1 | (2 << 4)), rec[3]) << "the fade first";
	EXPECT_EQ(n, GroupBytes(f, groups) - 2u + 3u) << "the narrow form, 2 under the widest";
	SnapEntityState back;
	memset(&back, 0, sizeof(back));
	ReadGroups(rec + 3, f, back, groups);
	EXPECT_EQ(0u, DiffMask(e, back));
}

// [Kaori-Chani] An update carrying only HEALTH, the first group past the first mask byte, writes
// the second byte and reads back through the mask and the group codec with nothing else moved.
TEST(SnapshotFormat, AnUpdateCarryingOnlyHealthRoundTrips)
{
	const SnapFrame f = FrameNarrow();
	const SDWORD values[] = { -1, 7, SNAP_HEALTH_NARROW_MAX, -SNAP_HEALTH_NARROW_MAX - 1,
		SNAP_HEALTH_NARROW_MAX + 1, -100000, SNAP_HEALTH_WIDE_MAX, -SNAP_HEALTH_WIDE_MAX - 1 };
	for (unsigned int i = 0; i < sizeof(values) / sizeof(values[0]); ++i)
	{
		SnapEntityState e;
		memset(&e, 0, sizeof(e));
		e.health = values[i];
		const bool narrow = VarIsNarrow(e.health);
		BYTE rec[SNAP_MAX_RECORD_BYTES];
		const unsigned int n = WriteRecordBody(rec, f, SNAPGRP_HEALTH, 0, e);
		EXPECT_EQ(2u + (narrow ? 2u : 4u), n) << values[i];
		EXPECT_EQ((BYTE)SNAPGRP_EXT, rec[0]) << "no group bit in the first byte, only EXT";
		EXPECT_EQ((BYTE)(SNAPGRP_HEALTH >> 8), rec[1]);
		EXPECT_EQ(narrow ? 0 : SNAP_HEALTH_WIDE_FLAG, rec[2] & SNAP_HEALTH_WIDE_FLAG) << values[i];

		DWORD mask = 0;
		ASSERT_EQ(1, ReadRecordMask(rec[0], rec + 1, n - 1, ZSNAP_VERSION, mask));
		const WORD groups = (WORD)(mask & SNAPGRP_GROUPMASK);
		EXPECT_EQ((WORD)SNAPGRP_HEALTH, groups) << "not a leave, and nothing dropped";
		unsigned int need = 0;
		ASSERT_TRUE(GroupBytesRead(f, groups, rec + 2, n - 2, need));
		EXPECT_EQ(n - 2, need);
		EXPECT_EQ(n - 2, GroupBytesFor(f, groups, e));
		EXPECT_FALSE(GroupBytesRead(f, groups, rec + 2, 0, need)) << "its flag byte not in hand";
		EXPECT_FALSE(GroupBytesRead(f, groups, rec + 2, n - 3, need)) << "one byte short";

		SnapEntityState back;
		memset(&back, 0x5A, sizeof(back));
		SnapEntityState want;
		memcpy(&want, &back, sizeof(want));
		ReadGroups(rec + 2, f, back, groups);
		want.health = values[i];
		EXPECT_EQ(0, memcmp(&want, &back, sizeof(back))) << "only health moved, for " << values[i];
	}
}

// [Kaori-Chani] HEALTH is a group like the rest: DiffMask flags it, an enter carries it only off
// the class base, and a state at the base sums as it did before the group existed.
TEST(SnapshotFormat, HealthIsDiffedEnteredOffTheBaseAndSummedOnlyWhenSet)
{
	SnapEntityState a, b;
	memset(&a, 0, sizeof(a));
	b = a;
	EXPECT_EQ((DWORD)(SNAPGRP_ALL | SNAPGRP_ENTER) & ~(SNAPGRP_HEALTH | SNAPGRP_TID | SNAPGRP_FLAGS
		| SNAPGRP_SIZE | SNAPGRP_FLOORCLIP
		| SNAPGRP_TARGET | SNAPGRP_FADE | SNAPGRP_FUAINDEX | SNAPGRP_SYNCKEYS), EnterMask(a));
	const BYTE before = StateChecksum(a);
	b.health = -40;
	EXPECT_EQ((WORD)SNAPGRP_HEALTH, DiffMask(a, b));
	EXPECT_EQ((DWORD)(SNAPGRP_ALL | SNAPGRP_ENTER)
		& ~(SNAPGRP_TID | SNAPGRP_FLAGS | SNAPGRP_SIZE | SNAPGRP_FLOORCLIP
		| SNAPGRP_TARGET | SNAPGRP_FADE | SNAPGRP_FUAINDEX | SNAPGRP_SYNCKEYS), EnterMask(b));
	EXPECT_NE(0u, (unsigned int)(SNAPGRP_ALL & SNAPGRP_HEALTH));
	EXPECT_EQ(15, SNAP_GROUP_COUNT);
	b.health = 0;
	EXPECT_EQ(before, StateChecksum(b));

	EXPECT_EQ(-10, QuantHealth(10, 20));
	EXPECT_EQ(0, QuantHealth(4000, 4000));
	EXPECT_EQ(SNAP_HEALTH_WIDE_MAX, QuantHealth(0x7FFFFFFF, -5));
	EXPECT_EQ(-SNAP_HEALTH_WIDE_MAX - 1, QuantHealth(-0x7FFFFFFF - 1, 5));
	EXPECT_TRUE(VarIsNarrow(SNAP_HEALTH_NARROW_MAX));
	EXPECT_FALSE(VarIsNarrow(SNAP_HEALTH_NARROW_MAX + 1));
	EXPECT_TRUE(VarIsNarrow(-SNAP_HEALTH_NARROW_MAX - 1));
	EXPECT_FALSE(VarIsNarrow(-SNAP_HEALTH_NARROW_MAX - 2));
}

// [Kaori-Chani] misc bit 7 is MF_FRIENDLY's alone: no other misc field overlaps it.
TEST(SnapshotFormat, TheFriendlyBitIsMiscsLastSpareAndOverlapsNothing)
{
	EXPECT_EQ(0x80, SNAPMISC_FRIENDLY);
	const WORD others = (WORD)(SNAPMISC_CORPSE | SNAPMISC_INVISIBLE | SNAPMISC_FLOORCLIP
		| SNAPMISC_WATERMASK | SNAP_MISC_BALLISTIC | SNAP_MISC_STEERING | SNAP_MISC_CHECKSUM
		| SNAPMISC_CROUCH_MASK);
	EXPECT_EQ(0, others & SNAPMISC_FRIENDLY);
	EXPECT_EQ(0xFFFF, others | SNAPMISC_FRIENDLY) << "every misc bit is now spoken for";
}

// [Kaori-Chani] A non-player's burrow bit is the crouch's lowest, and overlaps no other field.
TEST(SnapshotFormat, TheBurrowBitIsTheCrouchsLowestAndOverlapsNoOtherField)
{
	EXPECT_EQ(0x1000, SNAPMISC_BURROWING);
	EXPECT_EQ(SNAPMISC_BURROWING, SNAPMISC_CROUCH_MASK & SNAPMISC_BURROWING);
	const WORD others = (WORD)(SNAPMISC_CORPSE | SNAPMISC_INVISIBLE | SNAPMISC_FLOORCLIP
		| SNAPMISC_WATERMASK | SNAP_MISC_BALLISTIC | SNAP_MISC_STEERING | SNAP_MISC_CHECKSUM
		| SNAPMISC_FRIENDLY);
	EXPECT_EQ(0, others & SNAPMISC_BURROWING);
}

// [Kaori-Chani] Bit 12 with neither missile bit is a non-player's end, its other bits kept but the
// death entry of one with no Death.
TEST(SnapshotFormat, AnEndIsTheBurrowBitOnWhatIsNoMissile)
{
	EXPECT_TRUE(RecordEnds(false, SNAPMISC_BURROWING));
	EXPECT_FALSE(RecordEnds(true, SNAPMISC_BURROWING)) << "a player's crouch";
	EXPECT_FALSE(RecordEnds(false, 0));
	EXPECT_FALSE(RecordEnds(false, SNAPMISC_BURROWING | SNAP_MISC_BALLISTIC)) << "burrowing";
	EXPECT_FALSE(RecordEnds(false, SNAPMISC_BURROWING | SNAP_MISC_STEERING)) << "burrowing";
	const WORD entry = (WORD)(2 << SNAPMISC_DEATHENTRY_SHIFT);
	const WORD kept = (WORD)(SNAPMISC_CORPSE | SNAPMISC_FRIENDLY | SNAPMISC_RIDDEN);
	const WORD was = (WORD)(kept | entry | SNAP_MISC_BALLISTIC | SNAP_MISC_STEERING);
	EXPECT_EQ(kept | entry | SNAPMISC_BURROWING, EndMisc(was, true));
	EXPECT_EQ(kept | SNAPMISC_BURROWING, EndMisc(was, false));
	EXPECT_TRUE(RecordEnds(false, EndMisc(was, true)));
}

// [MGOOOOOO] A missile that stood still and is sent off tells its place with its velocity, and no other actor does.
TEST(SnapshotFormat, AMissilesNewVelocityTellsItsPlace)
{
	SnapEntityState has, cur;
	memset(&has, 0, sizeof(has));
	has.misc = SNAP_MISC_BALLISTIC;
	cur = has;
	EXPECT_EQ(0u, LaunchOwes(has, cur));
	cur.qvy = 5;
	EXPECT_EQ((DWORD)SNAPGRP_POS, LaunchOwes(has, cur));
	cur.misc = SNAP_MISC_STEERING;
	EXPECT_EQ((DWORD)SNAPGRP_POS, LaunchOwes(has, cur));
	cur.misc = SNAP_MISC_BALLISTIC | SNAP_MISC_STEERING;
	EXPECT_EQ(0u, LaunchOwes(has, cur)) << "the gravity class";
	cur.misc = 0;
	EXPECT_EQ(0u, LaunchOwes(has, cur));
}

// [MGOOOOOO] An end's first record tells its state though the actor stood in it before, and the next copies none again.
TEST(SnapshotFormat, AnEndOwesItsStateOnce)
{
	SnapEntityState has, end;
	memset(&has, 0, sizeof(has));
	has.qstate = 7;
	end = has;
	end.misc = EndMisc(0, false);
	EXPECT_EQ((DWORD)(SNAPGRP_VELMISC | SNAPGRP_APPEAR), EndOwes(has, end));
	EXPECT_EQ(0u, EndOwes(end, end));
}

// [Kaori-Chani] An update carrying only TID, the second byte's bit 2, writes it in HEALTH's form
// and reads back through the mask and the group codec with nothing else moved.
TEST(SnapshotFormat, AnUpdateCarryingOnlyATidRoundTrips)
{
	const SnapFrame f = FrameNarrow();
	const SDWORD values[] = { 1, 50, SNAP_HEALTH_NARROW_MAX, -SNAP_HEALTH_NARROW_MAX - 1,
		SNAP_HEALTH_NARROW_MAX + 1, 100000, SNAP_HEALTH_WIDE_MAX, -SNAP_HEALTH_WIDE_MAX - 1 };
	for (unsigned int i = 0; i < sizeof(values) / sizeof(values[0]); ++i)
	{
		SnapEntityState e;
		memset(&e, 0, sizeof(e));
		e.tid = values[i];
		const bool narrow = VarIsNarrow(e.tid);
		BYTE rec[SNAP_MAX_RECORD_BYTES];
		const unsigned int n = WriteRecordBody(rec, f, SNAPGRP_TID, 0, e);
		EXPECT_EQ(2u + (narrow ? 2u : 4u), n) << values[i];
		EXPECT_EQ((BYTE)SNAPGRP_EXT, rec[0]);
		EXPECT_EQ((BYTE)(SNAPGRP_TID >> 8), rec[1]);
		EXPECT_EQ(narrow ? 0 : SNAP_TID_WIDE_FLAG, rec[2] & SNAP_TID_WIDE_FLAG) << values[i];

		DWORD mask = 0;
		ASSERT_EQ(1, ReadRecordMask(rec[0], rec + 1, n - 1, ZSNAP_VERSION, mask));
		const WORD groups = (WORD)(mask & SNAPGRP_GROUPMASK);
		EXPECT_EQ((WORD)SNAPGRP_TID, groups);
		unsigned int need = 0;
		ASSERT_TRUE(GroupBytesRead(f, groups, rec + 2, n - 2, need));
		EXPECT_EQ(n - 2, need);
		EXPECT_EQ(n - 2, GroupBytesFor(f, groups, e));
		EXPECT_FALSE(GroupBytesRead(f, groups, rec + 2, 0, need)) << "its flag byte not in hand";
		EXPECT_FALSE(GroupBytesRead(f, groups, rec + 2, n - 3, need)) << "one byte short";

		SnapEntityState back;
		memset(&back, 0x5A, sizeof(back));
		SnapEntityState want;
		memcpy(&want, &back, sizeof(want));
		ReadGroups(rec + 2, f, back, groups);
		want.tid = values[i];
		EXPECT_EQ(0, memcmp(&want, &back, sizeof(back))) << "only the TID moved, for " << values[i];
	}
}

// [Kaori-Chani] HEALTH then TID, each sized by its own first byte: a wide health ahead of a narrow
// TID and the other way round both read back, and a record cut inside either is refused.
TEST(SnapshotFormat, HealthAndATidReadBackInWriteOrder)
{
	const SnapFrame f = FrameNarrow();
	const SDWORD pairs[][2] = { { -100000, 5 }, { 7, 200000 }, { -3, -9 } };
	for (unsigned int i = 0; i < 3; ++i)
	{
		SnapEntityState e;
		memset(&e, 0, sizeof(e));
		e.health = pairs[i][0];
		e.tid = pairs[i][1];
		const WORD groups = (WORD)(SNAPGRP_HEALTH | SNAPGRP_TID);
		BYTE rec[SNAP_MAX_RECORD_BYTES];
		const unsigned int n = WriteRecordBody(rec, f, groups, 0, e);
		EXPECT_EQ(2u + VarBytes(e.health) + VarBytes(e.tid), n) << i;
		unsigned int need = 0;
		ASSERT_TRUE(GroupBytesRead(f, groups, rec + 2, n - 2, need));
		EXPECT_EQ(n - 2, need);
		EXPECT_FALSE(GroupBytesRead(f, groups, rec + 2, VarBytes(e.health), need))
			<< "TID's flag byte not in hand";
		SnapEntityState back;
		memset(&back, 0, sizeof(back));
		ReadGroups(rec + 2, f, back, groups);
		EXPECT_EQ(e.health, back.health) << i;
		EXPECT_EQ(e.tid, back.tid) << i;
	}
}

// [Kaori-Chani] TID is a group like HEALTH: DiffMask flags it, an enter carries it only when set,
// a state with none sums as it did, and QuantTid clamps into the wide form.
TEST(SnapshotFormat, ATidIsDiffedEnteredWhenSetAndSummedOnlyWhenSet)
{
	SnapEntityState a, b;
	memset(&a, 0, sizeof(a));
	b = a;
	const BYTE before = StateChecksum(a);
	b.tid = 42;
	EXPECT_EQ((WORD)SNAPGRP_TID, DiffMask(a, b));
	EXPECT_EQ((DWORD)(SNAPGRP_ALL | SNAPGRP_ENTER)
		& ~(SNAPGRP_HEALTH | SNAPGRP_FLAGS | SNAPGRP_SIZE | SNAPGRP_FLOORCLIP
		| SNAPGRP_TARGET | SNAPGRP_FADE | SNAPGRP_FUAINDEX | SNAPGRP_SYNCKEYS), EnterMask(b));
	EXPECT_NE(0u, (unsigned int)(SNAPGRP_EXTKNOWN & SNAPGRP_TID));
	b.tid = 0;
	EXPECT_EQ(before, StateChecksum(b));

	EXPECT_EQ(42, QuantTid(42));
	EXPECT_EQ(-7, QuantTid(-7));
	EXPECT_EQ(SNAP_HEALTH_WIDE_MAX, QuantTid(0x7FFFFFFF));
	EXPECT_EQ(-SNAP_HEALTH_WIDE_MAX - 1, QuantTid(-0x7FFFFFFF - 1));
}

// [Kaori-Chani] A reused id: an untagged enter leaves TID out over the last occupant's, and both
// sides hold StartEnter's zero, so a mirror never takes a TID that belonged to another actor.
TEST(SnapshotFormat, AnEnterOverAStaleTidHoldsZeroOnBothSides)
{
	const SnapFrame f = FrameNarrow();
	SnapEntityState stale;
	memset(&stale, 0, sizeof(stale));
	stale.id = 9;
	stale.classId = 77;
	stale.tid = 1234;

	SnapEntityState cur;
	memset(&cur, 0, sizeof(cur));
	cur.id = 9;
	cur.classId = 1234;
	cur.qx = 16;
	const DWORD mask = EnterMask(cur);
	ASSERT_EQ(0, mask & SNAPGRP_TID);

	SnapEntityState willHold = stale;
	StartEnter(willHold, cur.id, cur.classId);
	MergeGroups(willHold, f, cur, (WORD)(mask & SNAPGRP_GROUPMASK));
	EXPECT_EQ(0, willHold.tid) << "the last occupant's TID is not the new one's";
	EXPECT_EQ(0, DiffMask(willHold, cur) & SNAPGRP_TID) << "so no TID 0 is re-sent";

	BYTE rec[SNAP_MAX_RECORD_BYTES];
	const unsigned int n = WriteRecordBody(rec, f, mask, cur.classId, cur, &willHold);
	DWORD got = 0;
	const int ext = ReadRecordMask(rec[0], rec + 1, n - 1, ZSNAP_VERSION, got);
	ASSERT_EQ(1, ext);
	unsigned int at = 1 + (unsigned int)ext;
	SnapEntityState st = stale;
	StartEnter(st, cur.id, (WORD)(Read16(rec + at) & SNAP_CLASS_MASK));
	at += EnterHeadBytes(f, false);
	const WORD groups = (WORD)(got & SNAPGRP_GROUPMASK);
	unsigned int need = 0;
	ASSERT_TRUE(GroupBytesRead(f, groups, rec + at, n - at, need));
	ReadGroups(rec + at, f, st, groups);
	EXPECT_EQ(0, st.tid);
	const BYTE sent = (BYTE)((st.misc & SNAP_MISC_CHECKSUM) >> SNAP_MISC_CHECKSUM_SHIFT);
	EXPECT_EQ(StateChecksum(st), sent) << "the client holds what the server stamped";

	cur.tid = 55;
	const DWORD tagged = EnterMask(cur);
	ASSERT_NE(0, tagged & SNAPGRP_TID);
	const unsigned int m = WriteRecordBody(rec, f, tagged, cur.classId, cur);
	ASSERT_EQ(1, ReadRecordMask(rec[0], rec + 1, m - 1, ZSNAP_VERSION, got));
	st = stale;
	StartEnter(st, cur.id, cur.classId);
	ReadGroups(rec + 2 + EnterHeadBytes(f, false), f, st, (WORD)(got & SNAPGRP_GROUPMASK));
	EXPECT_EQ(55, st.tid) << "a tagged enter carries its own";
}

// [Kaori-Chani] A reused id: an unhurt enter leaves HEALTH out over a corpse's stale health, and
// the server's held state, its checksum and what the client reads all start from StartEnter's zero.
TEST(SnapshotFormat, AnEnterLeavingHealthOutHoldsZeroOnBothSides)
{
	const SnapFrame f = FrameNarrow();
	SnapEntityState stale;
	memset(&stale, 0, sizeof(stale));
	stale.id = 9;
	stale.classId = 77;
	stale.qx = 400;
	stale.health = -999940;
	stale.misc = SNAPMISC_CORPSE;

	SnapEntityState cur;
	memset(&cur, 0, sizeof(cur));
	cur.id = 9;
	cur.classId = 1234;
	cur.qx = 16;
	cur.qy = -8;
	cur.qstate = 5;
	const DWORD mask = EnterMask(cur);
	ASSERT_EQ(0, mask & SNAPGRP_HEALTH);

	SnapEntityState willHold = stale;
	StartEnter(willHold, cur.id, cur.classId);
	MergeGroups(willHold, f, cur, (WORD)(mask & SNAPGRP_GROUPMASK));
	EXPECT_EQ(0, willHold.health) << "the corpse's health is not the new occupant's";
	EXPECT_EQ(0, DiffMask(willHold, cur) & SNAPGRP_HEALTH) << "so no HEALTH 0 is re-sent";

	BYTE rec[SNAP_MAX_RECORD_BYTES];
	const unsigned int n = WriteRecordBody(rec, f, mask, cur.classId, cur, &willHold);
	DWORD got = 0;
	const int ext = ReadRecordMask(rec[0], rec + 1, n - 1, ZSNAP_VERSION, got);
	ASSERT_EQ(1, ext);
	ASSERT_NE(0, got & SNAPGRP_ENTER);
	unsigned int at = 1 + (unsigned int)ext;
	SnapEntityState st = stale;
	StartEnter(st, cur.id, (WORD)(Read16(rec + at) & SNAP_CLASS_MASK));
	at += EnterHeadBytes(f, false);
	const WORD groups = (WORD)(got & SNAPGRP_GROUPMASK);
	unsigned int need = 0;
	ASSERT_TRUE(GroupBytesRead(f, groups, rec + at, n - at, need));
	EXPECT_EQ(n, at + need);
	ReadGroups(rec + at, f, st, groups);

	const BYTE sent = (BYTE)((st.misc & SNAP_MISC_CHECKSUM) >> SNAP_MISC_CHECKSUM_SHIFT);
	EXPECT_EQ(StateChecksum(willHold), sent) << "stamped from what the server holds";
	EXPECT_EQ(StateChecksum(st), sent) << "and the client holds the same";
	EXPECT_EQ(willHold.health, st.health);
	EXPECT_EQ(cur.classId, st.classId);

	SnapEntityState kept = stale;
	MergeGroups(kept, f, cur, (WORD)(mask & SNAPGRP_GROUPMASK));
	EXPECT_EQ(-999940, kept.health) << "merging onto the old state alone keeps the corpse's";
	EXPECT_NE(StateChecksum(kept), StateChecksum(st)) << "and its sum would fail on the client";
}

// [Kaori-Chani] A state with flag words: words 0, 3 and 13 set, their mask and digest summed.
static SnapEntityState formattest_FlagState(SnapFlagWords& fw)
{
	memset(&fw, 0, sizeof(fw));
	fw.w[0] = 0x00400000u;
	fw.w[3] = 0x00000400u;
	fw.w[13] = 0x80000001u;
	SnapEntityState e;
	memset(&e, 0, sizeof(e));
	SummarizeFlagWords(fw, e.flagMask, e.flagDigest);
	return e;
}

// [Kaori-Chani] An update carrying only FLAGS, the second byte's bit 3, writes its word mask and
// each set word, and reads back the words, the mask and the digest with nothing else moved.
TEST(SnapshotFormat, AnUpdateCarryingOnlyFlagsRoundTrips)
{
	const SnapFrame f = FrameNarrow();
	SnapFlagWords fw;
	const SnapEntityState e = formattest_FlagState(fw);
	ASSERT_EQ((1 << 0) | (1 << 3) | (1 << 13), e.flagMask);
	BYTE rec[SNAP_MAX_RECORD_BYTES];
	const unsigned int n = WriteRecordBody(rec, f, SNAPGRP_FLAGS, 0, e, NULL, 0, &fw);
	EXPECT_EQ(2u + 2u + 3u * 4u, n);
	EXPECT_EQ((BYTE)SNAPGRP_EXT, rec[0]);
	EXPECT_EQ((BYTE)(SNAPGRP_FLAGS >> 8), rec[1]);
	EXPECT_EQ(e.flagMask, Read16(rec + 2));
	EXPECT_EQ(0x00000400u, Read32(rec + 8)) << "set words only, in word order";
	EXPECT_EQ(n, RecordBodyBytes(f, SNAPGRP_FLAGS, e, 0));

	DWORD mask = 0;
	ASSERT_EQ(1, ReadRecordMask(rec[0], rec + 1, n - 1, ZSNAP_VERSION, mask));
	const WORD groups = (WORD)(mask & SNAPGRP_GROUPMASK);
	EXPECT_EQ((WORD)SNAPGRP_FLAGS, groups);
	unsigned int need = 0;
	ASSERT_TRUE(GroupBytesRead(f, groups, rec + 2, n - 2, need));
	EXPECT_EQ(n - 2, need);
	EXPECT_EQ(n - 2, GroupBytesFor(f, groups, e));
	EXPECT_FALSE(GroupBytesRead(f, groups, rec + 2, 1, need)) << "its word mask not in hand";
	EXPECT_FALSE(GroupBytesRead(f, groups, rec + 2, n - 3, need)) << "one byte short";

	SnapEntityState back;
	memset(&back, 0x5A, sizeof(back));
	SnapEntityState want;
	memcpy(&want, &back, sizeof(want));
	SnapFlagWords got;
	memset(&got, 0x5A, sizeof(got));
	ReadGroups(rec + 2, f, back, groups, &got);
	want.flagMask = e.flagMask;
	want.flagDigest = e.flagDigest;
	EXPECT_EQ(0, memcmp(&want, &back, sizeof(back))) << "only the mask and digest moved";
	EXPECT_EQ(0, memcmp(&fw, &got, sizeof(fw))) << "and the words, unset ones zero";
}

// [Kaori-Chani] A word mask bit past the 14 this reader knows sizes the group and is skipped, so a
// newer writer's word is not misread as the next record.
TEST(SnapshotFormat, AFlagsWordPastTheKnownOnesIsSkipped)
{
	const SnapFrame f = FrameNarrow();
	BYTE g[2 + 4 + 4];
	Put16(g, (WORD)((1 << 1) | (1 << 15)));
	Put32(g + 2, 0x10u);
	Put32(g + 6, 0xDEADBEEFu);
	unsigned int need = 0;
	ASSERT_TRUE(GroupBytesRead(f, SNAPGRP_FLAGS, g, sizeof(g), need));
	EXPECT_EQ(sizeof(g), need);
	SnapEntityState st;
	memset(&st, 0, sizeof(st));
	SnapFlagWords got;
	ReadGroups(g, f, st, SNAPGRP_FLAGS, &got);
	EXPECT_EQ(1 << 1, st.flagMask);
	EXPECT_EQ(0x10u, got.w[1]);
}

// [Kaori-Chani] FLAGS is a group like TID: DiffMask flags a change of mask or of digest, an enter
// carries it only off the class's, and a state with none sums as it did.
TEST(SnapshotFormat, FlagsAreDiffedEnteredOffTheClassAndSummedOnlyWhenSet)
{
	SnapEntityState a, b;
	memset(&a, 0, sizeof(a));
	const BYTE before = StateChecksum(a);
	SnapFlagWords fw;
	b = formattest_FlagState(fw);
	EXPECT_EQ((WORD)SNAPGRP_FLAGS, DiffMask(a, b));
	EXPECT_EQ((DWORD)(SNAPGRP_ALL | SNAPGRP_ENTER)
		& ~(SNAPGRP_HEALTH | SNAPGRP_TID | SNAPGRP_SIZE | SNAPGRP_FLOORCLIP
		| SNAPGRP_TARGET | SNAPGRP_FADE | SNAPGRP_FUAINDEX | SNAPGRP_SYNCKEYS), EnterMask(b));
	SnapEntityState unset = a;
	unset.flagDigest = 0x1234u;
	EXPECT_EQ(before, StateChecksum(unset)) << "a digest with no word set is not summed";
	EXPECT_NE(0u, (unsigned int)(SNAPGRP_EXTKNOWN & SNAPGRP_FLAGS));

	SnapEntityState c = b;
	fw.w[3] = 0x00000800u;
	SummarizeFlagWords(fw, c.flagMask, c.flagDigest);
	EXPECT_EQ(b.flagMask, c.flagMask);
	EXPECT_EQ((WORD)SNAPGRP_FLAGS, DiffMask(b, c)) << "a word's value alone";

	memset(&fw, 0, sizeof(fw));
	SummarizeFlagWords(fw, c.flagMask, c.flagDigest);
	EXPECT_EQ(0, c.flagMask);
	EXPECT_EQ(0u, c.flagDigest);
	EXPECT_EQ(0, DiffMask(a, c));
	EXPECT_EQ(before, StateChecksum(c));
}

// [Kaori-Chani] MergeGroups takes FLAGS' mask and digest as they are, its words being held apart,
// and leaves them alone when FLAGS is not merged.
TEST(SnapshotFormat, MergingFlagsTakesTheMaskAndDigestWithoutTheWords)
{
	const SnapFrame f = FrameNarrow();
	SnapFlagWords fw;
	SnapEntityState src = formattest_FlagState(fw);
	src.qx = 32;
	SnapEntityState dst;
	memset(&dst, 0, sizeof(dst));
	MergeGroups(dst, f, src, SNAPGRP_POS);
	EXPECT_EQ(0, dst.flagMask);
	EXPECT_EQ(0u, dst.flagDigest);
	MergeGroups(dst, f, src, (WORD)(SNAPGRP_POS | SNAPGRP_FLAGS));
	EXPECT_EQ(src.flagMask, dst.flagMask);
	EXPECT_EQ(src.flagDigest, dst.flagDigest);
	EXPECT_EQ(src.qx, dst.qx);
	EXPECT_EQ(0, DiffMask(dst, src));
}

// [Kaori-Chani] A reused id: an enter at the class's words leaves FLAGS out over the last
// occupant's, and both sides hold StartEnter's zero, which the checksum the client checks agrees.
TEST(SnapshotFormat, AnEnterOverStaleFlagsHoldsZeroOnBothSides)
{
	const SnapFrame f = FrameNarrow();
	SnapFlagWords fw;
	SnapEntityState stale = formattest_FlagState(fw);
	stale.id = 9;

	SnapEntityState cur;
	memset(&cur, 0, sizeof(cur));
	cur.id = 9;
	cur.classId = 1234;
	cur.qx = 16;
	const DWORD mask = EnterMask(cur);
	ASSERT_EQ(0, mask & SNAPGRP_FLAGS);
	SnapEntityState willHold = stale;
	StartEnter(willHold, cur.id, cur.classId);
	MergeGroups(willHold, f, cur, (WORD)(mask & SNAPGRP_GROUPMASK));
	EXPECT_EQ(0, willHold.flagMask);
	EXPECT_EQ(0, DiffMask(willHold, cur) & SNAPGRP_FLAGS);

	SnapEntityState flagged = formattest_FlagState(fw);
	flagged.id = 9;
	flagged.classId = 1234;
	const DWORD all = EnterMask(flagged);
	ASSERT_NE(0, all & SNAPGRP_FLAGS);
	BYTE rec[SNAP_MAX_RECORD_BYTES];
	const unsigned int n = WriteRecordBody(rec, f, all, flagged.classId, flagged, NULL, 0, &fw);
	EXPECT_EQ(n, RecordBodyBytes(f, all, flagged, 0));
	DWORD got = 0;
	ASSERT_EQ(1, ReadRecordMask(rec[0], rec + 1, n - 1, ZSNAP_VERSION, got));
	SnapEntityState st = stale;
	StartEnter(st, flagged.id, flagged.classId);
	const unsigned int at = 2 + EnterHeadBytes(f, false);
	unsigned int need = 0;
	ASSERT_TRUE(GroupBytesRead(f, (WORD)(got & SNAPGRP_GROUPMASK), rec + at, n - at, need));
	EXPECT_EQ(n - at, need);
	SnapFlagWords back;
	ReadGroups(rec + at, f, st, (WORD)(got & SNAPGRP_GROUPMASK), &back);
	EXPECT_EQ(flagged.flagDigest, st.flagDigest);
	const BYTE sent = (BYTE)((st.misc & SNAP_MISC_CHECKSUM) >> SNAP_MISC_CHECKSUM_SHIFT);
	EXPECT_EQ(StateChecksum(st), sent) << "the client holds what the server stamped";
}

// [Kaori-Chani] The emitter's exact size is what the writer writes, for an enter with a target and
// every group, and for an update, a leave and a record with every flag word set.
TEST(SnapshotFormat, ARecordsExactSizeIsWhatTheWriterWrites)
{
	const SnapFrame f = FrameNarrow();
	SnapFlagWords fw;
	for (unsigned int k = 0; k < SNAP_FLAGWORDS; ++k)
		fw.w[k] = 1u + k;
	SnapEntityState e;
	memset(&e, 0, sizeof(e));
	e.health = 100000;
	e.tid = 100000;
	e.qtics = 200;
	e.qstate = 0x1234;
	e.sizeR = -96;
	e.floorclip = 192;
	e.target = 0x1234;
	SummarizeFlagWords(fw, e.flagMask, e.flagDigest);
	e.fadeKind = 1;
	e.fadeDir = -1;
	e.fadeTic = 1000;
	e.fadeAlpha = 0x8000;
	e.spawnAge = 9;
	e.headQState = 0x0123;
	e.headAge = 7 | SNAP_HEAD_WAY;
	SetFuaIndex(e, SNAP_FUAINDEX_LIMIT - 1);
	e.syncSet = 0xFF;
	e.syncNonzero = 0xFF;
	e.subPhase = 31;
	e.subCarry = 0xC0;
	const DWORD masks[] = { (DWORD)(SNAPGRP_ALL | SNAPGRP_ENTER), SNAPGRP_POS, 0,
		(DWORD)(SNAPGRP_FLAGS | SNAPGRP_VELMISC), (DWORD)(SNAPGRP_FLAGS | SNAPGRP_SIZE),
		(DWORD)(SNAPGRP_SIZE | SNAPGRP_FLOORCLIP), (DWORD)(SNAPGRP_ENTER | SNAPGRP_VELMISC),
		(DWORD)(SNAPGRP_ENTER | SNAPGRP_POS), (DWORD)(SNAPGRP_POS | SNAPGRP_FADE) };
	const SnapVelFrac frac = { { -8192, 8191, 1 }, { 9, -9, 0 }, 6 };
	for (unsigned int i = 0; i < sizeof(masks) / sizeof(masks[0]); ++i)
	{
		for (WORD target = 0; target < 4; ++target)
		{
			const SnapVelFrac* const pFrac = (target & 2) ? &frac : NULL;
			BYTE rec[SNAP_MAX_RECORD_BYTES];
			const unsigned int n = WriteRecordBody(rec, f, masks[i], 7, e, NULL, target & 1, &fw,
				pFrac);
			EXPECT_EQ(n, RecordBodyBytes(f, masks[i], e, target & 1, pFrac)) << i << " " << target;
			EXPECT_LE(n + SNAP_IDGAP_MAXBYTES, (unsigned int)SNAP_MAX_RECORD_BYTES_NARROW);
		}
	}
	EXPECT_EQ((unsigned int)SNAP_MAX_RECORD_BYTES_NARROW - SNAP_IDGAP_MAXBYTES,
		RecordBodyBytes(f, (DWORD)(SNAPGRP_ALL | SNAPGRP_ENTER), e, 1, &frac))
		<< "every flag word set, a wide APPEAR, HEALTH and TID, SIZE, FLOORCLIP, TARGET, FADE, "
		"a wide index, SYNCKEYS, the velocity remainders, the spawn age, the flight, the head and "
		"the sub-tic timing: the worst case";
}

// [Kaori-Chani] Map units as a fixed_t, whose constructor takes the raw value.
static fixed_t formattest_Units(double u)
{
	return (fixed_t)(long long)(u * 65536.0);
}

// [Kaori-Chani] An update carrying only SIZE, the second byte's bit 5, writes radius then height as
// signed words and reads back through the mask and the group codec with nothing else moved.
TEST(SnapshotFormat, AnUpdateCarryingOnlySizeRoundTrips)
{
	const SnapFrame f = FrameNarrow();
	SnapEntityState e;
	memset(&e, 0, sizeof(e));
	e.sizeR = -96;
	e.sizeH = 480;
	BYTE rec[SNAP_MAX_RECORD_BYTES];
	const unsigned int n = WriteRecordBody(rec, f, SNAPGRP_SIZE, 0, e);
	EXPECT_EQ(2u + 4u, n);
	EXPECT_EQ((BYTE)SNAPGRP_EXT, rec[0]);
	EXPECT_EQ((BYTE)0x20, rec[1]) << "bit 5";
	EXPECT_EQ((WORD)(SWORD)-96, Read16(rec + 2));
	EXPECT_EQ((WORD)480, Read16(rec + 4));
	EXPECT_EQ(n, RecordBodyBytes(f, SNAPGRP_SIZE, e, 0));

	DWORD mask = 0;
	ASSERT_EQ(1, ReadRecordMask(rec[0], rec + 1, n - 1, ZSNAP_VERSION, mask));
	const WORD groups = (WORD)(mask & SNAPGRP_GROUPMASK);
	EXPECT_EQ((WORD)SNAPGRP_SIZE, groups);
	unsigned int need = 0;
	ASSERT_TRUE(GroupBytesRead(f, groups, rec + 2, n - 2, need));
	EXPECT_EQ(n - 2, need);
	EXPECT_EQ(n - 2, GroupBytesFor(f, groups, e));
	EXPECT_EQ((unsigned int)SNAP_GRPB_SIZE, GroupBytes(f, groups));
	EXPECT_FALSE(GroupBytesRead(f, groups, rec + 2, n - 3, need)) << "one byte short";

	SnapEntityState back;
	memset(&back, 0x5A, sizeof(back));
	SnapEntityState want;
	memcpy(&want, &back, sizeof(want));
	ReadGroups(rec + 2, f, back, groups);
	want.sizeR = -96;
	want.sizeH = 480;
	EXPECT_EQ(0, memcmp(&want, &back, sizeof(back))) << "only the size moved";
}

// [Kaori-Chani] SIZE follows FLAGS, whose word mask sizes it, and both read back in write order.
TEST(SnapshotFormat, SizeReadsBackAfterTheFlagWords)
{
	const SnapFrame f = FrameNarrow();
	SnapFlagWords fw;
	SnapEntityState e = formattest_FlagState(fw);
	e.sizeR = 7;
	e.sizeH = -32768;
	const WORD groups = (WORD)(SNAPGRP_FLAGS | SNAPGRP_SIZE);
	BYTE rec[SNAP_MAX_RECORD_BYTES];
	const unsigned int n = WriteRecordBody(rec, f, groups, 0, e, NULL, 0, &fw);
	EXPECT_EQ(2u + 2u + 3u * 4u + 4u, n);
	EXPECT_EQ((WORD)7, Read16(rec + n - 4)) << "the last four bytes";
	unsigned int need = 0;
	ASSERT_TRUE(GroupBytesRead(f, groups, rec + 2, n - 2, need));
	EXPECT_EQ(n - 2, need);
	SnapEntityState back;
	memset(&back, 0, sizeof(back));
	SnapFlagWords got;
	ReadGroups(rec + 2, f, back, groups, &got);
	EXPECT_EQ(e.flagDigest, back.flagDigest);
	EXPECT_EQ(7, back.sizeR);
	EXPECT_EQ(-32768, back.sizeH);
}

// [Kaori-Chani] SIZE is a group like FLAGS: DiffMask flags either word, an enter carries it only
// off the class's, a state at the class's size sums as it did, and MergeGroups takes it by codec.
TEST(SnapshotFormat, SizeIsDiffedEnteredOffTheClassAndSummedOnlyWhenSet)
{
	const SnapFrame f = FrameNarrow();
	SnapEntityState a, b;
	memset(&a, 0, sizeof(a));
	const BYTE before = StateChecksum(a);
	b = a;
	b.sizeH = -480;
	EXPECT_EQ((WORD)SNAPGRP_SIZE, DiffMask(a, b));
	EXPECT_NE(0, EnterMask(b) & SNAPGRP_SIZE) << "a height alone";
	b.sizeH = 0;
	b.sizeR = 3;
	EXPECT_EQ((WORD)SNAPGRP_SIZE, DiffMask(a, b)) << "a radius alone";
	EXPECT_NE(0, EnterMask(b) & SNAPGRP_SIZE);
	EXPECT_EQ(0, EnterMask(a) & SNAPGRP_SIZE) << "the class's size costs a joiner nothing";
	EXPECT_NE(0u, (unsigned int)(SNAPGRP_EXTKNOWN & SNAPGRP_SIZE));
	EXPECT_NE(0u, (unsigned int)(SNAPGRP_ALL & SNAPGRP_SIZE));

	// [Kaori-Chani] Either word alone is summed, so some of 16 values moves the 4-bit sum.
	unsigned int movedR = 0, movedH = 0;
	for (SWORD v = 1; v <= 16; ++v)
	{
		SnapEntityState r = a, h = a;
		r.sizeR = v;
		h.sizeH = v;
		movedR += (StateChecksum(r) != before) ? 1u : 0u;
		movedH += (StateChecksum(h) != before) ? 1u : 0u;
	}
	EXPECT_GT(movedR, 0u);
	EXPECT_GT(movedH, 0u);

	SnapEntityState dst;
	memset(&dst, 0, sizeof(dst));
	b.qx = 32;
	MergeGroups(dst, f, b, SNAPGRP_POS);
	EXPECT_EQ(0, dst.sizeR);
	MergeGroups(dst, f, b, (WORD)(SNAPGRP_POS | SNAPGRP_SIZE));
	EXPECT_EQ(3, dst.sizeR);
	EXPECT_EQ(0, DiffMask(dst, b));

	// [Kaori-Chani] A reused id: the stale size is StartEnter's zero, which the client sums alike.
	SnapEntityState willHold = b;
	StartEnter(willHold, 9, 1234);
	EXPECT_EQ(0, willHold.sizeR);
	EXPECT_EQ(before, StateChecksum(willHold));
}

// [Kaori-Chani] QuantSize rounds the difference to the nearest sixteenth, half up, and clamps it to
// a signed word; SizeFromWire adds it back to the class's, never below 0.
TEST(SnapshotFormat, ASizeIsQuantizedOffTheClassAndRebuiltFromIt)
{
	const fixed_t cls = formattest_Units(10.0);
	EXPECT_EQ(0, QuantSize(cls, cls));
	EXPECT_EQ(-96, QuantSize(formattest_Units(4.0), cls));
	EXPECT_EQ(formattest_Units(4.0), SizeFromWire(cls, -96)) << "a whole unit comes back exact";
	EXPECT_EQ(cls, SizeFromWire(cls, 0));

	const long long raw = (long long)cls;
	EXPECT_EQ(1, QuantSize((fixed_t)(raw + 0x800), cls)) << "half a sixteenth rounds up";
	EXPECT_EQ(0, QuantSize((fixed_t)(raw + 0x7FF), cls));
	EXPECT_EQ(0, QuantSize((fixed_t)(raw - 0x800), cls));
	EXPECT_EQ(-1, QuantSize((fixed_t)(raw - 0x801), cls));

	EXPECT_EQ(SNAP_SIZE_MAX, QuantSize(formattest_Units(5000.0), formattest_Units(0.0)));
	EXPECT_EQ(-SNAP_SIZE_MAX - 1, QuantSize(formattest_Units(0.0), formattest_Units(5000.0)));
	EXPECT_EQ(formattest_Units(0.0), SizeFromWire(formattest_Units(1.0), -32768))
		<< "a class narrower than the difference clamps to 0";

	// [Kaori-Chani] Every size within range comes back within half a sixteenth of the server's.
	const fixed_t odd = formattest_Units(20.3);
	for (int s = 0; s < 4000; s += 7)
	{
		const fixed_t v = (fixed_t)(long long)(s * 1021);
		const long long err = (long long)SizeFromWire(odd, QuantSize(v, odd)) - (long long)v;
		EXPECT_LE(err, 0x800) << s;
		EXPECT_GE(err, -0x800) << s;
	}
}

// [Kaori-Chani] An update carrying only FLOORCLIP, the second byte's bit 4, writes one signed word
// and reads back through the mask and the group codec with nothing else moved.
TEST(SnapshotFormat, AnUpdateCarryingOnlyFloorClipRoundTrips)
{
	const SnapFrame f = FrameNarrow();
	SnapEntityState e;
	memset(&e, 0, sizeof(e));
	e.floorclip = -200;
	BYTE rec[SNAP_MAX_RECORD_BYTES];
	const unsigned int n = WriteRecordBody(rec, f, SNAPGRP_FLOORCLIP, 0, e);
	EXPECT_EQ(2u + 2u, n);
	EXPECT_EQ((BYTE)SNAPGRP_EXT, rec[0]);
	EXPECT_EQ((BYTE)0x10, rec[1]) << "bit 4";
	EXPECT_EQ((WORD)(SWORD)-200, Read16(rec + 2));
	EXPECT_EQ(n, RecordBodyBytes(f, SNAPGRP_FLOORCLIP, e, 0));

	DWORD mask = 0;
	ASSERT_EQ(1, ReadRecordMask(rec[0], rec + 1, n - 1, ZSNAP_VERSION, mask));
	const WORD groups = (WORD)(mask & SNAPGRP_GROUPMASK);
	EXPECT_EQ((WORD)SNAPGRP_FLOORCLIP, groups);
	unsigned int need = 0;
	ASSERT_TRUE(GroupBytesRead(f, groups, rec + 2, n - 2, need));
	EXPECT_EQ(n - 2, need);
	EXPECT_EQ(n - 2, GroupBytesFor(f, groups, e));
	EXPECT_EQ((unsigned int)SNAP_GRPB_FLOORCLIP, GroupBytes(f, groups));
	EXPECT_FALSE(GroupBytesRead(f, groups, rec + 2, n - 3, need)) << "one byte short";

	SnapEntityState back;
	memset(&back, 0x5A, sizeof(back));
	SnapEntityState want;
	memcpy(&want, &back, sizeof(want));
	ReadGroups(rec + 2, f, back, groups);
	want.floorclip = -200;
	EXPECT_EQ(0, memcmp(&want, &back, sizeof(back))) << "only the floorclip moved";
}

// [Kaori-Chani] FLOORCLIP follows SIZE though its bit is lower, and all three read back in order.
TEST(SnapshotFormat, FloorClipReadsBackAfterTheSize)
{
	const SnapFrame f = FrameNarrow();
	SnapFlagWords fw;
	SnapEntityState e = formattest_FlagState(fw);
	e.sizeR = 7;
	e.sizeH = -3;
	e.floorclip = 192;
	const WORD groups = (WORD)(SNAPGRP_FLAGS | SNAPGRP_SIZE | SNAPGRP_FLOORCLIP);
	BYTE rec[SNAP_MAX_RECORD_BYTES];
	const unsigned int n = WriteRecordBody(rec, f, groups, 0, e, NULL, 0, &fw);
	EXPECT_EQ(2u + 2u + 3u * 4u + 4u + 2u, n);
	EXPECT_EQ((BYTE)0x38, rec[1]) << "bits 3, 4 and 5";
	EXPECT_EQ((WORD)192, Read16(rec + n - 2)) << "the last two bytes";
	EXPECT_EQ((WORD)7, Read16(rec + n - 6)) << "the size before it";
	unsigned int need = 0;
	ASSERT_TRUE(GroupBytesRead(f, groups, rec + 2, n - 2, need));
	EXPECT_EQ(n - 2, need);
	SnapEntityState back;
	memset(&back, 0, sizeof(back));
	SnapFlagWords got;
	ReadGroups(rec + 2, f, back, groups, &got);
	EXPECT_EQ(e.flagDigest, back.flagDigest);
	EXPECT_EQ(7, back.sizeR);
	EXPECT_EQ(-3, back.sizeH);
	EXPECT_EQ(192, back.floorclip);
}

// [Kaori-Chani] An update carrying only TARGET, the second byte's bit 7, writes the net id after
// FLOORCLIP, reads back with nothing else moved, and is refused cut at every length.
TEST(SnapshotFormat, AnUpdateCarryingOnlyATargetRoundTripsAfterTheFloorClip)
{
	const SnapFrame f = FrameNarrow();
	SnapEntityState e;
	memset(&e, 0, sizeof(e));
	e.target = 0xBEEF;
	e.targetGen = 0x21;
	BYTE rec[SNAP_MAX_RECORD_BYTES];
	unsigned int n = WriteRecordBody(rec, f, SNAPGRP_TARGET, 0, e);
	EXPECT_EQ(2u + 2u + 1u, n);
	EXPECT_EQ((BYTE)SNAPGRP_EXT, rec[0]);
	EXPECT_EQ((BYTE)0x80, rec[1]) << "bit 7";
	EXPECT_EQ((WORD)0xBEEF, Read16(rec + 2));
	EXPECT_EQ((BYTE)0x21, rec[4]) << "its generation after it";
	EXPECT_EQ(n, RecordBodyBytes(f, SNAPGRP_TARGET, e, 0));
	DWORD mask = 0;
	ASSERT_EQ(1, ReadRecordMask(rec[0], rec + 1, n - 1, ZSNAP_VERSION, mask));
	EXPECT_EQ((WORD)SNAPGRP_TARGET, (WORD)(mask & SNAPGRP_GROUPMASK));
	EXPECT_EQ((unsigned int)SNAP_GRPB_TARGET + SNAP_GEN_BYTES, GroupBytes(f, SNAPGRP_TARGET));
	SnapEntityState back;
	memset(&back, 0x5A, sizeof(back));
	SnapEntityState want;
	memcpy(&want, &back, sizeof(want));
	ReadGroups(rec + 2, f, back, SNAPGRP_TARGET);
	want.target = 0xBEEF;
	want.targetGen = 0x21;
	EXPECT_EQ(0, memcmp(&want, &back, sizeof(back))) << "only the target moved";

	e.floorclip = -200;
	const WORD groups = (WORD)(SNAPGRP_FLOORCLIP | SNAPGRP_TARGET);
	n = WriteRecordBody(rec, f, groups, 0, e);
	EXPECT_EQ(2u + 2u + 2u + 1u, n);
	EXPECT_EQ((BYTE)0x90, rec[1]) << "bits 4 and 7";
	EXPECT_EQ((WORD)0xBEEF, Read16(rec + n - 3)) << "the target and its generation last";
	EXPECT_EQ((WORD)(SWORD)-200, Read16(rec + n - 5)) << "the floorclip before it";
	unsigned int need = 0;
	ASSERT_TRUE(GroupBytesRead(f, groups, rec + 2, n - 2, need));
	EXPECT_EQ(n - 2, need);
	EXPECT_EQ(n - 2, GroupBytesFor(f, groups, e));
	for (unsigned int cut = 0; cut < n - 2; ++cut)
		EXPECT_FALSE(GroupBytesRead(f, groups, rec + 2, cut, need)) << "cut at " << cut;
	memset(&back, 0, sizeof(back));
	ReadGroups(rec + 2, f, back, groups);
	EXPECT_EQ(-200, back.floorclip);
	EXPECT_EQ(0xBEEF, back.target);
	EXPECT_EQ(0x21, back.targetGen);
}

// [Kaori-Chani] TARGET is a group like TID: DiffMask flags it, an enter carries it only when set, a
// state with none sums as it did, MergeGroups takes it by codec, and the reader knows its bit.
TEST(SnapshotFormat, ATargetIsDiffedEnteredOnlyWhenSetAndSummedOnlyWhenSet)
{
	const SnapFrame f = FrameNarrow();
	SnapEntityState a, b;
	memset(&a, 0, sizeof(a));
	const BYTE before = StateChecksum(a);
	b = a;
	b.target = 77;
	EXPECT_EQ((WORD)SNAPGRP_TARGET, DiffMask(a, b));
	EXPECT_NE(0, EnterMask(b) & SNAPGRP_TARGET);
	EXPECT_EQ(0, EnterMask(a) & SNAPGRP_TARGET) << "no target costs a joiner nothing";
	EXPECT_NE(0u, (unsigned int)(SNAPGRP_EXTKNOWN & SNAPGRP_TARGET));
	EXPECT_NE(0u, (unsigned int)(SNAPGRP_ALL & SNAPGRP_TARGET));
	unsigned int moved = 0;
	for (WORD v = 1; v <= 16; ++v)
	{
		SnapEntityState c = a;
		c.target = v;
		moved += (StateChecksum(c) != before) ? 1u : 0u;
	}
	EXPECT_GT(moved, 0u) << "the target is summed";
	SnapEntityState dst;
	memset(&dst, 0, sizeof(dst));
	b.qx = 32;
	MergeGroups(dst, f, b, SNAPGRP_POS);
	EXPECT_EQ(0, dst.target);
	MergeGroups(dst, f, b, (WORD)(SNAPGRP_POS | SNAPGRP_TARGET));
	EXPECT_EQ(77, dst.target);
	EXPECT_EQ(0, DiffMask(dst, b));
}

// [Kaori-Chani] FLOORCLIP is a group like TID: DiffMask flags it, an enter carries it only when
// set, a state standing clear sums as it did, and MergeGroups takes it by codec.
TEST(SnapshotFormat, FloorClipIsDiffedEnteredOnlyWhenSetAndSummedOnlyWhenSet)
{
	const SnapFrame f = FrameNarrow();
	SnapEntityState a, b;
	memset(&a, 0, sizeof(a));
	const BYTE before = StateChecksum(a);
	b = a;
	b.floorclip = 192;
	EXPECT_EQ((WORD)SNAPGRP_FLOORCLIP, DiffMask(a, b));
	EXPECT_NE(0, EnterMask(b) & SNAPGRP_FLOORCLIP);
	EXPECT_EQ(0, EnterMask(a) & SNAPGRP_FLOORCLIP) << "standing clear costs a joiner nothing";
	EXPECT_NE(0u, (unsigned int)(SNAPGRP_EXTKNOWN & SNAPGRP_FLOORCLIP));
	EXPECT_NE(0u, (unsigned int)(SNAPGRP_ALL & SNAPGRP_FLOORCLIP));

	// [Kaori-Chani] The floorclip is summed, so some of 16 values moves the 4-bit sum.
	unsigned int moved = 0;
	for (SWORD v = 1; v <= 16; ++v)
	{
		SnapEntityState c = a;
		c.floorclip = v;
		moved += (StateChecksum(c) != before) ? 1u : 0u;
	}
	EXPECT_GT(moved, 0u);

	SnapEntityState dst;
	memset(&dst, 0, sizeof(dst));
	b.qx = 32;
	MergeGroups(dst, f, b, SNAPGRP_POS);
	EXPECT_EQ(0, dst.floorclip);
	MergeGroups(dst, f, b, (WORD)(SNAPGRP_POS | SNAPGRP_FLOORCLIP));
	EXPECT_EQ(192, dst.floorclip);
	EXPECT_EQ(0, DiffMask(dst, b));

	// [Kaori-Chani] A reused id: the stale floorclip is StartEnter's zero, summed alike.
	SnapEntityState willHold = b;
	StartEnter(willHold, 9, 1234);
	EXPECT_EQ(0, willHold.floorclip);
	EXPECT_EQ(before, StateChecksum(willHold));
}

// [Kaori-Chani] QuantFloorClip rounds to the nearest sixteenth and clamps as QuantSize does, and
// FloorClipFromWire gives it back, a negative one too.
TEST(SnapshotFormat, AFloorClipIsQuantizedAndRebuilt)
{
	EXPECT_EQ(0, QuantFloorClip(formattest_Units(0.0)));
	EXPECT_EQ(192, QuantFloorClip(formattest_Units(12.0)));
	EXPECT_EQ(formattest_Units(12.0), FloorClipFromWire(192)) << "the small splash's 12 exact";
	EXPECT_EQ(formattest_Units(0.0), FloorClipFromWire(0));
	EXPECT_EQ(formattest_Units(-2.5), FloorClipFromWire(QuantFloorClip(formattest_Units(-2.5))))
		<< "nothing clamps a negative one to 0";
	EXPECT_EQ(1, QuantFloorClip((fixed_t)(long long)0x800)) << "half a sixteenth rounds up";
	EXPECT_EQ(0, QuantFloorClip((fixed_t)(long long)0x7FF));
	EXPECT_EQ(SNAP_SIZE_MAX, QuantFloorClip(formattest_Units(5000.0)));
	EXPECT_EQ(-SNAP_SIZE_MAX - 1, QuantFloorClip(formattest_Units(-5000.0)));
	EXPECT_EQ(formattest_Units(-2048.0), FloorClipFromWire(-32768));
}

// [Kaori-Chani] An enter's velocity remainders follow its shooter under the third byte's bit 0,
// and the next group reads where it would without them.
TEST(SnapshotFormat, AnEntersVelocityRemaindersFollowItsShooter)
{
	const SnapFrame f = FrameNarrow();
	SnapEntityState e;
	memset(&e, 0, sizeof(e));
	e.qvx = 6;
	const SnapVelFrac frac = { { -8192, 0, 300 } };
	const DWORD mask = (DWORD)(SNAPGRP_ENTER | SNAPGRP_VELMISC);
	BYTE rec[SNAP_MAX_RECORD_BYTES];
	const unsigned int n = WriteRecordBody(rec, f, mask, 7, e, NULL, 42, NULL, &frac);
	EXPECT_EQ(3u + 3u + 3u + 6u + (unsigned int)SNAP_GRPB_VELMISC, n);
	EXPECT_EQ((BYTE)0x41, rec[1]) << "EXT2's bit 6 with ENTER's bit 0";
	EXPECT_EQ((BYTE)0x01, rec[2]) << "EXACTVEL, the third byte's bit 0";
	EXPECT_EQ((WORD)42, Read16(rec + 6)) << "the shooter first, past the class's generation";
	SnapVelFrac back;
	ASSERT_TRUE(ReadVelFrac(rec + 9, n - 9, back));
	EXPECT_EQ(-8192, back.v[0]);
	EXPECT_EQ(0, back.v[1]);
	EXPECT_EQ(300, back.v[2]);
	EXPECT_FALSE(ReadVelFrac(rec + 9, 5, back)) << "one byte short";
	EXPECT_EQ((WORD)6, Read16(rec + 15)) << "VELMISC where the remainders end";

	DWORD got = 0;
	ASSERT_EQ(2, ReadRecordMask(rec[0], rec + 1, n - 1, ZSNAP_VERSION, got));
	EXPECT_EQ(mask | SNAPGRP_EXACTVEL, got);
	EXPECT_EQ(0u, (unsigned int)(SNAPGRP_ALL & SNAPGRP_EXACTVEL)) << "not a group";
	EXPECT_EQ(mask, got & (SNAPGRP_GROUPMASK | SNAPGRP_ENTER));

	// [Kaori-Chani] Neither an update nor an enter without VELMISC takes them, nor sets the bit.
	const DWORD bare[] = { SNAPGRP_VELMISC, (DWORD)(SNAPGRP_ENTER | SNAPGRP_POS),
		(DWORD)(SNAPGRP_VELMISC | SNAPGRP_EXACTVEL) };
	for (unsigned int i = 0; i < 3; ++i)
	{
		BYTE plain[SNAP_MAX_RECORD_BYTES];
		const unsigned int m = WriteRecordBody(plain, f, bare[i], 7, e, NULL, 0, NULL, &frac);
		EXPECT_EQ(m, RecordBodyBytes(f, bare[i], e, 0, &frac)) << i;
		EXPECT_EQ(m, RecordBodyBytes(f, bare[i], e, 0)) << i;
		DWORD plainMask = 0;
		ReadRecordMask(plain[0], plain + 1, m - 1, ZSNAP_VERSION, plainMask);
		EXPECT_EQ(0, plainMask & SNAPGRP_EXACTVEL) << i;
	}
	EXPECT_FALSE(CarriesVelFrac(mask, NULL));
}

// [Kaori-Chani] A remainder is what the step's rounding leaves, so step and remainder give the
// velocity back exactly, netmissiles' 1.375 a tic among them, and a clamped step clamps it too.
TEST(SnapshotFormat, AVelocityIsItsStepAndRemainder)
{
	const fixed_t slow = (fixed_t)(long long)90112;
	EXPECT_EQ(6, QuantVel(slow)) << "1.375 rounds up to 1.5";
	EXPECT_EQ(-8192, QuantVelFrac(slow));
	EXPECT_EQ(slow, VelFromWire(QuantVel(slow), QuantVelFrac(slow)));
	EXPECT_EQ(0, QuantVelFrac(DequantVel(-40)));
	for (long long raw = -3000000; raw <= 3000000; raw += 7919)
	{
		const fixed_t v = (fixed_t)raw;
		EXPECT_EQ(v, VelFromWire(QuantVel(v), QuantVelFrac(v))) << raw;
		EXPECT_LE(QuantVelFrac(v), 8191) << raw;
		EXPECT_GE(QuantVelFrac(v), -8192) << raw;
	}
	EXPECT_EQ(32767, QuantVelFrac((fixed_t)(long long)0x7FFFFFFF)) << "past the step's clamp";
	EXPECT_EQ(-32768, QuantVelFrac((fixed_t)(long long)-0x7FFFFFFF));
}

// [Kaori-Chani] A .csnap's payloads are read at the wire its version recorded them in, the current
// one for a file of the current version.
TEST(SnapshotFormat, ACsnapsPayloadsAreReadAtTheWireItsVersionRecorded)
{
	EXPECT_EQ((unsigned int)ZSNAP_VERSION, CsnapStreamVersion(CSNAP_VERSION));
	EXPECT_EQ(54u, CsnapStreamVersion(38));
	EXPECT_EQ(53u, CsnapStreamVersion(37));
	EXPECT_EQ(52u, CsnapStreamVersion(36));
	EXPECT_EQ(51u, CsnapStreamVersion(35));
	EXPECT_EQ(40u, CsnapStreamVersion(24));
	EXPECT_EQ(39u, CsnapStreamVersion(23));
	EXPECT_EQ(38u, CsnapStreamVersion(22));
	EXPECT_EQ(37u, CsnapStreamVersion(21));
	EXPECT_EQ(36u, CsnapStreamVersion(20));
	EXPECT_EQ(35u, CsnapStreamVersion(19));
	EXPECT_EQ(35u, CsnapStreamVersion(15));
	EXPECT_EQ(28u, CsnapStreamVersion(14));
}

// [Kaori-Chani] The event codec end to end: byte counts, what the writer touched against what it
// reported, and the values against what went in.
TEST(SnapshotFormat, TheEventCodecRoundTripsAndTouchesNothingPastItsLength)
{
	const BYTE canary = 0xAA;
	BYTE buf[SNAP_MAX_EVENT_BYTES + 8];
	memset(buf, canary, sizeof(buf));

	SnapEntityState e;
	memset(&e, 0, sizeof(e));
	e.qstate = 0x1234;
	e.qtics = 7;
	e.qx = -1000;
	e.qy = 2000;
	e.qz = 40;
	const unsigned int evTic = 0xBEEF;
	const unsigned int n = WriteEventBody(buf, FORMATTEST_NARROW, SNAPEV_BRANCH, e, evTic);
	EXPECT_EQ(SNAP_EVENT_MASK_BYTES + EventBytes(FORMATTEST_NARROW, SNAPEV_BRANCH), n);
	ASSERT_LE(n, (unsigned int)SNAP_MAX_EVENT_BYTES);

	for (unsigned int i = n; i < (unsigned int)sizeof(buf); ++i)
		ASSERT_EQ(canary, buf[i]) << "byte " << i << " past the reported length " << n;

	EXPECT_NE(0, buf[0] & SNAPGRP_EVENT) << "the body's byte 0 announces EVENT";
	EXPECT_EQ(SNAPEV_BRANCH, buf[0] & SNAPEV_TYPEMASK);

	SnapEntityState r;
	memset(&r, 0, sizeof(r));
	const WORD ticBack = ReadEvent(buf + SNAP_EVENT_MASK_BYTES, FORMATTEST_NARROW,
		SNAPEV_BRANCH, r);
	EXPECT_EQ((WORD)evTic, ticBack);
	EXPECT_EQ(e.qstate, r.qstate);
	EXPECT_EQ(e.qtics, r.qtics);
	EXPECT_EQ(e.qx, r.qx);
	EXPECT_EQ(e.qy, r.qy);
	EXPECT_EQ(e.qz, r.qz);
}

// [Doruk-Aksoy] A detour writes its length byte, tic and state, a reader skips it by that byte, and a short payload reads false.
TEST(SnapshotFormat, ADetourEventRoundTripsBehindItsLengthByte)
{
	const BYTE canary = 0xAA;
	BYTE buf[SNAP_MAX_EVENT_BYTES + 8];
	memset(buf, canary, sizeof(buf));

	SnapEntityState e;
	memset(&e, 0, sizeof(e));
	e.qstate = 0x4321;
	const unsigned int n = WriteEventBody(buf, FORMATTEST_NARROW, SNAPEV_DETOUR, e, 0xCAFE);
	EXPECT_EQ(SNAP_EVENT_MASK_BYTES + SNAP_EVBYTES_DETOUR, n);
	for (unsigned int i = n; i < (unsigned int)sizeof(buf); ++i)
		ASSERT_EQ(canary, buf[i]) << "byte " << i << " past the reported length " << n;
	EXPECT_EQ(SNAPEV_DETOUR, buf[0] & SNAPEV_TYPEMASK);

	const BYTE* body = buf + SNAP_EVENT_MASK_BYTES;
	unsigned int recBytes = 0;
	bool bSkip = true;
	EXPECT_EQ(SNAPEVLEN_OK, EventRecordBytes(FORMATTEST_NARROW, SNAPEV_DETOUR, body,
		SNAP_EVBYTES_DETOUR, recBytes, bSkip));
	EXPECT_EQ((unsigned int)SNAP_EVBYTES_DETOUR, recBytes);
	EXPECT_FALSE(bSkip) << "a known self-describing type is handed over";

	WORD tic = 0, qstate = 0;
	ASSERT_TRUE(ReadDetour(body + 1, body[0], tic, qstate));
	EXPECT_EQ((WORD)0xCAFE, tic);
	EXPECT_EQ(e.qstate, qstate);
	for (unsigned int len = 0; len < SNAP_EVBYTES_DETOUR - 1; ++len)
		EXPECT_FALSE(ReadDetour(body + 1, len, tic, qstate)) << "read " << len << " bytes";
}

// [Kaori-Chani] A teleport writes its length byte and tic, is handed over as a known
// self-describing type, and a short payload reads false.
TEST(SnapshotFormat, ATeleportEventRoundTripsBehindItsLengthByte)
{
	const BYTE canary = 0xAA;
	BYTE buf[SNAP_MAX_EVENT_BYTES + 8];
	memset(buf, canary, sizeof(buf));

	SnapEntityState e;
	memset(&e, 0, sizeof(e));
	const unsigned int n = WriteEventBody(buf, FORMATTEST_NARROW, SNAPEV_TELEPORT, e, 0xBEEF);
	EXPECT_EQ(SNAP_EVENT_MASK_BYTES + SNAP_EVBYTES_TELEPORT, n);
	for (unsigned int i = n; i < (unsigned int)sizeof(buf); ++i)
		ASSERT_EQ(canary, buf[i]) << "byte " << i << " past the reported length " << n;
	EXPECT_EQ(SNAPGRP_EVENT | SNAPEV_TELEPORT, (int)buf[0]);

	const BYTE* body = buf + SNAP_EVENT_MASK_BYTES;
	unsigned int recBytes = 0;
	bool bSkip = true;
	EXPECT_EQ(SNAPEVLEN_OK, EventRecordBytes(FORMATTEST_NARROW, SNAPEV_TELEPORT, body,
		SNAP_EVBYTES_TELEPORT, recBytes, bSkip));
	EXPECT_EQ((unsigned int)SNAP_EVBYTES_TELEPORT, recBytes);
	EXPECT_FALSE(bSkip) << "a known self-describing type is handed over";

	WORD tic = 0;
	ASSERT_TRUE(ReadTeleport(body + 1, body[0], tic));
	EXPECT_EQ((WORD)0xBEEF, tic);
	for (unsigned int len = 0; len < SNAP_EVBYTES_TELEPORT - 1; ++len)
		EXPECT_FALSE(ReadTeleport(body + 1, len, tic)) << "read " << len << " bytes";
}

// [Kaori-Chani] A freeze writes its length byte, tic and bits, is handed over as a known
// self-describing type, and a short payload reads false.
TEST(SnapshotFormat, AFreezeEventRoundTripsBehindItsLengthByte)
{
	const BYTE canary = 0xAA;
	BYTE buf[SNAP_MAX_EVENT_BYTES + 8];
	memset(buf, canary, sizeof(buf));

	const unsigned int n = WriteFreezeBody(buf, 0x1BEEF, 0x80F00001u);
	EXPECT_EQ(SNAP_EVENT_MASK_BYTES + SNAP_EVBYTES_FREEZE, n);
	for (unsigned int i = n; i < (unsigned int)sizeof(buf); ++i)
		ASSERT_EQ(canary, buf[i]) << "byte " << i << " past the reported length " << n;
	EXPECT_EQ(SNAPGRP_EVENT | SNAPEV_FREEZE, (int)buf[0]);

	const BYTE* body = buf + SNAP_EVENT_MASK_BYTES;
	unsigned int recBytes = 0;
	bool bSkip = true;
	EXPECT_EQ(SNAPEVLEN_OK, EventRecordBytes(FORMATTEST_NARROW, SNAPEV_FREEZE, body,
		SNAP_EVBYTES_FREEZE, recBytes, bSkip));
	EXPECT_EQ((unsigned int)SNAP_EVBYTES_FREEZE, recBytes);
	EXPECT_FALSE(bSkip) << "a known self-describing type is handed over";

	WORD tic = 0;
	DWORD bits = 0;
	ASSERT_TRUE(ReadFreeze(body + 1, body[0], tic, bits));
	EXPECT_EQ((WORD)0xBEEF, tic);
	EXPECT_EQ((DWORD)0x80F00001u, bits);
	for (unsigned int len = 0; len < SNAP_EVBYTES_FREEZE - 1; ++len)
		EXPECT_FALSE(ReadFreeze(body + 1, len, tic, bits)) << "read " << len << " bytes";
}

// [Kaori-Chani] Both forms, a gap of each width, and the backwards step of the unsorted prefix,
// which decodes only because the gap is taken mod 2^16.
TEST(SnapshotFormat, TheEntityIdCodecRoundTrips)
{
	static const WORD ids[6] = { 1, 2, 900, 1000, 65530, 3 };
	BYTE idbuf[6 * SNAP_IDGAP_MAXBYTES];
	SnapIdCursor w;
	IdCursorReset(w);
	unsigned int off = 0;
	for (unsigned int i = 0; i < 6; ++i)
	{
		const unsigned int want = RecordIdBytes(ids[i], w);
		const unsigned int got = WriteRecordId(idbuf + off, ids[i], w);
		// The layout pass sizes a chunk from RecordIdBytes, so a disagreement is a chunk
		// overrunning its datagram.
		EXPECT_EQ(want, got) << "id " << ids[i];
		off += got;
	}

	SnapIdCursor r;
	IdCursorReset(r);
	unsigned int ro = 0;
	for (unsigned int i = 0; i < 6; ++i)
	{
		WORD back = 0;
		const unsigned int used = ReadRecordId(idbuf + ro, off - ro, back, r);
		ASSERT_NE(0u, used) << "id " << ids[i];
		ASSERT_EQ(ids[i], back) << "id " << ids[i];
		ro += used;
	}
}

// [Kaori-Chani] A gap cut short by the payload's end is refused, as is a fourth continuation byte.
TEST(SnapshotFormat, AnOverlongOrTruncatedIdGapIsRefused)
{
	BYTE bad[8];
	memset(bad, 0xFF, sizeof(bad));
	unsigned int gap = 123;
	EXPECT_EQ(0u, ReadIdGap(bad, sizeof(bad), gap)) << "an overlong gap";

	const unsigned int wide = PutIdGap(bad, 40000);
	for (unsigned int avail = 0; avail < wide; ++avail)
		ASSERT_EQ(0u, ReadIdGap(bad, avail, gap)) << avail << " of " << wide << " bytes";
}

// [Kaori-Chani] The local block through the same three checks, every fixed_t unchanged, with
// values in each field's sign bit and top byte.
TEST(SnapshotFormat, TheLocalBlockRoundTripsEveryField)
{
	const BYTE canary = 0x5C;
	BYTE buf[SNAP_MAX_EVENT_BYTES + 8];
	memset(buf, canary, sizeof(buf));

	SnapLocalState s;
	s.clientTic = 0xDEADBEEF;
	s.x = (fixed_t)0x7FFFFFFF;
	s.y = fixed_t::FromSignedBits(0x80000000u);
	s.z = -1;
	s.velx = (fixed_t)0x01020304;
	s.vely = (fixed_t)-0x01020304;
	s.velz = 0;
	s.jumpTics = -2;

	const unsigned int n = WriteLocalBody(buf, FORMATTEST_NARROW, s);
	EXPECT_EQ(SNAP_EVENT_MASK_BYTES + EventBytes(FORMATTEST_NARROW, SNAPEV_LOCAL), n);
	ASSERT_LE(n, (unsigned int)SNAP_MAX_EVENT_BYTES);
	for (unsigned int i = n; i < (unsigned int)sizeof(buf); ++i)
		ASSERT_EQ(canary, buf[i]) << "byte " << i << " past the reported length " << n;

	EXPECT_NE(0, buf[0] & SNAPGRP_EVENT);
	EXPECT_EQ(SNAPEV_LOCAL, buf[0] & SNAPEV_TYPEMASK);

	SnapLocalState b;
	memset(&b, 0, sizeof(b));
	ReadLocal(buf + SNAP_EVENT_MASK_BYTES, FORMATTEST_NARROW, b);
	EXPECT_EQ(s.clientTic, b.clientTic);
	EXPECT_EQ(s.x, b.x);
	EXPECT_EQ(s.y, b.y);
	EXPECT_EQ(s.z, b.z);
	EXPECT_EQ(s.velx, b.velx);
	EXPECT_EQ(s.vely, b.vely);
	EXPECT_EQ(s.velz, b.velz);
	EXPECT_EQ(s.jumpTics, b.jumpTics);
}

// [Kaori-Chani] Angle truncates: reconstruction error under one step (2^20 BAM).
TEST(SnapshotFormat, AngleTruncatesWithinOneStep)
{
	DWORD seed = FORMATTEST_SEED;
	int bad = 0;
	for (int i = 0; i < FORMATTEST_SAMPLES; ++i)
	{
		const angle_t a = (angle_t)formattest_Next(seed);
		if (a - DequantAngle(QuantAngle(a)) >= (1u << 20))
			++bad;
	}
	EXPECT_EQ(0, bad) << bad << " of " << FORMATTEST_SAMPLES << " samples (seed 0x"
		<< std::hex << (unsigned int)FORMATTEST_SEED << ")";
}

// [Kaori-Chani] Full range, which is mostly the clamp, then the unclamped range alone (plus or
// minus 8191 steps inclusive), so the rounding is exercised too.
TEST(SnapshotFormat, VelocityRoundsWithinHalfAStepOverTheSweep)
{
	DWORD seed = FORMATTEST_SEED;
	int bad = 0;
	const DWORD span = ((DWORD)8191 << 14) * 2 + 1;
	for (int i = 0; i < FORMATTEST_SAMPLES; ++i)
	{
		if (formattest_VelBad(formattest_Sample(seed)))
			++bad;
		if (formattest_VelBad((fixed_t)(long long)(formattest_Next(seed) % span)
			- (fixed_t)(8191 << 14)))
			++bad;
	}
	EXPECT_EQ(0, bad) << bad << " of " << (2 * FORMATTEST_SAMPLES) << " samples (seed 0x"
		<< std::hex << (unsigned int)FORMATTEST_SEED << ")";
}

TEST(SnapshotFormat, VelocityRoundsCorrectlyNearZero)
{
	EXPECT_EQ(0, QuantVel(-1));
	EXPECT_EQ(0, QuantVel(1));
	EXPECT_EQ(0, QuantVel(-(1 << 13)));
	EXPECT_EQ(1, QuantVel(1 << 13));
}

// [Kaori-Chani] The cosmetic codec's exact bytes, which pin the wire rather than only its
// round trip: 8.5 quarters rounds to 9 and -4.5 to -4, and a damage of 300 clamps to 255.
TEST(SnapshotFormat, TheCosmeticCodecWritesItsExactBytes)
{
	BYTE buf[40];
	bool bBig, bSmall;
	SnapCosGeneric g;
	memset(&g, 0, sizeof(g));
	g.classId = 0x1234;
	g.x = (5 << FRACBITS) + 123;
	g.y = -(3 << FRACBITS);
	g.z = 100 << FRACBITS;
	g.angle = 0x80000000u;
	g.vel[0] = 2 * FRACUNIT + FRACUNIT / 8;
	g.vel[1] = -FRACUNIT - FRACUNIT / 8;
	g.stateCode = -1;
	static const BYTE gWant[] = { 0x00, 0x34, 0x12, 0x05, 0x00, 0xFD, 0xFF, 0x64, 0x00,
		0x80, 0x09, 0xFC, 0x00 };
	EXPECT_EQ(sizeof(gWant),
		CosWriteGeneric(buf, FORMATTEST_NARROW, SNAP_COSE_COPY, g, bBig, bSmall));
	EXPECT_EQ(0, memcmp(buf, gWant, sizeof(gWant)));
	EXPECT_FALSE(bBig);
	EXPECT_FALSE(bSmall);

	SnapCosBlood b;
	b.x = 10 << FRACBITS;
	b.y = -FRACUNIT;
	b.z = 0;
	b.dir = 0x40000000u;
	b.damage = 300;						// clamps to 255
	b.originator = 0x0102;
	static const BYTE bWant[] = { 0x22, 0x0A, 0x00, 0xFF, 0xFF, 0x00, 0x00, 0x40, 0xFF,
		0x02, 0x01 };
	EXPECT_EQ(sizeof(bWant), CosWriteBlood(buf, FORMATTEST_NARROW,
		SNAP_COSE_BLOOD | SNAP_COSE_BLOODPLAIN, b));
	EXPECT_EQ(0, memcmp(buf, bWant, sizeof(bWant)));

	// [Kaori-Chani] A splatter carries no direction or damage.
	EXPECT_EQ(9u, CosWriteBlood(buf, FORMATTEST_NARROW,
		SNAP_COSE_SPLATTER | SNAP_COSE_SPLATTER2, b));

	SnapCosBlood rb;
	SnapCosCursor bcur = { bWant + 1, bWant + sizeof(bWant) };
	CosReadBlood(bcur, FORMATTEST_NARROW, bWant[0], rb);
	EXPECT_EQ(bcur.end, bcur.p);
	EXPECT_EQ(b.x, rb.x);
	EXPECT_EQ(b.y, rb.y);
	EXPECT_EQ(b.dir, rb.dir);
	EXPECT_EQ(255, rb.damage);
	EXPECT_EQ(0x0102, rb.originator);
}

// [Kaori-Chani] The longest body, 31 bytes: fine velocity (one axis under a unit, one past 32), a
// state and all four extras.
TEST(SnapshotFormat, TheCosmeticCodecRoundTripsItsLongestBody)
{
	BYTE buf[40];
	bool bBig, bSmall;
	SnapCosGeneric g;
	memset(&g, 0, sizeof(g));
	g.classId = 0x1234;
	g.x = (5 << FRACBITS) + 123;
	g.y = -(3 << FRACBITS);
	g.z = 100 << FRACBITS;
	g.angle = 0x80000000u;
	g.vel[0] = FRACUNIT / 2;
	g.vel[1] = -40 * FRACUNIT;
	g.vel[2] = 100 * FRACUNIT;
	g.stateCode = 0x3005;
	g.extras = SNAP_COSX_ACTED | SNAP_COSX_TRANSLATION | SNAP_COSX_ALPHA | SNAP_COSX_SCALE
		| SNAP_COSX_STYLE | SNAP_COSX_TID;
	g.transType = 3;
	g.transIndex = 0x0102;
	g.alpha = FRACUNIT / 2;
	g.scaleX = FRACUNIT * 3 / 2;
	g.scaleY = FRACUNIT / 4;
	g.style = 0xDEADBEEFu;
	g.tid = -490;

	const unsigned int len = CosWriteGeneric(buf, FORMATTEST_NARROW, SNAP_COSE_PLAIN, g,
		bBig, bSmall);
	SnapCosGeneric r;
	SnapCosCursor cur = { buf + 1, buf + len };
	CosReadGeneric(cur, FORMATTEST_NARROW, buf[0], r);
	EXPECT_EQ(35u, len);
	EXPECT_EQ(buf + len, cur.p);
	EXPECT_TRUE(bBig);
	EXPECT_TRUE(bSmall);
	EXPECT_EQ(SNAP_COSE_PLAIN, buf[0] & SNAP_COSE_KIND_MASK);
	EXPECT_EQ(0x1234, r.classId);
	EXPECT_EQ(5 << FRACBITS, r.x);
	EXPECT_EQ(g.y, r.y);
	EXPECT_EQ(g.z, r.z);
	EXPECT_EQ(g.angle, r.angle);
	EXPECT_EQ(g.vel[0], r.vel[0]);
	EXPECT_EQ(g.vel[1], r.vel[1]);
	EXPECT_EQ(g.vel[2], r.vel[2]);
	EXPECT_EQ(0x3005, r.stateCode);
	EXPECT_EQ(g.extras, r.extras);
	EXPECT_EQ(3, r.transType);
	EXPECT_EQ(0x0102, r.transIndex);
	EXPECT_LE(abs(r.alpha - g.alpha), 257);
	EXPECT_EQ(g.scaleX, r.scaleX);
	EXPECT_EQ(g.scaleY, r.scaleY);
	EXPECT_EQ(g.style, r.style);
	EXPECT_EQ(-490, r.tid);

	// [Kaori-Chani] One byte short: the read runs past the end, which is how the client finds a
	// truncated event.
	SnapCosCursor cut = { buf + 1, buf + len - 1 };
	CosReadGeneric(cut, FORMATTEST_NARROW, buf[0], r);
	EXPECT_GT(cut.p, cut.end);
}

// [Kaori-Chani] Alpha, byte 22, clamps to [0, FRACUNIT] before it scales, so 200.0 is 255 and
// below zero is 0.
TEST(SnapshotFormat, TheCosmeticCodecClampsAlphaBeforeItScales)
{
	BYTE buf[40];
	bool bBig, bSmall;
	SnapCosGeneric g;
	memset(&g, 0, sizeof(g));
	g.stateCode = 0x3005;
	g.extras = SNAP_COSX_ACTED | SNAP_COSX_TRANSLATION | SNAP_COSX_ALPHA | SNAP_COSX_SCALE
		| SNAP_COSX_STYLE;
	g.vel[1] = -40 * FRACUNIT;

	g.alpha = 200 * FRACUNIT;
	CosWriteGeneric(buf, FORMATTEST_NARROW, SNAP_COSE_PLAIN, g, bBig, bSmall);
	EXPECT_EQ(255, buf[22]);

	g.alpha = -FRACUNIT;
	CosWriteGeneric(buf, FORMATTEST_NARROW, SNAP_COSE_PLAIN, g, bBig, bSmall);
	EXPECT_EQ(0, buf[22]);
}

//*****************************************************************************
//	THE ENTRY POINTS THE LAYERS ABOVE CALL
//
// These are called by the server, the client and the recorder rather than by
// anything in the format layer, so nothing above reaches them yet. They are
// pure, so they are tested here instead of waiting for their callers.

TEST(SnapshotFormat, TheZsnapHeaderCarriesTheFrameFromVersion33)
{
	EXPECT_EQ((unsigned int)ZSNAP_HEADER_SIZE, ZsnapHeaderBytes(32));
	EXPECT_EQ((unsigned int)(ZSNAP_HEADER_SIZE + ZSNAP_HEADER_FRAME), ZsnapHeaderBytes(33));
	EXPECT_EQ((unsigned int)(ZSNAP_HEADER_SIZE + ZSNAP_HEADER_FRAME), ZsnapHeaderBytes(34));
	// From v35 the mover index's width rides with the frame, one byte more.
	EXPECT_EQ((unsigned int)(ZSNAP_HEADER_SIZE + ZSNAP_HEADER_FRAME + 1),
		ZsnapHeaderBytes(35));
	EXPECT_EQ((unsigned int)(ZSNAP_HEADER_SIZE + ZSNAP_HEADER_FRAME35),
		ZsnapHeaderBytes(ZSNAP_VERSION));
}

// [Kaori-Chani] Each field names its own group, and a pitch moving inside one wire step names
// none: comparing all ten bits would dirty ANG forever, since the reference holds it truncated.
TEST(SnapshotFormat, DiffMaskNamesTheGroupEachFieldBelongsTo)
{
	SnapEntityState a, b;
	memset(&a, 0, sizeof(a));
	memset(&b, 0, sizeof(b));
	EXPECT_EQ(0, DiffMask(a, b)) << "two identical states differ in nothing";

	b = a; b.qx = 1;          EXPECT_EQ(SNAPGRP_POS, DiffMask(a, b)) << "qx";
	b = a; b.qy = 1;          EXPECT_EQ(SNAPGRP_POS, DiffMask(a, b)) << "qy";
	b = a; b.qz = 1;          EXPECT_EQ(SNAPGRP_POSZ, DiffMask(a, b)) << "qz";
	b = a; b.qangle = 1;      EXPECT_EQ(SNAPGRP_ANG, DiffMask(a, b)) << "qangle";
	b = a; b.qvx = 1;         EXPECT_EQ(SNAPGRP_VELMISC, DiffMask(a, b)) << "qvx";
	b = a; b.qvy = 1;         EXPECT_EQ(SNAPGRP_VELMISC, DiffMask(a, b)) << "qvy";
	b = a; b.qvz = 1;         EXPECT_EQ(SNAPGRP_VELMISC, DiffMask(a, b)) << "qvz";
	b = a; b.qstate = 1;      EXPECT_EQ(SNAPGRP_APPEAR, DiffMask(a, b)) << "qstate";
	b = a; b.renderstate = 1; EXPECT_EQ(SNAPGRP_RENDER, DiffMask(a, b)) << "renderstate";
	b = a; b.misc = 1;        EXPECT_EQ(SNAPGRP_VELMISC, DiffMask(a, b)) << "misc";
	b = a; b.effects = 1;     EXPECT_EQ(SNAPGRP_VELMISC, DiffMask(a, b)) << "effects";

	b = a; b.qpitch = 1;
	ASSERT_EQ(WirePitch(a.qpitch), WirePitch(b.qpitch)) << "the two must share one wire step";
	EXPECT_EQ(0, DiffMask(a, b)) << "a pitch inside one wire step is not a change";
	b.qpitch = 4;
	ASSERT_NE(WirePitch(a.qpitch), WirePitch(b.qpitch));
	EXPECT_EQ(SNAPGRP_ANG, DiffMask(a, b)) << "a pitch across a wire step is";
}

// [Kaori-Chani] A change of height alone tells an actor's place on its tic, as one of x or y does.
TEST(SnapshotFormat, AnyPartOfAPlaceDatesIt)
{
	SnapEntityState a, b;
	memset(&a, 0, sizeof(a));
	b = a; b.qx = 1;		EXPECT_TRUE(CarriesPlace(DiffMask(a, b)));
	b = a; b.qy = 1;		EXPECT_TRUE(CarriesPlace(DiffMask(a, b)));
	b = a; b.qz = 1;		EXPECT_TRUE(CarriesPlace(DiffMask(a, b)));
	b = a; b.qangle = 1;	EXPECT_FALSE(CarriesPlace(DiffMask(a, b)));
	EXPECT_FALSE(CarriesPlace(0));
}

// [Kaori-Chani] Overlaid through the codec, so only the groups named move, and VELMISC's round
// trip leaves nothing in misc but the checked bit a captured state never holds.
TEST(SnapshotFormat, MergeGroupsOverlaysOnlyTheGroupsNamed)
{
	const SnapFrame f = FrameNarrow();
	SnapEntityState src, dst;
	memset(&src, 0, sizeof(src));
	memset(&dst, 0, sizeof(dst));
	src.qx = 120; src.qy = -34; src.qz = 9;
	src.qangle = 0x0ABC; src.qpitch = 0x154;
	src.qvx = 5; src.qvy = -6; src.qvz = 7;
	src.qstate = 0x0333; src.qtics = 4;
	src.renderstate = 0xDEADBEEF;
	src.effects = 3;
	dst.qz = 99;
	dst.qangle = 0x7000;
	dst.renderstate = 1;

	MergeGroups(dst, f, src, (BYTE)SNAPGRP_POS);
	EXPECT_EQ(src.qx, dst.qx);
	EXPECT_EQ(src.qy, dst.qy);
	EXPECT_EQ(99, dst.qz) << "POSZ was not named";
	EXPECT_EQ(0x7000, dst.qangle) << "ANG was not named";
	EXPECT_EQ(1u, dst.renderstate) << "RENDER was not named";

	MergeGroups(dst, f, src, (BYTE)(SNAPGRP_POSZ | SNAPGRP_RENDER));
	EXPECT_EQ(src.qz, dst.qz);
	EXPECT_EQ(src.renderstate, dst.renderstate);

	dst.misc = 0xFFFF;
	MergeGroups(dst, f, src, (BYTE)SNAPGRP_VELMISC);
	EXPECT_EQ(src.qvx, dst.qvx);
	EXPECT_EQ(src.qvy, dst.qvy);
	EXPECT_EQ(src.qvz, dst.qvz);
	EXPECT_EQ(0, (WORD)(dst.misc & ~SNAP_MISC_CHECKED)) << "only the checked bit survives";
}

TEST(SnapshotFormat, ASpriteAndItsFrameShareOneWord)
{
	EXPECT_EQ((WORD)((7 << 5) | 3), PackSpriteFrame(7, 3));
	EXPECT_EQ((WORD)((2047 << 5) | 31), PackSpriteFrame(2047, 31));
	EXPECT_EQ((WORD)((2047 << 5) | 0), PackSpriteFrame(5000, 32))
		<< "the sprite clamps at 2047 and the frame takes five bits";
}

// [Kaori-Chani] Up is negative in BAM, which is the sign the field must keep: this is the pair
// the widening would have broken, zero-extending a shot into the floor.
TEST(SnapshotFormat, PitchTakesTenBitsAndComesBackSigned)
{
	const fixed_t up = fixed_t::FromSignedBits(0xC0000000u);		// a quarter turn above level
	const WORD q = QuantPitch(up);
	EXPECT_LT(DequantPitch(q), 0) << "a pitch above level stays negative";
	EXPECT_EQ(q, QuantPitch(DequantPitch(q))) << "the field round-trips";
	EXPECT_EQ(0, QuantPitch(0));
	EXPECT_EQ(0, DequantPitch(0));
}

// [Kaori-Chani] The render state packs a translation, a style and an alpha into one DWORD; alpha
// is eight bits, so it comes back within a step.
TEST(SnapshotFormat, TheRenderStatePacksAndUnpacks)
{
	static const DWORD translations[] = { 0u, 0x0123u, (DWORD)SNAP_RS_TRANS_MASK };
	for (unsigned int i = 0; i < sizeof(translations) / sizeof(translations[0]); ++i)
	{
		const DWORD rs = PackRenderState(translations[i], 5, FRACUNIT / 2);
		EXPECT_EQ(translations[i], TranslationFromState(rs)) << "translation " << i;
		EXPECT_EQ(5, StyleIndexFromState(rs)) << "translation " << i;
		// [Kaori-Chani] Alpha rides in six bits as 1/63rds, so it comes back on its own step
		// rather than exactly: that step is what this pins, not an invented tolerance.
		EXPECT_EQ(DequantAlpha(QuantAlpha(FRACUNIT / 2)), AlphaFromState(rs))
			<< "translation " << i;
	}
	// [Kaori-Chani] A translation type rides above the index and survives with it.
	const DWORD typed = (DWORD)(((DWORD)1 << SNAP_RS_TRANS_SHIFT) | 0x0045u);
	EXPECT_EQ(typed, TranslationFromState(PackRenderState(typed, 0, 0)));
}

TEST(SnapshotFormat, EveryStrideOfIdsIsExemptFromAppear)
{
	EXPECT_TRUE(AppearExempt(0));
	EXPECT_TRUE(AppearExempt(SNAP_APPEAR_EXEMPT_STRIDE));
	EXPECT_TRUE(AppearExempt(2 * SNAP_APPEAR_EXEMPT_STRIDE));
	EXPECT_FALSE(AppearExempt(1));
	EXPECT_FALSE(AppearExempt(SNAP_APPEAR_EXEMPT_STRIDE - 1));
}

// [Kaori-Chani] A width read from a file or a command is refused unless this build encodes it.
TEST(SnapshotFormat, OnlyTheTwoEncodedWidthsAreKnown)
{
	EXPECT_TRUE(FrameWidthKnown(SNAP_FRAME_NARROW));
	EXPECT_TRUE(FrameWidthKnown(SNAP_FRAME_WIDE));
	EXPECT_FALSE(FrameWidthKnown(0));
	EXPECT_FALSE(FrameWidthKnown(1));
	EXPECT_FALSE(FrameWidthKnown(SNAP_FRAME_WIDE + 1));
}

// [Kaori-Chani] Four bits from half a unit up: standing reads 0 and fully crouched 0xF, and a
// value one step off standing cannot read as standing.
TEST(SnapshotFormat, CrouchTakesFourBitsFromHalfAUnitUp)
{
	const int fu = 65536, half = fu / 2;
	EXPECT_EQ(0, QuantCrouch(fu, fu)) << "standing";
	EXPECT_EQ(0, QuantCrouch(fu + 1000, fu)) << "past standing";
	EXPECT_EQ(0xF, QuantCrouch(half, fu)) << "fully crouched";
	EXPECT_EQ(0xF, QuantCrouch(half - 1000, fu)) << "past fully crouched";
	EXPECT_EQ(fu, CrouchFromWire(0, fu));
	EXPECT_EQ(half, CrouchFromWire(0xF, fu));
	EXPECT_EQ(half, CrouchFromWire(0x10, fu)) << "past the field reads as fully crouched";

	const int step = (fu - half) / 15;
	EXPECT_NE(0, QuantCrouch(fu - step, fu)) << "one step off standing is not standing";
	for (WORD q = 1; q < 0xF; ++q)
		EXPECT_EQ(q, QuantCrouch(CrouchFromWire(q, fu), fu)) << "step " << q;
}

// [Kaori-Chani] The two bits are read together: ballistic alone is suppressible, steering alone
// steers, and a missile carrying both is neither.
TEST(SnapshotFormat, TheMissileBitsAreReadTogether)
{
	const WORD both = (WORD)(SNAP_MISC_BALLISTIC | SNAP_MISC_STEERING);
	EXPECT_TRUE(IsSuppressible(SNAP_MISC_BALLISTIC));
	EXPECT_FALSE(IsSuppressible(SNAP_MISC_STEERING));
	EXPECT_FALSE(IsSuppressible(both));
	EXPECT_FALSE(IsSuppressible(0));

	EXPECT_TRUE(IsSteering(SNAP_MISC_STEERING));
	EXPECT_FALSE(IsSteering(SNAP_MISC_BALLISTIC));
	EXPECT_FALSE(IsSteering(both));
	EXPECT_FALSE(IsSteering(0));
}

// [Kaori-Chani] Every class is tracked but the animated door, which the reader refuses.
TEST(SnapshotFormat, EveryMoverClassButTheAnimatedDoorIsTracked)
{
	for (unsigned int c = 0; c < SNAPMV_COUNT; ++c)
		EXPECT_EQ(c != (unsigned int)SNAPMV_ANIMDOOR, MoverClassTracked(c)) << "class " << c;
	EXPECT_FALSE(MoverClassTracked(SNAPMV_COUNT));
	EXPECT_FALSE(MoverClassTracked(255));
}

// [Kaori-Chani] A record's planes are its class's, less the ones its flags say it does not carry.
TEST(SnapshotFormat, ARecordsPlanesAreItsClassLessWhatItNarrows)
{
	for (BYTE c = 0; c < SNAPMV_COUNT; ++c)
	{
		const BYTE all = MoverPlanes(c);
		EXPECT_EQ(all, RecordPlanes(c, 0)) << "class " << (int)c;
		EXPECT_EQ((BYTE)(all & ~SNAPMV_PLANE_FLOOR), RecordPlanes(c, SNAPMVF_NOFLOOR))
			<< "class " << (int)c;
		EXPECT_EQ((BYTE)(all & ~SNAPMV_PLANE_CEILING), RecordPlanes(c, SNAPMVF_NOCEILING))
			<< "class " << (int)c;
		EXPECT_EQ((BYTE)(all & ~(SNAPMV_PLANE_FLOOR | SNAPMV_PLANE_CEILING)),
			RecordPlanes(c, (BYTE)(SNAPMVF_NOFLOOR | SNAPMVF_NOCEILING))) << "class " << (int)c;
	}
}

// [Kaori-Chani] One record is its id then its body, which is what the chunk layout sizes.
TEST(SnapshotFormat, ARecordIsItsIdThenItsBody)
{
	const SnapFrame f = FrameNarrow();
	SnapEntityState e, held;
	memset(&e, 0, sizeof(e));
	e.qx = 11; e.qy = -22; e.qz = 3; e.qstate = 7; e.qtics = 2;
	held = e;
	held.qx = 99;
	const BYTE mask = (BYTE)(SNAPGRP_POS | SNAPGRP_POSZ | SNAPGRP_APPEAR);

	BYTE whole[SNAP_MAX_RECORD_BYTES], parts[SNAP_MAX_RECORD_BYTES];
	SnapIdCursor cw, cp;
	IdCursorReset(cw);
	IdCursorReset(cp);
	const unsigned int n = WriteRecord(whole, f, 4242, cw, mask, 1234, e);
	unsigned int m = WriteRecordId(parts, 4242, cp);
	m += WriteRecordBody(parts + m, f, mask, 1234, e);
	EXPECT_EQ(m, n);
	EXPECT_EQ(0, memcmp(whole, parts, n));

	// [Kaori-Chani] The held state and the target id reach the body the same way.
	IdCursorReset(cw);
	IdCursorReset(cp);
	const unsigned int nh = WriteRecord(whole, f, 7, cw, (WORD)(mask | SNAPGRP_ENTER), 1234, e,
		&held, 55);
	unsigned int mh = WriteRecordId(parts, 7, cp);
	mh += WriteRecordBody(parts + mh, f, (WORD)(mask | SNAPGRP_ENTER), 1234, e, &held, 55);
	EXPECT_EQ(mh, nh);
	EXPECT_EQ(0, memcmp(whole, parts, nh));
}

// [Kaori-Chani] An axis whose extent is empty keeps the narrow frame: a map can hold nothing on
// one axis, and the sweep has no bounds there to widen from.
TEST(SnapshotFormat, AnAxisWithNoExtentKeepsItsNarrowFrame)
{
	const long long lo[3] = { 1, -60000, 0 }, hi[3] = { -1, 60000, 0 };
	bool bOver = true;
	const SnapFrame f = FrameFromExtent(lo, hi, -0x80000000LL, 0x7FFFFFFFLL, &bOver);
	EXPECT_FALSE(bOver);
	EXPECT_EQ(0, f.origin[0]);
	EXPECT_EQ(SNAP_FRAME_NARROW, f.width[0]) << "the empty axis";
	EXPECT_EQ(SNAP_FRAME_WIDE, f.width[1]) << "the axis that does have an extent";
}

// [Kaori-Chani] The record id's own two refusals, apart from the gap reader's: a first id that
// does not fit in what is left, and a gap the reader rejects. Each leaves the cursor as it was,
// so a payload cut short mid-record cannot shift every id after it.
TEST(SnapshotFormat, ATruncatedOrMalformedRecordIdIsRefused)
{
	BYTE buf[8];
	memset(buf, 0xFF, sizeof(buf));
	WORD id = 7;
	SnapIdCursor c;
	IdCursorReset(c);
	for (unsigned int avail = 0; avail < SNAP_REC_IDBYTES_RAW; ++avail)
	{
		ASSERT_EQ(0u, ReadRecordId(buf, avail, id, c)) << avail << " bytes for the first id";
		ASSERT_TRUE(c.first) << "the cursor stands where it was, at " << avail << " bytes";
	}

	// Past the first record an id is a gap, and an overlong one is refused here too.
	IdCursorReset(c);
	ASSERT_EQ((unsigned int)SNAP_REC_IDBYTES_RAW, ReadRecordId(buf, sizeof(buf), id, c));
	EXPECT_EQ(0u, ReadRecordId(buf, sizeof(buf), id, c)) << "an overlong gap";
}

// [Kaori-Chani] A leave is its mask alone: no class and no groups, so nothing past the mask is
// written for a reader to walk into.
TEST(SnapshotFormat, ALeaveIsItsMaskAlone)
{
	const SnapFrame f = FrameNarrow();
	SnapEntityState e;
	memset(&e, 0, sizeof(e));
	e.qx = 5; e.qy = 6;

	BYTE rec[SNAP_MAX_RECORD_BYTES];
	memset(rec, 0xAB, sizeof(rec));
	const unsigned int n = WriteRecordBody(rec, f, 0, 1234, e);
	EXPECT_EQ(RecordMaskBytes(0), n);
	EXPECT_EQ(0, rec[0]);
	EXPECT_EQ(0xAB, rec[n]) << "nothing is written past the mask";
}

// [Kaori-Chani] The polyobject walk refuses before it reads: too little for the header, a count
// past the array it would fill, an entry with no room left, and a kind this build does not know.
TEST(SnapshotFormat, APolyobjectBodyIsRefusedBeforeItIsWalked)
{
	const SnapFrame f = FrameNarrow();
	const unsigned int header = PolyHeaderBytes(f);
	BYTE body[SNAPMV_BODY_MAX];
	memset(body, 0, sizeof(body));

	for (unsigned int avail = 0; avail < header; ++avail)
		ASSERT_EQ(0u, MoverPolyBodyBytes(f, body, avail)) << avail << " of " << header << " bytes";

	body[header - 1] = (BYTE)(SNAPPO_MAXENTRIES + 1);
	EXPECT_EQ(0u, MoverPolyBodyBytes(f, body, sizeof(body))) << "a count past the array";

	body[header - 1] = 1;
	EXPECT_EQ(0u, MoverPolyBodyBytes(f, body, header)) << "an entry with no room at all";

	body[header] = 6;	// no SNAPPO_ type is 6
	EXPECT_EQ(0u, PolyEntryBytes(f, 6)) << "a kind this build does not know";
	EXPECT_EQ(0u, MoverPolyBodyBytes(f, body, header + 1)) << "that kind inside the walk";

	SnapMoverPoly s;
	memset(&s, 0, sizeof(s));
	EXPECT_FALSE(ReadMoverPoly(body, f, header + 1, s)) << "a body the walk refuses";
}

// [Kaori-Chani] A sliding door and a swinging one share one entry shape, so the writer and the
// reader treat them as one arm: this pins the sliding half, which the round trip above does not.
TEST(SnapshotFormat, ASlidingPolyobjectDoorRoundTrips)
{
	const SnapFrame f = FrameNarrow();
	SnapMoverPoly a;
	memset(&a, 0, sizeof(a));
	a.x = 7 << FRACBITS; a.y = -(9 << FRACBITS); a.angle = 0x40000000u; a.count = 1;
	a.e[0].kind = SNAPPO_SLIDE; a.e[0].gen = 3;
	a.e[0].speed = 1 << FRACBITS; a.e[0].dist = 2;
	a.e[0].xSpeed = -4; a.e[0].ySpeed = 5; a.e[0].direction = -2;
	a.e[0].totalDist = 128 << FRACBITS; a.e[0].tics = 6;
	a.e[0].waitTics = 35; a.e[0].close = 1;

	BYTE body[SNAPMV_BODY_MAX];
	const unsigned int bn = WriteMoverPoly(body, f, a);
	EXPECT_EQ(PolyHeaderBytes(f) + (unsigned int)SNAPPO_DOOR_BYTES, bn);
	EXPECT_EQ(bn, MoverPolyBodyBytes(f, body, bn));

	SnapMoverPoly b;
	memset(&b, 0, sizeof(b));
	ASSERT_TRUE(ReadMoverPoly(body, f, bn, b));
	ASSERT_EQ(1, (int)b.count);
	EXPECT_EQ(SNAPPO_SLIDE, b.e[0].kind);
	EXPECT_EQ(a.x, b.x);
	EXPECT_EQ(a.y, b.y);
	EXPECT_EQ(a.e[0].speed, b.e[0].speed);
	EXPECT_EQ(a.e[0].dist, b.e[0].dist);
	EXPECT_EQ(a.e[0].xSpeed, b.e[0].xSpeed);
	EXPECT_EQ(a.e[0].ySpeed, b.e[0].ySpeed);
	EXPECT_EQ(a.e[0].direction, b.e[0].direction);
	EXPECT_EQ(a.e[0].totalDist, b.e[0].totalDist);
	EXPECT_EQ(a.e[0].tics, b.e[0].tics);
	EXPECT_EQ(a.e[0].waitTics, b.e[0].waitTics);
	EXPECT_EQ(a.e[0].close, b.e[0].close);
}

// [Kaori-Chani] Alpha's two clamp ends: opaque must come back exactly opaque, since 1/63rds were
// chosen over a shift so that a fully opaque actor does not draw slightly translucent.
TEST(SnapshotFormat, AlphaClampsAtBothEndsAndOpaqueIsExact)
{
	EXPECT_EQ(63, QuantAlpha(FRACUNIT)) << "exactly opaque";
	EXPECT_EQ(63, QuantAlpha(FRACUNIT * 2)) << "past opaque clamps, it does not wrap";
	EXPECT_EQ(0, QuantAlpha(0));
	EXPECT_EQ(0, QuantAlpha(-FRACUNIT)) << "a negative alpha floors at clear";
	EXPECT_EQ(FRACUNIT, DequantAlpha(63)) << "opaque round-trips exactly";
	EXPECT_EQ(FRACUNIT, DequantAlpha(255)) << "a wire value past the six bits still reads opaque";
	EXPECT_EQ(0, DequantAlpha(0));
	EXPECT_EQ(63, QuantAlpha(DequantAlpha(63))) << "and back again";
}

// [Kaori-Chani] The sprite and its frame share one word, so the pair that reads them back is what
// makes the packing worth anything.
TEST(SnapshotFormat, ASpriteAndItsFrameComeBackApart)
{
	static const WORD sprites[] = { 0, 1, 1000, 2047 };
	static const BYTE frames[] = { 0, 1, 30, 31 };
	for (unsigned int i = 0; i < sizeof(sprites) / sizeof(sprites[0]); ++i)
	{
		for (unsigned int j = 0; j < sizeof(frames) / sizeof(frames[0]); ++j)
		{
			const WORD sf = PackSpriteFrame(sprites[i], frames[j]);
			EXPECT_EQ(sprites[i], SpriteFromPack(sf)) << i << ", " << j;
			EXPECT_EQ(frames[j], FrameFromPack(sf)) << i << ", " << j;
		}
	}
	// [Kaori-Chani] The clamped sprite reads back as the clamp, not as what was asked for.
	EXPECT_EQ(2047, SpriteFromPack(PackSpriteFrame(5000, 0)));
}

// [Kaori-Chani] The psprite event's body and its reader, which the client's weapon layers go
// through: the mask byte leads, and the reader is handed the payload past it.
TEST(SnapshotFormat, ThePSpriteBodyRoundTripsBothLayers)
{
	SnapPSpriteState a, b;
	memset(&a, 0, sizeof(a));
	memset(&b, 0xEE, sizeof(b));
	a.weaponClass = 0xBEEF;
	a.qstate[0] = 1234;					a.qtics[0] = 7;
	a.qstate[1] = SNAP_STATE_UNKNOWN;	a.qtics[1] = 255;

	BYTE body[SNAP_MAX_EVENT_BYTES];
	memset(body, 0, sizeof(body));
	const unsigned int n = WritePSpriteBody(body, a);
	EXPECT_EQ((unsigned int)(SNAP_EVENT_MASK_BYTES + 2 + (2 + 1) * 2), n);
	EXPECT_EQ((BYTE)(SNAPGRP_EVENT | SNAPEV_PSPRITE), body[0]) << "the mask leads the body";

	ReadPSprite(body[0], body + SNAP_EVENT_MASK_BYTES, b);
	EXPECT_EQ(a.weaponClass, b.weaponClass);
	for (unsigned int L = 0; L < 2; ++L)
	{
		EXPECT_EQ(a.qstate[L], b.qstate[L]) << "layer " << L;
		EXPECT_EQ(a.qtics[L], b.qtics[L]) << "layer " << L;
	}
	EXPECT_EQ(0, (int)b.buttons) << "no buttons follow";
	EXPECT_EQ(0, (int)b.entries) << "nor the entries";
	EXPECT_EQ(0, (int)b.counted) << "and the reader can tell";
	EXPECT_EQ(0, (int)b.jumps);
	EXPECT_EQ((unsigned int)SNAP_EVBYTES_PSPRITE, EventBytes(FORMATTEST_NARROW, body[0]));
	EXPECT_TRUE(EventIsPSprite(body[0]));
}

// [Kaori-Chani] A record with an attack button down takes the longer type, the buttons and the low
// six bits of the entry count last, a bit that is neither button never travelling as one.
TEST(SnapshotFormat, APSpriteRecordCarriesTheAttackButtonsHeld)
{
	for (int held = 1; held <= 255; ++held)
	{
		SnapPSpriteState a, b;
		memset(&a, 0, sizeof(a));
		memset(&b, 0xEE, sizeof(b));
		a.weaponClass = 77;
		a.qstate[0] = 5;	a.qtics[0] = 4;
		a.qstate[1] = 9;	a.qtics[1] = 3;
		a.buttons = (BYTE)held;
		a.entries = (BYTE)(255 - held);

		const int want = held & (SNAP_PSPR_ATTACK | SNAP_PSPR_ALTATTACK);
		BYTE body[SNAP_MAX_EVENT_BYTES];
		const unsigned int n = WritePSpriteBody(body, a);
		EXPECT_EQ(SNAPGRP_EVENT | (want ? SNAPEV_PSPRITEHELD : SNAPEV_PSPRITE), (int)body[0]);
		EXPECT_EQ(SNAP_EVENT_MASK_BYTES + EventBytes(FORMATTEST_NARROW, body[0]), n);
		EXPECT_TRUE(EventIsPSprite(body[0]));
		body[n] = 0xFF;
		ReadPSprite(body[0], body + SNAP_EVENT_MASK_BYTES, b);
		EXPECT_EQ(want, (int)b.buttons) << "held " << held;
		EXPECT_EQ(want ? ((255 - held) % SNAP_PSPR_ENTRIES) : 0, (int)b.entries) << "held " << held;
		EXPECT_EQ(want ? 1 : 0, (int)b.counted);
		EXPECT_EQ(0, (int)b.jumps) << "a layer that never jumped says nothing of it";
		EXPECT_EQ(a.qstate[1], b.qstate[1]);
		EXPECT_EQ(a.qtics[1], b.qtics[1]);
	}
	EXPECT_FALSE(EventIsPSprite(SNAPEV_LOCAL));
	EXPECT_FALSE(EventIsPSprite(SNAPEV_BRANCHHEAD));
}

// [Kaori-Chani] A player whose weapon has jumped tells the last jump's number in every record, with
// the count and whatever is held, until the number wraps to none.
TEST(SnapshotFormat, APSpriteRecordCarriesTheLastJumpsNumber)
{
	for (int jumps = 0; jumps <= 255; ++jumps)
	{
		SnapPSpriteState a, b;
		memset(&a, 0, sizeof(a));
		memset(&b, 0xEE, sizeof(b));
		a.weaponClass = 77;
		a.qstate[1] = 9;	a.qtics[1] = 3;
		a.buttons = (BYTE)(jumps % 4);
		a.entries = 70;
		a.jumps = (BYTE)jumps;

		BYTE body[SNAP_MAX_EVENT_BYTES];
		const unsigned int n = WritePSpriteBody(body, a);
		EXPECT_EQ(SNAPGRP_EVENT | (jumps ? SNAPEV_PSPRITEJUMPED : SNAPEV_PSPRITE), (int)body[0]);
		EXPECT_EQ(SNAP_EVENT_MASK_BYTES + EventBytes(FORMATTEST_NARROW, body[0]), n);
		EXPECT_TRUE(EventIsPSprite(body[0]));
		body[n] = 0xFF;
		ReadPSprite(body[0], body + SNAP_EVENT_MASK_BYTES, b);
		EXPECT_EQ(jumps, (int)b.jumps);
		EXPECT_EQ(jumps % 4, (int)b.buttons) << "jump " << jumps;
		EXPECT_EQ(jumps ? 1 : 0, (int)b.counted);
		EXPECT_EQ(jumps ? 6 : 0, (int)b.entries);
		EXPECT_EQ(a.qtics[1], b.qtics[1]);
	}
}

// [Kaori-Chani] A record goes for a weapon, a state, a button, a jump or a state entered again,
// never for a state's tics alone.
TEST(SnapshotFormat, APSpriteRecordMovesOnWhatItNamesNotItsTics)
{
	SnapPSpriteState a, b;
	memset(&a, 0, sizeof(a));
	b = a;
	EXPECT_FALSE(PSpriteMoved(a, b));
	b.qtics[0] = 3;	b.qtics[1] = 8;
	EXPECT_FALSE(PSpriteMoved(a, b)) << "tics alone";
	b = a;	b.weaponClass = 1;
	EXPECT_TRUE(PSpriteMoved(a, b)) << "the weapon";
	b = a;	b.qstate[0] = 1;
	EXPECT_TRUE(PSpriteMoved(a, b)) << "the weapon's state";
	b = a;	b.qstate[1] = 1;
	EXPECT_TRUE(PSpriteMoved(a, b)) << "the flash's state";
	b = a;	b.buttons = SNAP_PSPR_ALTATTACK;
	EXPECT_TRUE(PSpriteMoved(a, b)) << "a button";
	b = a;	b.entries = 1;
	EXPECT_TRUE(PSpriteMoved(a, b)) << "a loop round to the same state";
	b = a;	b.jumps = 1;
	EXPECT_TRUE(PSpriteMoved(a, b)) << "a jump back to a state it loops on";
}

// [Kaori-Chani] The property event: only what a script changed travels, so each flag is read
// back exactly as it was written and a flag left out stays the class default.
TEST(SnapshotFormat, APropsBodyCarriesOnlyTheFlagsItSets)
{
	static const BYTE combos[] = { 0, SNAP_PROPS_SCALE, SNAP_PROPS_ROLL, SNAP_PROPS_MATERIAL,
		SNAP_PROPS_SCALE | SNAP_PROPS_ROLL,
		SNAP_PROPS_SCALE | SNAP_PROPS_ROLL | SNAP_PROPS_MATERIAL };

	for (unsigned int i = 0; i < sizeof(combos); ++i)
	{
		SnapProps a, b;
		memset(&a, 0, sizeof(a));
		memset(&b, 0xEE, sizeof(b));
		a.flags = combos[i];
		a.scaleX = QuantScale(DequantScale(358));	// 1.398, a scale a script would set
		a.scaleY = 256;								// 1.0 exactly
		a.roll = 0x4000;							// a quarter turn in the top 16 bits
		a.matLen = 9;
		memcpy(a.material, "fua_glow1", 9);

		BYTE body[SNAP_MAX_EVENT_BYTES];
		memset(body, 0, sizeof(body));
		const unsigned int n = WritePropsBody(body, a);
		EXPECT_EQ((BYTE)(SNAPGRP_EVENT | SNAPEV_PROPS), body[0]) << "the mask leads the body";
		// The length byte counts everything after itself, and is never 0: a zero
		// length is EventRecordBytes' sentinel for a body it cannot trust.
		ASSERT_EQ((unsigned int)body[1], n - 2) << "combo " << (int)combos[i];
		EXPECT_GT((unsigned int)body[1], 0u) << "combo " << (int)combos[i];
		EXPECT_LE(n, (unsigned int)(SNAP_EVENT_MASK_BYTES + SNAP_EVBYTES_PROPS));

		ASSERT_TRUE(ReadProps(body + 2, body[1], b)) << "combo " << (int)combos[i];
		EXPECT_EQ(a.flags, b.flags);
		EXPECT_EQ((combos[i] & SNAP_PROPS_SCALE) ? a.scaleX : 0, b.scaleX);
		EXPECT_EQ((combos[i] & SNAP_PROPS_SCALE) ? a.scaleY : 0, b.scaleY);
		EXPECT_EQ((combos[i] & SNAP_PROPS_ROLL) ? a.roll : 0, b.roll);
		if (combos[i] & SNAP_PROPS_MATERIAL)
		{
			ASSERT_EQ(a.matLen, b.matLen);
			EXPECT_EQ(0, memcmp(a.material, b.material, a.matLen));
		}
		else
		{
			EXPECT_EQ(0, b.matLen);
		}
	}
}

// [Kaori-Chani] A uniform costs bytes only where its slot is set, and an unset row is never
// written, so it comes back as nothing rather than as stale values.
TEST(SnapshotFormat, APropsCarriesOnlyTheUniformSlotsThatAreSet)
{
	SnapProps a, b;
	memset(&a, 0, sizeof(a));
	a.flags = SNAP_PROPS_UNIFORMS;
	a.uniSet = 0xA5;					// slots 0, 2, 5 and 7
	for (unsigned int u = 0; u < SNAP_PROPS_UNIFORM_SLOTS; ++u)
		for (unsigned int k = 0; k < 4; ++k)
			a.uni[u][k] = (float)(u + 1) + (float)k / 8.f;

	BYTE body[SNAP_MAX_EVENT_BYTES];
	const unsigned int n = WritePropsBody(body, a);
	EXPECT_EQ(4u, PropsUniformCount(a.uniSet));
	ASSERT_EQ((unsigned int)(SNAP_EVENT_MASK_BYTES + 1 + 1 + 1 + 4 * 16), n);

	memset(&b, 0xEE, sizeof(b));
	ASSERT_TRUE(ReadProps(body + 2, body[1], b));
	EXPECT_EQ(a.uniSet, b.uniSet);
	for (unsigned int u = 0; u < SNAP_PROPS_UNIFORM_SLOTS; ++u)
		for (unsigned int k = 0; k < 4; ++k)
			EXPECT_EQ((a.uniSet & (1u << u)) ? a.uni[u][k] : 0.f, b.uni[u][k])
				<< "slot " << u << " component " << k;

	// A float crosses as its bits: the value read back is the one written, not a
	// rounding of it.
	EXPECT_EQ(a.uni[0][1], b.uni[0][1]);

	// Every flag at once, the widest body there is, which is what the envelope is
	// sized for and what a buffer must hold.
	a.flags = SNAP_PROPS_SCALE | SNAP_PROPS_ROLL | SNAP_PROPS_MATERIAL | SNAP_PROPS_UNIFORMS
		| SNAP_PROPS_ARGS | SNAP_PROPS_STENCIL | SNAP_PROPS_GRAVITY;
	a.flags2 = SNAP_PROPS2_KNOWN;
	a.alpha = 0x4000;
	a.sprite = 0x0123;
	a.spriteRotation = -3840;
	a.team = 1;
	a.friendPlayer = 64;
	a.uniSet = 0xFF;
	a.argSet = 0x1F;
	a.matLen = SNAP_PROPS_MATNAME_MAX;
	memset(a.material, 'm', SNAP_PROPS_MATNAME_MAX);
	a.flags3 = SNAP_PROPS3_KNOWN;
	a.speciesLen = SNAP_PROPS_SPECIES_MAX;
	memset(a.species, 's', SNAP_PROPS_SPECIES_MAX);
	a.shooter = 0x1234;
	a.lightCount = SNAP_PROPS_LIGHTS_MAX;
	for (unsigned int l = 0; l < SNAP_PROPS_LIGHTS_MAX; ++l)
	{
		a.lights[l].idLen = a.lights[l].defLen = SNAP_PROPS_LIGHTNAME_MAX;
		memset(a.lights[l].id, 'i', SNAP_PROPS_LIGHTNAME_MAX);
		memset(a.lights[l].def, 'd', SNAP_PROPS_LIGHTNAME_MAX);
	}
	a.thruBits = 0x80000006u;
	a.tagLen = SNAP_PROPS_TAG_MAX;
	memset(a.tag, 't', SNAP_PROPS_TAG_MAX);
	a.visible[3] = -32768;
	// [Doruk-Aksoy] Less the timing values, which travel apart from the envelope as the words do.
	a.flags4 = SNAP_PROPS4_KNOWN & ~SNAP_PROPS4_TIMING;
	a.memberSet = 0xFF;
	a.members[7] = -5;
	a.marineSprite = 0x0456;
	a.hiddenFrom = 0x0789;
	const unsigned int widest = WritePropsBody(body, a);
	EXPECT_EQ((unsigned int)(SNAP_EVENT_MASK_BYTES + SNAP_EVBYTES_PROPS), widest);
	EXPECT_LE(SNAP_EVBYTES_PROPS, SNAP_EVBYTES_MAX) << "the envelope sizes every event buffer";
	ASSERT_EQ(SNAP_EVLEN_WIDE, body[1]) << "the widest body takes the wide length";
	const unsigned int wideLen = Read16(body + 2);
	ASSERT_TRUE(ReadProps(body + 4, wideLen, b));
	unsigned int rn = 0;
	bool bSkip = true;
	ASSERT_EQ(SNAPEVLEN_OK, EventRecordBytes(FORMATTEST_NARROW, SNAPEV_PROPS, body + 1,
		widest - 1, rn, bSkip));
	EXPECT_EQ(widest - 1, rn);
	EXPECT_FALSE(bSkip);
	EXPECT_EQ(SNAP_PROPS3_KNOWN, b.flags3);
	EXPECT_EQ(SNAP_PROPS_SPECIES_MAX, b.speciesLen);
	EXPECT_EQ(0, memcmp(a.species, b.species, SNAP_PROPS_SPECIES_MAX));
	EXPECT_EQ(0x1234, b.shooter);
	EXPECT_EQ(SNAP_PROPS_LIGHTS_MAX, b.lightCount);
	EXPECT_EQ(0x80000006u, b.thruBits);
	EXPECT_EQ(SNAP_PROPS_TAG_MAX, b.tagLen);
	EXPECT_EQ(-32768, b.visible[3]);
	EXPECT_EQ(SNAP_PROPS4_KNOWN & ~SNAP_PROPS4_TIMING, b.flags4);
	EXPECT_EQ(0xFF, b.memberSet);
	EXPECT_EQ(-5, b.members[7]);
	EXPECT_EQ(0, b.uvCount) << "no words given, none written";
	EXPECT_EQ(0x0456, b.marineSprite);
	EXPECT_EQ(0x0789, b.hiddenFrom);
	EXPECT_EQ(0u, PropsMoved(a, b) & ((DWORD)0xFFFF << 16))
		<< "the lights, members, user variables and marine sprite come back as written";
	EXPECT_EQ(0xFF, b.uniSet);
	EXPECT_EQ(SNAP_PROPS_MATNAME_MAX, b.matLen);
	EXPECT_EQ(0x1F, b.argSet);
	EXPECT_EQ(0x4000, b.alpha);
	EXPECT_EQ(0x0123, b.sprite);
	EXPECT_EQ(-3840, b.spriteRotation);
	EXPECT_EQ(1, b.team);
	EXPECT_EQ(64, b.friendPlayer);
	EXPECT_EQ((unsigned int)(SNAP_EVBYTES_PROPS - 3), wideLen);
}

// [Kaori-Chani] A body of 254 bytes keeps its one length byte, and one past it moves up two for
// the wide length, both reading back the same set.
TEST(SnapshotFormat, APropsBodyPast254TakesTheWideLength)
{
	bool sawByte = false, sawWide = false;
	for (unsigned int len = 40; len <= SNAP_PROPS_SPECIES_MAX; ++len)
	{
		SnapProps a, b;
		memset(&a, 0, sizeof(a));
		a.flags = SNAP_PROPS_UNIFORMS | SNAP_PROPS_MATERIAL;
		a.uniSet = 0xFF;
		a.matLen = SNAP_PROPS_MATNAME_MAX;
		memset(a.material, 'm', SNAP_PROPS_MATNAME_MAX);
		a.flags3 = SNAP_PROPS3_SPECIES;
		a.speciesLen = (BYTE)len;
		memset(a.species, 'k', len);
		BYTE body[SNAP_MAX_EVENT_BYTES];
		const unsigned int n = WritePropsBody(body, a);
		const unsigned int lead = EventLengthLead(body + 1, n - 1);
		ASSERT_NE(0u, lead) << len;
		const unsigned int bodyLen = EventLengthOf(body + 1, lead);
		EXPECT_EQ(n, SNAP_EVENT_MASK_BYTES + lead + bodyLen) << len;
		if (bodyLen <= SNAP_EVLEN_MAX)
		{
			EXPECT_EQ(1u, lead) << len;
			sawByte |= (bodyLen == SNAP_EVLEN_MAX);
		}
		else
		{
			EXPECT_EQ(3u, lead) << len;
			sawWide |= (bodyLen == SNAP_EVLEN_MAX + 1);
		}
		ASSERT_TRUE(ReadProps(body + 1 + lead, bodyLen, b)) << len;
		EXPECT_EQ(0u, PropsMoved(a, b)) << len;
		EXPECT_EQ(0, memcmp(a.material, b.material, SNAP_PROPS_MATNAME_MAX)) << len;
	}
	EXPECT_TRUE(sawByte) << "no body of exactly 254";
	EXPECT_TRUE(sawWide) << "no body of exactly 255";
	EXPECT_EQ(0u, EventLengthLead(nullptr, 0));
	const BYTE cut[2] = { SNAP_EVLEN_WIDE, 1 };
	EXPECT_EQ(0u, EventLengthLead(cut, 2)) << "a wide length short of its second byte";
}

// [Kaori-Chani] Species and shooter come back as written after the second byte's fields, a long
// name is capped at the writer, and a body naming more than the cap is refused.
TEST(SnapshotFormat, APropsCarriesASpeciesAndAShooter)
{
	SnapProps a, b;
	memset(&a, 0, sizeof(a));
	a.flags3 = SNAP_PROPS3_SPECIES;
	a.speciesLen = 5;
	memcpy(a.species, "ZxKin", 5);
	BYTE body[SNAP_MAX_EVENT_BYTES];
	unsigned int n = WritePropsBody(body, a);
	EXPECT_EQ((unsigned int)(SNAP_EVENT_MASK_BYTES + 1 + 1 + 1 + 1 + 1 + 5), n)
		<< "flags, flags2, flags3, the name's length and the name";
	EXPECT_EQ(SNAP_PROPS_MORE, body[2]) << "the first byte announces the second alone";
	EXPECT_EQ(SNAP_PROPS2_MORE, body[3]) << "the second announces the third alone";
	ASSERT_TRUE(ReadProps(body + 2, body[1], b));
	EXPECT_EQ(0, b.flags) << "MORE is stripped";
	EXPECT_EQ(0, b.flags2) << "MORE is stripped";
	EXPECT_EQ(SNAP_PROPS3_SPECIES, b.flags3);
	EXPECT_EQ(5, b.speciesLen);
	EXPECT_EQ(0, memcmp("ZxKin", b.species, 5));
	EXPECT_EQ(0, b.shooter);
	// [Kaori-Chani] A name's set refuses every cut, its length byte's own included.
	for (unsigned int cut = 0; cut < body[1]; ++cut)
		EXPECT_FALSE(ReadProps(body + 2, cut, b)) << "cut at " << cut;

	a.flags3 = SNAP_PROPS3_SHOOTER;
	a.shooter = 0x0BCD;
	a.flags2 = SNAP_PROPS2_TEAM;
	a.team = 3;
	n = WritePropsBody(body, a);
	ASSERT_TRUE(ReadProps(body + 2, body[1], b));
	EXPECT_EQ(0x0BCD, b.shooter);
	EXPECT_EQ(0, b.speciesLen) << "a name its flag doesn't carry doesn't travel";
	EXPECT_EQ(3, b.team);
	EXPECT_EQ(SNAP_PROPS2_TEAM, b.flags2);
	for (unsigned int cut = 0; cut < body[1]; ++cut)
		EXPECT_FALSE(ReadProps(body + 2, cut, b)) << "cut at " << cut;

	a.flags3 = SNAP_PROPS3_KNOWN | 0x40;
	a.speciesLen = 200;
	memset(a.species, 'z', SNAP_PROPS_SPECIES_MAX);
	n = WritePropsBody(body, a);
	ASSERT_TRUE(ReadProps(body + 2, body[1], b));
	EXPECT_EQ(SNAP_PROPS3_KNOWN, b.flags3) << "the free third-byte flag isn't written";
	EXPECT_EQ(SNAP_PROPS_SPECIES_MAX, b.speciesLen) << "a long name is capped";
	EXPECT_EQ(0x0BCD, b.shooter);

	const unsigned int nameAt = 2 + 1 + 1 + 1 + 1;
	ASSERT_EQ(SNAP_PROPS_SPECIES_MAX, body[nameAt]);
	body[nameAt] = SNAP_PROPS_SPECIES_MAX + 1;
	EXPECT_FALSE(ReadProps(body + 2, body[1], b)) << "a name past the cap";
	(void)n;
}

// [Kaori-Chani] A definition's light carries its two names and a direct light its id and its look,
// each coming back as written, and a body cut anywhere or naming past a cap is refused.
TEST(SnapshotFormat, APropsCarriesAttachedLights)
{
	SnapProps a, b;
	memset(&a, 0, sizeof(a));
	a.flags3 = SNAP_PROPS3_LIGHTS;
	a.lightCount = 2;
	a.lights[0].idLen = 4;
	memcpy(a.lights[0].id, "glow", 4);
	a.lights[0].defLen = 8;
	memcpy(a.lights[0].def, "REDLIGHT", 8);
	a.lights[1].idLen = 3;
	memcpy(a.lights[1].id, "aim", 3);
	a.lights[1].type = 2;
	a.lights[1].color = 0xFF2040F0u;
	a.lights[1].radius1 = -48;
	a.lights[1].radius2 = 0x12345678;
	a.lights[1].flags = 0x0140;
	BYTE body[SNAP_MAX_EVENT_BYTES];
	const unsigned int n = WritePropsBody(body, a);
	EXPECT_EQ((unsigned int)(SNAP_EVENT_MASK_BYTES + 1 + 1 + 1 + 1 + 1 + (2 + 4 + 8)
		+ (2 + 3 + SNAP_PROPS_LIGHTLOOK)), n)
		<< "flags, flags2, flags3, the count, a definition's names, a direct light's id and look";
	ASSERT_TRUE(ReadProps(body + 2, body[1], b));
	EXPECT_EQ(SNAP_PROPS3_LIGHTS, b.flags3);
	EXPECT_EQ(0u, PropsMoved(a, b));
	EXPECT_EQ(0, memcmp("REDLIGHT", b.lights[0].def, 8));
	EXPECT_EQ(2, b.lights[1].type);
	EXPECT_EQ(0xFF2040F0u, b.lights[1].color);
	EXPECT_EQ(-48, b.lights[1].radius1);
	EXPECT_EQ(0x12345678, b.lights[1].radius2);
	EXPECT_EQ(0x0140, b.lights[1].flags);
	for (unsigned int cut = 0; cut < body[1]; ++cut)
		EXPECT_FALSE(ReadProps(body + 2, cut, b)) << "cut at " << cut;

	// [Kaori-Chani] Too many lights and a long id are capped at the writer, and refused past it.
	a.lightCount = SNAP_PROPS_LIGHTS_MAX + 3;
	a.lights[0].idLen = 200;
	memset(a.lights[0].id, 'x', SNAP_PROPS_LIGHTNAME_MAX);
	WritePropsBody(body, a);
	ASSERT_TRUE(ReadProps(body + 2, body[1], b));
	EXPECT_EQ(SNAP_PROPS_LIGHTS_MAX, b.lightCount) << "the count is capped";
	EXPECT_EQ(SNAP_PROPS_LIGHTNAME_MAX, b.lights[0].idLen) << "a long id is capped";
	const unsigned int countAt = 2 + 1 + 1 + 1;
	ASSERT_EQ(SNAP_PROPS_LIGHTS_MAX, body[countAt]);
	body[countAt] = SNAP_PROPS_LIGHTS_MAX + 1;
	EXPECT_FALSE(ReadProps(body + 2, body[1], b)) << "a count past the cap";
	body[countAt] = SNAP_PROPS_LIGHTS_MAX;
	body[countAt + 1] = SNAP_PROPS_LIGHTNAME_MAX + 1;
	EXPECT_FALSE(ReadProps(body + 2, body[1], b)) << "an id past the cap";
	body[countAt + 1] = SNAP_PROPS_LIGHTNAME_MAX;
	ASSERT_TRUE(ReadProps(body + 2, body[1], b));
	const unsigned int defAt = countAt + 1 + 1 + SNAP_PROPS_LIGHTNAME_MAX;
	ASSERT_EQ(8, body[defAt]);
	body[defAt] = SNAP_PROPS_LIGHTNAME_MAX + 1;
	EXPECT_FALSE(ReadProps(body + 2, body[1], b)) << "a definition past the cap";
}

// [Kaori-Chani] The groups and a tag come back as written after the lights, a tag of no text
// told as none, a long tag capped at the writer, and a body cut anywhere or past the cap refused.
TEST(SnapshotFormat, APropsCarriesThruBitsAndATag)
{
	SnapProps a, b;
	memset(&a, 0, sizeof(a));
	a.flags3 = SNAP_PROPS3_THRUBITS | SNAP_PROPS3_TAG;
	a.thruBits = 0x80000006u;
	a.tagLen = 7;
	memcpy(a.tag, "Renamed", 7);
	BYTE body[SNAP_MAX_EVENT_BYTES];
	unsigned int n = WritePropsBody(body, a);
	EXPECT_EQ((unsigned int)(SNAP_EVENT_MASK_BYTES + 1 + 1 + 1 + 1 + 4 + 1 + 7), n)
		<< "flags, flags2, flags3, the groups, the tag's length and the tag";
	ASSERT_TRUE(ReadProps(body + 2, body[1], b));
	EXPECT_EQ(SNAP_PROPS3_THRUBITS | SNAP_PROPS3_TAG, b.flags3);
	EXPECT_EQ(0x80000006u, b.thruBits);
	EXPECT_EQ(7, b.tagLen);
	EXPECT_EQ(0, memcmp("Renamed", b.tag, 7));
	EXPECT_EQ(0u, PropsMoved(a, b));
	for (unsigned int cut = 0; cut < body[1]; ++cut)
		EXPECT_FALSE(ReadProps(body + 2, cut, b)) << "cut at " << cut;

	a.flags3 = SNAP_PROPS3_TAG;
	a.tagLen = 0;
	n = WritePropsBody(body, a);
	ASSERT_TRUE(ReadProps(body + 2, body[1], b));
	EXPECT_EQ(SNAP_PROPS3_TAG, b.flags3) << "a tag of no text is told";
	EXPECT_EQ(0, b.tagLen);
	EXPECT_EQ(0u, b.thruBits) << "groups their flag doesn't carry don't travel";
	for (unsigned int cut = 0; cut < body[1]; ++cut)
		EXPECT_FALSE(ReadProps(body + 2, cut, b)) << "cut at " << cut;

	a.tagLen = 200;
	memset(a.tag, 'z', SNAP_PROPS_TAG_MAX);
	n = WritePropsBody(body, a);
	ASSERT_TRUE(ReadProps(body + 2, body[1], b));
	EXPECT_EQ(SNAP_PROPS_TAG_MAX, b.tagLen) << "a long tag is capped";
	const unsigned int tagAt = 2 + 1 + 1 + 1;
	ASSERT_EQ(SNAP_PROPS_TAG_MAX, body[tagAt]);
	body[tagAt] = SNAP_PROPS_TAG_MAX + 1;
	EXPECT_FALSE(ReadProps(body + 2, body[1], b)) << "a tag past the cap";
	(void)n;
}

// [Kaori-Chani] The visible rotation comes back as written after the tag, a whole degree exact, and
// a body cut anywhere in it is refused.
TEST(SnapshotFormat, APropsCarriesTheVisibleRotation)
{
	SnapProps a, b;
	memset(&a, 0, sizeof(a));
	memset(&b, 0xEE, sizeof(b));
	a.flags3 = SNAP_PROPS3_VISIBLE;
	a.visible[0] = QuantDegrees(-10.0);
	a.visible[1] = QuantDegrees(45.0);
	a.visible[2] = QuantDegrees(-5.0);
	a.visible[3] = QuantDegrees(15.0);
	BYTE body[SNAP_MAX_EVENT_BYTES];
	unsigned int n = WritePropsBody(body, a);
	EXPECT_EQ((unsigned int)(SNAP_EVENT_MASK_BYTES + 1 + 1 + 1 + 1 + 8), n)
		<< "flags, flags2, flags3 and the four angles";
	ASSERT_TRUE(ReadProps(body + 2, body[1], b));
	EXPECT_EQ(SNAP_PROPS3_VISIBLE, b.flags3);
	EXPECT_EQ(-10.0, DequantDegrees(b.visible[0]));
	EXPECT_EQ(45.0, DequantDegrees(b.visible[1]));
	EXPECT_EQ(-5.0, DequantDegrees(b.visible[2]));
	EXPECT_EQ(15.0, DequantDegrees(b.visible[3]));
	EXPECT_EQ(0u, PropsMoved(a, b));
	for (unsigned int cut = 0; cut < body[1]; ++cut)
		EXPECT_FALSE(ReadProps(body + 2, cut, b)) << "cut at " << cut;

	a.flags3 = SNAP_PROPS3_TAG | SNAP_PROPS3_VISIBLE;
	a.tagLen = 3;
	memcpy(a.tag, "abc", 3);
	n = WritePropsBody(body, a);
	ASSERT_TRUE(ReadProps(body + 2, body[1], b));
	EXPECT_EQ(3, b.tagLen);
	EXPECT_EQ(0u, PropsMoved(a, b)) << "the angles follow the tag";
	for (unsigned int cut = 0; cut < body[1]; ++cut)
		EXPECT_FALSE(ReadProps(body + 2, cut, b)) << "cut at " << cut;
	(void)n;
}

// [Kaori-Chani] Stencil, gravity and exact alpha come back as written, after the args, and the
// second flags byte is announced by MORE, which the writer sets and the reader strips.
TEST(SnapshotFormat, APropsCarriesStencilGravityAndExactAlpha)
{
	SnapProps a, b;
	memset(&a, 0, sizeof(a));
	memset(&b, 0xEE, sizeof(b));
	a.flags = SNAP_PROPS_ARGS | SNAP_PROPS_STENCIL | SNAP_PROPS_GRAVITY;
	a.argSet = 0x01;
	a.args[0] = 9;
	a.stencil = 0xFF8000;
	a.gravity = QuantGravity((fixed_t)(-SNAP_FRACUNIT / 4));
	a.flags2 = SNAP_PROPS2_ALPHA;
	a.alpha = ExactAlphaOf((fixed_t)(SNAP_FRACUNIT / 4));
	BYTE body[SNAP_MAX_EVENT_BYTES];
	const unsigned int n = WritePropsBody(body, a);
	EXPECT_EQ((unsigned int)(SNAP_EVENT_MASK_BYTES + 1 + 1 + 1 + 4 + 3 + 2 + 1 + 2), n);
	EXPECT_EQ(a.flags | SNAP_PROPS_MORE, body[2]) << "MORE announces the second byte";
	ASSERT_TRUE(ReadProps(body + 2, body[1], b));
	EXPECT_EQ(a.flags, b.flags) << "and the reader strips it";
	EXPECT_EQ(SNAP_PROPS2_ALPHA, b.flags2);
	EXPECT_EQ(9, b.args[0]);
	EXPECT_EQ(0xFF8000u, b.stencil);
	EXPECT_EQ(-64, b.gravity);
	EXPECT_EQ(0x4000, b.alpha);

	// No second-byte flag, no second byte: MORE is the writer's, whatever the caller left in flags.
	a.flags |= SNAP_PROPS_MORE;
	a.flags2 = 0;
	EXPECT_EQ(n - 3, WritePropsBody(body, a));
	EXPECT_EQ(0, body[2] & SNAP_PROPS_MORE);
	ASSERT_TRUE(ReadProps(body + 2, body[1], b));
	EXPECT_EQ(0, b.flags2);
	EXPECT_EQ(0, b.alpha);
}

// [Kaori-Chani] A set carries what either flags byte names, so an exact alpha alone is told.
TEST(SnapshotFormat, ASetCarriesWhatEitherFlagsByteNames)
{
	SnapProps s;
	memset(&s, 0, sizeof(s));
	EXPECT_FALSE(PropsCarry(s));
	s.flags2 = SNAP_PROPS2_ALPHA;
	s.alpha = ExactAlphaOf((fixed_t)(SNAP_FRACUNIT / 4));
	EXPECT_TRUE(PropsCarry(s)) << "an exact alpha alone";
	s.flags2 = 0;
	s.flags = SNAP_PROPS_GRAVITY;
	EXPECT_TRUE(PropsCarry(s));
}

// [Kaori-Chani] Each field that moves names its own bit, a flag alone moving names its field, and
// a uniform row or arg no mask covers moves nothing.
TEST(SnapshotFormat, PropsMovedNamesEachFieldThatMoves)
{
	SnapProps a;
	memset(&a, 0, sizeof(a));
	SnapProps b = a;
	EXPECT_EQ(0, PropsMoved(a, b));
	b.uni[2][1] = 1.f;
	b.args[3] = 7;
	EXPECT_EQ(0, PropsMoved(a, b)) << "rows and args no mask covers";
	b = a;
	b.flags = SNAP_PROPS_STENCIL;
	EXPECT_EQ(SNAP_PROPS_STENCIL, PropsMoved(a, b)) << "a flag alone";
	b = a;
	b.flags2 = SNAP_PROPS2_ALPHA;
	EXPECT_EQ(SNAP_PROPS2_ALPHA << 8, PropsMoved(a, b));
	struct Case { void (*set)(SnapProps &); int bit; const char * what; };
	const Case cases[] = {
		{ [](SnapProps & s) { s.scaleY = 9; }, SNAP_PROPS_SCALE, "scale" },
		{ [](SnapProps & s) { s.roll = 9; }, SNAP_PROPS_ROLL, "roll" },
		{ [](SnapProps & s) { s.matLen = 1; }, SNAP_PROPS_MATERIAL, "material length" },
		{ [](SnapProps & s) { s.uniSet = 1; }, SNAP_PROPS_UNIFORMS, "uniform mask" },
		{ [](SnapProps & s) { s.argSet = 1; }, SNAP_PROPS_ARGS, "arg mask" },
		{ [](SnapProps & s) { s.stencil = 9; }, SNAP_PROPS_STENCIL, "stencil" },
		{ [](SnapProps & s) { s.gravity = 9; }, SNAP_PROPS_GRAVITY, "gravity" },
		{ [](SnapProps & s) { s.alpha = 9; }, SNAP_PROPS2_ALPHA << 8, "alpha" },
		{ [](SnapProps & s) { s.spriteState = 9; }, SNAP_PROPS2_SPRITE << 8, "sprite's qstate" },
		{ [](SnapProps & s) { s.offsetY = 1.f; }, SNAP_PROPS2_OFFSET << 8, "offset" },
		{ [](SnapProps & s) { s.viewRoll = 9; }, SNAP_PROPS2_VIEW << 8, "view" },
		{ [](SnapProps & s) { s.spriteRotation = 9; }, SNAP_PROPS2_SPRITEANGLES << 8,
			"sprite angles" },
		{ [](SnapProps & s) { s.team = 1; }, SNAP_PROPS2_TEAM << 8, "team" },
		{ [](SnapProps & s) { s.friendPlayer = 2; }, SNAP_PROPS2_FRIEND << 8, "friend player" },
		{ [](SnapProps & s) { s.flags3 = SNAP_PROPS3_SHOOTER; }, SNAP_PROPS3_SHOOTER << 16,
			"third-byte flag" },
		{ [](SnapProps & s) { s.speciesLen = 1; }, SNAP_PROPS3_SPECIES << 16, "species length" },
		{ [](SnapProps & s) { s.shooter = 9; }, SNAP_PROPS3_SHOOTER << 16, "shooter" },
		{ [](SnapProps & s) { s.lightCount = 1; }, SNAP_PROPS3_LIGHTS << 16, "light count" },
		{ [](SnapProps & s) { s.thruBits = 2; }, SNAP_PROPS3_THRUBITS << 16, "thru bits" },
		{ [](SnapProps & s) { s.tagLen = 1; }, SNAP_PROPS3_TAG << 16, "tag length" },
		{ [](SnapProps & s) { s.visible[2] = 9; }, SNAP_PROPS3_VISIBLE << 16, "visible rotation" },
	};
	for (const Case & c : cases)
	{
		b = a;
		c.set(b);
		EXPECT_EQ(c.bit, PropsMoved(a, b)) << c.what;
	}
	// [Kaori-Chani] A covered row, a covered arg and a same-length name each move their field.
	a.uniSet = b.uniSet = 0x04;
	a.argSet = b.argSet = 0x08;
	a.matLen = b.matLen = 3;
	memcpy(a.material, "abc", 3);
	b = a;
	b.uni[2][1] = 1.f;
	b.args[3] = 7;
	b.material[2] = 'd';
	EXPECT_EQ(SNAP_PROPS_UNIFORMS | SNAP_PROPS_ARGS | SNAP_PROPS_MATERIAL, PropsMoved(a, b));
	b.offsetX = 2.f;
	b.viewYaw = 1;
	EXPECT_EQ(SNAP_PROPS_UNIFORMS | SNAP_PROPS_ARGS | SNAP_PROPS_MATERIAL
		| ((SNAP_PROPS2_OFFSET | SNAP_PROPS2_VIEW) << 8), PropsMoved(a, b)) << "fields together";
	// [Kaori-Chani] A same-length species moves on its name alone.
	a = b;
	a.speciesLen = b.speciesLen = 2;
	memcpy(a.species, "ab", 2);
	memcpy(b.species, "ac", 2);
	EXPECT_EQ((DWORD)SNAP_PROPS3_SPECIES << 16, PropsMoved(a, b));
	// [Kaori-Chani] A light moves on a name or on a direct light's look, never a definition's.
	a = b;
	a.lightCount = b.lightCount = 1;
	b.lights[0].type = 3;
	EXPECT_EQ((DWORD)SNAP_PROPS3_LIGHTS << 16, PropsMoved(a, b)) << "a direct light's look";
	a.lights[0].defLen = b.lights[0].defLen = 1;
	EXPECT_EQ(0u, PropsMoved(a, b)) << "a definition's look doesn't travel";
	b.lights[0].def[0] = 'x';
	EXPECT_EQ((DWORD)SNAP_PROPS3_LIGHTS << 16, PropsMoved(a, b)) << "a definition's name";
	// [Kaori-Chani] A same-length tag moves on its text alone.
	a = b;
	a.tagLen = b.tagLen = 2;
	memcpy(a.tag, "ab", 2);
	memcpy(b.tag, "ac", 2);
	EXPECT_EQ((DWORD)SNAP_PROPS3_TAG << 16, PropsMoved(a, b));
}

// [Kaori-Chani] A body cut anywhere in the new fields is refused, and a third-byte flag no reader
// knows yet is skipped with the bytes after it, as a first-byte one is.
TEST(SnapshotFormat, APropsBodyShortOfItsSecondByteIsRefused)
{
	SnapProps a, b;
	memset(&a, 0, sizeof(a));
	a.flags = SNAP_PROPS_STENCIL | SNAP_PROPS_GRAVITY;
	a.stencil = 0x123456;
	a.gravity = 0x0100;
	a.flags2 = SNAP_PROPS2_ALPHA;
	a.alpha = 0x1234;
	a.flags3 = SNAP_PROPS3_SHOOTER;
	a.shooter = 0x0102;
	BYTE body[SNAP_MAX_EVENT_BYTES];
	const unsigned int n = WritePropsBody(body, a);
	const unsigned int len = body[1];
	EXPECT_EQ(n, len + 2);
	for (unsigned int cut = 0; cut < len; ++cut)
		EXPECT_FALSE(ReadProps(body + 2, cut, b)) << "cut at " << cut;
	ASSERT_TRUE(ReadProps(body + 2, len, b));

	body[2 + 1 + 3 + 2 + 1 + 2] |= 0x40;
	body[2 + len] = 0xAB;
	ASSERT_TRUE(ReadProps(body + 2, len + 1, b)) << "an unknown flag and its byte are skipped";
	EXPECT_EQ(0x1234, b.alpha);
	EXPECT_EQ(0x123456u, b.stencil);
	EXPECT_EQ(0x0102, b.shooter);
}

// [Kaori-Chani] The sprite, its offset, the view angles and the sprite angles come back as written,
// and a set of them alone, its first byte 0, is a whole body.
TEST(SnapshotFormat, APropsCarriesTheSpriteItsOffsetAndItsAngles)
{
	SnapProps a, b;
	memset(&a, 0, sizeof(a));
	memset(&b, 0xEE, sizeof(b));
	a.flags2 = SNAP_PROPS2_SPRITE | SNAP_PROPS2_OFFSET | SNAP_PROPS2_VIEW
		| SNAP_PROPS2_SPRITEANGLES;
	a.sprite = 0x0456;
	a.frame = 2;
	a.spriteState = 0x0789;
	a.offsetX = 12.5f;
	a.offsetY = -6.f;
	a.viewYaw = QuantDegrees(-40);
	a.viewPitch = QuantDegrees(-20);
	a.viewRoll = QuantDegrees(-15);
	a.spriteAngle = QuantDegrees(225);
	a.spriteRotation = QuantDegrees(-60);
	BYTE body[SNAP_MAX_EVENT_BYTES];
	const unsigned int n = WritePropsBody(body, a);
	EXPECT_EQ((unsigned int)(SNAP_EVENT_MASK_BYTES + 1 + 1 + 1 + 5 + 8 + 6 + 4), n);
	EXPECT_EQ(SNAP_PROPS_MORE, body[2]) << "the first byte announces the second alone";
	ASSERT_TRUE(ReadProps(body + 2, body[1], b));
	EXPECT_EQ(0, b.flags);
	EXPECT_EQ(a.flags2, b.flags2);
	EXPECT_EQ(0x0456, b.sprite);
	EXPECT_EQ(2, b.frame);
	EXPECT_EQ(0x0789, b.spriteState);
	EXPECT_EQ(12.5f, b.offsetX);
	EXPECT_EQ(-6.f, b.offsetY);
	EXPECT_EQ(-40.0, DequantDegrees(b.viewYaw));
	EXPECT_EQ(-20.0, DequantDegrees(b.viewPitch));
	EXPECT_EQ(-15.0, DequantDegrees(b.viewRoll));
	EXPECT_EQ(225.0, DequantDegrees(b.spriteAngle));
	EXPECT_EQ(-60.0, DequantDegrees(b.spriteRotation));
	EXPECT_EQ(0, b.alpha) << "a field whose flag is clear is not read";

	for (unsigned int cut = 0; cut < body[1]; ++cut)
		EXPECT_FALSE(ReadProps(body + 2, cut, b)) << "cut at " << cut;
}

// [Kaori-Chani] A non-player's team and friend player come back as written, a byte each after the
// sprite angles, and a body cut short of either is refused.
TEST(SnapshotFormat, APropsCarriesATeamAndAFriendPlayer)
{
	SnapProps a, b;
	memset(&a, 0, sizeof(a));
	a.flags2 = SNAP_PROPS2_SPRITEANGLES | SNAP_PROPS2_TEAM | SNAP_PROPS2_FRIEND;
	a.spriteAngle = QuantDegrees(90);
	a.team = 255;
	a.friendPlayer = 3;
	BYTE body[SNAP_MAX_EVENT_BYTES];
	const unsigned int n = WritePropsBody(body, a);
	EXPECT_EQ((unsigned int)(SNAP_EVENT_MASK_BYTES + 1 + 1 + 1 + 4 + 1 + 1), n);
	ASSERT_TRUE(ReadProps(body + 2, body[1], b));
	EXPECT_EQ(a.flags2, b.flags2);
	EXPECT_EQ(90.0, DequantDegrees(b.spriteAngle));
	EXPECT_EQ(255, b.team);
	EXPECT_EQ(3, b.friendPlayer);
	for (unsigned int cut = 0; cut < body[1]; ++cut)
		EXPECT_FALSE(ReadProps(body + 2, cut, b)) << "cut at " << cut;

	a.flags2 = SNAP_PROPS2_FRIEND;
	memset(&b, 0xEE, sizeof(b));
	ASSERT_EQ((unsigned int)(SNAP_EVENT_MASK_BYTES + 1 + 1 + 1 + 1), WritePropsBody(body, a));
	ASSERT_TRUE(ReadProps(body + 2, body[1], b));
	EXPECT_EQ(0, b.team) << "a team whose flag is clear is not read";
	EXPECT_EQ(3, b.friendPlayer);
}

// [Kaori-Chani] Degrees cross in 1/64ths, so a whole degree comes back exact where BAM's top 16
// bits would not, and a view angle's BAM comes back as the one a script set.
TEST(SnapshotFormat, DegreesCrossInSixtyFourthsAndViewAnglesKeepTheirBam)
{
	EXPECT_EQ(-3840, QuantDegrees(-60));
	EXPECT_EQ(30.0, DequantDegrees(QuantDegrees(30)));
	EXPECT_EQ(270.5, DequantDegrees(QuantDegrees(270.5)));
	EXPECT_EQ(64, QuantDegrees(1.0 + 1.0 / 256)) << "below a 64th rounds";
	EXPECT_EQ(32767, QuantDegrees(100000));
	EXPECT_EQ(-32768, QuantDegrees(-100000));

	const double degrees[] = { -40, -20, -15, 0, 30, 45, 89, 179.5, -180 };
	for (double d : degrees)
	{
		const int bam = (int)(DWORD)(long long)floor(d * (4294967296.0 / 360.0) + 0.5);
		EXPECT_EQ(QuantDegrees(d), QuantViewAngle(bam)) << d;
		EXPECT_EQ(bam, DequantViewAngle(QuantViewAngle(bam))) << d;
	}
}

// [Kaori-Chani] Gravity at 8.8 clamps rather than wrapping; exact alpha is told only off the
// 63rds and below 1, and a mirror holds it only while its render word is that 63rd.
TEST(SnapshotFormat, GravityQuantizesAndExactAlphaHoldsItsOwn63rd)
{
	EXPECT_EQ(32, QuantGravity((fixed_t)(SNAP_FRACUNIT / 8)));
	EXPECT_EQ((fixed_t)(SNAP_FRACUNIT / 8), DequantGravity(32));
	EXPECT_EQ(512, QuantGravity((fixed_t)(2 * SNAP_FRACUNIT)));
	EXPECT_EQ(76, QuantGravity((fixed_t)19661)) << "0.3 lands on 0.297";
	EXPECT_EQ(32767, QuantGravity((fixed_t)((long long)SNAP_FRACUNIT * 1000)));
	EXPECT_EQ(-32768, QuantGravity((fixed_t)(-(long long)SNAP_FRACUNIT * 1000)));

	EXPECT_EQ(0x4000, ExactAlphaOf((fixed_t)(SNAP_FRACUNIT / 4)));
	EXPECT_EQ(0, ExactAlphaOf(DequantAlpha(16))) << "a 63rd needs nothing";
	EXPECT_EQ(0, ExactAlphaOf(0));
	EXPECT_EQ(0, ExactAlphaOf((fixed_t)SNAP_FRACUNIT));
	EXPECT_EQ(0, ExactAlphaOf((fixed_t)(2 * SNAP_FRACUNIT)));
	EXPECT_EQ(0, ExactAlphaOf((fixed_t)-5));

	const BYTE q = QuantAlpha((fixed_t)(SNAP_FRACUNIT / 4));
	EXPECT_EQ(16, q);
	EXPECT_EQ((fixed_t)(SNAP_FRACUNIT / 4), HeldAlpha(q, 0x4000));
	EXPECT_EQ(DequantAlpha(15), HeldAlpha(15, 0x4000)) << "a fade moved the word";
	EXPECT_EQ(DequantAlpha(16), HeldAlpha(16, 0)) << "nothing told";
}

// [Kaori-Chani] Args cost four bytes only where set, signed values come back whole, and an
// unset arg reads 0, which a mirror takes as its class default.
TEST(SnapshotFormat, APropsCarriesOnlyTheArgsThatAreSet)
{
	SnapProps a, b;
	memset(&a, 0, sizeof(a));
	memset(&b, 0xEE, sizeof(b));
	a.flags = SNAP_PROPS_ARGS;
	a.argSet = 0x16;					// args 1, 2 and 4
	a.args[0] = 99;					// not in the mask, so never written
	a.args[1] = -1;
	a.args[2] = 7;
	a.args[4] = (int)0x80000000;
	BYTE body[SNAP_MAX_EVENT_BYTES];
	const unsigned int n = WritePropsBody(body, a);
	EXPECT_EQ((unsigned int)(SNAP_EVENT_MASK_BYTES + 1 + 1 + 1 + 3 * 4), n);
	ASSERT_TRUE(ReadProps(body + 2, body[1], b));
	EXPECT_EQ(SNAP_PROPS_ARGS, b.flags);
	EXPECT_EQ(0x16, b.argSet);
	EXPECT_EQ(0, b.args[0]);
	EXPECT_EQ(-1, b.args[1]);
	EXPECT_EQ(7, b.args[2]);
	EXPECT_EQ(0, b.args[3]);
	EXPECT_EQ((int)0x80000000, b.args[4]);

	// A mask bit past the five is dropped on the way out.
	a.argSet = 0xE4;
	EXPECT_EQ((unsigned int)(SNAP_EVENT_MASK_BYTES + 1 + 1 + 1 + 4), WritePropsBody(body, a));
	ASSERT_TRUE(ReadProps(body + 2, body[1], b));
	EXPECT_EQ(0x04, b.argSet);
}

// [Kaori-Chani] An args body cut short, or claiming an arg past the five, is refused.
TEST(SnapshotFormat, APropsBodyShortOfItsArgsIsRefused)
{
	SnapProps a, b;
	memset(&a, 0, sizeof(a));
	a.flags = SNAP_PROPS_ROLL | SNAP_PROPS_ARGS;
	a.roll = 3;
	a.argSet = 0x11;
	a.args[0] = 5;
	a.args[4] = 6;
	BYTE body[SNAP_MAX_EVENT_BYTES];
	const unsigned int n = WritePropsBody(body, a);
	const unsigned int len = body[1];
	EXPECT_EQ(n, len + 2);
	for (unsigned int cut = 0; cut < len; ++cut)
		EXPECT_FALSE(ReadProps(body + 2, cut, b)) << "cut at " << cut;
	EXPECT_TRUE(ReadProps(body + 2, len, b));

	body[2 + 1 + 2] = 0x21;
	EXPECT_FALSE(ReadProps(body + 2, len, b)) << "a sixth arg";
}

// [Kaori-Chani] A body whose mask claims rows it does not hold is refused, which is what a
// mangled packet or a bad sender produces.
TEST(SnapshotFormat, APropsBodyShortOfItsUniformRowsIsRefused)
{
	SnapProps a, b;
	memset(&a, 0, sizeof(a));
	a.flags = SNAP_PROPS_UNIFORMS;
	a.uniSet = 0x03;					// two slots, 32 bytes of rows
	BYTE body[SNAP_MAX_EVENT_BYTES];
	const unsigned int n = WritePropsBody(body, a);
	const unsigned int len = body[1];
	EXPECT_EQ(n, len + 2);
	for (unsigned int cut = 0; cut < len; ++cut)
		EXPECT_FALSE(ReadProps(body + 2, cut, b)) << "cut at " << cut;
	EXPECT_TRUE(ReadProps(body + 2, len, b));

	// The whole body, with the mask raised to claim rows that are not there.
	body[2 + 1] = 0xFF;
	EXPECT_FALSE(ReadProps(body + 2, len, b));
}

// [Kaori-Chani] A material flag with no name is how "no material at all" travels, which is a
// different thing from the flag being absent, and the name is capped rather than overrunning.
TEST(SnapshotFormat, APropsMaterialCarriesTheEmptyNameAndCapsALongOne)
{
	SnapProps a, b;
	memset(&a, 0, sizeof(a));
	a.flags = SNAP_PROPS_MATERIAL;
	a.matLen = 0;

	BYTE body[SNAP_MAX_EVENT_BYTES];
	const unsigned int n = WritePropsBody(body, a);
	EXPECT_EQ((unsigned int)(SNAP_EVENT_MASK_BYTES + 1 + 1 + 1), n);
	ASSERT_TRUE(ReadProps(body + 2, body[1], b));
	EXPECT_EQ(SNAP_PROPS_MATERIAL, b.flags);
	EXPECT_EQ(0, b.matLen);

	memset(&a, 0, sizeof(a));
	a.flags = SNAP_PROPS_MATERIAL;
	a.matLen = 255;					// past the cap, as a hostile or careless caller
	memset(a.material, 'x', SNAP_PROPS_MATNAME_MAX);
	const unsigned int wide = WritePropsBody(body, a);
	EXPECT_EQ((unsigned int)(SNAP_EVENT_MASK_BYTES + 1 + 1 + 1 + SNAP_PROPS_MATNAME_MAX), wide);
	ASSERT_TRUE(ReadProps(body + 2, body[1], b));
	EXPECT_EQ(SNAP_PROPS_MATNAME_MAX, b.matLen);
}

// [Kaori-Chani] A body cut anywhere, or one claiming a name longer than it holds, is refused
// rather than read past its end.
TEST(SnapshotFormat, APropsBodyShorterThanItsFlagsIsRefused)
{
	SnapProps a, b;
	memset(&a, 0, sizeof(a));
	a.flags = SNAP_PROPS_SCALE | SNAP_PROPS_ROLL | SNAP_PROPS_MATERIAL;
	a.scaleX = 300;
	a.scaleY = 256;
	a.roll = 1;
	a.matLen = 4;
	memcpy(a.material, "burn", 4);

	BYTE body[SNAP_MAX_EVENT_BYTES];
	const unsigned int n = WritePropsBody(body, a);
	const unsigned int len = body[1];
	for (unsigned int cut = 0; cut < len; ++cut)
		EXPECT_FALSE(ReadProps(body + 2, cut, b)) << "cut at " << cut;
	EXPECT_TRUE(ReadProps(body + 2, len, b)) << "the whole body reads";
	EXPECT_EQ(n, len + 2);

	// A name longer than the body holds, which only a bad sender or a mangled
	// packet produces.
	body[2 + 1 + 4 + 2] = (BYTE)(SNAP_PROPS_MATNAME_MAX);
	EXPECT_FALSE(ReadProps(body + 2, len, b));
}

// [Kaori-Chani] A scale crosses at 1/256: the quantizer clamps instead of wrapping, since a
// negative or enormous scale would otherwise come back as something else entirely.
TEST(SnapshotFormat, AScaleQuantizesToTwoBytesAndClamps)
{
	EXPECT_EQ(256, QuantScale(DequantScale(256)));
	EXPECT_EQ((long long)(256 << 8), (long long)DequantScale(256));
	EXPECT_EQ(0, QuantScale((fixed_t)-1));
	EXPECT_EQ(0, QuantScale((fixed_t)(-70000)));
	EXPECT_EQ(65535, QuantScale((fixed_t)(70000 << 8)));
	EXPECT_EQ(65535, QuantScale((fixed_t)((long long)1 << 40)));
	// A scale set by A_SetScale(1.4) lands within a 1/256 step of itself.
	const fixed_t set = (fixed_t)((long long)(1.4 * 65536.0));
	const fixed_t back = DequantScale(QuantScale(set));
	const long long off = (long long)set - (long long)back;
	EXPECT_LT((off < 0) ? -off : off, 256) << "within one step of 1/256";
}

// [Kaori-Chani] Each mover body writes its fixed_t fields as absolute 32-bit 16.16, so the tests
// below pin both extremes a wire field can carry, in both signs: a writer that narrowed a 48.16
// value without the reader sign-extending it back would turn every downward speed and every
// negative plane constant into a huge positive one. The byte count is pinned with them, since the
// chunk layout sizes a record from the constant and a writer disagreeing with it overruns a
// datagram.
namespace {

const fixed_t MOVERTEST_LOW  = fixed_t::FromSignedBits(0x80000000u);
const fixed_t MOVERTEST_HIGH = fixed_t::FromSignedBits(0x7FFFFFFFu);

} // namespace

TEST(SnapshotFormat, ACeilingBodyRoundTripsEveryField)
{
	SnapMoverCeiling a, b;
	memset(&a, 0, sizeof(a));
	memset(&b, 0xEE, sizeof(b));
	a.speed = MOVERTEST_LOW; a.speed1 = MOVERTEST_HIGH; a.speed2 = -FRACUNIT;
	a.bottom = -1; a.top = FRACUNIT * 64; a.planeD = MOVERTEST_LOW;
	a.tag = -2; a.ceilingID = 0x7FFF; a.crush = -1;
	a.type = 9; a.silent = 1; a.hexencrush = 1;
	a.direction = -1; a.oldDirection = 1;

	BYTE body[SNAPMV_BODY_MAX];
	const unsigned int n = WriteMoverCeiling(body, a);
	ASSERT_EQ((unsigned int)SNAPMV_CEILING_BYTES, n);
	ReadMoverCeiling(body, b);
	EXPECT_EQ(a.speed, b.speed);
	EXPECT_EQ(a.speed1, b.speed1);
	EXPECT_EQ(a.speed2, b.speed2);
	EXPECT_EQ(a.bottom, b.bottom);
	EXPECT_EQ(a.top, b.top);
	EXPECT_EQ(a.planeD, b.planeD);
	EXPECT_EQ(a.tag, b.tag);
	EXPECT_EQ(a.ceilingID, b.ceilingID);
	EXPECT_EQ(a.crush, b.crush);
	EXPECT_EQ(a.type, b.type);
	EXPECT_EQ(a.silent, b.silent);
	EXPECT_EQ(a.hexencrush, b.hexencrush);
	EXPECT_EQ(a.direction, b.direction);
	EXPECT_EQ(a.oldDirection, b.oldDirection);
}

TEST(SnapshotFormat, AFloorBodyRoundTripsInBothItsShapes)
{
	for (unsigned int s = 0; s < 2; ++s)
	{
		const bool bStair = (s == 1);
		SnapMoverFloor a, b;
		memset(&a, 0, sizeof(a));
		memset(&b, 0xEE, sizeof(b));
		a.speed = MOVERTEST_HIGH; a.destDist = MOVERTEST_LOW; a.planeD = -1;
		a.floorID = -3; a.crush = 0x7FFF;
		a.type = 4; a.hexencrush = 1; a.direction = -1;
		a.orgDist = MOVERTEST_LOW;
		a.resetCount = -1; a.delay = 0x7FFFFFFF; a.pauseTime = -2;
		a.stepTime = 8; a.perStepTime = -8;

		BYTE body[SNAPMV_BODY_MAX];
		const unsigned int n = WriteMoverFloor(body, a, bStair);
		ASSERT_EQ(bStair ? (unsigned int)SNAPMV_FLOOR_STAIR_BYTES
			: (unsigned int)SNAPMV_FLOOR_BYTES, n) << "stair " << bStair;
		ReadMoverFloor(body, b, bStair);
		EXPECT_EQ(a.speed, b.speed) << "stair " << bStair;
		EXPECT_EQ(a.destDist, b.destDist) << "stair " << bStair;
		EXPECT_EQ(a.planeD, b.planeD) << "stair " << bStair;
		EXPECT_EQ(a.floorID, b.floorID) << "stair " << bStair;
		EXPECT_EQ(a.crush, b.crush) << "stair " << bStair;
		EXPECT_EQ(a.type, b.type) << "stair " << bStair;
		EXPECT_EQ(a.hexencrush, b.hexencrush) << "stair " << bStair;
		EXPECT_EQ(a.direction, b.direction) << "stair " << bStair;
		if (bStair)
		{
			EXPECT_EQ(a.orgDist, b.orgDist);
			EXPECT_EQ(a.resetCount, b.resetCount);
			EXPECT_EQ(a.delay, b.delay);
			EXPECT_EQ(a.pauseTime, b.pauseTime);
			EXPECT_EQ(a.stepTime, b.stepTime);
			EXPECT_EQ(a.perStepTime, b.perStepTime);
		}
		else
		{
			// [Kaori-Chani] A decoded record carries only what the wire did, so the stair
			// fields read as zero rather than as whatever the caller left in the struct.
			EXPECT_EQ(0, b.orgDist);
			EXPECT_EQ(0, b.resetCount);
			EXPECT_EQ(0, b.delay);
			EXPECT_EQ(0, b.pauseTime);
			EXPECT_EQ(0, b.stepTime);
			EXPECT_EQ(0, b.perStepTime);
		}
	}
}

TEST(SnapshotFormat, ADoorBodyRoundTripsEveryField)
{
	SnapMoverDoor a, b;
	memset(&a, 0, sizeof(a));
	memset(&b, 0xEE, sizeof(b));
	a.speed = MOVERTEST_LOW; a.topDist = MOVERTEST_HIGH; a.botDist = -1;
	a.oldFloorDist = FRACUNIT * 8; a.planeD = MOVERTEST_LOW;
	a.topWait = -1; a.topCountdown = 0x7FFFFFFF; a.botSpot = -2;
	a.lightTag = -4; a.doorID = 0x7FFF;
	a.type = 3; a.direction = 2;

	BYTE body[SNAPMV_BODY_MAX];
	const unsigned int n = WriteMoverDoor(body, a);
	ASSERT_EQ((unsigned int)SNAPMV_DOOR_BYTES, n);
	ReadMoverDoor(body, b);
	EXPECT_EQ(a.speed, b.speed);
	EXPECT_EQ(a.topDist, b.topDist);
	EXPECT_EQ(a.botDist, b.botDist);
	EXPECT_EQ(a.oldFloorDist, b.oldFloorDist);
	EXPECT_EQ(a.planeD, b.planeD);
	EXPECT_EQ(a.topWait, b.topWait);
	EXPECT_EQ(a.topCountdown, b.topCountdown);
	EXPECT_EQ(a.botSpot, b.botSpot);
	EXPECT_EQ(a.lightTag, b.lightTag);
	EXPECT_EQ(a.doorID, b.doorID);
	EXPECT_EQ(a.type, b.type);
	EXPECT_EQ(a.direction, b.direction) << "a first wait of 2 is a phase, not a sign";
}

TEST(SnapshotFormat, AnElevatorBodyRoundTripsEveryField)
{
	SnapMoverElevator a, b;
	memset(&a, 0, sizeof(a));
	memset(&b, 0xEE, sizeof(b));
	a.speed = -FRACUNIT; a.floorDestDist = MOVERTEST_LOW;
	a.ceilingDestDist = MOVERTEST_HIGH; a.floorPlaneD = -1;
	a.ceilingPlaneD = FRACUNIT * 128;
	a.elevatorID = -5; a.type = 2; a.direction = -1;

	BYTE body[SNAPMV_BODY_MAX];
	const unsigned int n = WriteMoverElevator(body, a);
	ASSERT_EQ((unsigned int)SNAPMV_ELEVATOR_BYTES, n);
	ReadMoverElevator(body, b);
	EXPECT_EQ(a.speed, b.speed);
	EXPECT_EQ(a.floorDestDist, b.floorDestDist);
	EXPECT_EQ(a.ceilingDestDist, b.ceilingDestDist);
	EXPECT_EQ(a.floorPlaneD, b.floorPlaneD);
	EXPECT_EQ(a.ceilingPlaneD, b.ceilingPlaneD);
	EXPECT_EQ(a.elevatorID, b.elevatorID);
	EXPECT_EQ(a.type, b.type);
	EXPECT_EQ(a.direction, b.direction);
}

TEST(SnapshotFormat, APillarBodyRoundTripsEveryField)
{
	SnapMoverPillar a, b;
	memset(&a, 0, sizeof(a));
	memset(&b, 0xEE, sizeof(b));
	a.floorSpeed = MOVERTEST_LOW; a.ceilingSpeed = MOVERTEST_HIGH;
	a.floorTarget = -1; a.ceilingTarget = FRACUNIT * 32;
	a.floorPlaneD = MOVERTEST_LOW; a.ceilingPlaneD = -FRACUNIT;
	a.pillarID = -6; a.crush = 0x7FFF;
	a.type = 1; a.hexencrush = 1; a.blocked = SNAPMV_PLANE_BOTH;

	BYTE body[SNAPMV_BODY_MAX];
	const unsigned int n = WriteMoverPillar(body, a);
	ASSERT_EQ((unsigned int)SNAPMV_PILLAR_BYTES, n);
	ReadMoverPillar(body, b);
	EXPECT_EQ(a.floorSpeed, b.floorSpeed);
	EXPECT_EQ(a.ceilingSpeed, b.ceilingSpeed);
	EXPECT_EQ(a.floorTarget, b.floorTarget);
	EXPECT_EQ(a.ceilingTarget, b.ceilingTarget);
	EXPECT_EQ(a.floorPlaneD, b.floorPlaneD);
	EXPECT_EQ(a.ceilingPlaneD, b.ceilingPlaneD);
	EXPECT_EQ(a.pillarID, b.pillarID);
	EXPECT_EQ(a.crush, b.crush);
	EXPECT_EQ(a.type, b.type);
	EXPECT_EQ(a.hexencrush, b.hexencrush);
	EXPECT_EQ(a.blocked, b.blocked) << "which plane stalled";
}

// [Kaori-Chani] The map-reset count's wrap. A client and a datagram 128 or more apart read
// the sign backwards, which is the limit this states rather than leaves to be found.
TEST(SnapshotFormat, AResetCountIsAheadOrBehindAcrossItsWrap)
{
	EXPECT_EQ(0, ResetAhead(7, 7)) << "the same reset";
	EXPECT_EQ(1, ResetAhead(8, 7));
	EXPECT_EQ(-1, ResetAhead(7, 8));

	// The turn, which is what the difference exists for: 0 is one past 255.
	EXPECT_EQ(1, ResetAhead(0, 255));
	EXPECT_EQ(-1, ResetAhead(255, 0));
	EXPECT_EQ(2, ResetAhead(1, 255));

	// The limit: 127 ahead still reads ahead, 128 reads behind. A client that far behind
	// has timed out and rejoined with a fresh count, which is why this is not widened.
	EXPECT_EQ(127, ResetAhead(127, 0));
	EXPECT_EQ(-128, ResetAhead(128, 0));
	EXPECT_EQ(-127, ResetAhead(129, 0));
}

// [Kaori-Chani] The members ride a fourth byte the third's MORE announces: only the set ones cost
// four bytes, in mask order, the MORE is stripped, and every cut is refused.
TEST(SnapshotFormat, APropsSetCarriesTheMembersItWasToldInAFourthByte)
{
	SnapProps a, b;
	memset(&a, 0, sizeof(a));
	a.flags4 = SNAP_PROPS4_MEMBERS;
	a.memberSet = SNAP_PROPSM_SPEED | SNAP_PROPSM_SPECIAL | SNAP_PROPSM_WALLBOUNCE;
	a.members[0] = 20 * 65536;
	a.members[4] = 80;
	a.members[5] = 99;
	a.members[7] = -1;
	BYTE body[SNAP_MAX_EVENT_BYTES];
	const unsigned int n = WritePropsBody(body, a);
	ASSERT_EQ((unsigned int)(SNAP_EVENT_MASK_BYTES + 1 + 1 + 1 + 1 + 1 + 1 + 3 * 4), n);
	EXPECT_EQ(SNAP_PROPS_MORE, body[2]) << "the first byte announces the second alone";
	EXPECT_EQ(SNAP_PROPS2_MORE, body[3]) << "the second announces the third alone";
	EXPECT_EQ(SNAP_PROPS3_MORE, body[4]) << "the third announces the fourth alone";
	EXPECT_EQ(SNAP_PROPS4_MEMBERS, body[5]);
	EXPECT_EQ(a.memberSet, body[6]);
	EXPECT_EQ((DWORD)(20 * 65536), Read32(body + 7)) << "the speed first";
	EXPECT_EQ(80u, Read32(body + 11)) << "then the special";
	EXPECT_EQ(0xFFFFFFFFu, Read32(body + 15)) << "then the wall bounce factor";
	memset(&b, 0xEE, sizeof(b));
	ASSERT_TRUE(ReadProps(body + 2, body[1], b));
	EXPECT_EQ(0, b.flags3) << "MORE is stripped";
	EXPECT_EQ(SNAP_PROPS4_MEMBERS, b.flags4);
	EXPECT_EQ(a.memberSet, b.memberSet);
	EXPECT_EQ(20 * 65536, b.members[0]);
	EXPECT_EQ(80, b.members[4]);
	EXPECT_EQ(0, b.members[5]) << "a member its mask leaves out doesn't travel";
	EXPECT_EQ(-1, b.members[7]);
	EXPECT_TRUE(PropsCarry(b));
	EXPECT_EQ(0u, PropsMoved(a, b)) << "an untold member's value is never compared";
	for (unsigned int cut = 0; cut < body[1]; ++cut)
		EXPECT_FALSE(ReadProps(body + 2, cut, b)) << "cut at " << cut;

	SnapProps c = a;
	c.members[5] = 7;
	EXPECT_EQ(0u, PropsMoved(a, c)) << "nor after a change";
	c.members[4] = 81;
	EXPECT_EQ((DWORD)SNAP_PROPS4_MEMBERS << 24, PropsMoved(a, c));
	c = a;
	c.memberSet |= SNAP_PROPSM_FRICTION;
	EXPECT_EQ((DWORD)SNAP_PROPS4_MEMBERS << 24, PropsMoved(a, c));

	a.flags4 = SNAP_PROPS4_USERVARS;
	EXPECT_EQ((unsigned int)SNAP_EVENT_MASK_BYTES + 2, WritePropsBody(body, a))
		<< "a fourth-byte flag this build only reads opens nothing";
}

// [Kaori-Chani] The user variables ride the fourth byte after the marine's sprite, a two-byte count
// and then each word's index and four bytes as packed, read in place, and every cut is refused.
TEST(SnapshotFormat, APropsSetCarriesItsUserWordsAfterAMarineSprite)
{
	BYTE packed[2 * 6];
	Put16(packed, 3);
	Put32(packed + 2, (DWORD)-12);
	Put16(packed + 6, 0x1234);
	Put32(packed + 8, 0xC0040000u);
	const SnapUserWords w = { packed, 2 };
	SnapProps a, b;
	memset(&a, 0, sizeof(a));
	a.flags4 = SNAP_PROPS4_USERWORDS | SNAP_PROPS4_MARINE;
	a.uvCount = 2;
	a.uvHash = UserWordsHash(packed, 2);
	a.marineSprite = 0x0321;
	BYTE body[SNAP_MAX_EVENT_BYTES];
	const unsigned int n = WritePropsBody(body, a, &w);
	ASSERT_EQ((unsigned int)(SNAP_EVENT_MASK_BYTES + 1 + 1 + 1 + 1 + 1 + 2 + 2 + 2 * 6), n);
	EXPECT_EQ(SNAP_PROPS3_MORE, body[4]) << "the third announces the fourth alone";
	EXPECT_EQ(SNAP_PROPS4_USERWORDS | SNAP_PROPS4_MARINE, body[5]);
	EXPECT_EQ(0x0321, Read16(body + 6)) << "the marine's sprite first";
	EXPECT_EQ(2, Read16(body + 8)) << "then the words' count";
	EXPECT_EQ(0, memcmp(packed, body + 10, sizeof(packed))) << "and the words as packed";
	SnapUserWords r = { NULL, 99 };
	memset(&b, 0xEE, sizeof(b));
	ASSERT_TRUE(ReadProps(body + 2, body[1], b, &r));
	EXPECT_EQ(SNAP_PROPS4_USERWORDS | SNAP_PROPS4_MARINE, b.flags4);
	EXPECT_EQ(2, b.uvCount);
	EXPECT_EQ(a.uvHash, b.uvHash);
	EXPECT_EQ(body + 10, r.p) << "the words read where they lie";
	EXPECT_EQ(2u, r.count);
	EXPECT_EQ(0x0321, b.marineSprite);
	EXPECT_EQ(0u, PropsMoved(a, b));
	for (unsigned int cut = 0; cut < body[1]; ++cut)
		EXPECT_FALSE(ReadProps(body + 2, cut, b, &r)) << "cut at " << cut;
	ASSERT_TRUE(ReadProps(body + 2, body[1], b)) << "a reader may leave the words where they lie";
	EXPECT_EQ(a.uvHash, b.uvHash);

	BYTE moved[sizeof(packed)];
	memcpy(moved, packed, sizeof(packed));
	moved[11] ^= 1;
	SnapProps c = a;
	c.uvHash = UserWordsHash(moved, 2);
	EXPECT_EQ((DWORD)SNAP_PROPS4_USERWORDS << 24, PropsMoved(a, c)) << "a value moved alone";
	moved[11] ^= 1;
	Put16(moved + 6, 0x1235);
	c.uvHash = UserWordsHash(moved, 2);
	EXPECT_EQ((DWORD)SNAP_PROPS4_USERWORDS << 24, PropsMoved(a, c)) << "another word told";
	c = a;
	c.uvCount = 1;
	c.uvHash = UserWordsHash(packed, 1);
	EXPECT_EQ((DWORD)SNAP_PROPS4_USERWORDS << 24, PropsMoved(a, c)) << "one back at the class's";
	c = a;
	c.marineSprite = 0x0322;
	EXPECT_EQ((DWORD)SNAP_PROPS4_MARINE << 24, PropsMoved(a, c));

	Put16(body + 8, SNAP_PROPS_USERWORDS_MAX + 1);
	EXPECT_FALSE(ReadProps(body + 2, body[1], b)) << "a count past the cap is refused";
	a.flags4 = SNAP_PROPS4_USERWORDS;
	EXPECT_EQ((unsigned int)(SNAP_EVENT_MASK_BYTES + 1 + 1 + 1 + 1 + 1 + 2),
		WritePropsBody(body, a)) << "no words given, a count of none";
}

// [MGOOOOOO] Whose view leaves an actor out goes last, after the words, so a reader that doesn't know it skips it.
TEST(SnapshotFormat, APropsSetNamesWhoseViewLeavesItOutLast)
{
	BYTE packed[6];
	Put16(packed, 7);
	Put32(packed + 2, 42);
	const SnapUserWords w = { packed, 1 };
	SnapProps a, b;
	memset(&a, 0, sizeof(a));
	a.flags4 = SNAP_PROPS4_USERWORDS | SNAP_PROPS4_HIDDENFROM;
	a.uvCount = 1;
	a.uvHash = UserWordsHash(packed, 1);
	a.hiddenFrom = 3;
	BYTE body[SNAP_MAX_EVENT_BYTES];
	const unsigned int n = WritePropsBody(body, a, &w);
	EXPECT_EQ(3, Read16(body + n - 2));
	EXPECT_EQ(0, memcmp(packed, body + n - 8, sizeof(packed)));
	SnapUserWords r = { NULL, 0 };
	ASSERT_TRUE(ReadProps(body + 2, body[1], b, &r));
	EXPECT_EQ(3, b.hiddenFrom);
	EXPECT_EQ(0u, PropsMoved(a, b));
	for (unsigned int cut = 0; cut < body[1]; ++cut)
		EXPECT_FALSE(ReadProps(body + 2, cut, b, &r)) << "cut at " << cut;
	SnapProps c = a;
	c.hiddenFrom = 4;
	EXPECT_EQ((DWORD)SNAP_PROPS4_HIDDENFROM << 24, PropsMoved(a, c)) << "another master";
}

// [Kaori-Chani] A set takes words to the cap and leaves the rest out, the widest inside one payload
// a client takes, past the wide length.
TEST(SnapshotFormat, APropsSetTakesWordsToItsCap)
{
	std::vector<BYTE> many(6 * (SNAP_PROPS_USERWORDS_MAX + 1), 0x5A);
	const SnapUserWords w = { &many[0], SNAP_PROPS_USERWORDS_MAX + 1 };
	std::vector<BYTE> body(SNAP_MAX_EVENT_BYTES + many.size());
	SnapProps a, b;
	memset(&a, 0, sizeof(a));
	a.flags4 = SNAP_PROPS4_USERWORDS;
	const unsigned int n = WritePropsBody(&body[0], a, &w);
	ASSERT_EQ(SNAP_EVLEN_WIDE, body[1]);
	const unsigned int len = Read16(&body[2]);
	EXPECT_EQ(n, len + 4);
	SnapUserWords r = { NULL, 0 };
	ASSERT_TRUE(ReadProps(&body[4], len, b, &r));
	EXPECT_EQ((unsigned int)SNAP_PROPS_USERWORDS_MAX, r.count) << "the word past the cap left out";
	EXPECT_LE(n + SNAP_IDGAP_MAXBYTES, 8192u) << "inside one payload a client takes";
}

// [Doruk-Aksoy] A held weapon's own values for the timing tests: a speed in phase 21 and, where asked, a minimum in phase 22.
static SnapWeaponTiming formattest_Weapon(WORD classId, bool bMinimum)
{
	SnapWeaponTiming w;
	memset(&w, 0, sizeof(w));
	w.classId = classId;
	w.which = (BYTE)(SNAP_PROPS4_SPEEDS | (bMinimum ? SNAP_PROPS4_MINTICS : 0));
	w.speeds.set = 1u << 21;
	w.speeds.v[21] = 32768;
	w.minTics.set = bMinimum ? (1u << 22) : 0u;
	w.minTics.v[22] = bMinimum ? 98304 : 0;
	return w;
}

// [Doruk-Aksoy] features/subtic: a set carries an actor's own speeds and minimums, each a phase mask then each set phase's value, and a pawn's held weapons' after them, all after the words, travelling apart as the words do.
TEST(SnapshotFormat, APropsSetCarriesSpeedsMinimumsAndHeldWeaponsAfterItsWords)
{
	SnapTiming t;
	memset(&t, 0, sizeof(t));
	t.which = SNAP_PROPS4_SPEEDS | SNAP_PROPS4_MINTICS;
	t.speeds.set = (1u << 4) | (1u << 30);
	t.speeds.v[4] = 87381;
	t.speeds.v[30] = -1;
	t.minTics.set = 1u << 0;
	t.minTics.v[0] = 0;
	t.weaponCount = 2;
	t.more = true;
	t.weapons[0] = formattest_Weapon(0x0123, false);
	t.weapons[1] = formattest_Weapon(0x7FFF, true);
	const BYTE flags4 = SNAP_PROPS4_TIMING;
	BYTE packed[1024];
	const unsigned int count = WriteTiming(packed, flags4, t);
	ASSERT_EQ(PhaseValuesBytes(t.speeds.set) + PhaseValuesBytes(t.minTics.set) + 1
		+ (3 + PhaseValuesBytes(1u << 21)) + (3 + 2 * PhaseValuesBytes(1u << 21)), count);
	EXPECT_EQ(12u, PhaseValuesBytes(t.speeds.set)) << "a mask, then four bytes a set phase";
	EXPECT_EQ(t.speeds.set, Read32(packed));
	EXPECT_EQ(87381u, Read32(packed + 4)) << "phase 4's value first, in phase order";
	EXPECT_EQ(0xFFFFFFFFu, Read32(packed + 8));
	EXPECT_EQ(2 | SNAP_PROPS_WEAPONS_MORE, (int)packed[12 + 8]) << "the count, and more held than told";

	unsigned int n = 0, ends[3];
	SnapTiming r;
	ASSERT_TRUE(ReadTiming(packed, count, flags4, n, r, ends));
	EXPECT_EQ(count, n);
	EXPECT_EQ(12u, ends[0]);
	EXPECT_EQ(20u, ends[1]);
	EXPECT_EQ(count, ends[2]);
	EXPECT_EQ(t.which, r.which);
	EXPECT_EQ(t.speeds.set, r.speeds.set);
	EXPECT_EQ(87381, r.speeds.v[4]);
	EXPECT_EQ(-1, r.speeds.v[30]);
	EXPECT_EQ(0, r.speeds.v[5]) << "an unset phase reads as 0";
	EXPECT_EQ(1u, r.minTics.set);
	EXPECT_EQ(2, (int)r.weaponCount);
	EXPECT_TRUE(r.more);
	EXPECT_EQ(0x0123, r.weapons[0].classId);
	EXPECT_EQ(SNAP_PROPS4_SPEEDS, (int)r.weapons[0].which);
	EXPECT_EQ(32768, r.weapons[0].speeds.v[21]);
	EXPECT_EQ(0x7FFF, r.weapons[1].classId);
	EXPECT_EQ(98304, r.weapons[1].minTics.v[22]);

	// [Doruk-Aksoy] In a set, after the words, which the set's hashes stand for.
	BYTE words[6];
	Put16(words, 3);
	Put32(words + 2, 7);
	const SnapUserWords w = { words, 1 };
	const SnapTimingBytes tb = { packed, count };
	SnapProps a, b;
	memset(&a, 0, sizeof(a));
	a.flags4 = SNAP_PROPS4_USERWORDS | flags4;
	a.uvCount = 1;
	a.uvHash = UserWordsHash(words, 1);
	TimingHashes(packed, ends, flags4, a.timingHash);
	a.timingBytes = (WORD)count;
	BYTE body[SNAP_MAX_EVENT_BYTES + 1024];
	const unsigned int bodyBytes = WritePropsBody(body, a, &w, &tb);
	ASSERT_EQ((unsigned int)(SNAP_EVENT_MASK_BYTES + 1 + 1 + 1 + 1 + 1 + 2 + 6) + count, bodyBytes);
	EXPECT_EQ(SNAP_PROPS4_USERWORDS | SNAP_PROPS4_TIMING, (int)body[5]);
	EXPECT_EQ(0, memcmp(packed, body + 14, count)) << "the timing bytes as packed, after the words";
	SnapUserWords rw = { NULL, 0 };
	SnapTimingBytes rt = { NULL, 99 };
	memset(&b, 0xEE, sizeof(b));
	ASSERT_TRUE(ReadProps(body + 2, body[1], b, &rw, &rt));
	EXPECT_EQ(a.flags4, b.flags4);
	EXPECT_EQ(body + 14, rt.p) << "the timing bytes read where they lie";
	EXPECT_EQ(count, rt.count);
	EXPECT_EQ(a.timingBytes, b.timingBytes);
	EXPECT_EQ(0u, PropsMoved(a, b));
	EXPECT_NE(0u, b.timingHash[0]);
	for (unsigned int cut = 0; cut < body[1]; ++cut)
		EXPECT_FALSE(ReadProps(body + 2, cut, b)) << "cut at " << cut;
	ASSERT_TRUE(ReadProps(body + 2, body[1], b)) << "a reader may leave the bytes where they lie";
	EXPECT_EQ(a.timingHash[2], b.timingHash[2]);

	// [Doruk-Aksoy] Each block moves its own bit.
	static const BYTE bits[3] = { SNAP_PROPS4_SPEEDS, SNAP_PROPS4_MINTICS, SNAP_PROPS4_WEAPONS };
	for (unsigned int k = 0; k < 3; ++k)
	{
		SnapProps c = a;
		c.timingHash[k] ^= 1;
		EXPECT_EQ((DWORD)bits[k] << 24, PropsMoved(a, c)) << "block " << k;
	}

	// [Doruk-Aksoy] A frame flag whose mask names unset phases, a count past the cap, a weapon's unknown block or no bytes at all is refused.
	BYTE bad[1024];
	memcpy(bad, packed, count);
	Put32(bad, t.speeds.set | SNAP_PROPS_PHASES_FRAME);
	n = 0;
	EXPECT_FALSE(ReadTiming(bad, count, flags4, n, r)) << "a frame mask of unset phases";
	memcpy(bad, packed, count);
	bad[20] = SNAP_PROPS_WEAPONS_MAX + 1;
	n = 0;
	EXPECT_FALSE(ReadTiming(bad, count, flags4, n, r)) << "a count past the cap";
	memcpy(bad, packed, count);
	bad[23] = 0x01;
	n = 0;
	EXPECT_FALSE(ReadTiming(bad, count, flags4, n, r)) << "a weapon's unknown block";
	for (unsigned int cut = 0; cut < count; ++cut)
	{
		n = 0;
		EXPECT_FALSE(ReadTiming(packed, cut, flags4, n, r)) << "cut at " << cut;
	}
	// [Doruk-Aksoy] A timing flag with no bytes to back it is dropped, and with it each MORE that only it needed.
	a.flags4 = SNAP_PROPS4_SPEEDS;
	EXPECT_EQ((unsigned int)(SNAP_EVENT_MASK_BYTES + 1 + 1), WritePropsBody(body, a))
		<< "no bytes given, no flag written";
	const SnapTimingBytes none = { packed, 0 };
	EXPECT_EQ((unsigned int)(SNAP_EVENT_MASK_BYTES + 1 + 1), WritePropsBody(body, a, NULL, &none));
	a.flags4 = SNAP_PROPS4_SPEEDS | SNAP_PROPS4_MARINE;
	ASSERT_EQ((unsigned int)(SNAP_EVENT_MASK_BYTES + 1 + 1 + 1 + 1 + 1 + 2), WritePropsBody(body, a));
	EXPECT_EQ(SNAP_PROPS4_MARINE, (int)body[5]) << "the other flags of the byte stay";

	// [Doruk-Aksoy] The writer caps the weapons it tells, and each block names only phases in range.
	t.weaponCount = SNAP_PROPS_WEAPONS_MAX + 3;
	for (unsigned int k = 0; k < SNAP_PROPS_WEAPONS_MAX; ++k)
		t.weapons[k] = formattest_Weapon((WORD)k, false);
	t.weapons[0].which = 0xFF;
	t.speeds.set = 0xFFFFFFFFu;
	const unsigned int capped = WriteTiming(packed, flags4, t);
	n = 0;
	ASSERT_TRUE(ReadTiming(packed, capped, flags4, n, r));
	EXPECT_EQ(capped, n);
	EXPECT_EQ(SNAP_PROPS_PHASEMASK, r.speeds.set);
	EXPECT_EQ(SNAP_PROPS_WEAPONS_MAX, (int)r.weaponCount);
	EXPECT_EQ(SNAP_PROPS4_SPEEDS | SNAP_PROPS4_MINTICS, (int)r.weapons[0].which);
	EXPECT_EQ((unsigned int)SNAP_PROPS_PHASEVALUES_MAX, PhaseValuesBytes(0xFFFFFFFFu, 0xFFFFFFFFu));
	EXPECT_EQ((unsigned int)SNAP_PROPS_PHASEVALUES_MAX - 4, PhaseValuesBytes(0xFFFFFFFFu)) << "no frame mask";
	EXPECT_EQ(0u, PropsBytesHash(packed, 0));
}

// [Doruk-Aksoy] A block's frame-set phases follow its mask behind bit 31, only where some set phase is one, and a reader refuses a mask of none or of unset phases.
TEST(SnapshotFormat, ABlocksFrameSetPhasesFollowItsMask)
{
	SnapPhaseValues v;
	memset(&v, 0, sizeof(v));
	v.set = (1u << 2) | (1u << 9);
	v.frame = (1u << 9) | (1u << 20);
	v.v[2] = 65536;
	v.v[9] = 2 * 65536;
	EXPECT_EQ(16u, PhaseValuesBytes(v.set, v.frame));
	EXPECT_EQ(12u, PhaseValuesBytes(v.set, 1u << 20)) << "a frame bit of no set phase takes no mask";
	BYTE p[64];
	ASSERT_EQ(16u, WritePhaseValues(p, v));
	EXPECT_EQ(v.set | SNAP_PROPS_PHASES_FRAME, Read32(p));
	EXPECT_EQ(1u << 9, Read32(p + 4)) << "only the set phases' frame bits";
	EXPECT_EQ(65536u, Read32(p + 8));
	SnapPhaseValues r;
	unsigned int n = 0;
	ASSERT_TRUE(ReadPhaseValues(p, 16, n, r));
	EXPECT_EQ(16u, n);
	EXPECT_EQ(v.set, r.set);
	EXPECT_EQ(1u << 9, r.frame);
	EXPECT_EQ(2 * 65536, r.v[9]);
	for (unsigned int cut = 0; cut < 16; ++cut)
	{
		n = 0;
		EXPECT_FALSE(ReadPhaseValues(p, cut, n, r)) << "cut at " << cut;
	}
	Put32(p + 4, 0);
	n = 0;
	EXPECT_FALSE(ReadPhaseValues(p, 16, n, r)) << "a frame mask of none";
	Put32(p + 4, (1u << 9) | (1u << 3));
	n = 0;
	EXPECT_FALSE(ReadPhaseValues(p, 16, n, r)) << "a frame mask past the set phases";

	// [Doruk-Aksoy] With no frame-set phase the block is as before, and a read clears an older frame mask.
	v.frame = 1u << 20;
	ASSERT_EQ(12u, WritePhaseValues(p, v));
	EXPECT_EQ(v.set, Read32(p));
	r.frame = 0xFFu;
	n = 0;
	ASSERT_TRUE(ReadPhaseValues(p, 12, n, r));
	EXPECT_EQ(0u, r.frame);
}

// [Doruk-Aksoy] A set carries only the blocks its flags name, in their order, a weapon only its own, and a block it leaves out hashes as none.
TEST(SnapshotFormat, ATimingSetCarriesOnlyTheBlocksItsFlagsName)
{
	SnapTiming t;
	memset(&t, 0, sizeof(t));
	t.minTics.set = 1u << 3;
	t.minTics.v[3] = 65536;
	t.weaponCount = 1;
	t.weapons[0] = formattest_Weapon(0x0042, true);
	t.weapons[0].which = SNAP_PROPS4_MINTICS;
	const BYTE flags4 = SNAP_PROPS4_MINTICS | SNAP_PROPS4_WEAPONS;
	BYTE packed[256];
	const unsigned int count = WriteTiming(packed, flags4, t);
	ASSERT_EQ(8u + 1 + 3 + 8, count) << "the minimums, then one weapon of its minimums alone";
	EXPECT_EQ(1, (int)packed[8]) << "no more held than told";
	unsigned int n = 0, ends[3];
	SnapTiming r;
	ASSERT_TRUE(ReadTiming(packed, count, flags4, n, r, ends));
	EXPECT_EQ(0u, ends[0]) << "no speeds";
	EXPECT_EQ(8u, ends[1]);
	EXPECT_EQ(SNAP_PROPS4_MINTICS, (int)r.which);
	EXPECT_FALSE(r.more);
	EXPECT_EQ(SNAP_PROPS4_MINTICS, (int)r.weapons[0].which);
	EXPECT_EQ(0u, r.weapons[0].speeds.set);
	EXPECT_EQ(98304, r.weapons[0].minTics.v[22]);
	DWORD hash[3];
	TimingHashes(packed, ends, flags4, hash);
	EXPECT_EQ(0u, hash[0]) << "a block left out hashes as none";
	EXPECT_NE(0u, hash[1]);
	EXPECT_NE(0u, hash[2]);

	t.speeds.set = 1u << 0;
	t.speeds.v[0] = 2 * 65536;
	const unsigned int speedsOnly = WriteTiming(packed, SNAP_PROPS4_SPEEDS, t);
	ASSERT_EQ(8u, speedsOnly) << "only the speeds, the minimums and weapons left out";
	n = 0;
	ASSERT_TRUE(ReadTiming(packed, speedsOnly, SNAP_PROPS4_SPEEDS, n, r));
	EXPECT_EQ(speedsOnly, n);
	EXPECT_EQ(0u, r.minTics.set);
	EXPECT_EQ(0, (int)r.weaponCount);
}

// [Doruk-Aksoy] The held weapons' room shrinks with the words a set carries and its own blocks, and is none past a payload.
TEST(SnapshotFormat, TheHeldWeaponsRoomKeepsAWidestSetInsideOnePayload)
{
	const unsigned int own = 2 * SNAP_PROPS_PHASEVALUES_MAX;
	EXPECT_EQ((unsigned int)(SNAP_PROPS_PAYLOAD_MAX - SNAP_EVENT_HEADER_MAX - SNAP_EVBYTES_PROPS - 1),
		TimingWeaponRoom(0, 0));
	EXPECT_EQ(TimingWeaponRoom(0, 0) - 60 - own, TimingWeaponRoom(10, own));
	EXPECT_LT(TimingWeaponRoom(SNAP_PROPS_USERWORDS_MAX, own), (unsigned int)SNAP_PROPS_WEAPON_MAX)
		<< "the widest words leave room for no weapon";
	EXPECT_EQ(0u, TimingWeaponRoom(SNAP_PROPS_USERWORDS_MAX + 10, own));
	EXPECT_EQ(SNAP_PROPS_PHASES * 4 + 8, SNAP_PROPS_PHASEVALUES_MAX);
}

// [Kaori-Chani] An older writer's words, a one-byte count before the marine's sprite, read as this
// build's own.
TEST(SnapshotFormat, AnOlderWritersUserVariablesReadAsWords)
{
	const BYTE body[] = { SNAP_PROPS_MORE, SNAP_PROPS2_MORE, SNAP_PROPS3_MORE,
		SNAP_PROPS4_USERVARS | SNAP_PROPS4_MARINE, 1, 0x03, 0x00, 0xF4, 0xFF, 0xFF, 0xFF,
		0x21, 0x03 };
	SnapProps b;
	SnapUserWords r = { NULL, 0 };
	ASSERT_TRUE(ReadProps(body, sizeof(body), b, &r));
	EXPECT_EQ(SNAP_PROPS4_USERWORDS | SNAP_PROPS4_MARINE, b.flags4);
	EXPECT_EQ(1, b.uvCount);
	EXPECT_EQ(UserWordsHash(body + 5, 1), b.uvHash);
	EXPECT_EQ(body + 5, r.p);
	EXPECT_EQ(1u, r.count);
	EXPECT_EQ(0x0321, b.marineSprite);
	for (unsigned int cut = 0; cut < sizeof(body); ++cut)
		EXPECT_FALSE(ReadProps(body, cut, b)) << "cut at " << cut;
	BYTE over[sizeof(body)];
	memcpy(over, body, sizeof(body));
	over[4] = SNAP_PROPS_USERVARS_MAX + 1;
	EXPECT_FALSE(ReadProps(over, sizeof(over), b)) << "a count past the old cap is refused";
}

// [Kaori-Chani] A late APPEAR goes wide, its age in the first byte's low bits, and a v41 writer's
// wide first byte, only the flag, reads as on time (c44d7).
TEST(SnapshotFormat, ALateAppearCarriesItsAgeInTheWideForm)
{
	const SnapFrame f = FrameNarrow();
	SnapEntityState e;
	memset(&e, 0, sizeof(e));
	e.qstate = 55;
	e.qtics = 3;
	EXPECT_TRUE(AppearIsNarrow(e)) << "on time";
	e.appearAge = 6;
	EXPECT_FALSE(AppearIsNarrow(e)) << "late";
	BYTE buf[SNAP_MAX_RECORD_BYTES];
	EXPECT_EQ((unsigned int)SNAP_GRPB_APPEAR_WIDE, WriteGroups(buf, f, e, SNAPGRP_APPEAR));
	EXPECT_EQ((BYTE)0x86, buf[0]);
	SnapEntityState back;
	memset(&back, 0, sizeof(back));
	ReadGroups(buf, f, back, SNAPGRP_APPEAR);
	EXPECT_EQ(6, (int)back.appearAge);
	EXPECT_EQ(3, (int)back.qtics);
	EXPECT_EQ(55, (int)back.qstate);
	buf[0] = SNAP_APPEAR_WIDE_FLAG;
	ReadGroups(buf, f, back, SNAPGRP_APPEAR);
	EXPECT_EQ(0, (int)back.appearAge) << "a v41 writer's wide form";
}

// [Kaori-Chani] An enter's spawn age follows its remainders under the third byte's bit 2, only for
// an actor spawned before the snapshot, and the groups read where they would without it (c44d7).
TEST(SnapshotFormat, AnEntersSpawnAgeFollowsItsRemainders)
{
	const SnapFrame f = FrameNarrow();
	SnapEntityState e;
	memset(&e, 0, sizeof(e));
	e.qvx = 6;
	e.spawnAge = 9;
	const SnapVelFrac frac = { { 1, 2, 3 } };
	const DWORD mask = (DWORD)(SNAPGRP_ENTER | SNAPGRP_VELMISC);
	BYTE rec[SNAP_MAX_RECORD_BYTES];
	const unsigned int n = WriteRecordBody(rec, f, mask, 7, e, NULL, 0, NULL, &frac);
	EXPECT_EQ(3u + 3u + 6u + 1u + (unsigned int)SNAP_GRPB_VELMISC, n);
	EXPECT_EQ(n, RecordBodyBytes(f, mask, e, 0, &frac));
	EXPECT_EQ((BYTE)0x05, rec[2]) << "EXACTVEL and SPAWNAGE";
	EXPECT_EQ((BYTE)9, rec[12]) << "after the remainders";
	EXPECT_EQ((WORD)6, Read16(rec + 13)) << "VELMISC where the age ends";
	DWORD got = 0;
	ASSERT_EQ(2, ReadRecordMask(rec[0], rec + 1, n - 1, ZSNAP_VERSION, got));
	EXPECT_EQ(mask | SNAPGRP_EXACTVEL | SNAPGRP_SPAWNAGE, got);
	EXPECT_EQ(0u, (unsigned int)(SNAPGRP_ALL & SNAPGRP_SPAWNAGE)) << "not a group";

	e.spawnAge = 0;
	EXPECT_EQ(n - 1, WriteRecordBody(rec, f, mask, 7, e, NULL, 0, NULL, &frac)) << "on time";
	EXPECT_EQ((BYTE)0x01, rec[2]);
	e.spawnAge = 9;
	EXPECT_FALSE(CarriesSpawnAge(SNAPGRP_VELMISC, e)) << "an update";
	EXPECT_EQ(RecordBodyBytes(f, SNAPGRP_VELMISC, e, 0), WriteRecordBody(rec, f,
		(DWORD)(SNAPGRP_VELMISC | SNAPGRP_SPAWNAGE), 7, e));
}

// [Kaori-Chani] A missile's flight follows its enter's spawn age under the third byte's bit 6, only
// with its remainders and tics to tell, and an older stream's reader refuses the bit (v52).
TEST(SnapshotFormat, AnEntersFlightFollowsItsSpawnAge)
{
	const SnapFrame f = FrameNarrow();
	SnapEntityState e;
	memset(&e, 0, sizeof(e));
	e.qvx = 6;
	e.spawnAge = 5;
	SnapVelFrac frac = { { 1, 2, 3 }, { -240, 0, 300 }, 6 };
	const DWORD mask = (DWORD)(SNAPGRP_ENTER | SNAPGRP_VELMISC);
	BYTE rec[SNAP_MAX_RECORD_BYTES];
	const unsigned int n = WriteRecordBody(rec, f, mask, 7, e, NULL, 0, NULL, &frac);
	EXPECT_EQ(3u + 3u + 6u + 1u + 7u + (unsigned int)SNAP_GRPB_VELMISC, n);
	EXPECT_EQ(n, RecordBodyBytes(f, mask, e, 0, &frac));
	EXPECT_EQ((BYTE)0x45, rec[2]) << "EXACTVEL, SPAWNAGE and FLIGHT";
	SnapVelFrac back = SnapVelFrac();
	ASSERT_TRUE(ReadFlight(rec + 13, n - 13, back)) << "after the spawn age";
	EXPECT_EQ(-240, back.from[0]);
	EXPECT_EQ(0, back.from[1]);
	EXPECT_EQ(300, back.from[2]);
	EXPECT_EQ(6, back.tics);
	EXPECT_FALSE(ReadFlight(rec + 13, 6, back)) << "one byte short";
	EXPECT_EQ((WORD)6, Read16(rec + 20)) << "VELMISC where the flight ends";
	DWORD got = 0;
	ASSERT_EQ(2, ReadRecordMask(rec[0], rec + 1, n - 1, ZSNAP_VERSION, got));
	EXPECT_EQ(mask | SNAPGRP_EXACTVEL | SNAPGRP_SPAWNAGE | SNAPGRP_FLIGHT, got);
	EXPECT_EQ(SNAPMASK_UNKNOWN, ReadRecordMask(rec[0], rec + 1, n - 1, ZSNAP_VERSION_FLIGHT - 1,
		got));
	EXPECT_EQ(0u, (unsigned int)(SNAPGRP_ALL & SNAPGRP_FLIGHT)) << "not a group";

	frac.tics = 0;
	EXPECT_EQ(n - 7, WriteRecordBody(rec, f, mask, 7, e, NULL, 0, NULL, &frac)) << "none to tell";
	EXPECT_EQ((BYTE)0x05, rec[2]);
	// [MGOOOOOO] One that didn't fly tells the cut of its first stay so too.
	frac.tics = ComputeFlightPack(0, 3);
	EXPECT_EQ(n, WriteRecordBody(rec, f, mask, 7, e, NULL, 0, NULL, &frac));
	ASSERT_TRUE(ReadFlight(rec + 13, n - 13, back));
	EXPECT_EQ(0, ComputeFlightPackedTics(back.tics));
	EXPECT_EQ(3, ComputeFlightPackedCut(back.tics));
	frac.tics = 6;
	EXPECT_FALSE(CarriesFlight(SNAPGRP_VELMISC, &frac)) << "an update";
	EXPECT_FALSE(CarriesFlight(mask, NULL));
}

// [Kaori-Chani] A stamp's age is held to its byte, and a late APPEAR's tics read as at its entry,
// with a sentinel, an on-time record and one without APPEAR left as they came (c44d7).
TEST(SnapshotFormat, ALateAppearsTicsReadAsAtItsEntry)
{
	EXPECT_EQ(3, (int)TicAge(880, 877, 127));
	EXPECT_EQ(0, (int)TicAge(877, 880, 127)) << "ahead";
	EXPECT_EQ(127, (int)TicAge(1000, 0, 127));
	EXPECT_EQ(255, (int)TicAge(1000, 0, 255));
	SnapEntityState st;
	memset(&st, 0, sizeof(st));
	st.qtics = 2;
	st.appearAge = 3;
	StampAppearTics(st, SNAPGRP_APPEAR);
	EXPECT_EQ(5, (int)st.qtics);
	st.qtics = 2;
	StampAppearTics(st, SNAPGRP_POS);
	EXPECT_EQ(2, (int)st.qtics) << "no APPEAR";
	st.qtics = 255;
	StampAppearTics(st, SNAPGRP_APPEAR);
	EXPECT_EQ(255, (int)st.qtics) << "the no-duration sentinel";
	st.qtics = 252;
	StampAppearTics(st, SNAPGRP_APPEAR);
	EXPECT_EQ(254, (int)st.qtics) << "short of the sentinel";
	st.qtics = 2;
	st.appearAge = 0;
	StampAppearTics(st, SNAPGRP_APPEAR);
	EXPECT_EQ(2, (int)st.qtics) << "on time";
}

// [Kaori-Chani] The ridden bit is a non-player's own, past its burrow and death entry, and the
// checksum takes it as every misc bit but its own nibble (c44d7).
TEST(SnapshotFormat, TheRiddenBitIsANonPlayersOwn)
{
	EXPECT_EQ(0, SNAPMISC_RIDDEN & (0xFF | SNAP_MISC_CHECKSUM | SNAPMISC_BURROWING
		| SNAPMISC_DEATHENTRY_MASK));
	EXPECT_NE(0, SNAPMISC_RIDDEN & SNAP_MISC_CHECKED);
	SnapEntityState e;
	memset(&e, 0, sizeof(e));
	const BYTE plain = StateChecksum(e);
	e.misc = SNAPMISC_RIDDEN;
	EXPECT_NE(plain, StateChecksum(e));
}

// [Kaori-Chani] A spawn age goes only within the horizon a replay can use, which covers the
// replay's reach past a frame's 8-tic clamp, so an older actor's enter carries none (c44d8).
TEST(SnapshotFormat, ASpawnAgeIsSentOnlyWithinTheReplaysHorizon)
{
	EXPECT_LE(SNAP_MS_CATCHUP + 8, SNAP_SPAWNAGE_HORIZON);
	EXPECT_EQ(9, (int)SpawnAgeSent(109, 100));
	EXPECT_EQ(SNAP_SPAWNAGE_HORIZON, (int)SpawnAgeSent(100 + SNAP_SPAWNAGE_HORIZON, 100));
	EXPECT_EQ(0, (int)SpawnAgeSent(101 + SNAP_SPAWNAGE_HORIZON, 100)) << "past the horizon";
	EXPECT_EQ(0, (int)SpawnAgeSent(5000, 100)) << "a joiner's long-placed thing";
	EXPECT_EQ(0, (int)SpawnAgeSent(100, 100)) << "spawned on the tic";
	EXPECT_EQ(0, (int)SpawnAgeSent(99, 100)) << "ahead";
	SnapEntityState e;
	memset(&e, 0, sizeof(e));
	e.spawnAge = SpawnAgeSent(5000, 100);
	EXPECT_FALSE(CarriesSpawnAge((DWORD)(SNAPGRP_ENTER | SNAPGRP_POS), e)) << "no byte";
}

// [Kaori-Chani] An APPEAR age is held so the reader's qtics plus it stays a stay under the
// sentinel, as netjumpdraw's 350-tic See would end early, and a sentinel's goes whole (c44d8).
TEST(SnapshotFormat, AnAppearAgeKeepsItsTicsUnderTheSentinel)
{
	EXPECT_EQ(3, (int)AppearAgeSent(880, 877, 4));
	EXPECT_EQ(127, (int)AppearAgeSent(1000, 0, 4)) << "the byte's cap";
	EXPECT_EQ(4, (int)AppearAgeSent(600, 500, 250)) << "a long state's age held";
	EXPECT_EQ(0, (int)AppearAgeSent(600, 500, 254));
	EXPECT_EQ(100, (int)AppearAgeSent(600, 500, 255)) << "the sentinel takes no age";
	SnapEntityState st;
	memset(&st, 0, sizeof(st));
	st.qtics = 250;
	st.appearAge = AppearAgeSent(600, 500, st.qtics);
	StampAppearTics(st, SNAPGRP_APPEAR);
	EXPECT_EQ(254, (int)st.qtics) << "its stay at its stamped entry, unclamped";
}

// [Doruk-Aksoy] A frozen monster's age stops at a cap, so its records name a later entry each time for one pass, where a long state's own next pass looks the same and must not count.
TEST(SnapshotFormat, AnAppearAgeAtACapIsHeldButForAStateAsLongItself)
{
	EXPECT_FALSE(ComputeAppearAgeHeld(126, 130, 4));
	EXPECT_TRUE(ComputeAppearAgeHeld(127, 131, 4)) << "the byte's cap";
	EXPECT_TRUE(ComputeAppearAgeHeld(4, 254, 4)) << "held under the sentinel";
	EXPECT_TRUE(ComputeAppearAgeHeld(127, 255, -1)) << "a rest's";
	EXPECT_FALSE(ComputeAppearAgeHeld(0, 254, 300)) << "a 300-tic state's own";
	EXPECT_FALSE(ComputeAppearAgeHeld(127, 200, 127));
}

// [Kaori-Chani] A branch observed on its state's entry goes as SNAPEV_BRANCH, a late one as
// SNAPEV_BRANCHAGED with its age a byte after the tic, and each reads back its own age (v43).
TEST(SnapshotFormat, ALateBranchEventCarriesItsAgeAndAnOnTimeOneNoByte)
{
	const SnapFrame& f = FORMATTEST_NARROW;
	SnapEntityState e, r;
	memset(&e, 0, sizeof(e));
	e.qstate = 77;
	e.qtics = 6;
	BYTE buf[SNAP_MAX_EVENT_BYTES];
	EXPECT_EQ((unsigned int)(SNAP_EVENT_MASK_BYTES + SNAP_EVBYTES_BRANCH),
		WriteEventBody(buf, f, SNAPEV_BRANCH, e, 540));
	EXPECT_EQ(SNAPGRP_EVENT | SNAPEV_BRANCH, (int)buf[0]);
	memset(&r, 0xFF, sizeof(r));
	EXPECT_EQ(540, (int)ReadEvent(buf + SNAP_EVENT_MASK_BYTES, f, buf[0], r));
	EXPECT_EQ(0, (int)r.appearAge);
	e.appearAge = 5;
	EXPECT_EQ((unsigned int)(SNAP_EVENT_MASK_BYTES + SNAP_EVBYTES_BRANCHAGED),
		WriteEventBody(buf, f, SNAPEV_BRANCH, e, 552));
	EXPECT_EQ(SNAPGRP_EVENT | SNAPEV_BRANCHAGED, (int)buf[0]);
	EXPECT_EQ((unsigned int)SNAP_EVBYTES_BRANCHAGED, EventBytes(f, buf[0]));
	memset(&r, 0, sizeof(r));
	EXPECT_EQ(552, (int)ReadEvent(buf + SNAP_EVENT_MASK_BYTES, f, buf[0], r));
	EXPECT_EQ(5, (int)r.appearAge);
	EXPECT_EQ(77, (int)r.qstate);
	EXPECT_EQ(6, (int)r.qtics);
	EXPECT_TRUE(EventIsBranch(SNAPEV_BRANCHAGED));
	EXPECT_FALSE(EventIsBranch(SNAPEV_LOCAL));
}

// [Kaori-Chani] A dying actor's APPEAR carries its chain head in the third mask byte's bit 3, the
// qstate and age after the mask, which no other record and no stream before v45 carries.
TEST(SnapshotFormat, ADyingActorsAppearCarriesItsHeadAndNoOtherRecordDoes)
{
	const SnapFrame& f = FORMATTEST_NARROW;
	SnapEntityState e;
	memset(&e, 0, sizeof(e));
	e.qstate = 21;
	e.qtics = 3;
	e.headQState = 17;
	e.headAge = 5;
	BYTE rec[SNAP_MAX_RECORD_BYTES];
	const DWORD mask = SNAPGRP_POS | SNAPGRP_APPEAR;
	const unsigned int n = WriteRecordBody(rec, f, mask, 0, e);
	EXPECT_EQ(RecordBodyBytes(f, mask, e, 0), n);
	EXPECT_EQ(3 + SNAP_RECORD_HEAD_BYTES + GroupBytesFor(f, mask, e), n);
	DWORD got = 0;
	ASSERT_EQ(2, ReadRecordMask(rec[0], rec + 1, n - 1, ZSNAP_VERSION, got));
	EXPECT_EQ((DWORD)SNAPGRP_HEAD, got & SNAPGRP_HEAD);
	EXPECT_EQ(17, (int)Read16(rec + 3));
	EXPECT_EQ(5, (int)rec[5]);
	EXPECT_TRUE(CarriesHead(mask, e));
	EXPECT_EQ(SNAPMASK_UNKNOWN, ReadRecordMask(rec[0], rec + 1, n - 1, ZSNAP_VERSION_HEAD - 1,
		got)) << "no older writer set it";
	const unsigned int m = WriteRecordBody(rec, f, SNAPGRP_POS, 0, e);
	EXPECT_EQ(1 + GroupBytesFor(f, SNAPGRP_POS, e), m) << "off an APPEAR, none";
	EXPECT_FALSE(CarriesHead(SNAPGRP_POS, e));
	e.headAge = 0;
	EXPECT_EQ(1 + GroupBytesFor(f, mask, e), WriteRecordBody(rec, f, mask, 0, e))
		<< "on time or on the head, none";
}

// [Doruk-Aksoy] An APPEAR of an actor with timing carries its phase and carry in the third mask byte's bit 7 after the head, which no other record and no stream before v54 carries.
TEST(SnapshotFormat, AnAppearCarriesItsPhaseAndCarryAfterTheHeadAndNoOtherRecordDoes)
{
	const SnapFrame& f = FORMATTEST_NARROW;
	SnapEntityState e;
	memset(&e, 0, sizeof(e));
	e.qstate = 21;
	e.qtics = 3;
	e.headQState = 17;
	e.headAge = 5;
	e.subPhase = 4 + 1;
	e.subCarry = 0xC0;
	BYTE rec[SNAP_MAX_RECORD_BYTES];
	const DWORD mask = SNAPGRP_POS | SNAPGRP_APPEAR;
	const unsigned int n = WriteRecordBody(rec, f, mask, 0, e);
	EXPECT_EQ(RecordBodyBytes(f, mask, e, 0), n);
	EXPECT_EQ(3 + SNAP_RECORD_HEAD_BYTES + SNAP_RECORD_SUBTIC_BYTES + GroupBytesFor(f, mask, e), n);
	DWORD got = 0;
	ASSERT_EQ(2, ReadRecordMask(rec[0], rec + 1, n - 1, ZSNAP_VERSION, got));
	EXPECT_EQ((DWORD)SNAPGRP_SUBTIC, got & SNAPGRP_SUBTIC);
	EXPECT_EQ(4, (int)rec[3 + SNAP_RECORD_HEAD_BYTES]) << "the phase itself on the wire";
	EXPECT_EQ(0xC0, (int)rec[4 + SNAP_RECORD_HEAD_BYTES]);
	SnapEntityState r;
	memset(&r, 0, sizeof(r));
	ReadRecordSubTic(rec + 3 + SNAP_RECORD_HEAD_BYTES, r);
	EXPECT_EQ(5, (int)r.subPhase);
	EXPECT_EQ(0xC0, (int)r.subCarry);
	EXPECT_TRUE(CarriesSubTic(mask, e));
	EXPECT_EQ(SNAPMASK_UNKNOWN, ReadRecordMask(rec[0], rec + 1, n - 1, ZSNAP_VERSION_SUBTIC - 1,
		got)) << "no older writer set it";
	EXPECT_EQ(1 + GroupBytesFor(f, SNAPGRP_POS, e), WriteRecordBody(rec, f, SNAPGRP_POS, 0, e))
		<< "off an APPEAR, none";
	EXPECT_FALSE(CarriesSubTic(SNAPGRP_POS, e));
	// [Doruk-Aksoy] Past the turns of a head that tells a Death's way.
	e.headAge = 5 | SNAP_HEAD_WAY;
	e.wayTurns = 0x0203;
	const unsigned int w = WriteRecordBody(rec, f, mask, 0, e);
	EXPECT_EQ(n + SNAP_RECORD_WAY_BYTES, w);
	EXPECT_EQ(RecordBodyBytes(f, mask, e, 0), w);
	const unsigned int head = ReadHead(rec + 3, w - 3, ZSNAP_VERSION, r);
	EXPECT_EQ(0x0203, (int)r.wayTurns);
	memset(&r, 0, sizeof(r));
	ReadRecordSubTic(rec + 3 + head, r);
	EXPECT_EQ(5, (int)r.subPhase);
	EXPECT_EQ(0xC0, (int)r.subCarry);
	e.headAge = 0;
	const unsigned int m = WriteRecordBody(rec, f, mask, 0, e);
	EXPECT_EQ(3 + SNAP_RECORD_SUBTIC_BYTES + GroupBytesFor(f, mask, e), m) << "without a head";
	EXPECT_EQ(4, (int)rec[3]);
	e.subPhase = 0;
	EXPECT_EQ(1 + GroupBytesFor(f, mask, e), WriteRecordBody(rec, f, mask, 0, e))
		<< "an actor without timing, none";
	EXPECT_FALSE(CarriesSubTic(mask, e));
}

// [Kaori-Chani] A branch past its chain's head goes as SNAPEV_BRANCHHEAD, an age byte after the tic
// and the head last, and every other branch reads back none (v45).
TEST(SnapshotFormat, ABranchPastItsHeadCarriesTheHeadLast)
{
	const SnapFrame& f = FORMATTEST_NARROW;
	SnapEntityState e, r;
	memset(&e, 0, sizeof(e));
	e.qstate = 21;
	e.qtics = 2;
	e.headQState = 17;
	e.headAge = 6;
	BYTE buf[SNAP_MAX_EVENT_BYTES];
	EXPECT_EQ((unsigned int)(SNAP_EVENT_MASK_BYTES + SNAP_EVBYTES_BRANCHHEAD),
		WriteEventBody(buf, f, SNAPEV_BRANCH, e, 560));
	EXPECT_EQ(SNAPGRP_EVENT | SNAPEV_BRANCHHEAD, (int)buf[0]);
	EXPECT_EQ((unsigned int)SNAP_EVBYTES_BRANCHHEAD, EventBytes(f, buf[0]));
	memset(&r, 0, sizeof(r));
	EXPECT_EQ(560, (int)ReadEvent(buf + SNAP_EVENT_MASK_BYTES, f, buf[0], r));
	EXPECT_EQ(0, (int)r.appearAge) << "on time, its age byte 0";
	EXPECT_EQ(21, (int)r.qstate);
	EXPECT_EQ(2, (int)r.qtics);
	EXPECT_EQ(17, (int)r.headQState);
	EXPECT_EQ(6, (int)r.headAge);
	EXPECT_TRUE(EventIsBranch(SNAPEV_BRANCHHEAD));
	e.headAge = 0;
	e.appearAge = 3;
	WriteEventBody(buf, f, SNAPEV_BRANCH, e, 561);
	EXPECT_EQ(SNAPGRP_EVENT | SNAPEV_BRANCHAGED, (int)buf[0]);
	memset(&r, 0xFF, sizeof(r));
	ReadEvent(buf + SNAP_EVENT_MASK_BYTES, f, buf[0], r);
	EXPECT_EQ(0, (int)r.headAge);
	EXPECT_EQ(SNAP_STATE_UNKNOWN, (int)r.headQState);
}

// [Kaori-Chani] A death's branch is one type whatever it carries, its bytes a headed branch's, its
// head none where the age says so (v52).
TEST(SnapshotFormat, ADeathsBranchSaysItIsOneWithOrWithoutAHead)
{
	const SnapFrame& f = FORMATTEST_NARROW;
	SnapEntityState e, r;
	memset(&e, 0, sizeof(e));
	e.qstate = 21;
	e.qtics = 8;
	e.headQState = 17;
	BYTE buf[SNAP_MAX_EVENT_BYTES];
	for (int age = 0; age < 3; age += 2)
	{
		e.headAge = (BYTE)age;
		e.appearAge = (BYTE)age;
		EXPECT_EQ((unsigned int)(SNAP_EVENT_MASK_BYTES + SNAP_EVBYTES_BRANCHDIED),
			WriteEventBody(buf, f, SNAPEV_BRANCHDIED, e, 570));
		EXPECT_EQ(SNAPGRP_EVENT | SNAPEV_BRANCHDIED, (int)buf[0]);
		EXPECT_EQ((unsigned int)SNAP_EVBYTES_BRANCHDIED, EventBytes(f, buf[0]));
		memset(&r, 0xAA, sizeof(r));
		EXPECT_EQ(570, (int)ReadEvent(buf + SNAP_EVENT_MASK_BYTES, f, buf[0], r));
		EXPECT_EQ(21, (int)r.qstate);
		EXPECT_EQ(8, (int)r.qtics);
		EXPECT_EQ(age, (int)r.appearAge);
		EXPECT_EQ(age, (int)r.headAge);
		EXPECT_EQ(age ? 17 : SNAP_STATE_UNKNOWN, (int)r.headQState);
	}
	EXPECT_TRUE(EventIsBranch(SNAPEV_BRANCHDIED));
}

// [Doruk-Aksoy] A head that tells a Death's way carries its turns after its age in a record and in an event of its own type, 2 bytes more, and any other head costs what it did.
TEST(SnapshotFormat, AHeadThatTellsADeathsWayCarriesItsTurnsLast)
{
	const SnapFrame& f = FORMATTEST_NARROW;
	SnapEntityState e, r;
	memset(&e, 0, sizeof(e));
	e.qstate = 21;
	e.qtics = 3;
	e.headQState = 17;
	e.headAge = 5 | SNAP_HEAD_WAY;
	e.wayTurns = 0x0203;
	BYTE rec[SNAP_MAX_RECORD_BYTES];
	const DWORD mask = SNAPGRP_POS | SNAPGRP_APPEAR;
	const unsigned int n = WriteRecordBody(rec, f, mask, 0, e);
	EXPECT_EQ(RecordBodyBytes(f, mask, e, 0), n);
	EXPECT_EQ(3u + SNAP_RECORD_HEAD_BYTES + SNAP_RECORD_WAY_BYTES + GroupBytesFor(f, mask, e), n);
	memset(&r, 0xAA, sizeof(r));
	EXPECT_EQ(5u, ReadHead(rec + 3, 5, ZSNAP_VERSION, r));
	EXPECT_EQ(17, (int)r.headQState);
	EXPECT_EQ(5 | SNAP_HEAD_WAY, (int)r.headAge);
	EXPECT_EQ(0x0203, (int)r.wayTurns);
	EXPECT_EQ(0u, ReadHead(rec + 3, 4, ZSNAP_VERSION, r)) << "the turns cut off";
	EXPECT_EQ(0u, ReadHead(rec + 3, 2, ZSNAP_VERSION, r));
	EXPECT_EQ(3u, ReadHead(rec + 3, 5, ZSNAP_VERSION_WAY - 1, r)) << "no older writer sent any";
	EXPECT_EQ(0, (int)r.wayTurns);
	EXPECT_EQ(4, HeadAgeTics(e.headAge, ZSNAP_VERSION));

	BYTE buf[SNAP_MAX_EVENT_BYTES];
	const BYTE types[2] = { SNAPEV_BRANCH, SNAPEV_BRANCHDIED };
	for (unsigned int k = 0; k < 2; ++k)
	{
		EXPECT_EQ((unsigned int)(SNAP_EVENT_MASK_BYTES + SNAP_EVBYTES_BRANCHWAY),
			WriteEventBody(buf, f, types[k], e, 580));
		EXPECT_EQ(SNAPGRP_EVENT | SNAPEV_BRANCHWAY, (int)buf[0]);
		EXPECT_EQ((unsigned int)SNAP_EVBYTES_BRANCHWAY, EventBytes(f, buf[0]));
		memset(&r, 0xAA, sizeof(r));
		EXPECT_EQ(580, (int)ReadEvent(buf + SNAP_EVENT_MASK_BYTES, f, buf[0], r));
		EXPECT_EQ(17, (int)r.headQState);
		EXPECT_EQ(5 | SNAP_HEAD_WAY, (int)r.headAge);
		EXPECT_EQ(0x0203, (int)r.wayTurns);
	}
	EXPECT_TRUE(EventIsBranch(SNAPEV_BRANCHWAY));
	EXPECT_TRUE(EventIsDeath(SNAPEV_BRANCHWAY));
	EXPECT_TRUE(EventIsDeath(SNAPEV_BRANCHDIED));
	EXPECT_FALSE(EventIsDeath(SNAPEV_BRANCH));

	e.headAge = 5;
	EXPECT_EQ(3u + SNAP_RECORD_HEAD_BYTES + GroupBytesFor(f, mask, e), WriteRecordBody(rec, f, mask, 0, e));
	WriteEventBody(buf, f, SNAPEV_BRANCHDIED, e, 581);
	EXPECT_EQ(SNAPGRP_EVENT | SNAPEV_BRANCHDIED, (int)buf[0]);
	memset(&r, 0xAA, sizeof(r));
	ReadEvent(buf + SNAP_EVENT_MASK_BYTES, f, buf[0], r);
	EXPECT_EQ(5, (int)r.headAge);
	EXPECT_EQ(0, (int)r.wayTurns);
}

// [Kaori-Chani] A head's age byte from v47 is its tics since plus one, so 1 is a head left on its
// own tic, and before v47 the tics since, 0 being none in both.
TEST(SnapshotFormat, AHeadsAgeByteCountsItsOwnTicFromV47)
{
	EXPECT_EQ(0, HeadAgeTics(1, ZSNAP_VERSION_HEADTIC));
	EXPECT_EQ(5, HeadAgeTics(6, ZSNAP_VERSION));
	EXPECT_EQ(0, HeadAgeTics(0, ZSNAP_VERSION)) << "none";
	EXPECT_EQ(5, HeadAgeTics(5, ZSNAP_VERSION_HEADTIC - 1)) << "v46's tics since";
	EXPECT_EQ(0, HeadAgeTics(0, ZSNAP_VERSION_HEAD)) << "v45's none";
}
