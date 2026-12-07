// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>

#include "features/decorate-uzdoom/computation/exactvalue_compute.h"

using namespace zx::decorateuzdoom;

namespace {

// [Doruk-Aksoy] A BAM step and a fixed-point step in degrees and units, and a value as the engine holds it once written.
const double kBamStep = 90. / 1073741824., kFixedStep = 1. / 65536.;
double AsBam(double degrees) { return std::round(degrees / kBamStep) * kBamStep; }
double AsFixed(double units) { return std::round(units / kFixedStep) * kFixedStep; }

}

TEST(ShortestDecimal, WhatWasWrittenComesBackFromTheEnginesUnit)
{
	EXPECT_NE(10., AsBam(10));
	EXPECT_EQ(10., ComputeShortestDecimal(AsBam(10), kBamStep));
	EXPECT_EQ(12.345, ComputeShortestDecimal(AsBam(12.345), kBamStep));
	EXPECT_EQ(-10., ComputeShortestDecimal(AsBam(-10), kBamStep));
	EXPECT_EQ(0.3, ComputeShortestDecimal(AsFixed(0.3), kFixedStep));
	EXPECT_EQ(1.1, ComputeShortestDecimal(AsFixed(1.1), kFixedStep));
	EXPECT_EQ(5., ComputeShortestDecimal(5., 1e-9));
}

TEST(ShortestDecimal, AValueWithNoShortDecimalNearIsKept)
{
	EXPECT_EQ(0.123456789123, ComputeShortestDecimal(0.123456789123, 1e-12));
}

TEST(ExactKept, AnAngleAWholeTurnApartIsKeptAndAClampIsNot)
{
	EXPECT_TRUE(ComputeExactKept(-10, AsBam(350), kBamStep, true));
	EXPECT_TRUE(ComputeExactKept(370, AsBam(10), kBamStep, true));
	EXPECT_TRUE(ComputeExactKept(10, AsBam(10), kBamStep, true));
	EXPECT_FALSE(ComputeExactKept(-120, AsBam(-89), kBamStep, true));
	EXPECT_TRUE(ComputeExactKept(0.3, AsFixed(0.3), kFixedStep, false));
	EXPECT_FALSE(ComputeExactKept(1.5, 1, kFixedStep, false));
	EXPECT_FALSE(ComputeExactKept(360.5, 0.5 - 360, kFixedStep, false));
}

TEST(ExactRead, TheWrittenValueWhileItsBitsStand)
{
	const ExactValue written = { 42, -10, true };
	EXPECT_EQ(-10., ComputeExactRead(written, 42, 350));
	EXPECT_EQ(350., ComputeExactRead(written, 43, 350));
	const ExactValue never = { 42, -10, false };
	EXPECT_EQ(350., ComputeExactRead(never, 42, 350));
}
