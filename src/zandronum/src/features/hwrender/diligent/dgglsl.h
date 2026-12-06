// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The backend's Vulkan GLSL made into GL's or Direct3D's: glslang to SPIR-V as the Vulkan device compiles it, then SPIRV-Cross to GL's GLSL (each texture's sampler combined under the texture's name) or to HLSL.

#ifndef ZX_DGGLSL_H
#define ZX_DGGLSL_H

#include <string>
#include "Shader.h"

namespace zx { namespace hwrender {

// [Doruk-Aksoy] GL's GLSL at glslVersion for one stage, or "" with the compiler's message in error; false in a build without the GL device.
bool TranslateShaderForGL(Diligent::SHADER_TYPE type, const char *name, const std::string &vulkanGlsl, int glslVersion,
	Diligent::SHADER_OPTIMIZATION_LEVEL optimization, std::string &out, std::string &error);

// [Doruk-Aksoy] GL's GLSL as the GL device hands it to the driver, with the source-language note Diligent appends to a verbatim source.
std::string GLDriverText(const std::string &glsl);

// [Doruk-Aksoy] HLSL at shaderModel (times ten) for one stage, its entry point main, or "" with the compiler's message in error; false in a build without a Direct3D device.
bool TranslateShaderForHLSL(Diligent::SHADER_TYPE type, const char *name, const std::string &vulkanGlsl, unsigned shaderModel,
	Diligent::SHADER_OPTIMIZATION_LEVEL optimization, std::string &out, std::string &error);

}}// namespace zx::hwrender

#endif // ZX_DGGLSL_H
