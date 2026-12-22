// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/hwrender/computation/texflags_compute.h"

#include <gtest/gtest.h>

using namespace zx::hwrender;

namespace {

PieceTexInputs None()
{
	PieceTexInputs in = { false, false, false, false, false, false, false, 0, false, 0, false, false, false, 0 };
	return in;
}

} // namespace

// [Doruk-Aksoy] The view fog's style in the bits each kind of piece has free, read back as the shaders read it; a level surface is never white.
TEST(TexFlags, FogStyleBitsRoundTrip)
{
	PieceTexInputs in = None();
	EXPECT_EQ(0, ComputeTexFlagsFogStyle(ComputePieceTexFlags(in)));
	in.fogStyle = 1;
	EXPECT_EQ(16384u, ComputePieceTexFlags(in));
	EXPECT_EQ(1, ComputeTexFlagsFogStyle(ComputePieceTexFlags(in)));
	in.fogStyle = 2;
	EXPECT_EQ(65536u, ComputePieceTexFlags(in));
	EXPECT_EQ(2, ComputeTexFlagsFogStyle(ComputePieceTexFlags(in)));
	in.fogStyle = 3;
	EXPECT_EQ(16384u | 65536u, ComputePieceTexFlags(in));
	EXPECT_EQ(3, ComputeTexFlagsFogStyle(ComputePieceTexFlags(in)));
	// [Doruk-Aksoy] A level surface is never multiplied or fuzzy, so those leave it plain.
	in.level = true;
	EXPECT_EQ(8u, ComputePieceTexFlags(in));
	EXPECT_EQ(0, ComputeTexFlagsFogStyle(ComputePieceTexFlags(in)));
	in.fogStyle = 2;
	EXPECT_EQ(8u, ComputePieceTexFlags(in));
	in.fogStyle = 1;
	EXPECT_EQ(8u | 65536u, ComputePieceTexFlags(in));
	EXPECT_EQ(1, ComputeTexFlagsFogStyle(ComputePieceTexFlags(in)));
	// [Doruk-Aksoy] A level surface's bit 14 refuses marks, and is no fog style.
	in.fogStyle = 0; in.noMarks = true;
	EXPECT_EQ(0, ComputeTexFlagsFogStyle(ComputePieceTexFlags(in)));
}

// [rc4l] The values the scene shaders test, pinned, since a flag moved on one side alone draws wrong with no error.
TEST(TexFlags, EachFlagIsTheBitTheShadersTest)
{
	EXPECT_EQ(0u, ComputePieceTexFlags(None()));
	PieceTexInputs in = None(); in.stencil = true; EXPECT_EQ(1u, ComputePieceTexFlags(in));
	in = None(); in.alphaTest = true; EXPECT_EQ(2u, ComputePieceTexFlags(in));
	in = None(); in.hud = true; EXPECT_EQ(4u, ComputePieceTexFlags(in));
	in = None(); in.level = true; EXPECT_EQ(8u, ComputePieceTexFlags(in));
	in = None(); in.inverse = true; EXPECT_EQ(16u, ComputePieceTexFlags(in));
	in = None(); in.colorBlend = true; EXPECT_EQ(32u, ComputePieceTexFlags(in));
	in = None(); in.fogLayer = true; EXPECT_EQ(64u, ComputePieceTexFlags(in));
	in = None(); in.fogBoundary = true; EXPECT_EQ(1024u, ComputePieceTexFlags(in));
	in = None(); in.fogPass = true; EXPECT_EQ(8192u, ComputePieceTexFlags(in));
	in = None(); in.noMarks = true; EXPECT_EQ(16384u, ComputePieceTexFlags(in));
	in = None(); in.additive = true; EXPECT_EQ(32768u, ComputePieceTexFlags(in));
}

// [Doruk-Aksoy] Bit 15 is additive only on a dynamic piece, since on a level surface it marks one lit from the sector light table.
TEST(TexFlags, AdditiveIsLeftOffALevelSurface)
{
	PieceTexInputs in = None();
	in.additive = true; in.level = true;
	EXPECT_EQ(8u, ComputePieceTexFlags(in));
}

// [rc4l] The fuzz shader and the culled faces each read back from their own bits, and a value too big for its field cannot spill into the next.
TEST(TexFlags, FuzzAndCullKeepToTheirOwnBits)
{
	PieceTexInputs in = None();
	in.fuzz = 7; in.cullFace = 2; in.level = true;
	const unsigned f = ComputePieceTexFlags(in);
	EXPECT_EQ(7u, (f >> 7) & 7);
	EXPECT_EQ(2u, (f >> 11) & 3);
	EXPECT_EQ(8u, f & 8);
	in = None(); in.fuzz = 9; in.cullFace = 5;
	EXPECT_EQ((1u << 7) | (1u << 11), ComputePieceTexFlags(in));
}
