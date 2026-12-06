// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/hwrender/computation/apitraits_compute.h"

namespace zx { namespace hwrender {

ApiTraits ComputeApiTraits(BackendApi api)
{
	// [Doruk-Aksoy] Indexed by BackendApi; Direct3D flips nothing, as Diligent's Vulkan device already draws in Direct3D's rows, and Direct3D 11 has no array to hold the materials.
	static const ApiTraits kRows[kBackendApiCount] = {
		{ ShaderText::Native, SpirvDevice::Vulkan, false, false, false, false, false, false },
		{ ShaderText::Native, SpirvDevice::WebGPU, false, false, false, false, false, false },
		{ ShaderText::TranslatedGLSL, SpirvDevice::OpenGL, true, true, true, false, false, false },
		{ ShaderText::TranslatedHLSL, SpirvDevice::Direct3D, false, false, false, true, true, true },
		{ ShaderText::TranslatedHLSL, SpirvDevice::Direct3D, false, true, false, true, false, true },
	};
	return kRows[api >= 0 && api < kBackendApiCount ? api : kBackendApiVulkan];
}

bool ComputeDeviceCompileOptimized(const ApiTraits &traits, bool spirvOptimized)
{
	return traits.shaders == ShaderText::TranslatedHLSL || spirvOptimized;
}

bool ComputeRayTracingUsable(const ApiTraits &traits, bool deviceHasIt)
{
	return deviceHasIt && traits.shaders == ShaderText::Native;
}

bool ComputeLayerSamplersEach(const ApiTraits &traits)
{
	return traits.shaders == ShaderText::TranslatedGLSL;
}

unsigned ComputeDrawFirstInstance(const ApiTraits &traits, unsigned first)
{
	return traits.vertexIdFromZero ? first : 0u;
}

bool ComputeUserProgramsInBackground(const ApiTraits &traits, bool queuePipelines, bool precompileAsync)
{
	return traits.shaders == ShaderText::TranslatedGLSL && queuePipelines && precompileAsync;
}

std::string ComputeApiShaderDefines(const ApiTraits &traits)
{
	std::string out;
	if (traits.rowsFromBottom) out += "#define FUA_API_GL 1\n";
	if (traits.bindsEachMaterial) out += "#define FUA_LAYER_BINDINGS 1\n";
	if (traits.vertexIdFromZero) out += "#define FUA_VERTEX_ID_FROM_ZERO 1\n";
	return out;
}

}} // namespace zx::hwrender
