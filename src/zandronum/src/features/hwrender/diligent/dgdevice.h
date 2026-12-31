// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The backend's device and swapchain made on one graphics API: Vulkan (dgdevice_vk.cpp), WebGPU (dgdevice_wgpu.cpp), OpenGL (dgdevice_gl.cpp) or Direct3D 12 and 11 (dgdevice_d3d.cpp), each NULL in a build without it.

#ifndef ZX_DGDEVICE_H
#define ZX_DGDEVICE_H

#include "RenderDevice.h"
#include "DeviceContext.h"
#include "SwapChain.h"
#include "NativeWindow.h"
#include <cstddef>
#include <functional>
#include <string>
#include <vector>
#include "features/hwrender/computation/materialslots_compute.h"   // [rc4l] DescriptorLimits
#include "features/hwrender/computation/apitraits_compute.h"   // [Doruk-Aksoy] ApiTraits

namespace Diligent { struct IMemoryAllocator; }

class FString;

namespace zx { namespace hwrender {

struct DeviceApi
{
	// [rc4l] The API's name for the console, as in "Vulkan device created".
	const char *name;
	// [rc4l] The device and its context with the backend's optional features asked for, and the descriptor limits the material array is sized from (zero where there is no array); false with the reason in report.
	bool (*createDevice)(Diligent::IRenderDevice **device, Diligent::IDeviceContext **context, DescriptorLimits &limits, FString &report);
	// [rc4l] A swapchain on the window.
	void (*createSwapChain)(Diligent::IRenderDevice *device, Diligent::IDeviceContext *context, const Diligent::SwapChainDesc &desc,
		const Diligent::NativeWindow &window, Diligent::ISwapChain **swap);
	// [rc4l] Whether the CPU can wait for the GPU (an idle wait, a readback mapped at once), which a browser's WebGPU only does asynchronously.
	bool canWaitForGPU;
	// [rc4l] Whether a page's compositor paces the frames (a browser's canvas), which ComputePresentInterval presents at 1.
	bool pagePaced;
	// [rc4l] Keeps a texture or buffer so freeReleased can free its GPU memory once nothing holds it; NULL where releasing it frees it, as on Vulkan.
	void (*keep)(Diligent::IDeviceObject *object);
	// [rc4l] Frees each kept object nothing holds any more, once a present has submitted the frame that last drew with it.
	void (*freeReleased)();
	// [Doruk-Aksoy] For an API whose device is made on the backend's window (OpenGL): whether it will start, asked at launch before that window exists, createDevice being called once it does; NULL where the launch makes the device at once.
	bool (*probe)(FString &report);
	// [Doruk-Aksoy] Whether createDevice made the swapchain too, which createSwapChain then hands over once and a vsync change never remakes (OpenGL's).
	bool swapChainWithDevice;
	// [Doruk-Aksoy] Whether starting a pipeline costs the frame that starts it next to nothing (all but WebGPU's), so ones wanted later are started from the frames (QueuePipelines).
	bool startsPipelinesFree;
	// [Doruk-Aksoy] Whether the swapchain takes its window's size only when made or told (OpenGL's, DXGI's), so each new size of the window's client area is passed on to it.
	bool swapChainSizedOnce;
	// [Doruk-Aksoy] Whether a binding's resources are read only when it is committed (OpenGL's, Direct3D 11's), so one no frame in flight holds can take a new buffer in place.
	bool bindingsReadAtCommit;
};

const DeviceApi *VulkanDeviceApi();
const DeviceApi *WebGPUDeviceApi();
const DeviceApi *OpenGLDeviceApi();
const DeviceApi *D3D12DeviceApi();
const DeviceApi *D3D11DeviceApi();
// [Doruk-Aksoy] Whether this launch's Direct3D 12 device compiles its HLSL with DXC, its DLLs having loaded beside the exe (dgdevice_d3d.cpp).
bool D3D12CompilesWithDxc();
// [Doruk-Aksoy] What names this build in the key of Direct3D bytecode kept on disk, empty without Direct3D.
const char *ShaderBuildTag();
// [Doruk-Aksoy] Removes other builds' bytecode folders in apiFolder untouched for two weeks, never build's own (a no-op without Direct3D).
void PruneShaderBytecode(const char *apiFolder, const char *build);
// [Doruk-Aksoy] Writes key's record of `bytes` beside path and moves it there, so an engine or helper reading at the same time never sees half a file; one kept first by another stays (dgscene.cpp).
void KeepShaderRecord(const std::string &path, const std::string &key, const void *bytes, size_t size);
// [Doruk-Aksoy] Where an OpenGL program's binary for `stage` and the driver's exact text is kept, and its key; false where binaries are not kept this launch (dgdevice_gl.cpp).
bool GLBinaryRecord(int stage, const std::string &driverText, std::string &path, std::string &key);

// [Doruk-Aksoy] The backend's window, made now if it is not yet, and the swapchain's description for it; false with the reason (dgwindow.cpp).
bool BackendSwapChainTarget(Diligent::SwapChainDesc &desc, Diligent::NativeWindow &window, FString &report);
// [rc4l] The API this launch's device is made on (ComputeBackendApi over vid_backend and the command line's -vulkan, -opengl, -d3d12, -d3d11 or -webgpu), from those the build has.
const DeviceApi *ChosenDeviceApi();

// [rc4l] ChosenDeviceApi's canWaitForGPU, for the readbacks and idle waits that need it.
bool CanWaitForGPU();

// [rc4l] Whether pipelines are made in the background (ComputeAsyncPipelines over fua_dg_async_pipelines and CanWaitForGPU).
bool AsyncPipelines();

// [Doruk-Aksoy] ComputeQueuePipelines over AsyncPipelines and ChosenDeviceApi's startsPipelinesFree.
bool QueuePipelines();

// [rc4l] ChosenDeviceApi's pagePaced, for the present interval.
bool PagePaced();

// [Doruk-Aksoy] What the started device's API does its own way (ComputeApiTraits), Vulkan's before a device starts.
ApiTraits DeviceTraits();

// [Doruk-Aksoy] A viewport or scissor set on the context with its rows mirrored where they count from the bottom (ComputeApiRows), so it covers the rows Vulkan's would; a whole target's needs neither.
void SetViewport(Diligent::IDeviceContext *ctx, const Diligent::Viewport &vp, Diligent::Uint32 targetW, Diligent::Uint32 targetH);
void SetScissor(Diligent::IDeviceContext *ctx, const Diligent::Rect &rect, Diligent::Uint32 targetW, Diligent::Uint32 targetH);
// [Doruk-Aksoy] Targets bound to be drawn into, whole, as every pipeline keeps to a scissor (CreatePipeline) and the last pass's would stay.
void BindTargets(Diligent::IDeviceContext *ctx, Diligent::Uint32 count, Diligent::ITextureView **colors, Diligent::ITextureView *depth);

// [rc4l] A texture or buffer made on the device and kept by its API (DeviceApi::keep); NULL in out when it could not be made.
// [rc4l] madeName names it in fua_dg_made where desc.Name is a tag many share, as every material's is.
void CreateDeviceTexture(const Diligent::TextureDesc &desc, const Diligent::TextureData *data, Diligent::ITexture **out, const char *madeName = nullptr);
void CreateDeviceBuffer(const Diligent::BufferDesc &desc, const Diligent::BufferData *data, Diligent::IBuffer **out);
// [Doruk-Aksoy] One empty texture CreateDeviceTextures makes: its description, its fua_dg_made name and where it goes.
struct DeviceTextureAsk
{
	const Diligent::TextureDesc *desc;
	const char *madeName;
	Diligent::ITexture **out;
};
// [Doruk-Aksoy] Each ask's texture made as CreateDeviceTexture makes it, on several threads where the device's traits say so (makesTexturesInParallel).
void CreateDeviceTextures(const std::vector<DeviceTextureAsk> &asks);
// [Doruk-Aksoy] fn for 0..n-1 across every core but one, this thread among them, as Diligent's own compile pool spreads its compiles.
void ForEachOnAllCores(int n, const std::function<void(int)> &fn);
// [rc4l] A GPU object made under kind and name, counted when the level is being played rather than loaded (dgframe.cpp, fua_dg_made).
void NoteMadeInPlay(const char *kind, const char *name);
// [Doruk-Aksoy] While on, what is made is made ahead on the device's pool, which no frame waits on, so NoteMadeInPlay counts none of it.
void NoteMadeAhead(bool on);

// [rc4l] After a present: keeps the swapchain's own textures, which a resize makes again, and frees every kept object nothing holds any more.
void FreeReleasedObjects(Diligent::ISwapChain *swap);

// [Doruk-Aksoy] The allocator a device factory is given before it makes the device, so Diligent's memory goes through the engine's operator new, counted and traced by features/telemetry (mem/allocations_live, fua_allocsites) as the rest is.
Diligent::IMemoryAllocator *EngineMemoryAllocator();
// [Doruk-Aksoy] An aligned block cut from operator new, so it is counted and traced too; freed with FreeAlignedNew.
void *AllocateAlignedNew(size_t size, size_t alignment);
void FreeAlignedNew(void *ptr);

}} // namespace zx::hwrender

#endif // ZX_DGDEVICE_H
