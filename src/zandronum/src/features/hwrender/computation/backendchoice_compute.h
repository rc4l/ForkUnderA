// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Which renderer a launch draws with: the backend unless the player chose GL (Legacy) or the backend cannot start, and on which graphics API.

#ifndef ZX_BACKENDCHOICE_COMPUTE_H
#define ZX_BACKENDCHOICE_COMPUTE_H

namespace zx { namespace hwrender {

// [rc4l] vid_backend's values: GL (Legacy), the backend on Vulkan (Recommended, the default), on WebGPU, and on OpenGL.
enum { kVidBackendGL = 0, kVidBackendVulkan = 1, kVidBackendWebGPU = 2, kVidBackendOpenGL = 3 };

// [rc4l] The graphics API the backend's device is made on.
enum BackendApi { kBackendApiVulkan = 0, kBackendApiWebGPU = 1, kBackendApiOpenGL = 2, kBackendApiCount = 3 };

// [Doruk-Aksoy] Which of the backend's APIs this build has, indexed by BackendApi.
struct BuiltApis
{
	bool has[kBackendApiCount];
};

// [Doruk-Aksoy] The API a command line asks for (-vulkan, -opengl, -webgpu, in that order of precedence), or -1 for none.
int ComputeArgBackendApi(bool argVulkan, bool argOpenGL, bool argWebGPU);

// [Doruk-Aksoy] The API a vid_backend value names: WebGPU and OpenGL by their own values, Vulkan for any other.
BackendApi ComputeApiForVidBackend(int vidBackend);

// [rc4l] Whether a launch asks for the backend alone: -gl and a backend argument override vid_backend, -gl winning, and a build without the backend never does.
bool ComputeWantsBackendOnly(int vidBackend, bool argBackend, bool argGL, bool built);

// [Doruk-Aksoy] Whether a launch fell back: it asked for the backend alone and the backend could not start, so GL (Legacy) draws alone, never with the backend beside it.
bool ComputeFellBack(bool wantedBackendOnly, bool backendStarted);

// [rc4l] The command line's API, else the setting's, when built; else the first the build has of Vulkan, OpenGL and WebGPU.
BackendApi ComputeBackendApi(int vidBackend, int argApi, const BuiltApis &built);

// [Doruk-Aksoy] The APIs a launch tries in turn into out, returning how many: the chosen one, then whichever of Vulkan and OpenGL the build has besides, WebGPU never standing in for another.
int ComputeFallbackApis(BackendApi chosen, const BuiltApis &built, BackendApi out[kBackendApiCount]);

// [rc4l] vid_backend as this build can honour it: WebGPU in a build whose only renderer it is (a browser's), Vulkan for an API not built, else as asked.
int ComputeVidBackendFor(int wanted, const BuiltApis &built);

// [rc4l] Whether the player has a renderer to choose, which a build whose only renderer is WebGPU does not.
bool ComputeVidBackendChoosable(const BuiltApis &built);

// [Doruk-Aksoy] Whether the engine's window must be made able to carry a GL context: on OpenGL, where the platform makes the context Diligent attaches to (GLX on Linux) rather than Diligent itself (Windows).
bool ComputeBackendWindowNeedsGL(BackendApi api, bool appMakesContext);

}} // namespace zx::hwrender

#endif // ZX_BACKENDCHOICE_COMPUTE_H
