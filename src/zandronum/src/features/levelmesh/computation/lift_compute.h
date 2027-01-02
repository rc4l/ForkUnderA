// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The lift table the level's vertex shader moves baked flats and walls by, and the rules that say when a moved plane may move them there instead of baking them again.

#ifndef ZX_LIFT_COMPUTE_H
#define ZX_LIFT_COMPUTE_H

#include <cstddef>
#include <vector>

namespace zx { namespace levelmesh {

// [Doruk-Aksoy] One entry: the span its vertices were baked over, the span it covers now, and how its texture's v follows.
struct LiftEntry
{
	float bakedBottom, bakedTop, nowBottom, nowTop;
	float vConst, vPerZ;   // [Doruk-Aksoy] a vertex's v gains vConst less vPerZ times how far it rose
};

// [Doruk-Aksoy] The floats an entry takes in the table the shader reads (binding Lifts).
const int kLiftFloats = 6;
// [Doruk-Aksoy] The most entries the table holds, past which a surface rebuilds as it did before.
const unsigned kMaxLifts = 262144;
// [Doruk-Aksoy] The most entries one frame's writes list before the whole table is sent instead.
const unsigned kMaxLiftWrites = 65536;

// [Doruk-Aksoy] A level flat baked at height baked, standing at now.
LiftEntry ComputeFlatLift(float baked, float now);

// [Doruk-Aksoy] The kSceneVS lift of a vertex at height y, step for step: the baked span's ends go exactly to the span's ends now and a point between them goes in proportion.
float ComputeLiftedY(const LiftEntry &e, float y);
// [Doruk-Aksoy] And of its texture v, given where it was baked.
float ComputeLiftedV(const LiftEntry &e, float y, float v);

// [Doruk-Aksoy] The table and what changed in it since the backend last sent it.
struct LiftTable
{
	std::vector<float> values;      // [Doruk-Aksoy] kLiftFloats per entry
	std::vector<unsigned> writes;   // [Doruk-Aksoy] entries written since the last send
	bool whole = true;              // [Doruk-Aksoy] send all of it instead
	std::vector<int> spare;         // [Doruk-Aksoy] entries given back, handed out again first
};

// [Doruk-Aksoy] A new entry, which lifts nothing until it is set; -1 once kMaxLifts are taken.
int ComputeAllocLift(LiftTable &t);
// [Doruk-Aksoy] An entry its surface no longer needs, for the next ComputeAllocLift.
void ComputeFreeLift(LiftTable &t, int slot);
// [Doruk-Aksoy] Entry slot set to e, listed for the next send when it changed.
void ComputeSetLift(LiftTable &t, int slot, const LiftEntry &e);
// [Doruk-Aksoy] Entry slot set to e without listing it, for lanes that each set entries of their own; whether it changed and so is owed a ComputeNoteLifts.
bool ComputePutLift(LiftTable &t, int slot, const LiftEntry &e);
// [Doruk-Aksoy] The entries ComputePutLift changed, listed for the next send.
void ComputeNoteLifts(LiftTable &t, const std::vector<unsigned> &slots);
// [Doruk-Aksoy] Whether entry slot still moves its vertices away from where they were baked, false for one the table does not hold.
bool ComputeLiftAway(const LiftTable &t, int slot);
// [Doruk-Aksoy] A translucent piece's sort centre and height span moved as entry slot of t draws its vertices now, unchanged for a slot the table does not hold.
void ComputeLiftedSortSpan(const LiftTable &t, int slot, float &centre, float &lo, float &hi);
// [Doruk-Aksoy] The baked height entry slot of t draws at height y, the other way about, and y itself for a slot the table does not hold.
float ComputeBakedY(const LiftTable &t, int slot, float y);
// [Doruk-Aksoy] A level's table, empty and owed whole.
void ComputeClearLifts(LiftTable &t);
// [Doruk-Aksoy] After a send: nothing owed.
void ComputeLiftsSent(LiftTable &t);

// [Doruk-Aksoy] The most plane heights a wall's lift watches: its sectors' four, both sides' 3D floor planes and its light list's.
const int kMaxLiftPlanes = 32;

// [Doruk-Aksoy] A wall's plane heights ranked as baked, ties kept, which decide every piece's span, band and existence, so a wall whose ranking holds keeps its shape.
struct LiftOrder
{
	int n = 0;
	unsigned char rank[kMaxLiftPlanes];   // [Doruk-Aksoy] the planes from lowest to highest
	bool tie[kMaxLiftPlanes];             // [Doruk-Aksoy] whether rank[i] stood level with rank[i - 1]
};

// [Doruk-Aksoy] The ranking of n heights, false past kMaxLiftPlanes.
bool ComputeLiftOrderOf(const float *h, int n, LiftOrder &out);
// [Doruk-Aksoy] Whether heights hNow still rank as o did, no two crossing, meeting or parting.
bool ComputeLiftOrderHolds(const LiftOrder &o, const float *hNow, int n);
// [Doruk-Aksoy] How many of a wall's heights, its front floor and ceiling and then its back's, a piece's glow (the front's) or colour gradient (either side's) is measured from.
int ComputeBoundPlanes(bool glow, bool gradient);
// [Doruk-Aksoy] Whether the first bound of the heights stand where they were.
bool ComputeBoundPlanesHeld(const float *was, const float *now, int bound);
// [Doruk-Aksoy] Which of the n heights is at z, -1 for none.
int ComputeWallLiftPlane(const float *h, int n, float z);
// [Doruk-Aksoy] A running mix of what a wall's lift relies on staying the same (its 3D floors, their flags, its light list's entries).
unsigned long long ComputeLiftShapeMix(unsigned long long shape, unsigned long long value);

// [Doruk-Aksoy] A level wall piece as baked: the planes its top and bottom stand on, and the plane its texture is hung from with the v there.
struct WallPartLift
{
	int topPlane = -1, bottomPlane = -1, anchorPlane = -1;
	float bakedTop = 0.f, bakedBottom = 0.f, bakedAnchor = 0.f;
	float vAnchor = 0.f;       // [Doruk-Aksoy] after the bake's whole-texture shift
	float texHeight = 0.f;
	bool vShift = false;       // [Doruk-Aksoy] whether the bake took whole textures off v at the anchor (CheckTexturePosition)
};

// [Doruk-Aksoy] A piece spanning zbottom..ztop on planes h whose texture has v vAnchor at height anchor, false when an end or the anchor stands on no plane or the texture has no height.
bool ComputeWallPartBake(const float *h, int n, float ztop, float zbottom, float anchor, float vAnchor, float texHeight, bool vShift, WallPartLift &out);
// [Doruk-Aksoy] That piece's entry with its planes at hNow and its texture's top at texTopNow, as a bake there would place it.
LiftEntry ComputeWallPartLift(const WallPartLift &b, const float *hNow, float texTopNow);

// [Doruk-Aksoy] Whether a wall lifted last at lastMs has stood still long enough by nowMs to be baked once more, which puts its seam splits back exactly.
bool ComputeLiftSettles(unsigned lastMs, unsigned nowMs);
const unsigned kLiftSettleMs = 250;

}} // namespace zx::levelmesh

#endif
