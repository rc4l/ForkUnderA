// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/levelmesh/computation/lift_compute.h"
#include "features/surfaces/computation/walluv_compute.h"   // [Doruk-Aksoy] ComputeWallV, the v a bake gives

#include <cmath>

namespace zx { namespace levelmesh {

LiftEntry ComputeFlatLift(float baked, float now)
{
	LiftEntry e = { baked, baked, now, now, 0.f, 0.f };
	return e;
}

float ComputeLiftedY(const LiftEntry &e, float y)
{
	if (e.nowBottom == e.bakedBottom && e.nowTop == e.bakedTop) return y;
	const float span = e.bakedTop - e.bakedBottom;
	if (span <= 0.f) return e.nowBottom + (y - e.bakedBottom);
	if (y >= e.bakedTop) return e.nowTop;
	if (y <= e.bakedBottom) return e.nowBottom;
	return e.nowBottom + (y - e.bakedBottom) * ((e.nowTop - e.nowBottom) / span);
}

float ComputeLiftedV(const LiftEntry &e, float y, float v)
{
	return v + e.vConst - e.vPerZ * (ComputeLiftedY(e, y) - y);
}

int ComputeAllocLift(LiftTable &t)
{
	if (!t.spare.empty())
	{
		const int slot = t.spare.back();
		t.spare.pop_back();
		return slot;
	}
	const unsigned entries = (unsigned)(t.values.size() / kLiftFloats);
	if (entries >= kMaxLifts) return -1;
	t.values.resize(t.values.size() + kLiftFloats, 0.f);
	if (!t.whole) t.writes.push_back(entries);
	return (int)entries;
}

void ComputeFreeLift(LiftTable &t, int slot)
{
	if (slot >= 0 && (size_t)(slot + 1) * kLiftFloats <= t.values.size()) t.spare.push_back(slot);
}

void ComputeSetLift(LiftTable &t, int slot, const LiftEntry &e)
{
	if (slot < 0 || (size_t)(slot + 1) * kLiftFloats > t.values.size()) return;
	const float now[kLiftFloats] = { e.bakedBottom, e.bakedTop, e.nowBottom, e.nowTop, e.vConst, e.vPerZ };
	float *at = &t.values[(size_t)slot * kLiftFloats];
	bool same = true;
	for (int i = 0; i < kLiftFloats; i++) if (at[i] != now[i]) { same = false; at[i] = now[i]; }
	if (same || t.whole) return;
	if (t.writes.size() >= kMaxLiftWrites) { t.whole = true; t.writes.clear(); return; }
	t.writes.push_back((unsigned)slot);
}

void ComputeClearLifts(LiftTable &t)
{
	t.values.clear();
	t.writes.clear();
	t.spare.clear();
	t.whole = true;
}

bool ComputeLiftAway(const LiftTable &t, int slot)
{
	if (slot < 0 || (size_t)(slot + 1) * kLiftFloats > t.values.size()) return false;
	const float *at = &t.values[(size_t)slot * kLiftFloats];
	return at[2] != at[0] || at[3] != at[1] || at[4] != 0.f;
}

void ComputeLiftsSent(LiftTable &t)
{
	t.writes.clear();
	t.whole = false;
}

unsigned ComputeWallLiftOrder(const float h[4])
{
	unsigned order = 0;
	for (int i = 0; i < 4; i++)
		for (int j = i + 1; j < 4; j++)
			order = order * 3u + (h[i] < h[j] ? 0u : h[i] == h[j] ? 1u : 2u);
	return order;
}

int ComputeWallLiftPlane(const float h[4], float z)
{
	for (int i = 0; i < 4; i++) if (h[i] == z) return i;
	return -1;
}

bool ComputeWallPartBake(const float h[4], float ztop, float zbottom, float vTop, float texHeight, bool vShift, WallPartLift &out)
{
	out = WallPartLift();
	if (texHeight == 0.f) return false;
	out.topPlane = ComputeWallLiftPlane(h, ztop);
	out.bottomPlane = ComputeWallLiftPlane(h, zbottom);
	if (out.topPlane < 0 || out.bottomPlane < 0) return false;
	out.bakedTop = ztop;
	out.bakedBottom = zbottom;
	out.vTop = vTop;
	out.texHeight = texHeight;
	out.vShift = vShift;
	return true;
}

LiftEntry ComputeWallPartLift(const WallPartLift &b, const float hNow[4], float texTopNow)
{
	LiftEntry e;
	e.bakedBottom = b.bakedBottom;
	e.bakedTop = b.bakedTop;
	e.nowBottom = hNow[b.bottomPlane];
	e.nowTop = hNow[b.topPlane];
	float vTopNow = zx::surfaces::ComputeWallV(e.nowTop, texTopNow, b.texHeight);
	if (b.vShift) vTopNow -= std::floor(vTopNow);
	e.vPerZ = 1.f / b.texHeight;
	// [Doruk-Aksoy] The top's v lands on vTopNow, and v runs on down the wall at the texture's own rate.
	e.vConst = (vTopNow - b.vTop) + e.vPerZ * (e.nowTop - e.bakedTop);
	return e;
}

bool ComputeLiftSettles(unsigned lastMs, unsigned nowMs)
{
	return nowMs - lastMs >= kLiftSettleMs;
}

}} // namespace zx::levelmesh
