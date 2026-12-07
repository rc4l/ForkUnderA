// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Which graphics API the backend draws a launch with.

#ifndef ZX_BACKENDCHOICE_COMPUTE_H
#define ZX_BACKENDCHOICE_COMPUTE_H

#include <string>

namespace zx { namespace hwrender {

// [rc4l] vid_backend's values: the retired GL (Legacy), which reads as OpenGL, the backend on Vulkan (Recommended, the default), on WebGPU, and on OpenGL.
// [Doruk-Aksoy] Then the backend on Direct3D 12 and on Direct3D 11, which Windows builds have.
enum { kVidBackendRetiredGL = 0, kVidBackendVulkan = 1, kVidBackendWebGPU = 2, kVidBackendOpenGL = 3, kVidBackendD3D12 = 4, kVidBackendD3D11 = 5 };

// [rc4l] The graphics API the backend's device is made on.
enum BackendApi { kBackendApiVulkan = 0, kBackendApiWebGPU = 1, kBackendApiOpenGL = 2, kBackendApiD3D12 = 3, kBackendApiD3D11 = 4, kBackendApiCount = 5 };

// [Doruk-Aksoy] Which of the backend's APIs this build has, indexed by BackendApi.
struct BuiltApis
{
	bool has[kBackendApiCount];
};

// [Doruk-Aksoy] Which APIs a command line names (-vulkan, -webgpu, -opengl, -d3d12, -d3d11), indexed by BackendApi.
struct AskedApis
{
	bool named[kBackendApiCount];
};

// [Doruk-Aksoy] The API a command line asks for, the first named of Vulkan, OpenGL (or the retired -gl), Direct3D 12, Direct3D 11 and WebGPU, or -1 for none.
int ComputeArgBackendApi(const AskedApis &asked, bool argRetiredGL);

// [Doruk-Aksoy] The API a vid_backend value names: each API by its own value, Vulkan for any other.
BackendApi ComputeApiForVidBackend(int vidBackend);

// [Doruk-Aksoy] The vid_backend value that names an API.
int ComputeVidBackendForApi(BackendApi api);

// [rc4l] The command line's API, else the setting's, when built; else the first the build has of Vulkan, OpenGL, Direct3D 12, Direct3D 11 and WebGPU.
BackendApi ComputeBackendApi(int vidBackend, int argApi, const BuiltApis &built);

// [Doruk-Aksoy] The APIs a launch tries in turn into out, returning how many: the chosen one, then whichever of Vulkan, OpenGL, Direct3D 12 and Direct3D 11 the build has besides, WebGPU never standing in for another.
int ComputeFallbackApis(BackendApi chosen, const BuiltApis &built, BackendApi out[kBackendApiCount]);

// [Doruk-Aksoy] Whether `make` started an API's device, what it left behind on failing let go of by `release`, so the next API tried starts from no device.
template <class Make, class Release>
bool ComputeDeviceOrNothing(Make make, Release release)
{
	if (make()) return true;
	release();
	return false;
}

// [rc4l] vid_backend as this build can honour it: WebGPU in a build whose only renderer it is (a browser's), OpenGL for the retired GL (Legacy), Vulkan for an API not built, else as asked.
int ComputeVidBackendFor(int wanted, const BuiltApis &built);

// [rc4l] Whether the player has a renderer to choose, which a build whose only renderer is WebGPU does not.
bool ComputeVidBackendChoosable(const BuiltApis &built);

// [Doruk-Aksoy] An API's command-line switch without its dash (vulkan, webgpu, opengl, d3d12, d3d11), Vulkan's for any other value.
const char *ComputeBackendApiArgName(BackendApi api);

// [Doruk-Aksoy] A build's APIs by switch name, comma-separated, in the order a player is best served by (Vulkan, OpenGL, Direct3D 12, Direct3D 11, WebGPU).
std::string ComputeBuiltApiList(const BuiltApis &built);

// [Doruk-Aksoy] Whether a fua_dev_fail_apis list (switch names split by commas or spaces, any case) names an API, whose device then pretends it cannot start.
bool ComputeDevApiFails(const char *list, BackendApi api);

// [Doruk-Aksoy] Whether the engine's window must be made able to carry a GL context: on OpenGL, where the platform makes the context Diligent attaches to (GLX on Linux) rather than Diligent itself (Windows).
bool ComputeBackendWindowNeedsGL(BackendApi api, bool appMakesContext);

}} // namespace zx::hwrender

#endif // ZX_BACKENDCHOICE_COMPUTE_H
