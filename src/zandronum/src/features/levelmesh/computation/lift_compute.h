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
// [Doruk-Aksoy] Whether entry slot still moves its vertices away from where they were baked, false for one the table does not hold.
bool ComputeLiftAway(const LiftTable &t, int slot);
// [Doruk-Aksoy] A level's table, empty and owed whole.
void ComputeClearLifts(LiftTable &t);
// [Doruk-Aksoy] After a send: nothing owed.
void ComputeLiftsSent(LiftTable &t);

// [Doruk-Aksoy] A wall's four plane heights (front floor, front ceiling, back floor, back ceiling) as their six pairwise orders, which decide every part's span and existence, so walls whose order holds keep their shape.
unsigned ComputeWallLiftOrder(const float h[4]);
// [Doruk-Aksoy] Which of the four is at z, -1 for none.
int ComputeWallLiftPlane(const float h[4], float z);

// [Doruk-Aksoy] A level wall part as baked: the planes its top and bottom stand on, its span, its v at the top and its texture's height.
struct WallPartLift
{
	int topPlane = -1, bottomPlane = -1;
	float bakedTop = 0.f, bakedBottom = 0.f;
	float vTop = 0.f;          // [Doruk-Aksoy] after the bake's whole-texture shift
	float texHeight = 0.f;
	bool vShift = false;       // [Doruk-Aksoy] whether the bake took whole textures off v (CheckTexturePosition)
};

// [Doruk-Aksoy] A part spanning zbottom..ztop on planes h with v vTop at its top, false when either end stands on no plane or the texture has no height.
bool ComputeWallPartBake(const float h[4], float ztop, float zbottom, float vTop, float texHeight, bool vShift, WallPartLift &out);
// [Doruk-Aksoy] That part's entry with its planes at hNow and its texture's top at texTopNow, as a bake there would place it.
LiftEntry ComputeWallPartLift(const WallPartLift &b, const float hNow[4], float texTopNow);

// [Doruk-Aksoy] Whether a wall lifted last at lastMs has stood still long enough by nowMs to be baked once more, which puts its seam splits back exactly.
bool ComputeLiftSettles(unsigned lastMs, unsigned nowMs);
const unsigned kLiftSettleMs = 250;

}} // namespace zx::levelmesh

#endif
