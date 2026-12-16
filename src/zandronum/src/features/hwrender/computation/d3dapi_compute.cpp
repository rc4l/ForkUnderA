// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/hwrender/computation/d3dapi_compute.h"

namespace zx { namespace hwrender {

std::string ComputeHlslAttribSemantic(unsigned location)
{
	return "ATTRIB" + std::to_string(location);
}

HlslCompiler ComputeHlslCompiler(BackendApi api, bool dxcLoads)
{
	return api == kBackendApiD3D12 && dxcLoads ? HlslCompiler::DXC : HlslCompiler::FXC;
}

unsigned ComputeHlslShaderModel(BackendApi api, HlslCompiler compiler)
{
	if (compiler == HlslCompiler::DXC) return 60u;
	return api == kBackendApiD3D12 ? 51u : 50u;
}

bool ComputeHlslUnboundedArrays(unsigned shaderModel)
{
	return shaderModel >= 51u;
}

bool ComputeHlslOptimized(int setting, HlslCompiler compiler)
{
	if (setting == 0 || setting == 1) return setting == 1;
	return compiler == HlslCompiler::DXC;
}

bool ComputeMipsNeedRenderTarget(BackendApi api)
{
	return api != kBackendApiD3D12;
}

unsigned ComputeD3D12TextureHeapSize(bool placed)
{
	return placed ? 64u << 20 : 0u;
}

}} // namespace zx::hwrender
