// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] See dggputimer.h; the ring's bookkeeping is features/hwrender/computation/queryring_compute.h, and this file only makes, issues and reads the queries.

#include "features/hwrender/diligent/dggputimer.h"
#include "features/hwrender/diligent/dgshared.h"   // [rc4l] GetDevice
#include "features/hwrender/computation/queryring_compute.h"
#include "features/telemetry/telemetry.h"
#include "features/dynres/dynres.h"   // [rc4l] WantsGpuTime

#include "RenderDevice.h"
#include "Query.h"
#include "RefCntAutoPtr.hpp"

namespace zx { namespace hwrender {

namespace {

struct PassTimer
{
	const char *name;
	zx::telemetry::Counter counter = -1;
	QueryRing ring;
	Diligent::RefCntAutoPtr<Diligent::IQuery> queries[QueryRing::kSlots];
	// [Doruk-Aksoy] On GL each slot is a timestamp at each end (queries the begin, ends the end), as its duration queries cannot nest inside the frame's.
	Diligent::RefCntAutoPtr<Diligent::IQuery> ends[QueryRing::kSlots];
	bool byStamps = false;
	int open = -1;
	bool unsupported = false;
	// [Doruk-Aksoy] Whether the pass was timed since the last collect, as the post-process passes run only on frames with a shader on.
	bool timed = false;
	double lastMs = -1.0;
};

PassTimer g_passes[kGpuPasses] = { { "gpu/frame_ms" }, { "gpu/world_ms" }, { "gpu/2d_ms" }, { "gpu/post_scene_ms" }, { "gpu/post_screen_ms" },
	{ "gpu/decals_ms" }, { "gpu/sorted_ms" } };

// [rc4l] The pass's queries, made the first time it is timed; false, its gauge marked unavailable, where the device has no duration queries.
bool Ready(PassTimer &t)
{
	if (t.counter < 0) t.counter = zx::telemetry::Register(zx::telemetry::CounterSpec{ t.name, "ms", zx::telemetry::CounterKind::Gauge, 0 });
	if (t.unsupported) return false;
	if (t.queries[0]) return true;
	Diligent::IRenderDevice *device = GetDevice();
	t.byStamps = OnOpenGL();
	const Diligent::DEVICE_FEATURE_STATE has = device == nullptr ? Diligent::DEVICE_FEATURE_STATE_DISABLED
		: (t.byStamps ? device->GetDeviceInfo().Features.TimestampQueries : device->GetDeviceInfo().Features.DurationQueries);
	if (has == Diligent::DEVICE_FEATURE_STATE_DISABLED)
	{
		t.unsupported = true;
		zx::telemetry::Set(t.counter, -1.0);
		return false;
	}
	Diligent::QueryDesc qd;
	qd.Name = t.name;
	qd.Type = t.byStamps ? Diligent::QUERY_TYPE_TIMESTAMP : Diligent::QUERY_TYPE_DURATION;
	for (int i = 0; i < QueryRing::kSlots; i++)
	{
		device->CreateQuery(qd, &t.queries[i]);
		if (t.byStamps) device->CreateQuery(qd, &t.ends[i]);
	}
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
	if (t.open < 0 || !t.queries[t.open]) return;
	// [Doruk-Aksoy] A timestamp is taken by EndQuery alone.
	if (t.byStamps) ctx->EndQuery(t.queries[t.open]);
	else ctx->BeginQuery(t.queries[t.open]);
}

void EndGpuPass(Diligent::IDeviceContext *ctx, GpuPass pass)
{
	PassTimer &t = g_passes[pass];
	if (t.open < 0) return;
	Diligent::IQuery *end = t.byStamps ? t.ends[t.open] : t.queries[t.open];
	if (end != nullptr) ctx->EndQuery(end);
	t.open = -1;
}

void CollectGpuPasses()
{
	for (PassTimer &t : g_passes)
	{
		t.ring.Collect([&](int slot)
		{
			if (!t.queries[slot]) return true;
			if (t.byStamps)
			{
				Diligent::QueryDataTimestamp b, e;
				if (!t.ends[slot] || !t.queries[slot]->GetData(&b, sizeof(b)) || !t.ends[slot]->GetData(&e, sizeof(e))) return false;
				t.lastMs = ComputeQueryMs(ComputeStampTicks(b.Counter, e.Counter), e.Frequency);
			}
			else
			{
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
		for (Diligent::RefCntAutoPtr<Diligent::IQuery> &q : t.ends) q.Release();
		t.ring = QueryRing();
		t.open = -1;
		t.lastMs = -1.0;
	}
}

double LastGpuPassMs(GpuPass pass)
{
	return g_passes[pass].lastMs;
}

}} // namespace zx::hwrender
