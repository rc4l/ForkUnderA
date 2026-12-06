// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include "features/hwrender/computation/apitraits_compute.h"

using namespace zx::hwrender;

// [Doruk-Aksoy] Vulkan and WebGPU take the backend's own GLSL and need nothing done their own way.
TEST(ApiTraits, VulkanAndWebGPUTakeTheShadersAsWritten)
{
	for (const BackendApi api : { kBackendApiVulkan, kBackendApiWebGPU })
	{
		const ApiTraits t = ComputeApiTraits(api);
		EXPECT_EQ(ShaderText::Native, t.shaders);
		EXPECT_FALSE(t.rowsFromBottom);
		EXPECT_FALSE(t.bindsEachMaterial);
		EXPECT_FALSE(t.chainsTimerQueries);
		EXPECT_FALSE(t.rawStorageBuffers);
	}
	EXPECT_EQ(SpirvDevice::Vulkan, ComputeApiTraits(kBackendApiVulkan).spirv);
	EXPECT_EQ(SpirvDevice::WebGPU, ComputeApiTraits(kBackendApiWebGPU).spirv);
}

// [Doruk-Aksoy] OpenGL translates its shaders, counts rows from the bottom, binds each material and chains its timers.
TEST(ApiTraits, OpenGLDoesEachThingItsOwnWay)
{
	const ApiTraits t = ComputeApiTraits(kBackendApiOpenGL);
	EXPECT_EQ(ShaderText::TranslatedGLSL, t.shaders);
	EXPECT_EQ(SpirvDevice::OpenGL, t.spirv);
	EXPECT_TRUE(t.rowsFromBottom);
	EXPECT_TRUE(t.bindsEachMaterial);
	EXPECT_TRUE(t.chainsTimerQueries);
	EXPECT_FALSE(t.rawStorageBuffers);
}

// [Doruk-Aksoy] Both Direct3D APIs take HLSL in Vulkan's rows and raw storage buffers, and only Direct3D 11, which has no material array, binds each material.
TEST(ApiTraits, Direct3DTakesHLSLInVulkansRows)
{
	const ApiTraits d12 = ComputeApiTraits(kBackendApiD3D12), d11 = ComputeApiTraits(kBackendApiD3D11);
	EXPECT_EQ(ShaderText::TranslatedHLSL, d12.shaders);
	EXPECT_EQ(ShaderText::TranslatedHLSL, d11.shaders);
	EXPECT_EQ(SpirvDevice::Direct3D, d12.spirv);
	EXPECT_FALSE(d12.rowsFromBottom || d11.rowsFromBottom);
	EXPECT_FALSE(d12.bindsEachMaterial);
	EXPECT_TRUE(d11.bindsEachMaterial);
	EXPECT_FALSE(d12.chainsTimerQueries || d11.chainsTimerQueries);
	EXPECT_TRUE(d12.rawStorageBuffers && d11.rawStorageBuffers);
}

// [Doruk-Aksoy] Direct3D's vertex id counts from the draw's first vertex, where Vulkan's, GL's and WebGPU's count from the buffer's start.
TEST(ApiTraits, OnlyDirect3DCountsVertexIdsFromTheDrawsFirst)
{
	EXPECT_TRUE(ComputeApiTraits(kBackendApiD3D12).vertexIdFromZero);
	EXPECT_TRUE(ComputeApiTraits(kBackendApiD3D11).vertexIdFromZero);
	for (const BackendApi api : { kBackendApiVulkan, kBackendApiWebGPU, kBackendApiOpenGL })
		EXPECT_FALSE(ComputeApiTraits(api).vertexIdFromZero) << (int)api;
}

// [Doruk-Aksoy] A draw from vertex 37 starts its instances at 37 where the shader adds that back to a vertex id from 0, and at 0 elsewhere.
TEST(ApiTraits, ADrawsFirstVertexIsItsFirstInstanceOnlyWhereVertexIdsStartAtZero)
{
	EXPECT_EQ(37u, ComputeDrawFirstInstance(ComputeApiTraits(kBackendApiD3D11), 37u));
	EXPECT_EQ(37u, ComputeDrawFirstInstance(ComputeApiTraits(kBackendApiD3D12), 37u));
	EXPECT_EQ(0u, ComputeDrawFirstInstance(ComputeApiTraits(kBackendApiVulkan), 37u));
	EXPECT_EQ(0u, ComputeDrawFirstInstance(ComputeApiTraits(kBackendApiOpenGL), 37u));
}

// [Doruk-Aksoy] Only Direct3D 12 makes a level's textures on several threads, as its driver waits on each one's own allocation.
TEST(ApiTraits, OnlyDirect3D12MakesTexturesInParallel)
{
	EXPECT_TRUE(ComputeApiTraits(kBackendApiD3D12).makesTexturesInParallel);
	for (const BackendApi api : { kBackendApiVulkan, kBackendApiWebGPU, kBackendApiOpenGL, kBackendApiD3D11 })
		EXPECT_FALSE(ComputeApiTraits(api).makesTexturesInParallel) << (int)api;
}

// [Doruk-Aksoy] Only OpenGL leaves its GLDEFS programs to finish behind the frames, and only where those queue pipelines and compile asynchronously.
TEST(ApiTraits, OnlyOpenGLFinishesItsProgramsBehindTheFrames)
{
	EXPECT_TRUE(ComputeUserProgramsInBackground(ComputeApiTraits(kBackendApiOpenGL), true, true));
	EXPECT_FALSE(ComputeUserProgramsInBackground(ComputeApiTraits(kBackendApiOpenGL), false, true));
	EXPECT_FALSE(ComputeUserProgramsInBackground(ComputeApiTraits(kBackendApiOpenGL), true, false));
	for (const BackendApi api : { kBackendApiVulkan, kBackendApiWebGPU, kBackendApiD3D11, kBackendApiD3D12 })
		EXPECT_FALSE(ComputeUserProgramsInBackground(ComputeApiTraits(api), true, true)) << (int)api;
}

// [Doruk-Aksoy] An API out of range reads as Vulkan.
TEST(ApiTraits, AnUnknownApiIsVulkan)
{
	EXPECT_EQ(SpirvDevice::Vulkan, ComputeApiTraits(kBackendApiCount).spirv);
	EXPECT_EQ(SpirvDevice::Vulkan, ComputeApiTraits((BackendApi)-1).spirv);
}

// [Doruk-Aksoy] FXC always optimizes HLSL, and every other device's compile follows the SPIR-V setting.
TEST(ApiTraits, OnlyHLSLIsAlwaysCompiledOptimized)
{
	EXPECT_TRUE(ComputeDeviceCompileOptimized(ComputeApiTraits(kBackendApiD3D11), false));
	EXPECT_TRUE(ComputeDeviceCompileOptimized(ComputeApiTraits(kBackendApiD3D12), true));
	EXPECT_FALSE(ComputeDeviceCompileOptimized(ComputeApiTraits(kBackendApiVulkan), false));
	EXPECT_TRUE(ComputeDeviceCompileOptimized(ComputeApiTraits(kBackendApiVulkan), true));
	EXPECT_FALSE(ComputeDeviceCompileOptimized(ComputeApiTraits(kBackendApiOpenGL), false));
}

// [Doruk-Aksoy] Each define follows its own trait, so Direct3D 11 binds its layers without GL's present flip.
TEST(ApiTraits, TheDefinesFollowTheTraits)
{
	EXPECT_EQ("#define FUA_API_GL 1\n#define FUA_LAYER_BINDINGS 1\n", ComputeApiShaderDefines(ComputeApiTraits(kBackendApiOpenGL)));
	EXPECT_EQ("#define FUA_LAYER_BINDINGS 1\n#define FUA_VERTEX_ID_FROM_ZERO 1\n", ComputeApiShaderDefines(ComputeApiTraits(kBackendApiD3D11)));
	EXPECT_EQ("#define FUA_VERTEX_ID_FROM_ZERO 1\n", ComputeApiShaderDefines(ComputeApiTraits(kBackendApiD3D12)));
	EXPECT_EQ("", ComputeApiShaderDefines(ComputeApiTraits(kBackendApiVulkan)));
}

// [Doruk-Aksoy] A device's ray tracing serves only where its shaders are the backend's own GLSL, as FXC's HLSL has no ray queries though Diligent keeps the feature on a capable Direct3D 12 adapter.
TEST(ApiTraits, RaysAreTracedOnlyWhereTheShadersCanQueryThem)
{
	EXPECT_TRUE(ComputeRayTracingUsable(ComputeApiTraits(kBackendApiVulkan), true));
	EXPECT_FALSE(ComputeRayTracingUsable(ComputeApiTraits(kBackendApiVulkan), false));
	EXPECT_FALSE(ComputeRayTracingUsable(ComputeApiTraits(kBackendApiD3D12), true));
	EXPECT_FALSE(ComputeRayTracingUsable(ComputeApiTraits(kBackendApiOpenGL), true));
}

// [Doruk-Aksoy] Only GL's combined samplers take a layer's own name, as Direct3D 11 gives every immutable sampler one of its sixteen slots, used or not.
TEST(ApiTraits, OnlyOpenGLGivesEachLayerASamplerOfItsOwn)
{
	EXPECT_TRUE(ComputeLayerSamplersEach(ComputeApiTraits(kBackendApiOpenGL)));
	EXPECT_FALSE(ComputeLayerSamplersEach(ComputeApiTraits(kBackendApiD3D11)));
	EXPECT_FALSE(ComputeLayerSamplersEach(ComputeApiTraits(kBackendApiD3D12)));
	EXPECT_FALSE(ComputeLayerSamplersEach(ComputeApiTraits(kBackendApiVulkan)));
}
