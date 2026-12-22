// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_ACTORCHANGE_COMPUTE_H
#define ZX_ACTORCHANGE_COMPUTE_H

namespace zx { namespace decoratemethods {

// [Doruk-Aksoy] uzdoom's 1e37, the default of a speed or angle a call leaves out.
const double kUnsetDouble = 1e37;

// [Doruk-Aksoy] A value given, or fallback where the call left it at kUnsetDouble.
double ComputeGivenOr(double v, double fallback);

struct MethodVec3
{
	double x, y, z;
};

// [Doruk-Aksoy] uzdoom Actor.VelFromAngle and Thrust: speed along angle in degrees, z left at 0.
MethodVec3 ComputeVelFromAngle(double speed, double angle);

// [Doruk-Aksoy] uzdoom Actor.Vel3DFromAngle: speed along angle and pitch in degrees, a positive pitch aiming down.
MethodVec3 ComputeVel3DFromAngle(double speed, double angle, double pitch);

// [Doruk-Aksoy] uzdoom Actor.SinkMobj's floorclip, done set once it reached the height and sinks no further.
double ComputeSinkFloorClip(double floorclip, double height, double speed, bool *done);

// [Doruk-Aksoy] uzdoom Actor.RaiseMobj's floorclip, done set once it reached 0, where it stops.
double ComputeRaiseFloorClip(double floorclip, double speed, bool *done);

// [Doruk-Aksoy] A damage SetDamage stores, kept below the bits ours marks a damage expression with, which it would otherwise run.
int ComputeLiteralDamage(int damage);

// [Doruk-Aksoy] uzdoom Actor.CheckUnmorph's timing: a timed morph whose time came.
bool ComputeUnmorphDue(int unmorphTime, int levelTime);

// [Doruk-Aksoy] Whether Destroy removes an actor: never a live player's pawn, a snapshot mirror or an item someone holds.
bool ComputeDestroyRemoves(bool livePawn, bool mirror, bool heldItem);

// [Doruk-Aksoy] A distance in map units as 48.16 fixed point, rounded to the nearest step, its 64 bits whole past 32768 units.
long long ComputeFixedRaw(double units);

// [Doruk-Aksoy] uzdoom's FindFloorCeiling flags ours shares (spawn position, same sector, 3D floors only, 3D restrict); its portal and later flags mean nothing here.
int ComputeFloorCeilingFlags(int flags);

}} // namespace zx::decoratemethods

#endif // ZX_ACTORCHANGE_COMPUTE_H
