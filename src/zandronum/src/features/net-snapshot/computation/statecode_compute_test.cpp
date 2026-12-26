// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Doruk-Aksoy
//
// Filename: statecode_compute_test.cpp
//
// Description: Tests for statecode_compute: class codes keep their packing,
// and a DeHackEd frame no class in the chain owns still reaches a client.
//
//-----------------------------------------------------------------------------

#include "statecode_compute.h"
#include <gtest/gtest.h>

using namespace zx::netsnapshot;

TEST(StateCodeCompute, ClassCodesKeepTheRecordsPacking)
{
	EXPECT_EQ(6u, ComputeStateCodeMaxDepth(kQStateLayout));
	EXPECT_EQ(14u, ComputeStateCodeMaxDepth(kCosStateLayout));
	EXPECT_EQ(0, ComputeStateCodeForClass(kQStateLayout, 0, 0));
	EXPECT_EQ((2 << 13) | 5, ComputeStateCodeForClass(kQStateLayout, 2, 5));
	EXPECT_EQ((6 << 13) | 0x1FFF, ComputeStateCodeForClass(kQStateLayout, 6, 0x1FFF));
	EXPECT_EQ(0x3005, ComputeStateCodeForClass(kCosStateLayout, 3, 5));
}

TEST(StateCodeCompute, AClassCodePastTheLayoutIsRefused)
{
	EXPECT_EQ(-1, ComputeStateCodeForClass(kQStateLayout, 7, 0));
	EXPECT_EQ(-1, ComputeStateCodeForClass(kQStateLayout, 0, 0x2000));
	EXPECT_EQ(-1, ComputeStateCodeForClass(kQStateLayout, 0, -1));
	EXPECT_EQ(-1, ComputeStateCodeForClass(kCosStateLayout, 15, 0));
	EXPECT_EQ(-1, ComputeStateCodeForClass(kCosStateLayout, 0, 0x1000));
}

namespace {

// [MGOOOOOO] A class of a made-up chain, and the walk up it with the state a code is asked for.
struct ChainClass
{
	const ChainClass *parent;
	long states;
};

struct ChainOps
{
	const ChainClass *owner;
	long at;
	const ChainClass *Parent(const ChainClass *c) const { return c->parent; }
	long States(const ChainClass *c) const { return c->states; }
	long Offset(const ChainClass *c) const { return (c == owner) ? at : -1; }
};

// [MGOOOOOO] The code of the owner's state `at`, seen from `type`.
int ChainCode(const StateCodeLayout &layout, const ChainClass *type, const ChainClass *owner, long at)
{
	return ComputeStateCodeForChain(layout, type, ChainOps{owner, at});
}

// [MGOOOOOO] Whether the owner's state `at` comes back from its code as the same class and place.
bool ChainRoundTrips(const StateCodeLayout &layout, const ChainClass *type, const ChainClass *owner, long at)
{
	const int code = ChainCode(layout, type, owner, at);
	long offset = -1;
	return code >= 0 && ComputeStateCodeOwner(layout, type, (unsigned int)code, ChainOps{nullptr, 0}, &offset) == owner && offset == at;
}

} // namespace

// [MGOOOOOO] A class down to the deepest named depth keeps the code it always had, whatever its ancestors own.
TEST(StateCodeCompute, ANamedDepthKeepsItsCode)
{
	ChainClass chain[8];
	for (int i = 0; i < 8; ++i)
		chain[i] = {i < 7 ? &chain[i + 1] : nullptr, 10 + i};
	EXPECT_EQ(9, ChainCode(kQStateLayout, &chain[0], &chain[0], 9));
	EXPECT_EQ((2 << 13) | 5, ChainCode(kQStateLayout, &chain[0], &chain[2], 5));
	EXPECT_EQ((6 << 13) | 15, ChainCode(kQStateLayout, &chain[0], &chain[6], 15));
	EXPECT_EQ(0x7003, ChainCode(kCosStateLayout, &chain[0], &chain[7], 3));
	for (int i = 0; i < 8; ++i)
		EXPECT_TRUE(ChainRoundTrips(kQStateLayout, &chain[0], &chain[i], 9 + i)) << i;
}

// [MGOOOOOO] MM8BDM's classes stand on 100 empty slots, with the pain every class shares above them: 8 classes own states, up to 110 parents away.
TEST(StateCodeCompute, SharedStatesFarUpTheChainRoundTrip)
{
	ChainClass chain[112];
	for (int i = 0; i < 112; ++i)
		chain[i] = {i < 111 ? &chain[i + 1] : nullptr, i == 0 ? 28 : i == 4 ? 168 : i >= 106 ? 74 * (i - 105) : 0};
	for (const auto &layout : {kQStateLayout, kCosStateLayout})
	{
		EXPECT_TRUE(ChainRoundTrips(layout, &chain[0], &chain[4], 167));
		for (int i = 106; i < 112; ++i)
		{
			EXPECT_TRUE(ChainRoundTrips(layout, &chain[0], &chain[i], 0)) << i;
			EXPECT_TRUE(ChainRoundTrips(layout, &chain[0], &chain[i], chain[i].states - 1)) << i;
		}
	}
	EXPECT_EQ((6 << 13) | (74 + 148 + 3), ChainCode(kQStateLayout, &chain[0], &chain[108], 3));
}

// [MGOOOOOO] The run stops where the offset is full, a state no class owns has no code, and a code past the chain's end or a shallow class's states names nothing.
TEST(StateCodeCompute, AChainCodeOutOfReachIsRefused)
{
	ChainClass chain[9];
	for (int i = 0; i < 9; ++i)
		chain[i] = {i < 8 ? &chain[i + 1] : nullptr, i == 6 ? 0x1FFF : 4};
	EXPECT_EQ((6 << 13) | 0x1FFF, ChainCode(kQStateLayout, &chain[0], &chain[7], 0));
	EXPECT_EQ(-1, ChainCode(kQStateLayout, &chain[0], &chain[7], 1));
	EXPECT_EQ(-1, ChainCode(kQStateLayout, &chain[0], nullptr, 0));
	EXPECT_EQ(-1, ChainCode(kQStateLayout, nullptr, nullptr, 0));
	long offset = 77;
	const ChainOps none{nullptr, 0};
	EXPECT_EQ(nullptr, ComputeStateCodeOwner(kQStateLayout, &chain[0], (3 << 13) | 4, none, &offset));
	EXPECT_EQ(nullptr, ComputeStateCodeOwner(kQStateLayout, &chain[7], (2 << 13) | 0, none, &offset));
	EXPECT_EQ(nullptr, ComputeStateCodeOwner(kQStateLayout, &chain[2], (6 << 13) | 4, none, &offset));
	EXPECT_EQ(77, offset);
}

// [Doruk-Aksoy] Legacy of Rust's Ghoul dies in DSDHacked pool frames (1100 to 1566), which its class does not own.
TEST(StateCodeCompute, ALegacyOfRustDeathFrameRoundTrips)
{
	const int code = ComputeStateCodeForDehFrame(kQStateLayout, 1566);
	ASSERT_NE(-1, code);
	EXPECT_NE(0xFFFF, code);
	int frame = -1;
	ASSERT_TRUE(ComputeStateCodeDehFrame(kQStateLayout, (unsigned int)code, &frame));
	EXPECT_EQ(1566, frame);

	const int cos = ComputeStateCodeForDehFrame(kCosStateLayout, 1100);
	ASSERT_NE(-1, cos);
	ASSERT_TRUE(ComputeStateCodeDehFrame(kCosStateLayout, (unsigned int)cos, &frame));
	EXPECT_EQ(1100, frame);
}

TEST(StateCodeCompute, TheLowestAndHighestFramesFit)
{
	int frame = -1;
	ASSERT_TRUE(ComputeStateCodeDehFrame(kQStateLayout, (unsigned int)ComputeStateCodeForDehFrame(kQStateLayout, 0), &frame));
	EXPECT_EQ(0, frame);
	ASSERT_TRUE(ComputeStateCodeDehFrame(kQStateLayout, (unsigned int)ComputeStateCodeForDehFrame(kQStateLayout, 0x1FFE), &frame));
	EXPECT_EQ(0x1FFE, frame);
	EXPECT_EQ(0xFFFE, ComputeStateCodeForDehFrame(kQStateLayout, 0x1FFE));
}

// [Doruk-Aksoy] A frame that would pack to the unknown marker, past the layout or unnumbered stays unsent.
TEST(StateCodeCompute, AFrameOutsideTheLayoutIsNotEncoded)
{
	EXPECT_EQ(-1, ComputeStateCodeForDehFrame(kQStateLayout, 0x1FFF));
	EXPECT_EQ(-1, ComputeStateCodeForDehFrame(kQStateLayout, 16000));
	EXPECT_EQ(-1, ComputeStateCodeForDehFrame(kQStateLayout, -1));
	EXPECT_EQ(-1, ComputeStateCodeForDehFrame(kCosStateLayout, 0xFFF));
}

TEST(StateCodeCompute, ClassCodesAndTheMarkerAreNotDehFrames)
{
	int frame = 42;
	EXPECT_FALSE(ComputeStateCodeDehFrame(kQStateLayout, 0xFFFF, &frame));
	EXPECT_FALSE(ComputeStateCodeDehFrame(kQStateLayout, (6 << 13) | 3, &frame));
	EXPECT_FALSE(ComputeStateCodeDehFrame(kQStateLayout, 0, &frame));
	EXPECT_FALSE(ComputeStateCodeDehFrame(kCosStateLayout, 0x3005, &frame));
	EXPECT_EQ(42, frame);
}
