// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
#include "gtest/gtest.h"
#include "features/zscript/computation/fusion_compute.h"

using zs::ComputeFuseCode;
using zs::ComputeUnfusedOp;
using zs::FusedPair;

namespace {

// [rc4l] P is a parameter, C a call, L a load, X anything else; PP and PC are P fused with a P or a C.
enum { X = 1, P, C, L, PP, PC };
const FusedPair Pairs[] = { { P, P, PP }, { P, C, PC } };

std::vector<uint8_t> Fused(std::vector<uint8_t> ops)
{
	ComputeFuseCode(ops, Pairs, 2);
	return ops;
}

} // namespace

TEST(Fusion, EachFirstOfAPairIsFusedAndItsSecondKeepsItsOwnOpcode)
{
	EXPECT_EQ(Fused({ P, C }), std::vector<uint8_t>({ PC, C }));
	EXPECT_EQ(Fused({ X, P, X }), std::vector<uint8_t>({ X, P, X }));
	EXPECT_EQ(Fused({ P }), std::vector<uint8_t>({ P }));
	EXPECT_TRUE(Fused({}).empty());
}

TEST(Fusion, ARunOfParametersFusesEachIntoTheNextAndTheLastIntoTheCall)
{
	EXPECT_EQ(Fused({ P, P, P, C, L }), std::vector<uint8_t>({ PP, PP, PC, C, L }));
}

TEST(Fusion, AFusedOpcodeStartsWithItsFirst)
{
	EXPECT_EQ(ComputeUnfusedOp(PP, Pairs, 2), P);
	EXPECT_EQ(ComputeUnfusedOp(PC, Pairs, 2), P);
	EXPECT_EQ(ComputeUnfusedOp(L, Pairs, 2), L);
}
