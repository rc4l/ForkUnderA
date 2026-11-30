// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The backend's Vulkan GLSL made into GL's: glslang to SPIR-V as the Vulkan device compiles it, then SPIRV-Cross back to GLSL with each texture's sampler combined under the texture's name.

#ifndef ZX_DGGLSL_H
#define ZX_DGGLSL_H

#include <string>
#include "Shader.h"

namespace zx { namespace hwrender {

// [Doruk-Aksoy] GL's GLSL at glslVersion for one stage, or "" with the compiler's message in error; false in a build without the GL device.
bool TranslateShaderForGL(Diligent::SHADER_TYPE type, const char *name, const std::string &vulkanGlsl, int glslVersion,
	Diligent::SHADER_OPTIMIZATION_LEVEL optimization, std::string &out, std::string &error);

}} // namespace zx::hwrender

#endif // ZX_DGGLSL_H
