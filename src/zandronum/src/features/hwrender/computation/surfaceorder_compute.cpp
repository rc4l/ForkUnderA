// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/hwrender/computation/surfaceorder_compute.h"
#include "features/hwrender/computation/radixsort_compute.h"

#include <algorithm>
#include <cstddef>
#include <string.h>
#include <vector>

namespace zx { namespace hwrender {



static bool IsAdditive(const TranslucentDraw &d) { return d.blend == 2; }

// [Doruk-Aksoy] The last word on a tie: a piece with no actor first, then by its actor's record, then creation order, so the tic stream and the CPU path tie alike.
static unsigned long long TieOrder(const TranslucentDraw &d)
{
	return d.who >= 0 ? ((unsigned long long)(d.who + 1) << 32) | d.first : d.first;
}

bool ComputeDrawsBefore(const TranslucentDraw &a, const TranslucentDraw &b)
{
	// [rc4l] A decal is a STAGE, not a distance. This is the whole of the fix.
	//
	// GL never sorts a decal against anything: its renderer draws each wall's decals as passengers of
	// the wall they are glued to, walking the sidedef's attached list, in a pass that finishes before
	// sprites begin. Position in the order comes from what a thing IS.
	//
	// Reconstructing that from distance is what has failed three times, and it fails in a way that
	// looks like bad luck rather than a wrong rule: two coplanar quads differ in distance only by
	// where each centre happens to fall, so which of a scorch and a glow lands second depends on the
	// geometry of the pair. Answering it for the pair on screen -- a nudge, an exact-equality
	// tie-break, a coincidence radius -- fixes that pair and leaves the next one. Continuous fire
	// found the next one immediately: a scorch from one bolt overlapping the glow of another, too far
	// apart to be called coincident, ordered by distance, and eating a dark ring out of the middle of
	// the flash.
	//
	// So the stage decides, and inside it the order is GL's: additive last, because additive blending
	// only brightens and so can only be lost by being buried, then oldest first, which is the
	// attachment order GL walks.
	const bool aDecal = a.decal, bDecal = b.decal;
	if (aDecal != bDecal) return aDecal;

	if (aDecal)
	{
		if (IsAdditive(a) != IsAdditive(b)) return !IsAdditive(a);
		return TieOrder(a) < TieOrder(b);
	}

	// [rc4l] Then the plane layers, farthest first, a plane ahead of what shares its layer: a medkit under water is drawn before the water over it.
	if (a.layer != b.layer) return a.layer > b.layer;
	if (a.plane != b.plane) return a.plane;

	// Everything else is back to front, as it was.
	if (a.distSq != b.distSq) return a.distSq > b.distSq;

	// [rc4l] At equal distance, additive still draws last, and then the buffer offset decides.
	//
	// std::sort is not stable, so two draws at one distance traded places between frames and
	// flickered through each other. Falling back to creation order makes equal distances resolve the
	// same way every frame.
	if (IsAdditive(a) != IsAdditive(b)) return !IsAdditive(a);
	return TieOrder(a) < TieOrder(b);
}

TranslucentSortKey ComputeTranslucentSortKey(const TranslucentDraw &d)
{
	TranslucentSortKey k;
	k.lo = TieOrder(d);
	const unsigned long long additive = IsAdditive(d) ? 1ull : 0ull;
	// [rc4l] Decals are a stage ahead of everything (the top bit clear), ordered additive last then oldest first.
	if (d.decal)
	{
		k.hi = additive << 62;
		return k;
	}
	// [rc4l] Then farther plane layers first, a plane ahead of its layer, farther first, additive last; a non-negative float's bits rise with it, so their complement falls.
	unsigned bits;
	memcpy(&bits, &d.distSq, sizeof(bits));
	const unsigned long long layer = (unsigned long long)(0xffff - (d.layer < 0 ? 0 : d.layer > 0xffff ? 0xffff : d.layer));
	k.hi = (1ull << 63) | (layer << 47) | ((d.plane ? 0ull : 1ull) << 46) | ((unsigned long long)(~bits) << 14) | (additive << 13);
	return k;
}

void ComputeSortTranslucentOrder(std::vector<TranslucentOrder> &keys, std::vector<TranslucentHalf> &halves, std::vector<TranslucentHalf> &scratch, std::vector<TranslucentOrder> &moved)
{
	// [Doruk-Aksoy] Sorted by the high half alone, so the low half's passes and moving whole keys are spared, then each run of equal high halves put in its low halves' order.
	const size_t n = keys.size();
	halves.resize(n);
	for (size_t i = 0; i < n; i++) halves[i] = TranslucentHalf{ keys[i].key.hi, (unsigned)i };
	ComputeRadixSort<8>(halves, scratch, [](const TranslucentHalf &h, int b) { return (unsigned)(h.hi >> (8 * b)) & 0xFF; });
	for (size_t lo = 0, hi = 0; lo < n; lo = hi)
	{
		for (hi = lo + 1; hi < n && halves[hi].hi == halves[lo].hi; ) hi++;
		// [Doruk-Aksoy] An insertion sort, stable and quick on the runs of one or two that ties make.
		for (size_t k = lo + 1; k < hi; k++)
		{
			const TranslucentHalf h = halves[k];
			size_t j = k;
			for (; j > lo && keys[h.place].key.lo < keys[halves[j - 1].place].key.lo; j--) halves[j] = halves[j - 1];
			halves[j] = h;
		}
	}
	moved.resize(n);
	for (size_t k = 0; k < n; k++) moved[k] = keys[halves[k].place];
	keys.swap(moved);
}

bool ComputeMayStandBetween(float x, float y, const FlatFootprint &item, const FlatFootprint &plane)
{
	// [Doruk-Aksoy] What the eye sees the item through lies within the item's half width of the line to its middle, so that line is held against the plane's ground grown by as much.
	const float halfX = 0.5f * (item.maxX - item.minX), halfY = 0.5f * (item.maxY - item.minY);
	const float from[2] = { x, y }, by[2] = { item.minX + halfX - x, item.minY + halfY - y };
	const float lo[2] = { plane.minX - halfX, plane.minY - halfY }, hi[2] = { plane.maxX + halfX, plane.maxY + halfY };
	float enter = 0.f, leave = 1.f;
	for (int a = 0; a < 2; a++)
	{
		if (by[a] == 0.f)
		{
			if (from[a] < lo[a] || from[a] > hi[a]) return false;
			continue;
		}
		const float t1 = (lo[a] - from[a]) / by[a], t2 = (hi[a] - from[a]) / by[a];
		enter = std::max(enter, std::min(t1, t2));
		leave = std::min(leave, std::max(t1, t2));
	}
	return enter <= leave;
}

namespace {

// [Doruk-Aksoy] A height some translucent planes lie at, and the ground they lie over between them.
struct PlaneHeight { float h; FlatFootprint area; std::vector<int> planes; };

// [Doruk-Aksoy] The most pairs of a plane and a draw a pass looks at for heights it need not split at, past which it splits at the rest.
const size_t kHeightPairs = 16384;

// [rc4l] A floor seen from above hides what is below it; a ceiling seen from below, what is above.
bool Beyond(float lo, float hi, float h, float eyeZ)
{
	return eyeZ >= h ? hi <= h && lo < h : lo >= h && hi > h;
}

int LayerOf(float lo, float hi, float eyeZ, const std::vector<PlaneHeight> &heights)
{
	int layer = 0;
	for (const PlaneHeight &k : heights) layer += Beyond(lo, hi, k.h, eyeZ) ? 1 : 0;
	return layer;
}

// [Doruk-Aksoy] Whether planes at this height may stand in front of any part of any item.
bool HidesAny(const PlaneHeight &k, const BlendSpan *spans, int n, const BlendEye &eye)
{
	for (int i = 0; i < n; i++)
		if ((eye.z >= k.h ? spans[i].lo < k.h : spans[i].hi > k.h) && ComputeMayStandBetween(eye.x, eye.y, spans[i].area, k.area)) return true;
	return false;
}

}

int ComputeBlendLayers(const BlendSpan *spans, int n, const BlendEye &eye, size_t pieceLimit, int *layers, bool *planes, std::vector<BlendPiece> &pieces)
{
	pieces.clear();
	std::vector<PlaneHeight> heights;
	for (int i = 0; i < n; i++)
	{
		planes[i] = spans[i].surface && spans[i].lo == spans[i].hi;
		if (!planes[i]) continue;
		const FlatFootprint &a = spans[i].area;
		const auto at = std::find_if(heights.begin(), heights.end(), [&](const PlaneHeight &k) { return k.h == spans[i].lo; });
		if (at == heights.end()) heights.push_back({ spans[i].lo, a, { i } });
		else
		{
			at->planes.push_back(i);
			at->area = { std::min(at->area.minX, a.minX), std::max(at->area.maxX, a.maxX), std::min(at->area.minY, a.minY), std::max(at->area.maxY, a.maxY) };
		}
	}
	heights.erase(std::remove_if(heights.begin(), heights.end(), [&](const PlaneHeight &k) { return !HidesAny(k, spans, n, eye); }), heights.end());
	if (!heights.empty())
	{
		std::vector<BlendView> views(n);
		for (int i = 0; i < n; i++) views[i] = ComputeBlendView(spans[i], eye);
		size_t pairs = kHeightPairs;
		heights.erase(std::remove_if(heights.begin(), heights.end(), [&](const PlaneHeight &k) {
			if (ComputeHeightSplits(spans, views.data(), n, k.planes, eye, pairs)) return false;
			// [Doruk-Aksoy] Left to distance, its planes lose the place ahead of their layer that only a height splitting the order has.
			for (int p : k.planes) planes[p] = false;
			return true;
		}), heights.end());
	}
	std::sort(heights.begin(), heights.end(), [](const PlaneHeight &a, const PlaneHeight &b) { return a.h < b.h; });
	for (int i = 0; i < n; i++)
	{
		const BlendSpan &s = spans[i];
		layers[i] = LayerOf(s.lo, s.hi, eye.z, heights);
		if (!s.cuts) continue;
		size_t across = 0;
		for (const PlaneHeight &k : heights) across += k.h > s.lo && k.h < s.hi ? 1 : 0;
		if (across == 0 || pieces.size() + across + 1 > pieceLimit) continue;
		layers[i] = -1;
		float from = s.lo;
		for (const PlaneHeight &k : heights)
		{
			if (k.h <= s.lo || k.h >= s.hi) continue;
			pieces.push_back({ i, from, k.h, LayerOf(from, k.h, eye.z, heights) });
			from = k.h;
		}
		pieces.push_back({ i, from, s.hi, LayerOf(from, s.hi, eye.z, heights) });
	}
	return (int)heights.size();
}

bool ComputePiecesBefore(const ScenePiece &a, const ScenePiece &b)
{
	// Correctness first: blended after opaque, always.
	const int ba = (a.blendMode != 0), bb = (b.blendMode != 0);
	if (ba != bb) return ba < bb;
	// Then batching: identical state adjacent, so it draws once.
	if (a.material != b.material) return a.material < b.material;
	if (a.baseTex != b.baseTex) return a.baseTex < b.baseTex;
	return a.place < b.place;
}

} }   // namespace zx::hwrender
