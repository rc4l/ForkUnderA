// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/hwrender/computation/backendchoice_compute.h"

#include <cctype>
#include <string>

namespace zx { namespace hwrender {

namespace {

// [Doruk-Aksoy] Every API in the order a player is best served by, which the command line, a build's first choice and the fallback all follow.
const BackendApi kPreferred[kBackendApiCount] = { kBackendApiVulkan, kBackendApiOpenGL, kBackendApiD3D12, kBackendApiD3D11, kBackendApiWebGPU };

// [Doruk-Aksoy] Each API's vid_backend value, indexed by BackendApi.
const int kVidBackendOf[kBackendApiCount] = { kVidBackendVulkan, kVidBackendWebGPU, kVidBackendOpenGL, kVidBackendD3D12, kVidBackendD3D11 };

}

int ComputeArgBackendApi(const AskedApis &asked, bool argRetiredGL)
{
	for (const BackendApi api : kPreferred)
		if (asked.named[api] || (api == kBackendApiOpenGL && argRetiredGL)) return api;
	return -1;
}

BackendApi ComputeApiForVidBackend(int vidBackend)
{
	for (const BackendApi api : kPreferred)
		if (kVidBackendOf[api] == vidBackend) return api;
	return kBackendApiVulkan;
}

int ComputeVidBackendForApi(BackendApi api)
{
	return kVidBackendOf[api];
}

BackendApi ComputeBackendApi(int vidBackend, int argApi, const BuiltApis &built)
{
	if (argApi >= 0 && argApi < kBackendApiCount && built.has[argApi]) return (BackendApi)argApi;
	const BackendApi asked = ComputeApiForVidBackend(vidBackend);
	if (built.has[asked]) return asked;
	for (const BackendApi api : kPreferred)
		if (built.has[api]) return api;
	return kBackendApiVulkan;
}

int ComputeFallbackApis(BackendApi chosen, const BuiltApis &built, BackendApi out[kBackendApiCount])
{
	int n = 0;
	out[n++] = chosen;
	for (const BackendApi api : kPreferred)
		if (api != chosen && api != kBackendApiWebGPU && built.has[api]) out[n++] = api;
	return n;
}

int ComputeVidBackendFor(int wanted, const BuiltApis &built)
{
	if (!ComputeVidBackendChoosable(built)) return kVidBackendWebGPU;
	if (wanted == kVidBackendRetiredGL) wanted = kVidBackendOpenGL;
	if (built.has[ComputeApiForVidBackend(wanted)]) return wanted;
	return kVidBackendVulkan;
}

bool ComputeVidBackendChoosable(const BuiltApis &built)
{
	for (const BackendApi api : kPreferred)
		if (api != kBackendApiWebGPU && built.has[api]) return true;
	return !built.has[kBackendApiWebGPU];
}

bool ComputeBackendWindowNeedsGL(BackendApi api, bool appMakesContext)
{
	return api == kBackendApiOpenGL && appMakesContext;
}

const char *ComputeBackendApiArgName(BackendApi api)
{
	static const char *const kArgNameOf[kBackendApiCount] = { "vulkan", "webgpu", "opengl", "d3d12", "d3d11" };
	return kArgNameOf[api >= 0 && api < kBackendApiCount ? api : kBackendApiVulkan];
}

std::string ComputeBuiltApiList(const BuiltApis &built)
{
	std::string out;
	for (const BackendApi api : kPreferred)
	{
		if (!built.has[api]) continue;
		if (!out.empty()) out += ",";
		out += ComputeBackendApiArgName(api);
	}
	return out;
}

bool ComputeDevApiFails(const char *list, BackendApi api)
{
	if (list == nullptr) return false;
	const std::string name = ComputeBackendApiArgName(api);
	std::string word;
	// [Doruk-Aksoy] One pass past the end, so the last word is judged as the others are at their separator.
	for (const char *p = list;; p++)
	{
		const char c = *p;
		if (c == '\0' || c == ',' || c == ' ')
		{
			if (word == name) return true;
			word.clear();
			if (c == '\0') return false;
		}
		else word += (char)std::tolower((unsigned char)c);
	}
}

}} // namespace zx::hwrender
