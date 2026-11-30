// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/models/computation/modelnormal_compute.h"

#include <gtest/gtest.h>

using namespace zx::models;

// [Doruk-Aksoy] UZDoom's bits: x lowest, then y, then z, each two's complement in ten bits.
TEST(ModelNormal, PacksAsUZDoomsSetNormal)
{
	EXPECT_EQ(0u, ComputePackNormal(0.f, 0.f, 0.f));
	EXPECT_EQ(511u, ComputePackNormal(1.f, 0.f, 0.f));
	EXPECT_EQ(511u << 10, ComputePackNormal(0.f, 1.f, 0.f));
	EXPECT_EQ(511u << 20, ComputePackNormal(0.f, 0.f, 1.f));
	EXPECT_EQ(512u, ComputePackNormal(-1.f, 0.f, 0.f));
	EXPECT_EQ(768u << 10, ComputePackNormal(0.f, -0.5f, 0.f));
}

// [Doruk-Aksoy] A normal longer than one, as OBJ's computed ones are, saturates per component.
TEST(ModelNormal, SaturatesEachComponent)
{
	EXPECT_EQ(ComputePackNormal(1.f, -1.f, 0.f), ComputePackNormal(40.f, -40.f, 0.f));
}

TEST(ModelNormal, UnpacksAsTheGpuDoes)
{
	float n[3];
	ComputeUnpackNormal(ComputePackNormal(1.f, -1.f, 0.f), n);
	EXPECT_FLOAT_EQ(1.f, n[0]);
	EXPECT_FLOAT_EQ(-1.f, n[1]);
	EXPECT_FLOAT_EQ(0.f, n[2]);
	ComputeUnpackNormal(ComputePackNormal(0.f, 0.f, -0.5f), n);
	EXPECT_FLOAT_EQ(-256.f / 511.f, n[2]);
	// [Doruk-Aksoy] -512 reads past -1 and is held to it.
	ComputeUnpackNormal(512u, n);
	EXPECT_FLOAT_EQ(-1.f, n[0]);
}

// [Doruk-Aksoy] tab_anorms.h's up (z) lands where the positions' up does (index 1).
TEST(ModelNormal, Md2NormalTakesThePositionsAxes)
{
	const float up[3] = { 0.f, 0.f, 1.f }, side[3] = { 0.f, 1.f, 0.f };
	float out[3];
	ComputeMd2Normal(up, out);
	EXPECT_FLOAT_EQ(1.f, out[1]);
	EXPECT_FLOAT_EQ(0.f, out[2]);
	ComputeMd2Normal(side, out);
	EXPECT_FLOAT_EQ(1.f, out[2]);
	EXPECT_FLOAT_EQ(0.f, out[0]);
}
