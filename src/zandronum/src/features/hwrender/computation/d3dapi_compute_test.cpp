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

// [Doruk-Aksoy] Direct3D 12 targets 5.1 for its descriptor arrays and Direct3D 11 the 5.0 FXC compiles for it.
TEST(D3DApi, OnlyDirect3D12TargetsShaderModel51)
{
	EXPECT_EQ(51u, ComputeHlslShaderModel(kBackendApiD3D12));
	EXPECT_EQ(50u, ComputeHlslShaderModel(kBackendApiD3D11));
	EXPECT_EQ(50u, ComputeHlslShaderModel(kBackendApiVulkan));
}
