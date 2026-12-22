// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include "features/materials/computation/hirestex_compute.h"

using namespace zx::materials;

// [Doruk-Aksoy] A pattern's folder is everything between the program folder's %s and the last slash.
TEST(HiresTex, FolderIsThePatternsPathWithoutItsName)
{
	EXPECT_EQ("textures/doom/doom2", ComputeHiresFolder("%stextures/doom/doom2/%s-ck.%s"));
	EXPECT_EQ("textures/doom", ComputeHiresFolder("%stextures/doom/flat-%s.%s"));
	EXPECT_EQ("flats", ComputeHiresFolder("%sflats/%s.%s"));
	EXPECT_EQ("data/jdoom/textures", ComputeHiresFolder("data/jdoom/textures/%s.%s"));
	EXPECT_EQ("", ComputeHiresFolder("%s%s.%s"));
}
