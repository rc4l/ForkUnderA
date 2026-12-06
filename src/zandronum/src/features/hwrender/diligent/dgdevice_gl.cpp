// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The backend's device and swapchain on OpenGL, made together on the backend's window, as GL's context belongs to one window.

#include "features/hwrender/diligent/dgdevice.h"
#include "zstring.h"

#ifdef FUA_DILIGENT_OPENGL

#include "EngineFactoryOpenGL.h"
#include "RefCntAutoPtr.hpp"
#include "features/hwrender/diligent/dgplatform.h"   // [Doruk-Aksoy] Fua_ProbeOpenGL
#include "features/hwrender/computation/glapi_compute.h"
#include "features/levelmesh/modelmesh.h"   // [Doruk-Aksoy] SetGpuModelStorage

#include <string>
#include "c_cvars.h"

EXTERN_CVAR(Bool, fua_dg_validation)

// [Doruk-Aksoy] A GL_VERSION the probe judges in place of the driver's, read from the ini before video starts, to try the fallback on a machine whose GL runs the backend.
CVAR(String, fua_dev_opengl_version, "", CVAR_FUA_DEV_MODE)

namespace zx { namespace hwrender {

void *GetBackendWindow();   // [Doruk-Aksoy] dgwindow.cpp

// [Doruk-Aksoy] The swapchain made with the device until CreateSwapChain hands it over, since GL draws to the window its context was made on.
static Diligent::RefCntAutoPtr<Diligent::ISwapChain> g_swap;

// [Doruk-Aksoy] Whether this machine's GL runs the backend, from a throwaway context, so a launch falls back to GL (Legacy) as a failed Vulkan start does.
static bool Probe(FString &report)
{
	std::string version, renderer, extensions, why;
	if (!Fua_ProbeOpenGL(version, renderer, extensions, why))
	{
		report = why.empty() ? "no OpenGL context could be made" : why.c_str();
		return false;
	}
	version = ComputeProbeVersion(version, (const char *)fua_dev_opengl_version);
	int major = 0, minor = 0;
	if (!ComputeParseGLVersion(version, major, minor))
	{
		report.Format("OpenGL reports no version (\"%s\")", version.c_str());
		return false;
	}
	if (!ComputeOpenGLUsable(major, minor, ComputeHasClipControl(extensions), why))
	{
		report.Format("%s on %s", why.c_str(), renderer.c_str());
		return false;
	}
	return true;
}

static bool CreateDevice(Diligent::IRenderDevice **device, Diligent::IDeviceContext **context, DescriptorLimits &limits, FString &report)
{
	Diligent::SwapChainDesc scd;
	Diligent::NativeWindow window;
	if (!BackendSwapChainTarget(scd, window, report)) return false;
	std::string why;
	if (!Fua_MakeBackendGLContext(GetBackendWindow(), fua_dg_validation, why))
	{
		report = why.c_str();
		return false;
	}
	auto *factory = Diligent::GetEngineFactoryOpenGL();
	if (factory == nullptr)
	{
		report = "GetEngineFactoryOpenGL returned null";
		return false;
	}
	Diligent::EngineGLCreateInfo ci;
	ci.Window = window;
	// [Doruk-Aksoy] Vulkan's [0,1] depth through glClipControl, so the backend's projection serves both.
	ci.ZeroToOneNDZ = true;
	// [Doruk-Aksoy] Each stage a program of its own, as the translated shaders are written, which also lets Diligent read a shader's resources before its pipeline links.
	ci.Features.SeparablePrograms = Diligent::DEVICE_FEATURE_STATE_OPTIONAL;
	ci.Features.ShaderResourceQueries = Diligent::DEVICE_FEATURE_STATE_OPTIONAL;
	ci.Features.DepthClamp = Diligent::DEVICE_FEATURE_STATE_OPTIONAL;
	ci.Features.TimestampQueries = Diligent::DEVICE_FEATURE_STATE_OPTIONAL;
	ci.Features.DurationQueries = Diligent::DEVICE_FEATURE_STATE_OPTIONAL;
	// [Doruk-Aksoy] The driver's own background compiles (KHR_parallel_shader_compile), which the GLDEFS programs made at launch take as Vulkan's pool.
	ci.Features.AsyncShaderCompilation = Diligent::DEVICE_FEATURE_STATE_OPTIONAL;
	ci.EnableValidation = fua_dg_validation;
	factory->SetMemoryAllocator(EngineMemoryAllocator());
	factory->CreateDeviceAndSwapChainGL(ci, device, context, scd, &g_swap);
	if (*device == nullptr || !g_swap)
	{
		report = "CreateDeviceAndSwapChainGL failed -- no usable OpenGL context on the backend's window.";
		return false;
	}
	const Diligent::RenderDeviceInfo &info = (*device)->GetDeviceInfo();
	if (!ComputeOpenGLUsable((int)info.APIVersion.Major, (int)info.APIVersion.Minor, info.NDC.MinZ == 0.f, why))
	{
		report = why.c_str();
		return false;
	}
	// [Doruk-Aksoy] No material array: GL has no descriptor indexing, so each material draws with a binding of its own, as on WebGPU.
	limits = DescriptorLimits{ 0, 0, 0, 0, 0 };
	// [Doruk-Aksoy] Model surfaces are blended and placed by the vertex shader as on Vulkan, from resident geometry held to the block size GL 4.3 promises.
	zx::levelmesh::SetGpuModelStorage(kGLMinStorageBlockBytes);
	return true;
}

static void CreateSwapChain(Diligent::IRenderDevice *, Diligent::IDeviceContext *, const Diligent::SwapChainDesc &,
	const Diligent::NativeWindow &, Diligent::ISwapChain **swap)
{
	// [Doruk-Aksoy] The one made with the device, handed over whole, so the window's release at shutdown is its last.
	*swap = g_swap.Detach();
}

const DeviceApi *OpenGLDeviceApi()
{
	// [Doruk-Aksoy] Diligent frees a released GL object at once, so nothing is kept; vsync is each present's interval, so the swapchain is never remade; a pipeline of programs already linked starts in well under a millisecond (deps/patches 0001), so the frames start them.
	static const DeviceApi api = { "OpenGL", CreateDevice, CreateSwapChain, true, false, nullptr, nullptr, Probe, true, true, true, true };
	return &api;
}

}} // namespace zx::hwrender

#else

namespace zx { namespace hwrender {
const DeviceApi *OpenGLDeviceApi() { return nullptr; }
}} // namespace zx::hwrender

#endif // FUA_DILIGENT_OPENGL
