// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] vid_fps: the engine's part of a frame and the backend's, split where the backend starts drawing, and the frames the backend drew in its last whole second.

#include "features/hwrender/backendonly.h"

#include "stats.h"
#include "i_system.h"
#include "features/hwrender/computation/rendererrate_compute.h"
#include "features/telemetry/telemetry.h"

namespace zx { namespace hwrender {

static cycle_t       g_frameClock;
static RendererRate  g_backendRate = ComputeRateStart();

void FrameTimingBegin()
{
	g_frameClock.Reset();
	g_frameClock.Clock();
}

// [rc4l] The time since the last split, added to its telemetry counter, and the clock started again for the next part of the frame.
static double Split(zx::telemetry::Counter counter)
{
	g_frameClock.Unclock();
	const double ms = g_frameClock.TimeMS();
	zx::telemetry::Add(counter, ms);
	g_frameClock.Reset();
	g_frameClock.Clock();
	return ms;
}

static const zx::telemetry::Counter s_engineMs = zx::telemetry::Register(zx::telemetry::CounterSpec{ "frame/engine_ms", "ms", zx::telemetry::CounterKind::Time, 0 });
static const zx::telemetry::Counter s_backendMs = zx::telemetry::Register(zx::telemetry::CounterSpec{ "frame/backend_ms", "ms", zx::telemetry::CounterKind::Time, 0 });

void EngineFrameDone() { Split(s_engineMs); }
void BackendFrameDone() { ComputeRateFrame(g_backendRate, I_MSTime(), Split(s_backendMs)); }
bool BackendRateLive() { return ComputeRateLive(g_backendRate, I_MSTime()); }

void BackendRateShown(int &ms, int &fps)
{
	ms = g_backendRate.shownMs;
	fps = g_backendRate.shownFps;
}

}} // namespace zx::hwrender
