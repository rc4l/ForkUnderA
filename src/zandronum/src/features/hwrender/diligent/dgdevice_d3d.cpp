// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The backend's device and swapchain on Direct3D 12 and Direct3D 11, made as Vulkan's are, the swapchain apart on the backend's window.

#include "features/hwrender/diligent/dgdevice.h"
#include "zstring.h"

#if defined(FUA_DILIGENT_D3D12) || defined(FUA_DILIGENT_D3D11)

#include "RefCntAutoPtr.hpp"
#include "features/hwrender/computation/glapi_compute.h"   // [Doruk-Aksoy] kGLMinStorageBlockBytes
#include "features/levelmesh/modelmesh.h"   // [Doruk-Aksoy] SetGpuModelStorage

#include "c_cvars.h"

EXTERN_CVAR(Bool, fua_dg_validation)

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
	// [Doruk-Aksoy] FXC's compiles on Diligent's pool, which the GLDEFS shaders' programs take at launch as on Vulkan.
	ci.Features.AsyncShaderCompilation = Diligent::DEVICE_FEATURE_STATE_OPTIONAL;
	ci.EnableValidation = fua_dg_validation;
}

// [Doruk-Aksoy] The storage block a model's resident geometry is held to, the 128 MB a raw view of Direct3D 11's is sure to cover, as on GL.
static void SetStorage()
{
	zx::levelmesh::SetGpuModelStorage(kGLMinStorageBlockBytes);
}

}} // namespace zx::hwrender

#endif

#ifdef FUA_DILIGENT_D3D12

#include "EngineFactoryD3D12.h"

namespace zx { namespace hwrender {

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
	factory->SetMemoryAllocator(EngineMemoryAllocator());
	factory->CreateDeviceAndContextsD3D12(ci, device, context);
	if (*device == nullptr)
	{
		report = "CreateDeviceAndContextsD3D12 failed -- no usable Direct3D 12 device.";
		return false;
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
	// [Doruk-Aksoy] Diligent frees a released Direct3D 12 object once the GPU is done with it, so nothing is kept.
	static const DeviceApi api = { "Direct3D 12", CreateDeviceD3D12, CreateSwapChainD3D12, true, false, nullptr, nullptr, nullptr, false, true, false, false };
	return &api;
}

}} // namespace zx::hwrender

#else

namespace zx { namespace hwrender {
const DeviceApi *D3D12DeviceApi() { return nullptr; }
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
	// [Doruk-Aksoy] Diligent's Direct3D 11 objects are counted by the runtime, which frees each once the GPU is done with it, so nothing is kept.
	static const DeviceApi api = { "Direct3D 11", CreateDeviceD3D11, CreateSwapChainD3D11, true, false, nullptr, nullptr, nullptr, false, true, false, false };
	return &api;
}

}} // namespace zx::hwrender

#else

namespace zx { namespace hwrender {
const DeviceApi *D3D11DeviceApi() { return nullptr; }
}} // namespace zx::hwrender

#endif // FUA_DILIGENT_D3D11
