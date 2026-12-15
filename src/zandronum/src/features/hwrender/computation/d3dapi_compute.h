// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The rules the backend's Direct3D devices follow so the backend's Vulkan GLSL runs on them as HLSL.

#ifndef ZX_HWRENDER_D3DAPI_COMPUTE_H
#define ZX_HWRENDER_D3DAPI_COMPUTE_H

#include <string>

#include "features/hwrender/computation/backendchoice_compute.h"   // [Doruk-Aksoy] BackendApi

namespace zx { namespace hwrender {

// [Doruk-Aksoy] The semantic a vertex input at `location` takes in HLSL, ATTRIB<location>, which Diligent's Direct3D devices name each layout element's input by.
std::string ComputeHlslAttribSemantic(unsigned location);

// [Doruk-Aksoy] The compiler that turns the translated HLSL into bytecode.
enum class HlslCompiler { FXC, DXC };

// [Doruk-Aksoy] DXC on Direct3D 12 when its DLLs load, as it compiles the scene's shaders several times faster; FXC otherwise, the only one making Direct3D 11's bytecode.
HlslCompiler ComputeHlslCompiler(BackendApi api, bool dxcLoads);

// [Doruk-Aksoy] The HLSL shader model the translation targets, times ten: 6.0 for DXC, 5.1 for FXC on Direct3D 12 for its descriptor arrays, else 5.0, the most FXC compiles for Direct3D 11.
unsigned ComputeHlslShaderModel(BackendApi api, HlslCompiler compiler);

// [Doruk-Aksoy] Whether the compile is told to allow unbounded descriptor arrays, which shader models from 5.1 declare.
bool ComputeHlslUnboundedArrays(unsigned shaderModel);

// [Doruk-Aksoy] Whether FXC or DXC optimizes: 0 and 1 (fua_dg_hlsl_optimize) say so, else only DXC, as FXC's optimizer quadruples its compile and the driver optimizes the bytecode again.
bool ComputeHlslOptimized(int setting, HlslCompiler compiler);

// [Doruk-Aksoy] Whether a mipmapped material also binds as a render target for GenerateMips, which Direct3D 12 builds in a compute shader without one.
bool ComputeMipsNeedRenderTarget(BackendApi api);

// [Doruk-Aksoy] The heaps Direct3D 12 places textures in, 64 MB each, or 0 to make each a committed resource, which the driver makes one at a time.
unsigned ComputeD3D12TextureHeapSize(bool placed);

}} // namespace zx::hwrender

#endif // ZX_HWRENDER_D3DAPI_COMPUTE_H
