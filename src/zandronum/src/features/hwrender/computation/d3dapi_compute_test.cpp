// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include "features/hwrender/computation/d3dapi_compute.h"

using namespace zx::hwrender;

// [Doruk-Aksoy] Each location's input takes ATTRIB and its number, as Diligent names a layout element's InputIndex.
TEST(D3DApi, AVertexInputIsNamedByItsLocation)
{
	EXPECT_EQ("ATTRIB0", ComputeHlslAttribSemantic(0));
	EXPECT_EQ("ATTRIB7", ComputeHlslAttribSemantic(7));
	EXPECT_EQ("ATTRIB12", ComputeHlslAttribSemantic(12));
}

// [Doruk-Aksoy] Direct3D 12 takes DXC when its DLLs load, which compiles the scene's shaders 3 to 12 times faster than FXC; Direct3D 11's bytecode only FXC makes.
TEST(D3DApi, OnlyDirect3D12CompilesWithDxcAndOnlyWhenItLoads)
{
	EXPECT_EQ(HlslCompiler::DXC, ComputeHlslCompiler(kBackendApiD3D12, true));
	EXPECT_EQ(HlslCompiler::FXC, ComputeHlslCompiler(kBackendApiD3D12, false));
	EXPECT_EQ(HlslCompiler::FXC, ComputeHlslCompiler(kBackendApiD3D11, true));
	EXPECT_EQ(HlslCompiler::FXC, ComputeHlslCompiler(kBackendApiVulkan, true));
}

// [Doruk-Aksoy] DXC targets 6.0, FXC on Direct3D 12 5.1 for its descriptor arrays, and Direct3D 11 the 5.0 FXC compiles for it.
TEST(D3DApi, TheShaderModelFollowsTheApiAndItsCompiler)
{
	EXPECT_EQ(60u, ComputeHlslShaderModel(kBackendApiD3D12, HlslCompiler::DXC));
	EXPECT_EQ(51u, ComputeHlslShaderModel(kBackendApiD3D12, HlslCompiler::FXC));
	EXPECT_EQ(50u, ComputeHlslShaderModel(kBackendApiD3D11, HlslCompiler::FXC));
	EXPECT_EQ(50u, ComputeHlslShaderModel(kBackendApiVulkan, HlslCompiler::FXC));
}

// [Doruk-Aksoy] Unbounded descriptor arrays are declared from 5.1, and FXC compiles them only when told to.
TEST(D3DApi, UnboundedArraysAreAskedFromShaderModel51)
{
	EXPECT_TRUE(ComputeHlslUnboundedArrays(51u));
	EXPECT_TRUE(ComputeHlslUnboundedArrays(60u));
	EXPECT_FALSE(ComputeHlslUnboundedArrays(50u));
}

// [Doruk-Aksoy] 0 and 1 force the HLSL compiler's optimizer off and on; otherwise DXC optimizes and FXC does not, its optimizer costing about 4 times the compile with no faster frame, the driver optimizing the bytecode again.
TEST(D3DApi, TheHlslOptimizerFollowsItsSettingElseOnlyDxcOptimizes)
{
	for (HlslCompiler c : { HlslCompiler::FXC, HlslCompiler::DXC })
	{
		EXPECT_FALSE(ComputeHlslOptimized(0, c));
		EXPECT_TRUE(ComputeHlslOptimized(1, c));
	}
	EXPECT_FALSE(ComputeHlslOptimized(-1, HlslCompiler::FXC));
	EXPECT_FALSE(ComputeHlslOptimized(7, HlslCompiler::FXC));
	EXPECT_TRUE(ComputeHlslOptimized(-1, HlslCompiler::DXC));
	EXPECT_TRUE(ComputeHlslOptimized(7, HlslCompiler::DXC));
}

// [Doruk-Aksoy] A mipmapped material binds as a render target for its GenerateMips everywhere but Direct3D 12, whose mips Diligent builds in a compute shader, the flag only making each texture dearer to create.
TEST(D3DApi, OnlyDirect3D12MipsWithoutARenderTarget)
{
	EXPECT_FALSE(ComputeMipsNeedRenderTarget(kBackendApiD3D12));
	for (BackendApi api : { kBackendApiVulkan, kBackendApiOpenGL, kBackendApiD3D11, kBackendApiWebGPU })
		EXPECT_TRUE(ComputeMipsNeedRenderTarget(api)) << (int)api;
}

// [Doruk-Aksoy] Textures go in 64 MB heaps unless placement is off, when each is committed.
TEST(D3DApi, TexturesArePlacedIn64MBHeaps)
{
	EXPECT_EQ(64u * 1024u * 1024u, ComputeD3D12TextureHeapSize(true));
	EXPECT_EQ(0u, ComputeD3D12TextureHeapSize(false));
}
