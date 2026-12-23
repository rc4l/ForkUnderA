// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/jobs/computation/cpumask_compute.h"

#include <gtest/gtest.h>

using zx::jobs::ComputeCpuMask;

// [Doruk-Aksoy] A mask reads as hex, with or without its prefix, in either case.
TEST(CpuMask, AHexMaskReadsAsItsBits)
{
	EXPECT_EQ(0x3u, ComputeCpuMask("3"));
	EXPECT_EQ(0xFF00u, ComputeCpuMask("0xff00"));
	EXPECT_EQ(0xABCDEFu, ComputeCpuMask("0XabCDef"));
	EXPECT_EQ(0x0123456789ABCDEFull, ComputeCpuMask("0123456789abcdef")) << "sixteen digits fill the mask";
}

// [Doruk-Aksoy] Anything but a mask leaves the thread where the system puts it.
TEST(CpuMask, AnythingButAMaskIsNone)
{
	EXPECT_EQ(0u, ComputeCpuMask(nullptr));
	EXPECT_EQ(0u, ComputeCpuMask(""));
	EXPECT_EQ(0u, ComputeCpuMask("0x"));
	EXPECT_EQ(0u, ComputeCpuMask("12g4")) << "a stray letter";
	EXPECT_EQ(0u, ComputeCpuMask("-1"));
	EXPECT_EQ(0u, ComputeCpuMask("10000000000000000")) << "seventeen digits overflow";
	EXPECT_EQ(0u, ComputeCpuMask("0")) << "no CPU at all";
}
