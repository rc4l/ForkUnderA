// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/hwrender/computation/backendchoice_compute.h"

namespace zx { namespace hwrender {

int ComputeArgBackendApi(bool argVulkan, bool argOpenGL, bool argWebGPU)
{
	if (argVulkan) return kBackendApiVulkan;
	if (argOpenGL) return kBackendApiOpenGL;
	if (argWebGPU) return kBackendApiWebGPU;
	return -1;
}

BackendApi ComputeApiForVidBackend(int vidBackend)
{
	if (vidBackend == kVidBackendWebGPU) return kBackendApiWebGPU;
	if (vidBackend == kVidBackendOpenGL) return kBackendApiOpenGL;
	return kBackendApiVulkan;
}

bool ComputeWantsBackendOnly(int vidBackend, bool argBackend, bool argGL, bool built)
{
	if (!built || argGL) return false;
	return argBackend || vidBackend != kVidBackendGL;
}

bool ComputeFellBack(bool wantedBackendOnly, bool backendStarted)
{
	return wantedBackendOnly && !backendStarted;
}

BackendApi ComputeBackendApi(int vidBackend, int argApi, const BuiltApis &built)
{
	if (argApi >= 0 && argApi < kBackendApiCount && built.has[argApi]) return (BackendApi)argApi;
	const BackendApi asked = ComputeApiForVidBackend(vidBackend);
	if (built.has[asked]) return asked;
	// [Doruk-Aksoy] The first the build has, in the order a player is best served by.
	static const BackendApi kOrder[] = { kBackendApiVulkan, kBackendApiOpenGL, kBackendApiWebGPU };
	for (const BackendApi api : kOrder)
		if (built.has[api]) return api;
	return kBackendApiVulkan;
}

int ComputeFallbackApis(BackendApi chosen, const BuiltApis &built, BackendApi out[kBackendApiCount])
{
	int n = 0;
	out[n++] = chosen;
	static const BackendApi kStandIns[] = { kBackendApiVulkan, kBackendApiOpenGL };
	for (const BackendApi api : kStandIns)
		if (api != chosen && built.has[api]) out[n++] = api;
	return n;
}

int ComputeVidBackendFor(int wanted, const BuiltApis &built)
{
	if (!ComputeVidBackendChoosable(built)) return kVidBackendWebGPU;
	if (wanted == kVidBackendGL || built.has[ComputeApiForVidBackend(wanted)]) return wanted;
	return kVidBackendVulkan;
}

bool ComputeVidBackendChoosable(const BuiltApis &built)
{
	return built.has[kBackendApiVulkan] || built.has[kBackendApiOpenGL] || !built.has[kBackendApiWebGPU];
}

bool ComputeBackendWindowNeedsGL(BackendApi api, bool appMakesContext)
{
	return api == kBackendApiOpenGL && appMakesContext;
}

}} // namespace zx::hwrender
