// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Milestone 1 of the renderer backend swap: prove DiligentCore links into ForkUnderA and can
// create a Vulkan device in-process, alongside the live GL context.
//
// This deliberately does nothing else. No swapchain, no window, no drawing. The point is to answer
// the three questions that would otherwise be discovered late and expensively:
//   1. does Diligent's CMake and its ThirdParty tree (glslang, SPIRV-Tools, volk) link against a
//      2012-era ZDoom fork without symbol or CRT conflicts,
//   2. does a Vulkan device create on this machine at all, and what does it report,
//   3. does creating it disturb the running OpenGL renderer (it must not -- the two APIs share
//      nothing but the process until a swapchain enters the picture).
//
// Compiled only when FUA_DILIGENT is on; the whole file is empty otherwise, so a normal build is
// byte-identical and carries no Apache-2.0 dependency.

#include "c_dispatch.h"
#include "c_cvars.h"
#include "c_console.h"
#include "i_system.h"   // [Doruk-Aksoy] atterm
#include "v_text.h"   // [rc4l] TEXTCOLOR_ORANGE

#ifdef FUA_DILIGENT

// [rc4l] Diligent's platform macro (PLATFORM_WIN32, _LINUX or _MACOS) comes from the build, as its own targets have it.
#include "RefCntAutoPtr.hpp"
#include "DebugOutput.h"
#include "m_argv.h"
#include "features/hwrender/computation/asyncpipelines_compute.h"
#include "features/hwrender/computation/backendchoice_compute.h"
#include "features/hwrender/computation/diligentmessage_compute.h"
#include "features/hwrender/computation/glapi_compute.h"   // [Doruk-Aksoy] ComputeApiRows, ComputeApiViewportTop
#include "features/hwrender/backendonly.h"   // [rc4l] PrintDiligentMessages
#include "features/handoff/seam.h"   // [rc4l] OnMainThread
#include "features/handoff/computation/queue_compute.h"
#include <algorithm>
#include <atomic>
#include <functional>
#include <string>
#include <thread>
#include <vector>
#include "features/hwrender/diligent/dgdevice.h"
#include "features/hwrender/diligent/dgmemory.h"   // [rc4l] every texture and buffer counted by tag
#include "features/hwrender/diligent/dgreport.h"
#include <cstdarg>
#include "features/telemetry/telemetry.h"   // [rc4l] gpu/make_texture, gpu/make_buffer

EXTERN_CVAR(Int, vid_backend)
EXTERN_CVAR(Bool, fua_dg_async_pipelines)

// [Doruk-Aksoy] The APIs whose devices pretend they cannot start (switch names, as "vulkan,d3d12"), read from the ini before video starts, to walk the fallback on a machine where every device works.
CVAR(String, fua_dev_fail_apis, "", CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)

namespace zx { namespace hwrender {

// [rc4l] Held for the process lifetime once created, so a second probe reports the existing device
// rather than churning one. A real backend would own these; for now they only prove creation works.
static Diligent::RefCntAutoPtr<Diligent::IRenderDevice>  g_device;
static Diligent::RefCntAutoPtr<Diligent::IDeviceContext> g_context;
// [rc4l] The device's descriptor limits, read once it exists; all zero (no bindless) before that or without the feature.
static DescriptorLimits g_limits = { 0, 0, 0, 0, 0 };
// [Doruk-Aksoy] The array's size, worked out again only when the device or fua_dg_slotcap changes, since every batch and dynamic piece asks it every frame.
static unsigned g_slotCapacity = 0;
static void RefreshSlotCapacity();

}} // namespace zx::hwrender

// [rc4l] A smaller device's limits, for drawing as one would (0 is the device's own); the pipelines are rebuilt with the new array size.
CUSTOM_CVAR(Int, fua_dg_slotcap, 0, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
{
	zx::hwrender::RefreshSlotCapacity();
}

namespace zx { namespace hwrender {

static void RefreshSlotCapacity() { g_slotCapacity = ComputeCappedSlotCapacity(g_limits, fua_dg_slotcap); }

unsigned MaterialSlotCapacity() { return g_slotCapacity; }

// [Doruk-Aksoy] The API whose device is being tried or started (BackendDeviceStarts), -1 before the launch asks.
static int g_startedApi = -1;

BackendApi ChosenBackendApi()
{
	return g_startedApi >= 0 ? (BackendApi)g_startedApi : ComputeBackendApi(vid_backend, ArgBackendApi(), BuiltBackendApis());
}

const DeviceApi *ChosenDeviceApi()
{
	// [Doruk-Aksoy] Indexed by BackendApi, each NULL in a build without it.
	static const DeviceApi *const apis[kBackendApiCount] = { VulkanDeviceApi(), WebGPUDeviceApi(), OpenGLDeviceApi(), D3D12DeviceApi(), D3D11DeviceApi() };
	return apis[ChosenBackendApi()];
}

// [rc4l] Route Diligent's own diagnostics to the engine console. Without this a shader that fails to
// compile reports only "failed" and the actual glslang error is invisible -- which cost a build/run
// cycle the first time it happened.
// [rc4l] Diligent's INFO messages are off by default, because they are not for us.
//
// They report normal driver bookkeeping -- swapchain present mode, memory pages, and a full dump of
// every Vulkan extension the device supports -- and they drown the engine console. Errors always
// come through: a shader that fails to compile must not be silent, which is the whole reason this
// callback exists.
// [Doruk-Aksoy] It also prints the backend's own progress and setup lines (DgReport).
CVAR(Bool, fua_dg_verbose, false, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
// [Doruk-Aksoy] Diligent's warnings on the console (a sampler a shader left out, say), which tell a player nothing; fua_dg_validation shows them too.
CVAR(Bool, fua_dg_warnings, false, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
// [Doruk-Aksoy] On at launch, the Khronos validation layer checks every Vulkan call and its messages reach the console, for correctness runs only since it slows every frame; read once, when the device is made, and needs the Vulkan SDK's layer installed.
CVAR(Bool, fua_dg_validation, false, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)

void DgReport(const char *format, ...)
{
	if (!fua_dg_verbose) return;
	va_list args;
	va_start(args, format);
	VPrintf(PRINT_HIGH, format, args);
	va_end(args);
}

// [rc4l] Messages from Diligent's own threads (its thread pool names each worker through this callback), kept for the main thread, whose console it is.
static zx::Queue<std::string> &DiligentMessages()
{
	static zx::Queue<std::string> queue("hwrender/diligent_messages");
	return queue;
}

static void DiligentDebugMessage(Diligent::DEBUG_MESSAGE_SEVERITY sev, const Diligent::Char *msg,
                                 const Diligent::Char *func, const Diligent::Char *file, int line)
{
	const DiligentMessage kind = (sev == Diligent::DEBUG_MESSAGE_SEVERITY_ERROR ||
	                              sev == Diligent::DEBUG_MESSAGE_SEVERITY_FATAL_ERROR) ? DiligentMessage::Error :
	                             (sev == Diligent::DEBUG_MESSAGE_SEVERITY_WARNING) ? DiligentMessage::Warning : DiligentMessage::Info;
	if (!ComputeDiligentMessageShown(kind, fua_dg_verbose, fua_dg_warnings, fua_dg_validation)) return;
	const std::string text = std::string("[Diligent ") + ComputeDiligentMessageTag(kind) + "] " + (msg ? msg : "(null)") + "\n";
	if (!zx::handoff::OnMainThread())
	{
		DiligentMessages().Push(text);
		return;
	}
	zx::hwrender::PrintDiligentMessages();
	Printf("%s", text.c_str());
}

void PrintDiligentMessages()
{
	DiligentMessages().Drain([](const std::string &text) { Printf("%s", text.c_str()); });
}

// [Doruk-Aksoy] At exit, while the console is alive: a device that never got a swapchain (a -host server) skips ShutdownBackend, and its unflushed context's destructor printed to the freed console.
static void DetachDeviceAtExit()
{
	Diligent::SetDebugMessageCallback(nullptr);
	if (g_context) g_context->Flush();
}

static const char *AdapterTypeName(Diligent::ADAPTER_TYPE t)
{
	switch (t)
	{
	case Diligent::ADAPTER_TYPE_DISCRETE:   return "discrete";
	case Diligent::ADAPTER_TYPE_INTEGRATED: return "integrated";
	case Diligent::ADAPTER_TYPE_SOFTWARE:   return "software";
	default:                                return "unknown";
	}
}

// [rc4l] Accessors so the swapchain/pipeline code in dgwindow.cpp shares this one device rather than
// creating a second one -- two Vulkan devices in a process is legal and wasteful.
Diligent::IRenderDevice  *GetDevice()  { return g_device; }
Diligent::IDeviceContext *GetContext() { return g_context; }

void ClampDepthLikeGL(Diligent::GraphicsPipelineDesc &gp)
{
	gp.RasterizerDesc.DepthClipEnable = !(g_device.RawPtr() != nullptr && g_device->GetDeviceInfo().Features.DepthClamp == Diligent::DEVICE_FEATURE_STATE_ENABLED);
}

bool ProbeVulkan(FString &report)
{
	if (g_device)
	{
		// [rc4l] Report on the device that EXISTS rather than refusing.
		//
		// The features line is printed once, when the device is created, which is during startup --
		// before anything can connect to read it. So the one question this command exists to answer
		// ("does this GPU do bindless?") was the one it could not answer, and re-probing cannot help:
		// the device is already up and creating a second one is not what is being asked.
		{
			const auto &f = g_device->GetDeviceInfo( ).Features;
			const auto &rt = g_device->GetAdapterInfo( ).RayTracing;
			const auto &ad = g_device->GetAdapterInfo( );
			report.Format( "Diligent %s device already created\n"
				"  adapter: %s\n"
				"  ray tracing: %s (max recursion %u, caps 0x%x)\n"
				"  bindless resources: %s\n"
				"  shader resource static arrays: %s\n"
				"  shader resource runtime arrays: %s\n"
				"  material slots: %u",
				ChosenDeviceApi()->name, ad.Description,
				f.RayTracing ? "AVAILABLE" : "unavailable",
				(unsigned)rt.MaxRecursionDepth, (unsigned)rt.CapFlags,
				f.BindlessResources ? "yes" : "NO",
				f.ShaderResourceStaticArrays ? "yes" : "NO",
				f.ShaderResourceRuntimeArrays ? "yes" : "NO", MaterialSlotCapacity() );
		}
		return true;
	}

	Diligent::SetDebugMessageCallback(DiligentDebugMessage);

	const DeviceApi *api = ChosenDeviceApi();
	if (!ComputeDeviceOrNothing([&]() { return api->createDevice(&g_device, &g_context, g_limits, report); }, []() { g_context.Release(); g_device.Release(); })) return false;
	atterm(DetachDeviceAtExit);
	RefreshSlotCapacity();
	// [rc4l] A reference never let go, so the device outlives exit: destroying it finalizes glslang, whose global mutex is gone by then on macOS and whose lock aborts the quit, and the dozens of static objects that each hold the device make releasing it any sooner impossible.
	g_device->AddRef();
	if (MaterialSlotCapacity() > 0)
		zx::hwrender::DgReport("Diligent: %u material slots (stage limits %u images, %u samplers)\n", MaterialSlotCapacity(),
			g_limits.perStageSampledImages, g_limits.perStageSamplers);

	// [rc4l] Say whether inline ray tracing is actually available, and at what capability. Building a
	// reflection path on an assumption about the device is how a backend ends up failing on someone
	// else's machine with no clue why.
	{
		const auto &f = g_device->GetDeviceInfo().Features;
		const auto &rt = g_device->GetAdapterInfo().RayTracing;
		zx::hwrender::DgReport("Diligent: ray tracing %s (max recursion %u, caps 0x%x), bindless %s, sampler arrays %s, depth clamp %s\n",
			f.RayTracing ? "AVAILABLE" : "unavailable",
			(unsigned)rt.MaxRecursionDepth, (unsigned)rt.CapFlags,
			f.BindlessResources ? "yes" : "no",
			f.ShaderResourceStaticArrays ? "yes" : "no",
			f.DepthClamp ? "yes" : "no");
	}

	const auto &info = g_device->GetDeviceInfo();
	const auto &adapter = g_device->GetAdapterInfo();
	report.Format("Diligent %s device created\n"
		"  adapter: %s (%s)\n"
		"  API version: %d.%d\n"
		"  device memory: %llu MB",
		api->name, adapter.Description, AdapterTypeName(adapter.Type),
		(int)info.APIVersion.Major, (int)info.APIVersion.Minor,
		(unsigned long long)(adapter.Memory.LocalMemory / (1024 * 1024)));
	return true;
}

const char *BackendApiName() { return ChosenDeviceApi()->name; }

bool CanWaitForGPU() { return ChosenDeviceApi()->canWaitForGPU; }

bool AsyncPipelines() { return zx::hwrender::ComputeAsyncPipelines(fua_dg_async_pipelines, CanWaitForGPU()); }

bool QueuePipelines() { return zx::hwrender::ComputeQueuePipelines(AsyncPipelines(), ChosenDeviceApi()->startsPipelinesFree); }

bool PagePaced() { return ChosenDeviceApi()->pagePaced; }

ApiTraits DeviceTraits() { return ComputeApiTraits(g_device ? ChosenBackendApi() : kBackendApiVulkan); }

void SetViewport(Diligent::IDeviceContext *ctx, const Diligent::Viewport &vp, Diligent::Uint32 targetW, Diligent::Uint32 targetH)
{
	Diligent::Viewport api = vp;
	api.TopLeftY = ComputeApiViewportTop(vp.TopLeftY, vp.Height, (float)targetH, DeviceTraits().rowsFromBottom);
	ctx->SetViewports(1, &api, targetW, targetH);
}

void SetScissor(Diligent::IDeviceContext *ctx, const Diligent::Rect &rect, Diligent::Uint32 targetW, Diligent::Uint32 targetH)
{
	const RowSpan rows = ComputeApiRows(rect.top, rect.bottom, (int)targetH, DeviceTraits().rowsFromBottom);
	const Diligent::Rect api(rect.left, rows.top, rect.right, rows.bottom);
	ctx->SetScissorRects(1, &api, targetW, targetH);
}

void BindTargets(Diligent::IDeviceContext *ctx, Diligent::Uint32 count, Diligent::ITextureView **colors, Diligent::ITextureView *depth)
{
	ctx->SetRenderTargets(count, colors, depth, Diligent::RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
	// [Doruk-Aksoy] Past any target's size.
	const Diligent::Rect whole(0, 0, 32767, 32767);
	ctx->SetScissorRects(1, &whole, 0, 0);
}

void CreateDeviceTexture(const Diligent::TextureDesc &desc, const Diligent::TextureData *data, Diligent::ITexture **out, const char *madeName)
{
	ZX_ZONE("gpu/make_texture");   // [rc4l] a texture made, and its pixels uploaded when it has them
	g_device->CreateTexture(desc, data, out);
	if (ChosenDeviceApi()->keep != nullptr) ChosenDeviceApi()->keep(*out);
	TrackDeviceTexture(*out, desc);
	NoteMadeInPlay("texture", madeName != nullptr ? madeName : desc.Name);
}

void ForEachOnAllCores(int n, const std::function<void(int)> &fn)
{
	std::atomic<int> next{ 0 };
	auto run = [&]() { for (int i = next.fetch_add(1); i < n; i = next.fetch_add(1)) fn(i); };
	const int helpers = std::min(n, std::max(1, (int)std::thread::hardware_concurrency() - 1)) - 1;
	std::vector<std::thread> threads;
	for (int k = 0; k < helpers; k++) threads.emplace_back(run);
	run();
	for (std::thread &th : threads) th.join();
}

void CreateDeviceTextures(const std::vector<DeviceTextureAsk> &asks)
{
	if (!DeviceTraits().makesTexturesInParallel)
	{
		for (const DeviceTextureAsk &a : asks) CreateDeviceTexture(*a.desc, nullptr, a.out, a.madeName);
		return;
	}
	{
		ZX_ZONE("gpu/make_textures_parallel");   // [Doruk-Aksoy] a batch of empty textures made across the cores
		ForEachOnAllCores((int)asks.size(), [&](int i) { g_device->CreateTexture(*asks[i].desc, nullptr, asks[i].out); });
	}
	// [Doruk-Aksoy] What CreateDeviceTexture does beside the making stays on this thread.
	for (const DeviceTextureAsk &a : asks)
	{
		if (ChosenDeviceApi()->keep != nullptr) ChosenDeviceApi()->keep(*a.out);
		TrackDeviceTexture(*a.out, *a.desc);
		NoteMadeInPlay("texture", a.madeName != nullptr ? a.madeName : a.desc->Name);
	}
}

void CreateDeviceBuffer(const Diligent::BufferDesc &desc, const Diligent::BufferData *data, Diligent::IBuffer **out)
{
	ZX_ZONE("gpu/make_buffer");   // [rc4l] a buffer made, and its contents uploaded when it has them
	g_device->CreateBuffer(desc, data, out);
	if (ChosenDeviceApi()->keep != nullptr) ChosenDeviceApi()->keep(*out);
	TrackDeviceBuffer(*out, desc);
	NoteMadeInPlay("buffer", desc.Name);
}

void FreeReleasedObjects(Diligent::ISwapChain *swap)
{
	const DeviceApi *api = ChosenDeviceApi();
	if (api->keep == nullptr) return;
	if (swap != nullptr)
	{
		if (Diligent::ITextureView *rtv = swap->GetCurrentBackBufferRTV()) api->keep(rtv->GetTexture());
		if (Diligent::ITextureView *dsv = swap->GetDepthBufferDSV()) api->keep(dsv->GetTexture());
	}
	api->freeReleased();
}

bool BackendDeviceStarts()
{
	BackendApi order[kBackendApiCount];
	const int count = ComputeFallbackApis(ChosenBackendApi(), BuiltBackendApis(), order);
	FString failed;
	for (int i = 0; i < count; ++i)
	{
		g_startedApi = order[i];
		const DeviceApi *api = ChosenDeviceApi();
		FString report;
		const bool pretendsFailing = ComputeDevApiFails(fua_dev_fail_apis, order[i]);
		if (pretendsFailing) report.Format("fua_dev_fail_apis pretends no %s device can be made", api->name);
		// [Doruk-Aksoy] A device made on the backend's window is only asked now, and made with that window.
		if (!pretendsFailing && (api->probe != nullptr ? api->probe(report) : ProbeVulkan(report)))
		{
			if (i > 0) Printf(TEXTCOLOR_ORANGE "%s; drawing with %s instead.\n", failed.GetChars(), api->name);
			return true;
		}
		if (i > 0) failed += "; ";
		failed.AppendFormat("%s could not start (%s)", api->name, report.GetChars());
	}
	I_FatalError("No renderer could start: %s.", failed.GetChars());
	return false;
}

}} // namespace zx::hwrender

DIAG_ONLY_CCMD( fua_diligent_probe )
{
	FString report;
	const bool ok = zx::hwrender::ProbeVulkan( report );
	Printf( "%s%s\n", ok ? "" : "FAILED: ", report.GetChars( ) );
}

#else // !FUA_DILIGENT

DIAG_ONLY_CCMD( fua_diligent_probe )
{
	Printf( "This build has no Diligent backend (configure with -DFUA_DILIGENT=ON).\n" );
}

#endif // FUA_DILIGENT
