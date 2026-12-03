// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include "features/hwrender/computation/spirvoptimize_compute.h"

using namespace zx::hwrender;

// [Doruk-Aksoy] The default leaves Vulkan's SPIR-V as glslang made it and optimizes WebGPU's.
TEST(SpirvOptimize, TheDefaultOptimizesOnlyWebGPU)
{
	EXPECT_FALSE(ComputeOptimizeSpirv(-1, SpirvDevice::Vulkan));
	EXPECT_TRUE(ComputeOptimizeSpirv(-1, SpirvDevice::WebGPU));
	EXPECT_FALSE(ComputeOptimizeSpirv(7, SpirvDevice::Vulkan));
	EXPECT_TRUE(ComputeOptimizeSpirv(7, SpirvDevice::WebGPU));
}

// [Doruk-Aksoy] 1 and 0 hold on Vulkan and WebGPU.
TEST(SpirvOptimize, OneAndZeroHoldOnVulkanAndWebGPU)
{
	EXPECT_TRUE(ComputeOptimizeSpirv(1, SpirvDevice::Vulkan));
	EXPECT_TRUE(ComputeOptimizeSpirv(1, SpirvDevice::WebGPU));
	EXPECT_FALSE(ComputeOptimizeSpirv(0, SpirvDevice::Vulkan));
	EXPECT_FALSE(ComputeOptimizeSpirv(0, SpirvDevice::WebGPU));
}

// [Doruk-Aksoy] OpenGL never optimizes, whatever the setting.
TEST(SpirvOptimize, OpenGLIgnoresTheSetting)
{
	EXPECT_FALSE(ComputeOptimizeSpirv(1, SpirvDevice::OpenGL));
	EXPECT_FALSE(ComputeOptimizeSpirv(0, SpirvDevice::OpenGL));
	EXPECT_FALSE(ComputeOptimizeSpirv(-1, SpirvDevice::OpenGL));
}
