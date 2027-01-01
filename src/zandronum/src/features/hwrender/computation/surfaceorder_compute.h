// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Which translucent draw goes down first.
//
// GL never sorts a decal against a sprite. Its renderer has fixed passes -- the opaque world, then
// each wall's decals drawn as passengers of the wall they are glued to, then one back-to-front list
// of translucent things -- so a decal's place comes from what it IS. The Diligent backend has one
// merged list and must reconstruct that from numbers, which is where every layering fault so far has
// come from: a scorch painted over its own glow, a scorch over the impact flash, a decal over a
// sprite.
//
// The reason those took so long is that the finished picture cannot say which of two draws landed
// second, so each attempt was aimed at a symptom. Here the inputs are stated and the answer is a
// bool, so a rule that never fires is visible immediately rather than after a play session. The
// "additive draws last" rule shipped requiring the two distances to be EXACTLY equal, and coplanar
// quads with different centres never are: it had never once run, and looked exactly like a rule that
// was firing and losing.
//
// Header-pure and engine-free, so the ordering is unit-tested off-engine and the backend stays thin
// glue around it.

#ifndef ZX_SURFACEORDER_COMPUTE_H
#define ZX_SURFACEORDER_COMPUTE_H

#include "features/hwrender/computation/flatplane_compute.h"
#include "features/hwrender/computation/heightsplit_compute.h"

#include <cstddef>
#include <vector>

namespace zx { namespace hwrender {

// One entry in the translucent pass, reduced to what the order actually depends on.
struct TranslucentDraw
{
	float    distSq;        // squared distance from the camera to this draw's centre
	int      blend;         // 0 opaque/alpha-tested, 1 translucent, 2 additive, 3 fuzz
	bool     decal = false; // paint on a surface: coplanar with it, and depth-biased to win against it
	unsigned first;         // vertex offset, which is creation order: older marks have smaller ones
	// [Doruk-Aksoy] The actor a sprite piece draws, whose record order breaks a tie ahead of the offset so the tic stream and the CPU path agree, or -1.
	int      who = -1;
	// [rc4l] How many translucent level planes lie between it and the eye, and whether it is one of them (ComputeBlendLayers).
	int      layer = 0;
	bool     plane = false;
};


// Strict weak ordering: true when `a` must be drawn BEFORE `b`.
//
// Decals first, as a stage, because that is what they are -- paint on the surfaces the world pass
// just drew, finished before anything standing in front of them. Within the stage: additive last,
// then oldest first, which is the sidedef attachment order GL walks. Everything else back to front.
//
// The distances of two coplanar quads differ only by where each centre falls, so ordering marks
// against each other by distance answers a question the numbers cannot actually settle.
bool ComputeDrawsBefore(const TranslucentDraw &a, const TranslucentDraw &b);

// [rc4l] ComputeDrawsBefore as one 128-bit number per draw, compared high then low, so a sort compares two integers rather than walking the rule; `distSq` must not be negative, as a squared distance is not.
struct TranslucentSortKey
{
	unsigned long long hi, lo;
	bool operator<(const TranslucentSortKey &o) const { return hi != o.hi ? hi < o.hi : lo < o.lo; }
};
TranslucentSortKey ComputeTranslucentSortKey(const TranslucentDraw &d);

// [Doruk-Aksoy] A translucent draw's key with its place in the list, as the sort moves them.
struct TranslucentOrder
{
	TranslucentSortKey key;
	unsigned index;
};

// [Doruk-Aksoy] A key's high half with the place in the list its key has, which the sort moves rather than the whole key.
struct TranslucentHalf
{
	unsigned long long hi;
	unsigned place;
};

// [Doruk-Aksoy] Sorts by key, equal keys kept in their order, with halves and scratch as the radix sort's two buffers and moved as keys' second.
void ComputeSortTranslucentOrder(std::vector<TranslucentOrder> &keys, std::vector<TranslucentHalf> &halves, std::vector<TranslucentHalf> &scratch, std::vector<TranslucentOrder> &moved);

// [Doruk-Aksoy] How far behind a floor or ceiling the eye must be, in map units, before the pass leaves it out, so neither eye of a stereo view loses a sloped one.
constexpr float kFacesAwayBy = 8.f;

// [Doruk-Aksoy] Whether a floor or ceiling through (x, y, z) with unit normal n, in mesh space with y up, shows the eye its back, which the rasterizer would cull after it was sorted and sent.
inline bool ComputeFacesAway(const float n[3], float x, float y, float z, float eyeX, float eyeY, float eyeZ)
{
	return n[0] * (eyeX - x) + n[1] * (eyeY - y) + n[2] * (eyeZ - z) < -kFacesAwayBy;
}

// [Doruk-Aksoy] A piece of item `item` from height lo to hi, and the layer it lies in.
struct BlendPiece { int item; float lo, hi; int layer; };

// [Doruk-Aksoy] Whether something over `plane` may stand between an eye at (x, y) and something over `item`, never missing one that does.
bool ComputeMayStandBetween(float x, float y, const FlatFootprint &item, const FlatFootprint &plane);

// [rc4l] GL's GLDrawList sort against translucent flats: layers[i] counts the level-plane heights item i lies wholly beyond from the eye, planes[i] marks the planes, and the return is how many heights split the order.
// [Doruk-Aksoy] uzdoom@9f9c1eb18a HWDrawList::SortWallIntoPlane and SortSpriteIntoPlane: an item that may be cut and stands across such heights is, its layer -1 and its parts in pieces, while any other counts as on the eye's side, as does one past pieceLimit.
// [Doruk-Aksoy] A height that is in front of nothing splits nothing, so a level's far floors cut no sprite, and nor does one whose planes distance already has in order (ComputeHeightSplits).
int ComputeBlendLayers(const BlendSpan *spans, int n, const BlendEye &eye, size_t pieceLimit, int *layers, bool *planes, std::vector<BlendPiece> &pieces);

// [rc4l] The BUILD-time order: which piece's vertices go into the buffer before which.
//
// A different question from the one above, and it was answered by a lambda inside BuildSceneBuffer
// with three rules stacked in it -- opaque before blended, then material, then base texture. Two of
// those are batching (put identical state together so it draws once); one is CORRECTNESS, because a
// translucent surface has to be drawn after everything it shows through and cannot be sorted into
// the middle of the opaque run. Mixing the two in one unlabelled comparator is how the correctness
// half gets "tidied up" later by someone reading it all as batching.
//
// Materials and textures compare as opaque handles: the values mean nothing, they only have to
// order consistently, which is what puts equal state next to itself.
struct ScenePiece
{
	int         blendMode;    // 0 opaque/alpha-tested, non-zero blended
	const void *material;
	const void *baseTex;      // the animation identity: two frames of one flat share a material
	int         place = 0;    // [Doruk-Aksoy] the subsector or sidedef it stands on, so one batch's neighbours on the map lie together
};

bool ComputePiecesBefore(const ScenePiece &a, const ScenePiece &b);

// [rc4l] Whether two runs of n vertices sit in exactly the same places, which lets a translucent surface whose picture moved but whose geometry did not (a scrolling waterfall) be patched without re-sorting the scene.
template <typename A, typename B>
bool ComputeSamePositions(const A *a, const B *b, unsigned n)
{
	for (unsigned i = 0; i < n; i++)
		if (a[i].x != b[i].x || a[i].y != b[i].y || a[i].z != b[i].z) return false;
	return true;
}

// [Doruk-Aksoy] A piece's blend mode as its batch keeps it: 0 opaque or alpha-tested, 2 additive, 1 any other translucent style.
inline int ComputeBatchBlend(int blendMode) { return blendMode == 2 ? 2 : (blendMode != 0 ? 1 : 0); }

// [Doruk-Aksoy] The box n vertices occupy, lowest corner in mn and highest in mx, inside out (1e30 above -1e30) for none, as a translucent batch's culling box is kept once its one piece moves.
template <typename V>
void ComputeBoxOf(const V *v, unsigned n, float mn[3], float mx[3])
{
	mn[0] = mn[1] = mn[2] = 1e30f;
	mx[0] = mx[1] = mx[2] = -1e30f;
	for (unsigned i = 0; i < n; i++)
	{
		const float at[3] = { v[i].x, v[i].y, v[i].z };
		for (int a = 0; a < 3; a++)
		{
			if (at[a] < mn[a]) mn[a] = at[a];
			if (at[a] > mx[a]) mx[a] = at[a];
		}
	}
}

} }   // namespace zx::hwrender

#endif
