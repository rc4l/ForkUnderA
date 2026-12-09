// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] See dggputimer.h; the ring's bookkeeping is features/hwrender/computation/queryring_compute.h, and this file only makes, issues and reads the queries.

#include "features/hwrender/diligent/dggputimer.h"
#include "features/hwrender/diligent/dgshared.h"   // [rc4l] GetDevice
#include "features/hwrender/computation/queryring_compute.h"
#include "features/hwrender/computation/elapsedchain_compute.h"
#include "features/telemetry/telemetry.h"
#include "features/dynres/dynres.h"   // [rc4l] WantsGpuTime

#include "RenderDevice.h"
#include "DeviceContext.h"   // [rc4l] Declares IQuery through Diligent's own Query.h; a bare "Query.h" finds dxsdk's first.
#include "RefCntAutoPtr.hpp"

namespace zx { namespace hwrender {

namespace {

struct PassTimer
{
	const char *name;
	zx::telemetry::Counter counter = -1;
	QueryRing ring;
	Diligent::RefCntAutoPtr<Diligent::IQuery> queries[QueryRing::kSlots];
	// [Doruk-Aksoy] On GL each slot is the chain's marks at the pass's two ends rather than a query of its own.
	long long begins[QueryRing::kSlots] = {}, ends[QueryRing::kSlots] = {};
	bool chained = false;
	bool made = false;
	int open = -1;
	bool unsupported = false;
	// [Doruk-Aksoy] Whether the pass was timed since the last collect, as the post-process passes run only on frames with a shader on.
	bool timed = false;
	double lastMs = -1.0;
};

PassTimer g_passes[kGpuPasses] = { { "gpu/frame_ms" }, { "gpu/world_ms" }, { "gpu/2d_ms" }, { "gpu/post_scene_ms" }, { "gpu/post_screen_ms" },
	{ "gpu/decals_ms" }, { "gpu/sorted_ms" } };

// [Doruk-Aksoy] GL's segments, one elapsed query running between each two pass boundaries, made as the chain first reaches each slot.
ElapsedChain g_chain;
Diligent::RefCntAutoPtr<Diligent::IQuery> g_segments[ElapsedChain::kSegments];

Diligent::QueryDesc DurationDesc(const char *name)
{
	Diligent::QueryDesc qd;
	qd.Name = name;
	qd.Type = Diligent::QUERY_TYPE_DURATION;
	return qd;
}

// [Doruk-Aksoy] Ends the running segment and begins the next one, returning the boundary's mark.
long long MarkChain(Diligent::IDeviceContext *ctx, int depthDelta)
{
	const ElapsedChain::Step s = g_chain.Mark(depthDelta);
	if (s.end >= 0 && g_segments[s.end]) ctx->EndQuery(g_segments[s.end]);
	if (s.begin >= 0)
	{
		if (!g_segments[s.begin]) GetDevice()->CreateQuery(DurationDesc("gpu/segment"), &g_segments[s.begin]);
		if (g_segments[s.begin]) ctx->BeginQuery(g_segments[s.begin]);
	}
	return s.mark;
}

// [Doruk-Aksoy] A segment's ms once its result is in; a slot whose query could not be made counts nothing.
bool ReadSegment(int slot, double &ms)
{
	if (!g_segments[slot]) { ms = 0.0; return true; }
	Diligent::QueryDataDuration d;
	if (!g_segments[slot]->GetData(&d, sizeof(d))) return false;
	ms = ComputeQueryMs(d.Duration, d.Frequency);
	return true;
}

// [rc4l] The pass's queries, made the first time it is timed; false, its gauge marked unavailable, where the device has no duration queries.
bool Ready(PassTimer &t)
{
	if (t.counter < 0) t.counter = zx::telemetry::Register(zx::telemetry::CounterSpec{ t.name, "ms", zx::telemetry::CounterKind::Gauge, 0 });
	if (t.unsupported) return false;
	if (t.made) return true;
	Diligent::IRenderDevice *device = GetDevice();
	if (device == nullptr || device->GetDeviceInfo().Features.DurationQueries == Diligent::DEVICE_FEATURE_STATE_DISABLED)
	{
		t.unsupported = true;
		zx::telemetry::Set(t.counter, -1.0);
		return false;
	}
	// [Doruk-Aksoy] Where elapsed queries cannot nest (GL), the passes share the chain's segments.
	t.chained = DeviceTraits().chainsTimerQueries;
	if (!t.chained)
		for (int i = 0; i < QueryRing::kSlots; i++) device->CreateQuery(DurationDesc(t.name), &t.queries[i]);
	t.made = true;
	return true;
}

} // namespace

void BeginGpuPass(Diligent::IDeviceContext *ctx, GpuPass pass)
{
	PassTimer &t = g_passes[pass];
	// [rc4l] features/dynres reads the frame's time with telemetry off too.
	const bool wanted = zx::telemetry::g_enabled || (pass == kGpuFrame && zx::dynres::WantsGpuTime());
	if (!wanted || t.open >= 0 || !Ready(t)) return;
	t.open = t.ring.Begin();
	t.timed = true;
	if (t.open < 0) return;
	if (t.chained)
	{
		t.begins[t.open] = MarkChain(ctx, +1);
		t.ends[t.open] = -1;
	}
	else if (t.queries[t.open]) ctx->BeginQuery(t.queries[t.open]);
}

void EndGpuPass(Diligent::IDeviceContext *ctx, GpuPass pass)
{
	PassTimer &t = g_passes[pass];
	if (t.open < 0) return;
	if (t.chained) t.ends[t.open] = MarkChain(ctx, -1);
	else if (t.queries[t.open]) ctx->EndQuery(t.queries[t.open]);
	t.open = -1;
}

void CollectGpuPasses()
{
	for (PassTimer &t : g_passes)
	{
		t.ring.Collect([&](int slot)
		{
			if (t.chained)
			{
				double ms = 0.0;
				const ElapsedChain::Span span = g_chain.SpanMs(t.begins[slot], t.ends[slot], ms, ReadSegment);
				if (span == ElapsedChain::kWaiting) return false;
				if (span == ElapsedChain::kLost) return true;
				t.lastMs = ms;
			}
			else
			{
				if (!t.queries[slot]) return true;
				Diligent::QueryDataDuration d;
				if (!t.queries[slot]->GetData(&d, sizeof(d))) return false;
				t.lastMs = ComputeQueryMs(d.Duration, d.Frequency);
			}
			zx::telemetry::Set(t.counter, t.lastMs);
			return true;
		});
		// [Doruk-Aksoy] A pass that did not run since and has nothing left to read cost nothing, rather than holding its last time.
		if (!t.timed && t.ring.Idle() && t.counter >= 0 && !t.unsupported) zx::telemetry::Set(t.counter, 0.0);
		t.timed = false;
	}
}

void ReleaseGpuPasses()
{
	for (PassTimer &t : g_passes)
	{
		for (Diligent::RefCntAutoPtr<Diligent::IQuery> &q : t.queries) q.Release();
		t.ring = QueryRing();
		t.made = false;
		t.open = -1;
		t.lastMs = -1.0;
	}
	for (Diligent::RefCntAutoPtr<Diligent::IQuery> &q : g_segments) q.Release();
	g_chain = ElapsedChain();
}

double LastGpuPassMs(GpuPass pass)
{
	return g_passes[pass].lastMs;
}

}} // namespace zx::hwrender
