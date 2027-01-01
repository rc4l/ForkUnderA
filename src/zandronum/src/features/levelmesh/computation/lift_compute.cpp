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

bool ComputePutLift(LiftTable &t, int slot, const LiftEntry &e)
{
	if (slot < 0 || (size_t)(slot + 1) * kLiftFloats > t.values.size()) return false;
	const float now[kLiftFloats] = { e.bakedBottom, e.bakedTop, e.nowBottom, e.nowTop, e.vConst, e.vPerZ };
	float *at = &t.values[(size_t)slot * kLiftFloats];
	bool changed = false;
	for (int i = 0; i < kLiftFloats; i++) if (at[i] != now[i]) { changed = true; at[i] = now[i]; }
	return changed;
}

// [Doruk-Aksoy] One changed entry listed for the next send, or the whole table owed once the list is full.
static void NoteLift(LiftTable &t, unsigned slot)
{
	if (t.whole) return;
	if (t.writes.size() >= kMaxLiftWrites) { t.whole = true; t.writes.clear(); return; }
	t.writes.push_back(slot);
}

void ComputeNoteLifts(LiftTable &t, const std::vector<unsigned> &slots)
{
	for (const unsigned slot : slots) NoteLift(t, slot);
}

void ComputeSetLift(LiftTable &t, int slot, const LiftEntry &e)
{
	if (ComputePutLift(t, slot, e)) NoteLift(t, (unsigned)slot);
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

void ComputeLiftedSortSpan(const LiftTable &t, int slot, float &centre, float &lo, float &hi)
{
	if (slot < 0 || (size_t)(slot + 1) * kLiftFloats > t.values.size()) return;
	const float *at = &t.values[(size_t)slot * kLiftFloats];
	const LiftEntry e = { at[0], at[1], at[2], at[3], at[4], at[5] };
	centre = ComputeLiftedY(e, centre);
	lo = ComputeLiftedY(e, lo);
	hi = ComputeLiftedY(e, hi);
}

float ComputeBakedY(const LiftTable &t, int slot, float y)
{
	if (slot < 0 || (size_t)(slot + 1) * kLiftFloats > t.values.size()) return y;
	const float *at = &t.values[(size_t)slot * kLiftFloats];
	const LiftEntry back = { at[2], at[3], at[0], at[1], 0.f, 0.f };
	return ComputeLiftedY(back, y);
}

void ComputeLiftsSent(LiftTable &t)
{
	t.writes.clear();
	t.whole = false;
}

bool ComputeLiftOrderOf(const float *h, int n, LiftOrder &out)
{
	out.n = 0;
	if (n < 0 || n > kMaxLiftPlanes) return false;
	// [Doruk-Aksoy] Insertion sort, stable, over at most kMaxLiftPlanes.
	for (int i = 0; i < n; i++)
	{
		int j = i;
		while (j > 0 && h[out.rank[j - 1]] > h[i]) { out.rank[j] = out.rank[j - 1]; j--; }
		out.rank[j] = (unsigned char)i;
	}
	for (int i = 0; i < n; i++) out.tie[i] = i > 0 && h[out.rank[i]] == h[out.rank[i - 1]];
	out.n = n;
	return true;
}

bool ComputeLiftOrderHolds(const LiftOrder &o, const float *hNow, int n)
{
	if (n != o.n) return false;
	for (int i = 1; i < n; i++)
	{
		const float below = hNow[o.rank[i - 1]], at = hNow[o.rank[i]];
		if (o.tie[i] ? below != at : !(below < at)) return false;
	}
	return true;
}

int ComputeBoundPlanes(bool glow, bool gradient)
{
	return gradient ? 4 : glow ? 2 : 0;
}

bool ComputeBoundPlanesHeld(const float *was, const float *now, int bound)
{
	for (int i = 0; i < bound; i++) if (was[i] != now[i]) return false;
	return true;
}

int ComputeWallLiftPlane(const float *h, int n, float z)
{
	for (int i = 0; i < n; i++) if (h[i] == z) return i;
	return -1;
}

unsigned long long ComputeLiftShapeMix(unsigned long long shape, unsigned long long value)
{
	return (shape ^ value) * 1099511628211ull;
}

bool ComputeWallPartBake(const float *h, int n, float ztop, float zbottom, float anchor, float vAnchor, float texHeight, bool vShift, WallPartLift &out)
{
	out = WallPartLift();
	if (texHeight == 0.f) return false;
	out.topPlane = ComputeWallLiftPlane(h, n, ztop);
	out.bottomPlane = ComputeWallLiftPlane(h, n, zbottom);
	out.anchorPlane = ComputeWallLiftPlane(h, n, anchor);
	if (out.topPlane < 0 || out.bottomPlane < 0 || out.anchorPlane < 0) return false;
	out.bakedTop = ztop;
	out.bakedBottom = zbottom;
	out.bakedAnchor = anchor;
	out.vAnchor = vAnchor;
	out.texHeight = texHeight;
	out.vShift = vShift;
	return true;
}

LiftEntry ComputeWallPartLift(const WallPartLift &b, const float *hNow, float texTopNow)
{
	LiftEntry e;
	e.bakedBottom = b.bakedBottom;
	e.bakedTop = b.bakedTop;
	e.nowBottom = hNow[b.bottomPlane];
	e.nowTop = hNow[b.topPlane];
	const float anchorNow = hNow[b.anchorPlane];
	float vAnchorNow = zx::surfaces::ComputeWallV(anchorNow, texTopNow, b.texHeight);
	if (b.vShift) vAnchorNow -= std::floor(vAnchorNow);
	e.vPerZ = 1.f / b.texHeight;
	// [Doruk-Aksoy] The anchor's v lands on vAnchorNow, and v runs on along the wall at the texture's own rate.
	e.vConst = (vAnchorNow - b.vAnchor) + e.vPerZ * (anchorNow - b.bakedAnchor);
	return e;
}

bool ComputeLiftSettles(unsigned lastMs, unsigned nowMs)
{
	return nowMs - lastMs >= kLiftSettleMs;
}

}} // namespace zx::levelmesh
