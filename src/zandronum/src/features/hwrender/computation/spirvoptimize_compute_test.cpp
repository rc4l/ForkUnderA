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

// [Doruk-Aksoy] OpenGL and Direct3D, whose SPIR-V is translated to text their own compilers optimize, never optimize, whatever the setting.
TEST(SpirvOptimize, TranslatedDevicesIgnoreTheSetting)
{
	for (const SpirvDevice device : { SpirvDevice::OpenGL, SpirvDevice::Direct3D })
	{
		EXPECT_FALSE(ComputeOptimizeSpirv(1, device));
		EXPECT_FALSE(ComputeOptimizeSpirv(0, device));
		EXPECT_FALSE(ComputeOptimizeSpirv(-1, device));
	}
}
