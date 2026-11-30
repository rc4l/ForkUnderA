// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The route of Diligent's Archiver_GL.cpp, from the Vulkan GLSL the other devices take rather than from GL's own.

#include "features/hwrender/diligent/dgglsl.h"

#ifdef FUA_DILIGENT_OPENGL

#include "features/hwrender/computation/glapi_compute.h"
#include "GLSLangUtils.hpp"
#include "DataBlob.h"
#include "RefCntAutoPtr.hpp"
#include "spirv_glsl.hpp"

#include <cstdint>
#include <mutex>
#include <set>
#include <vector>

namespace zx { namespace hwrender {

bool TranslateShaderForGL(Diligent::SHADER_TYPE type, const char *name, const std::string &vulkanGlsl, int glslVersion,
	Diligent::SHADER_OPTIMIZATION_LEVEL optimization, std::string &out, std::string &error)
{
	// [Doruk-Aksoy] The GL device never starts glslang, which only the Vulkan and WebGPU devices do.
	static std::once_flag glslangUp;
	std::call_once(glslangUp, []() { Diligent::GLSLangUtils::InitializeGlslang(); });

	Diligent::RefCntAutoPtr<Diligent::IDataBlob> log;
	Diligent::GLSLangUtils::GLSLtoSPIRVAttribs attribs;
	attribs.ShaderType = type;
	attribs.ShaderSource = vulkanGlsl.c_str();
	attribs.SourceName = name;
	attribs.SourceCodeLen = (int)vulkanGlsl.size();
	attribs.Version = Diligent::GLSLangUtils::SpirvVersion::Vk100;
	attribs.AssignBindings = true;
	attribs.OptimizationLevel = optimization;
	attribs.ppCompilerOutput = &log;
	std::vector<unsigned int> spirv = Diligent::GLSLangUtils::GLSLtoSPIRV(attribs);
	if (spirv.empty())
	{
		error = log ? std::string((const char *)log->GetConstDataPtr(), log->GetSize()) : std::string("glslang failed");
		return false;
	}
	try
	{
		diligent_spirv_cross::CompilerGLSL compiler(std::move(spirv));
		diligent_spirv_cross::CompilerGLSL::Options options;
		options.version = (uint32_t)glslVersion;
		options.es = false;
		options.vulkan_semantics = false;
		// [Doruk-Aksoy] Diligent links each stage as a program of its own, which needs gl_PerVertex declared.
		options.separate_shader_objects = true;
		options.enable_420pack_extension = true;
		// [Doruk-Aksoy] Diligent's Vulkan device flips every viewport so NDC +1 is row 0, and its GL device does not, so GL's vertex stage flips y itself and a picture lands in memory as Vulkan's does.
		options.vertex.flip_vert_y = type == Diligent::SHADER_TYPE_VERTEX;
		compiler.set_common_options(options);
		compiler.build_combined_image_samplers();
		std::set<std::string> named;
		for (const diligent_spirv_cross::CombinedImageSampler &c : compiler.get_combined_image_samplers())
		{
			const std::string image = compiler.get_name(c.image_id);
			const std::string combined = ComputeCombinedSamplerName(image, compiler.get_name(c.sampler_id), named.count(image) != 0);
			named.insert(image);
			compiler.set_name(c.combined_id, combined);
		}
		out = compiler.compile();
	}
	catch (const std::exception &e)
	{
		error = e.what();
		return false;
	}
	return true;
}

}} // namespace zx::hwrender

#else

namespace zx { namespace hwrender {

bool TranslateShaderForGL(Diligent::SHADER_TYPE, const char *, const std::string &, int, Diligent::SHADER_OPTIMIZATION_LEVEL, std::string &, std::string &error)
{
	error = "this build has no OpenGL device";
	return false;
}

}} // namespace zx::hwrender

#endif // FUA_DILIGENT_OPENGL
