// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The backend's device and swapchain on Direct3D 12 and Direct3D 11, made as Vulkan's are, the swapchain apart on the backend's window.

#include "features/hwrender/diligent/dgdevice.h"
#include "zstring.h"

#if defined(FUA_DILIGENT_D3D12) || defined(FUA_DILIGENT_D3D11)

#include "RefCntAutoPtr.hpp"
#include "features/hwrender/computation/glapi_compute.h"   // [Doruk-Aksoy] kGLMinStorageBlockBytes
#include "features/hwrender/computation/d3dapi_compute.h"   // [Doruk-Aksoy] ComputeD3D12TextureHeapSize
#include "features/levelmesh/modelmesh.h"   // [Doruk-Aksoy] SetGpuModelStorage

#include "c_cvars.h"
#include "version.h"   // [Doruk-Aksoy] GetGitHash
#include "features/hwrender/diligent/dgplatform.h"   // [Doruk-Aksoy] Fua_ExeStamp, Fua_LibrariesLoad, since windows.h here clashes with the engine's DWORD
#include "features/hwrender/computation/shaderbytecode_compute.h"   // [Doruk-Aksoy] ComputeStaleBytecodeFolders

#include <string>
#include <vector>

EXTERN_CVAR(Bool, fua_dg_validation)

// [Doruk-Aksoy] Off makes each Direct3D 12 texture a committed resource again, read when the device is made, for timing a level's textures against.
CVAR(Bool, fua_dg_d3d12_placed, true, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)

namespace zx { namespace hwrender {

// [Doruk-Aksoy] The features both devices ask for, each OPTIONAL as on Vulkan, since a required one the device lacks fails creation outright.
static void AskFeatures(Diligent::EngineCreateInfo &ci)
{
	ci.Features.BindlessResources = Diligent::DEVICE_FEATURE_STATE_OPTIONAL;
	ci.Features.ShaderResourceStaticArrays = Diligent::DEVICE_FEATURE_STATE_OPTIONAL;
	ci.Features.ShaderResourceRuntimeArrays = Diligent::DEVICE_FEATURE_STATE_OPTIONAL;
	ci.Features.DepthClamp = Diligent::DEVICE_FEATURE_STATE_OPTIONAL;
	ci.Features.TimestampQueries = Diligent::DEVICE_FEATURE_STATE_OPTIONAL;
	ci.Features.DurationQueries = Diligent::DEVICE_FEATURE_STATE_OPTIONAL;
	// [Doruk-Aksoy] Diligent's pool for a shader asked in the background, though a batch's HLSL compiles on every core in dgscene.cpp's MakeHlslShaders.
	ci.Features.AsyncShaderCompilation = Diligent::DEVICE_FEATURE_STATE_OPTIONAL;
	ci.EnableValidation = fua_dg_validation;
}

// [Doruk-Aksoy] The storage block a model's resident geometry is held to, the 128 MB a raw view of Direct3D 11's is sure to cover, as on GL.
static void SetStorage()
{
	zx::levelmesh::SetGpuModelStorage(kGLMinStorageBlockBytes);
}

const char *ShaderBuildTag()
{
	// [Doruk-Aksoy] The exe's commit, size and write time, so bytecode a rebuilt engine translates differently is never taken from an older one's.
	static const std::string tag = std::string(GetGitHash()) + ":" + Fua_ExeStamp();
	return tag.c_str();
}

void PruneShaderBytecode(const char *apiFolder, const char *build)
{
	std::vector<BytecodeFolder> folders;
	for (const auto &f : Fua_SubfolderAges(apiFolder)) folders.push_back({ f.first, f.second });
	for (const std::string &stale : ComputeStaleBytecodeFolders(folders, build, 14.0))
		Fua_RemoveFlatFolder(std::string(apiFolder) + "/" + stale);
}

}} // namespace zx::hwrender

#else

namespace zx { namespace hwrender {
const char *ShaderBuildTag() { return ""; }
void PruneShaderBytecode(const char *, const char *) {}
}} // namespace zx::hwrender

#endif

#ifdef FUA_DILIGENT_D3D12

#include "EngineFactoryD3D12.h"
#include "cmdlib.h"   // [Doruk-Aksoy] progdir

namespace zx { namespace hwrender {

static bool g_dxc = false;
static FString g_dxcPath;

bool D3D12CompilesWithDxc() { return g_dxc; }

// [Doruk-Aksoy] Whether dxcompiler.dll and dxil.dll beside the exe both load, the second signing the first's DXIL, which Direct3D 12 refuses unsigned.
static bool DxcLoads()
{
	const FString dir = progdir.Len() > 0 && progdir[progdir.Len() - 1] != '/' && progdir[progdir.Len() - 1] != '\\' ? progdir + "/" : progdir;
	g_dxcPath = dir + "dxcompiler.dll";
	return Fua_LibrariesLoad((dir + "dxil.dll").GetChars(), g_dxcPath.GetChars());
}

// [Doruk-Aksoy] Whether one small pixel shader compiles and validates on DXC, since a mismatched dxcompiler.dll and dxil.dll load yet reject every shader.
static bool DxcCompiles(Diligent::IRenderDevice *device)
{
	Diligent::ShaderCreateInfo ci;
	ci.Desc.Name = "fua DXC probe";
	ci.Desc.ShaderType = Diligent::SHADER_TYPE_PIXEL;
	ci.Desc.UseCombinedTextureSamplers = true;
	ci.SourceLanguage = Diligent::SHADER_SOURCE_LANGUAGE_HLSL;
	ci.ShaderCompiler = Diligent::SHADER_COMPILER_DXC;
	ci.EntryPoint = "main";
	ci.Source = "float4 main(float4 p : SV_Position) : SV_Target { return p * 0.5; }";
	Diligent::RefCntAutoPtr<Diligent::IShader> shader;
	device->CreateShader(ci, &shader);
	return shader != nullptr;
}

static bool CreateDeviceD3D12(Diligent::IRenderDevice **device, Diligent::IDeviceContext **context, DescriptorLimits &limits, FString &report)
{
	auto *factory = Diligent::GetEngineFactoryD3D12();
	if (factory == nullptr)
	{
		report = "GetEngineFactoryD3D12 returned null";
		return false;
	}
	if (!factory->LoadD3D12())
	{
		report = "d3d12.dll could not be loaded";
		return false;
	}
	Diligent::EngineD3D12CreateInfo ci;
	AskFeatures(ci);
	// [Doruk-Aksoy] No ray tracing asked, as FXC's shader model 5.1 has no ray queries; Diligent keeps it on a capable adapter anyway, so RayTracingAvailable (ComputeRayTracingUsable) leaves it unused.
	ci.Features.RayTracing = Diligent::DEVICE_FEATURE_STATE_DISABLED;
	// [Doruk-Aksoy] Room in the shader-visible heap for a few world pipelines' whole material arrays at once, as Vulkan's pool is sized.
	ci.GPUDescriptorHeapSize[0] = 4 * (kMaxMaterialSlots + kOtherStageResources) + 32768;
	ci.GPUDescriptorHeapDynamicSize[0] = 16384;
	// [Doruk-Aksoy] Textures placed in shared heaps, as a committed resource each made a level's thousands of textures take seconds (deps/patches/DiligentCore 0004).
	ci.TextureHeapSize = ComputeD3D12TextureHeapSize(fua_dg_d3d12_placed);
	// [Doruk-Aksoy] DXC where it loads, compiling the scene's shaders 3 to 12 times faster than FXC and without FXC's optimizer faults; FXC's 5.1 otherwise.
	g_dxc = DxcLoads();
	if (g_dxc) ci.pDxCompilerPath = g_dxcPath.GetChars();
	factory->SetMemoryAllocator(EngineMemoryAllocator());
	factory->CreateDeviceAndContextsD3D12(ci, device, context);
	if (*device == nullptr)
	{
		report = "CreateDeviceAndContextsD3D12 failed -- no usable Direct3D 12 device.";
		return false;
	}
	if (g_dxc && !DxcCompiles(*device))
	{
		g_dxc = false;
		Printf("Direct3D 12: DXC beside the exe fails its own validation (a dxcompiler.dll and dxil.dll from different releases), so shaders compile with FXC\n");
	}
	// [Doruk-Aksoy] Resource binding tier 2 and up has no practical bound on the SRVs a stage sees, so the material array takes all it may.
	const bool bindless = (*device)->GetDeviceInfo().Features.BindlessResources == Diligent::DEVICE_FEATURE_STATE_ENABLED;
	limits = bindless ? DescriptorLimits{ 1000000, 2048, 1000000, 1000000, 2048 } : DescriptorLimits{ 0, 0, 0, 0, 0 };
	SetStorage();
	return true;
}

static void CreateSwapChainD3D12(Diligent::IRenderDevice *device, Diligent::IDeviceContext *context, const Diligent::SwapChainDesc &desc,
	const Diligent::NativeWindow &window, Diligent::ISwapChain **swap)
{
	Diligent::GetEngineFactoryD3D12()->CreateSwapChainD3D12(device, context, desc, Diligent::FullScreenModeDesc{}, window, swap);
}

const DeviceApi *D3D12DeviceApi()
{
	// [Doruk-Aksoy] Diligent frees a released Direct3D 12 object once the GPU is done with it, so nothing is kept, and a DXGI swapchain takes a new window size only when told.
	static const DeviceApi api = { "Direct3D 12", CreateDeviceD3D12, CreateSwapChainD3D12, true, false, nullptr, nullptr, nullptr, false, true, true, false };
	return &api;
}

}} // namespace zx::hwrender

#else

namespace zx { namespace hwrender {
const DeviceApi *D3D12DeviceApi() { return nullptr; }
bool D3D12CompilesWithDxc() { return false; }
}} // namespace zx::hwrender

#endif // FUA_DILIGENT_D3D12

#ifdef FUA_DILIGENT_D3D11

#include "EngineFactoryD3D11.h"

namespace zx { namespace hwrender {

static bool CreateDeviceD3D11(Diligent::IRenderDevice **device, Diligent::IDeviceContext **context, DescriptorLimits &limits, FString &report)
{
	auto *factory = Diligent::GetEngineFactoryD3D11();
	if (factory == nullptr)
	{
		report = "GetEngineFactoryD3D11 returned null";
		return false;
	}
	Diligent::EngineD3D11CreateInfo ci;
	AskFeatures(ci);
	// [Doruk-Aksoy] Feature level 11.0, the least whose compute, storage buffers and texture arrays the backend draws with.
	ci.GraphicsAPIVersion = Diligent::Version{ 11, 0 };
	factory->SetMemoryAllocator(EngineMemoryAllocator());
	factory->CreateDeviceAndContextsD3D11(ci, device, context);
	if (*device == nullptr)
	{
		report = "CreateDeviceAndContextsD3D11 failed -- no usable Direct3D 11 device.";
		return false;
	}
	// [Doruk-Aksoy] No material array: Direct3D 11 binds a fixed few textures a stage, so each material draws with a binding of its own, as on GL.
	limits = DescriptorLimits{ 0, 0, 0, 0, 0 };
	SetStorage();
	return true;
}

static void CreateSwapChainD3D11(Diligent::IRenderDevice *device, Diligent::IDeviceContext *context, const Diligent::SwapChainDesc &desc,
	const Diligent::NativeWindow &window, Diligent::ISwapChain **swap)
{
	Diligent::GetEngineFactoryD3D11()->CreateSwapChainD3D11(device, context, desc, Diligent::FullScreenModeDesc{}, window, swap);
}

const DeviceApi *D3D11DeviceApi()
{
	// [Doruk-Aksoy] Diligent's Direct3D 11 objects are counted by the runtime, which frees each once the GPU is done with it, so nothing is kept, a DXGI swapchain takes a new window size only when told, and a binding's resources go to the context only at its commit.
	static const DeviceApi api = { "Direct3D 11", CreateDeviceD3D11, CreateSwapChainD3D11, true, false, nullptr, nullptr, nullptr, false, true, true, true };
	return &api;
}

}} // namespace zx::hwrender

#else

namespace zx { namespace hwrender {
const DeviceApi *D3D11DeviceApi() { return nullptr; }
}} // namespace zx::hwrender

#endif // FUA_DILIGENT_D3D11
