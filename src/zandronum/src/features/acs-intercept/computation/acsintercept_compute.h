// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Leading a moving target with a projectile, solved in closed form, for fua_InterceptTime and fua_SpawnIntercept.

#ifndef ZX_ACSINTERCEPT_COMPUTE_H
#define ZX_ACSINTERCEPT_COMPUTE_H

#include <cstdint>

namespace zx { namespace acsintercept {

// [Doruk-Aksoy] The ACS function numbers, compiled into mods, so they never move.
enum
{
	kInterceptTime = 24013,
	kSpawnIntercept = 24014,
};

// [Doruk-Aksoy] The FI_ flags; the first two keep DnD's INTF_ values.
enum
{
	kFixedSpeed = 1,  // [Doruk-Aksoy] fly at exactly the speed: the height over the time, the horizontal speed the rest
	kSetAngle = 2,    // [Doruk-Aksoy] turn the shooter to the lead angle
	kTargetZVel = 4,  // [Doruk-Aksoy] count the target's vertical speed even when it falls
	kSetTracer = 8,   // [Doruk-Aksoy] the projectile's tracer is the target
	kFlatSolve = 16,  // [Doruk-Aksoy] solve as DnD's grid did, leaving the height difference out of the speed
};

// [Doruk-Aksoy] Tics the closest time stops at when the target outruns the shot and moves away, as DnD's grid stopped near 400.
const double kMaxClosestTime = 400.0;

struct Vec3
{
	double x, y, z;
};

// [Doruk-Aksoy] Everything one shot reads, in map units, tics and turns (1.0 a full turn, as ACS angles).
struct InterceptIn
{
	Vec3 shooter;
	double angle;          // [Doruk-Aksoy] the shooter's angle, which the offsets turn with
	Vec3 target;
	Vec3 targetVel;
	double targetHeight;
	bool targetNoGravity;
	double speed;
	int flags;
	Vec3 offset;           // [Doruk-Aksoy] the solve origin from the shooter: side (right), forward, up
	bool hasZaim;
	double zaim;           // [Doruk-Aksoy] the height on the target aimed at, half its height without one
	double angoff;         // [Doruk-Aksoy] turns the horizontal velocity after solving
	Vec3 spawnOffset;      // [Doruk-Aksoy] the spawn point from the solve origin: side (right), forward, up
	double time;           // [Doruk-Aksoy] above 0 skips the solve and aims to arrive then
};

struct InterceptOut
{
	bool reached;          // [Doruk-Aksoy] the shot meets the target; false when the closest time stands in
	double time;           // [Doruk-Aksoy] the time aimed for
	Vec3 vel;
	double leadAngle;      // [Doruk-Aksoy] the horizontal direction to the predicted point, in turns
	double angle;          // [Doruk-Aksoy] the projectile's angle: the lead angle turned by angoff
	Vec3 spawn;
};

// [Doruk-Aksoy] One call's arguments past the shooter, target and type, raw 16.16 where fixed, 0 where left out.
struct ShotArgs
{
	int speed;
	int flags;
	int side, forward, up;
	int angoff;
	int spawnSide, spawnForward, spawnUp;
	int time;
	int newtid;
	bool hasZaim;
	int zaim;
};

// [Doruk-Aksoy] fua_InterceptTime's (shooter, target, speed [, flags [, side, forward, up [, zaim]]]) or fua_SpawnIntercept's (shooter, target, type, speed [, flags [, side, forward, up [, angoff [, spawnside, spawnforward, spawnup [, time [, newtid [, zaim]]]]]]]).
ShotArgs ComputeInterceptArgs(const int *args, int argCount, bool spawn);

// [Doruk-Aksoy] A point moved from `base` by side (right of `angle`), forward and up.
Vec3 ComputeInterceptOffset(const Vec3 &base, double angle, const Vec3 &offset);

// [Doruk-Aksoy] The earliest time a shot of `speed` from the origin meets a target `d` away moving at `v`; else false, with `t` the time whose needed speed comes closest.
bool ComputeInterceptSolve(const Vec3 &d, const Vec3 &v, double speed, double &t);

// [Doruk-Aksoy] The whole shot: the solve (or the given time), the velocity in either mode, angoff and the spawn point.
InterceptOut ComputeIntercept(const InterceptIn &in);

// [Doruk-Aksoy] Map units as raw 16.16 fixed, rounded and held within what a 48.16 value carries.
int64_t ComputeInterceptRaw(double units);

// [Doruk-Aksoy] A time as the 16.16 fixed ACS returns, rounded and held within an int.
int ComputeInterceptTimeRaw(double tics);

// [Doruk-Aksoy] Turns as a Doom angle, a full turn per 2^32.
uint32_t ComputeInterceptAngle(double turns);

}} // namespace zx::acsintercept

#endif // ZX_ACSINTERCEPT_COMPUTE_H
