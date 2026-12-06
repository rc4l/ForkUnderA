// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The route of Diligent's Archiver_GL.cpp, from the Vulkan GLSL the other devices take rather than from GL's own, and the same route to Direct3D's HLSL.

#include "features/hwrender/diligent/dgglsl.h"

#if defined(FUA_DILIGENT_OPENGL) || defined(FUA_DILIGENT_D3D)

#include "features/hwrender/computation/glapi_compute.h"
#include "features/hwrender/computation/d3dapi_compute.h"
#include "GLSLangUtils.hpp"
#include "ShaderToolsCommon.hpp"   // [Doruk-Aksoy] AppendShaderSourceLanguageDefinition
#include "DataBlob.h"
#include "RefCntAutoPtr.hpp"
#ifdef FUA_DILIGENT_OPENGL
#include "spirv_glsl.hpp"
#endif
#ifdef FUA_DILIGENT_D3D
#include "spirv_hlsl.hpp"
#endif

#include <cstdint>
#include <mutex>
#include <set>
#include <utility>
#include <vector>

namespace zx { namespace hwrender {

// [Doruk-Aksoy] One stage's SPIR-V as the Vulkan device compiles it, or empty with glslang's message in error.
static std::vector<unsigned int> VulkanGlslToSpirv(Diligent::SHADER_TYPE type, const char *name, const std::string &vulkanGlsl,
	Diligent::SHADER_OPTIMIZATION_LEVEL optimization, std::string &error)
{
	// [Doruk-Aksoy] Neither the GL nor the Direct3D device starts glslang, which only the Vulkan and WebGPU devices do.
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
		error = log ? std::string((const char *)log->GetConstDataPtr(), log->GetSize()) : std::string("glslang failed");
	return spirv;
}

}} // namespace zx::hwrender

#endif

namespace zx { namespace hwrender {

#ifdef FUA_DILIGENT_OPENGL

bool TranslateShaderForGL(Diligent::SHADER_TYPE type, const char *name, const std::string &vulkanGlsl, int glslVersion,
	Diligent::SHADER_OPTIMIZATION_LEVEL optimization, std::string &out, std::string &error)
{
	std::vector<unsigned int> spirv = VulkanGlslToSpirv(type, name, vulkanGlsl, optimization, error);
	if (spirv.empty()) return false;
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

std::string GLDriverText(const std::string &glsl)
{
	std::string out = glsl;
	Diligent::AppendShaderSourceLanguageDefinition(out, Diligent::SHADER_SOURCE_LANGUAGE_GLSL_VERBATIM);
	return out;
}

#else

bool TranslateShaderForGL(Diligent::SHADER_TYPE, const char *, const std::string &, int, Diligent::SHADER_OPTIMIZATION_LEVEL, std::string &, std::string &error)
{
	error = "this build has no OpenGL device";
	return false;
}

std::string GLDriverText(const std::string &glsl) { return glsl; }

#endif // FUA_DILIGENT_OPENGL

#ifdef FUA_DILIGENT_D3D

bool TranslateShaderForHLSL(Diligent::SHADER_TYPE type, const char *name, const std::string &vulkanGlsl, unsigned shaderModel,
	Diligent::SHADER_OPTIMIZATION_LEVEL optimization, std::string &out, std::string &error)
{
	std::vector<unsigned int> spirv = VulkanGlslToSpirv(type, name, vulkanGlsl, optimization, error);
	if (spirv.empty()) return false;
	try
	{
		diligent_spirv_cross::CompilerHLSL compiler(std::move(spirv));
		diligent_spirv_cross::CompilerHLSL::Options options;
		options.shader_model = shaderModel;
		compiler.set_hlsl_options(options);
		// [Doruk-Aksoy] No registers written, so FXC places each resource and Diligent binds it by name, as on every other device.
		compiler.set_resource_binding_flags(diligent_spirv_cross::HLSL_BINDING_AUTO_ALL);
		const diligent_spirv_cross::ShaderResources resources = compiler.get_shader_resources();
		// [Doruk-Aksoy] A storage buffer is found by its block's name on Vulkan, so its HLSL buffer takes that name rather than the instance's.
		for (const diligent_spirv_cross::Resource &sb : resources.storage_buffers)
			compiler.set_name(sb.id, sb.name);
		// [Doruk-Aksoy] Each vertex input under the semantic Diligent gives its layout element.
		if (type == Diligent::SHADER_TYPE_VERTEX)
			for (const diligent_spirv_cross::Resource &in : resources.stage_inputs)
			{
				diligent_spirv_cross::HLSLVertexAttributeRemap remap;
				remap.location = compiler.get_decoration(in.id, spv::DecorationLocation);
				remap.semantic = ComputeHlslAttribSemantic(remap.location);
				compiler.add_vertex_attribute_remap(remap);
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

#else

bool TranslateShaderForHLSL(Diligent::SHADER_TYPE, const char *, const std::string &, unsigned, Diligent::SHADER_OPTIMIZATION_LEVEL, std::string &, std::string &error)
{
	error = "this build has no Direct3D device";
	return false;
}

#endif // FUA_DILIGENT_D3D

}} // namespace zx::hwrender
