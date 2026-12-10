// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include <gtest/gtest.h>
#include "features/zscript/computation/savefields_compute.h"

using zs::ComputeFieldSignature;
using zs::ComputeFieldSignatureSeed;

TEST(FieldSignature, IsTheFnv1aHashOfItsText)
{
	EXPECT_EQ(ComputeFieldSignature(ComputeFieldSignatureSeed, ""), 2166136261u);
	EXPECT_EQ(ComputeFieldSignature(ComputeFieldSignatureSeed, "a"), 0xe40c292cu);
	EXPECT_EQ(ComputeFieldSignature(ComputeFieldSignature(ComputeFieldSignatureSeed, "fo"), "o"), ComputeFieldSignature(ComputeFieldSignatureSeed, "foo"));
}

TEST(FieldSignature, ChangesWithAFieldsNameOrOrder)
{
	const uint32_t ab = ComputeFieldSignature(ComputeFieldSignature(ComputeFieldSignatureSeed, "a;"), "b;");
	EXPECT_NE(ab, ComputeFieldSignature(ComputeFieldSignature(ComputeFieldSignatureSeed, "b;"), "a;"));
	EXPECT_NE(ab, ComputeFieldSignature(ComputeFieldSignature(ComputeFieldSignatureSeed, "a;"), "c;"));
}
