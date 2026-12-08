// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] UZDoom's sprite shadows: who casts one, how far out, and how dark it is drawn.

#ifndef ZX_SPRITESHADOW_COMPUTE_H
#define ZX_SPRITESHADOW_COMPUTE_H

namespace zx { namespace sprites {

// [Doruk-Aksoy] r_actorspriteshadow's modes: none, only +CASTSPRITESHADOW actors, and every monster and player too.
enum { kShadowsOff = 0, kShadowsFlagged = 1, kShadowsAlways = 2 };

// [Doruk-Aksoy] How tall a shadow is against its sprite, as UZDoom squashes it.
const float kSpriteShadowScaleY = 0.15f;

// [Doruk-Aksoy] What R_ShouldDrawSpriteShadow reads of an actor; the op and destination are its style's after CheckFuzz.
struct SpriteShadowIn
{
	int  mode;        // [Doruk-Aksoy] r_actorspriteshadow
	bool cast;        // [Doruk-Aksoy] +CASTSPRITESHADOW
	bool noShadow;    // [Doruk-Aksoy] +NOSPRITESHADOW
	bool monster;     // [Doruk-Aksoy] +ISMONSTER
	bool player;
	bool flatOrWall;  // [Doruk-Aksoy] a flat or wall sprite, whose shadow UZDoom never draws
	int  blendOp, destAlpha;
};

// [Doruk-Aksoy] uzdoom@5446a1a355's R_ShouldDrawSpriteShadow: a flagged actor always, and under mode 2 any monster or player not +NOSPRITESHADOW whose style is plain or translucent.
bool ComputeSpriteShadowCast(const SpriteShadowIn &in);

// [Doruk-Aksoy] uzdoom@15159a3c19: within r_actorspriteshadowdist of the view, measured in three dimensions.
bool ComputeSpriteShadowInRange(double dx, double dy, double dz, double maxDist);

// [Doruk-Aksoy] uzdoom@ad49d52b1c: the shadow's alpha, the actor's times r_actorspriteshadowalpha, thinned over r_actorspriteshadowfadeheight above the floor when that is above 0.
float ComputeSpriteShadowAlpha(float trans, float shadowAlpha, float fadeHeight, double heightAboveFloor);

// [Doruk-Aksoy] How far beyond its actor a shadow sorts, enough to tell apart in a squared distance across a map.
const float kSpriteShadowSortPush = 0.0625f;

// [Doruk-Aksoy] uzdoom@8d9d56c339: a shadow's sort point, its actor's (x, y, z) moved kSpriteShadowSortPush away from the view, unmoved at the view itself.
void ComputeSpriteShadowSortPoint(float viewX, float viewY, float viewZ, float &x, float &y, float &z);

}} // namespace zx::sprites

#endif // ZX_SPRITESHADOW_COMPUTE_H
