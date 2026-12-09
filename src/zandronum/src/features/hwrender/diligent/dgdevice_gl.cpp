// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The backend's device and swapchain on OpenGL, made together on the backend's window, as GL's context belongs to one window.

#include "features/hwrender/diligent/dgdevice.h"
#include "zstring.h"

#ifdef FUA_DILIGENT_OPENGL

#include "EngineFactoryOpenGL.h"
#include "GLProgramBinaries.h"   // [Doruk-Aksoy] programs' binaries kept between launches (deps/patches 0003)
#include "RefCntAutoPtr.hpp"
#include "features/hwrender/computation/glbinary_compute.h"
#include "features/fileio/computation/readfile_compute.h"   // [Doruk-Aksoy] ComputeReadWholeFile
#include "features/telemetry/telemetry.h"   // [Doruk-Aksoy] gpu/made/gl_binary_hits
#include "m_misc.h"   // [Doruk-Aksoy] M_GetCachePath
#include "cmdlib.h"   // [Doruk-Aksoy] CreatePath
#include "features/hwrender/diligent/dgplatform.h"   // [Doruk-Aksoy] Fua_ProbeOpenGL
#include "features/hwrender/computation/glapi_compute.h"
#include "features/levelmesh/modelmesh.h"   // [Doruk-Aksoy] SetGpuModelStorage

#include <cstddef>
#include <string>
#include "c_cvars.h"

EXTERN_CVAR(Bool, fua_dg_validation)

// [Doruk-Aksoy] Off links every program from its source on every launch, for timing kept binaries against.
CVAR(Bool, fua_dg_gl_binaries, true, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
// [Doruk-Aksoy] Text added to the driver binaries are kept for, so a measurement starts from none kept; read from the config as the device starts.
CVAR(String, fua_dev_gl_binary_salt, "", CVAR_ARCHIVE | CVAR_GLOBALCONFIG | CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)

// [Doruk-Aksoy] A GL_VERSION the probe judges in place of the driver's, read from the ini before video starts, to try the fallback on a machine whose GL runs the backend.
CVAR(String, fua_dev_opengl_version, "", CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)

namespace zx { namespace hwrender {

void *GetBackendWindow();   // [Doruk-Aksoy] dgwindow.cpp

// [Doruk-Aksoy] The swapchain made with the device until CreateSwapChain hands it over, since GL draws to the window its context was made on.
static Diligent::RefCntAutoPtr<Diligent::ISwapChain> g_swap;

// [Doruk-Aksoy] The driver the probe found (ComputeGLDriverTag), which kept binaries are good for, and the cache folder and driver folder they are kept in once the device is up.
static std::string g_driverTag, g_binaryRoot, g_binaryFolder;

// [Doruk-Aksoy] Binaries loaded rather than linked, as a features/telemetry gauge.
static double s_binaryHits = 0.0;
static double BinaryHits() { return s_binaryHits; }
static const bool s_binaryHitsCounted = (zx::telemetry::Register(
	zx::telemetry::CounterSpec{ "gpu/made/gl_binary_hits", "programs", zx::telemetry::CounterKind::Gauge, 500 }, BinaryHits), true);

bool GLBinaryRecord(int stage, const std::string &driverText, std::string &path, std::string &key)
{
	if (g_binaryFolder.empty()) return false;
	key = ComputeBytecodeCacheKey(ComputeGLBinaryAsk(stage, driverText, g_driverTag));
	path = ComputeBytecodeCachePath(g_binaryRoot, "opengl", g_binaryFolder, key);
	return true;
}

// [Doruk-Aksoy] The kept binary of a program of one shader of `type` from `source`, for Diligent to load rather than link.
static bool FindBinary(Diligent::Uint32 type, const char *source, size_t length, Diligent::Uint32 &format, std::vector<Diligent::Uint8> &binary)
{
	std::string path, key, file;
	std::vector<unsigned char> code;
	unsigned kept = 0;
	if (!GLBinaryRecord((int)type, std::string(source, length), path, key) || !zx::ComputeReadWholeFile(path.c_str(), file) ||
		!ComputeParseBytecodeRecord(file, key, code) || !ComputeSplitGLBinaryCode(code, kept, binary)) return false;
	format = kept;
	s_binaryHits += 1.0;
	return true;
}

// [Doruk-Aksoy] A program Diligent linked from `source`, its binary kept for the next launch.
static void KeepBinary(Diligent::Uint32 type, const char *source, size_t length, Diligent::Uint32 format, const void *binary, size_t size)
{
	std::string path, key;
	if (!GLBinaryRecord((int)type, std::string(source, length), path, key)) return;
	const std::vector<unsigned char> code = ComputeGLBinaryCode(format, (const unsigned char *)binary, size);
	KeepShaderRecord(path, key, code.data(), code.size());
}

// [Doruk-Aksoy] Programs' binaries kept in this driver's folder of the cache (other drivers' long unused ones removed), and Diligent told to load and keep them.
static void KeepBinaries()
{
	if (!fua_dg_gl_binaries || g_driverTag.empty()) return;
	g_driverTag += (const char *)fua_dev_gl_binary_salt;
	g_binaryRoot = M_GetCachePath(true).GetChars();
	g_binaryFolder = ComputeBytecodeBuildFolder(g_driverTag);
	const std::string api = ComputeBytecodeApiFolder(g_binaryRoot, "opengl");
	CreatePath((api + "/" + g_binaryFolder).c_str());
	PruneShaderBytecode(api.c_str(), g_binaryFolder.c_str());
	Diligent::GLProgramBinaryHooks hooks;
	hooks.Find = FindBinary;
	hooks.Keep = KeepBinary;
	Diligent::SetGLProgramBinaryHooks(hooks);
}

// [Doruk-Aksoy] Whether this machine's GL runs the backend, from a throwaway context, so a launch falls back to GL (Legacy) as a failed Vulkan start does.
static bool Probe(FString &report)
{
	std::string version, renderer, extensions, why;
	if (!Fua_ProbeOpenGL(version, renderer, extensions, why))
	{
		report = why.empty() ? "no OpenGL context could be made" : why.c_str();
		return false;
	}
	g_driverTag = ComputeGLDriverTag(version, renderer);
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
		// [Doruk-Aksoy] The swapchain let go here, ahead of the device the caller lets go, as it holds the device's context.
		g_swap.Release();
		return false;
	}
	const Diligent::RenderDeviceInfo &info = (*device)->GetDeviceInfo();
	if (!ComputeOpenGLUsable((int)info.APIVersion.Major, (int)info.APIVersion.Minor, info.NDC.MinZ == 0.f, why))
	{
		report = why.c_str();
		g_swap.Release();
		return false;
	}
	// [Doruk-Aksoy] No material array: GL has no descriptor indexing, so each material draws with a binding of its own, as on WebGPU.
	limits = DescriptorLimits{ 0, 0, 0, 0, 0 };
	// [Doruk-Aksoy] Model surfaces are blended and placed by the vertex shader as on Vulkan, from resident geometry held to the block size GL 4.3 promises.
	zx::levelmesh::SetGpuModelStorage(kGLMinStorageBlockBytes);
	KeepBinaries();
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
bool GLBinaryRecord(int, const std::string &, std::string &, std::string &) { return false; }
}} // namespace zx::hwrender

#endif // FUA_DILIGENT_OPENGL
