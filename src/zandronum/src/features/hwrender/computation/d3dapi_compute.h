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

// [Doruk-Aksoy] The HLSL shader model the translation targets, times ten: 5.1 on Direct3D 12 for its descriptor arrays, else 5.0, the most FXC compiles for Direct3D 11.
unsigned ComputeHlslShaderModel(BackendApi api);

}} // namespace zx::hwrender

#endif // ZX_HWRENDER_D3DAPI_COMPUTE_H
