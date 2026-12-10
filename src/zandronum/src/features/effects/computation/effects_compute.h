// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Pure rules for FUA_EFFECT: which classes become effect records, and how a record moves and bounces.
#ifndef ZX_EFFECTS_COMPUTE_H
#define ZX_EFFECTS_COMPUTE_H

#include <cstddef>
#include <cstdint>
#include <vector>

namespace zx { namespace effects {

// [Doruk-Aksoy] What an action does to an effect: refused, run as it is, a spawn of another class, or one of the two that end it.
enum class ActionKind { Refused, Plain, Spawner, Countdown, Die };

// [Doruk-Aksoy] The kind of the DECORATE action of this name, case ignored, Refused for any outside the list.
ActionKind ComputeActionKind(const char *name);

// [Doruk-Aksoy] What one class's states and definition hold that keeps it an actor.
struct ClassFacts
{
	bool nativeBase = false;     // a native class other than Actor among its ancestors
	bool hasLights = false;      // a GLDEFS, state or DECORATE light on it
	bool refusedAction = false;  // an action outside the list
	bool spawnsActor = false;    // a spawn whose class is not a constant FUA_EFFECT class
	bool callsSpecial = false;   // an argument that runs a line special or a script
	bool particleTrail = false;  // a rocket or grenade trail
};

// [Doruk-Aksoy] Why a class stays an actor, the first that applies in this order.
enum class Refusal { None, NativeBase, Lights, Action, SpawnsActor, SpecialCall, ParticleTrail, SpawnsRefused };

// [Doruk-Aksoy] The class's verdict from its facts.
Refusal ComputeVerdict(const ClassFacts &facts);

// [Doruk-Aksoy] The warning's reason for a refusal, empty for none.
const char *ComputeRefusalText(Refusal refusal);

// [Doruk-Aksoy] Whether a spawned effect actor becomes a record: effects on, not a server, its class eligible, and nothing names it (a TID, a master or a tracer).
bool ComputeAdoptable(bool enabled, bool server, bool eligible, bool named);

// [Doruk-Aksoy] Whether an effect actor draws from the effects' stream, as its record would: its class eligible and nothing naming it; any other draws from the game's.
bool ComputeDrawsApart(bool eligible, bool named);

// [Doruk-Aksoy] Refuses each eligible class that spawns a refused one, spawns[i] holding the indexes class i spawns, until none is left.
void ComputeRefuseSpawners(std::vector<bool> &eligible, const std::vector<std::vector<size_t>> &spawns);

// [Doruk-Aksoy] How many of the oldest records go to make room for one more under the cap.
int ComputeEvictions(int live, int cap);

// [Doruk-Aksoy] The vertical gap through a two-sided line, in raw fixed units.
struct Opening { int64_t bottom, top; };
Opening ComputeOpening(int64_t frontFloor, int64_t frontCeiling, int64_t backFloor, int64_t backCeiling);

// [Doruk-Aksoy] A line an effect's move crosses, its opening at the crossing point.
struct LineFacts
{
	bool oneSided = false;
	bool blockEverything = false;  // ML_BLOCKEVERYTHING
	bool blocking = false;         // ML_BLOCKING, which only stops what is not a missile
	bool blockProjectiles = false; // ML_BLOCKPROJECTILE
	bool horizon = false;          // a Line_Horizon special
	bool skyBeyond = false;        // the sector it enters has a sky ceiling
	int64_t skyCeiling = 0;        // and that ceiling's height at the crossing
	Opening open = {0, 0};
};

// [Doruk-Aksoy] The effect crossing it.
struct Mover
{
	bool missile = false;
	bool skyExplode = false;  // +SKYEXPLODE
	bool onFloor = false;
	int64_t z = 0, height = 0, maxStep = 0;
};

// [Doruk-Aksoy] A line passed, a line that stops the move, or a sky the missile vanishes into.
enum class LineHit { Pass, Block, Sky };
LineHit ComputeLineHit(const LineFacts &line, const Mover &mover);

// [Doruk-Aksoy] The fraction of a blocked move an effect stops at, a unit short of where it struck so it stays on its side.
int64_t ComputeBackedFrac(int64_t fracRaw, int64_t moveLengthRaw);

// [Doruk-Aksoy] A height and its speed, raw fixed units.
struct ZState { int64_t z, velz; };

// [Doruk-Aksoy] The floor or ceiling a vertical move reached, if any.
enum class PlaneHit { None, Floor, Ceiling };

// [Doruk-Aksoy] One tic of P_ZMovement's height and gravity: the move, then gravity above the floor (doubled stepping off a ledge), then what it reached.
PlaneHit ComputeZMove(ZState &s, int64_t gravity, bool noGravity, int64_t floorz, int64_t ceilingz, int64_t height, int64_t oldFloorz);

// [Doruk-Aksoy] A velocity in raw fixed units.
struct Vel3 { int64_t x, y, z; };

// [Doruk-Aksoy] A velocity mirrored off a plane of unit normal (a, b, c) and scaled by a raw fixed factor, as FloorBounceMissile does.
Vel3 ComputePlaneBounce(Vel3 v, int64_t a, int64_t b, int64_t c, int64_t factorRaw);

// [Doruk-Aksoy] Mirrors actor.h's BOUNCE_ bits the rules read, static_asserted where the engine includes this.
enum
{
	ZX_EFFECT_BOUNCE_Walls = 1 << 0, ZX_EFFECT_BOUNCE_Floors = 1 << 1, ZX_EFFECT_BOUNCE_Ceilings = 1 << 2,
	ZX_EFFECT_BOUNCE_AutoOff = 1 << 5, ZX_EFFECT_BOUNCE_HereticType = 1 << 6, ZX_EFFECT_BOUNCE_UseSeeSound = 1 << 7,
	ZX_EFFECT_BOUNCE_NoWallSound = 1 << 8, ZX_EFFECT_BOUNCE_Quiet = 1 << 9, ZX_EFFECT_BOUNCE_MBF = 1 << 12,
	ZX_EFFECT_BOUNCE_AutoOffFloorOnly = 1 << 13,
	ZX_EFFECT_BOUNCE_TypeMask = (1 << 0) | (1 << 1) | (1 << 2) | (1 << 3) | (1 << 5) | (1 << 6) | (1 << 12),
};

// [Doruk-Aksoy] The bounce flags after a plane bounce: AutoOff stops a falling bouncer slower than 3 units, off a floor or, with AutoOff itself, a ceiling.
int ComputeAutoOff(int bounceFlags, bool floor, bool noGravity, int64_t velzRaw);

// [Doruk-Aksoy] Which sound a bounce makes, as PlayBounceSound picks it.
enum class BounceSound { None, Grenade, See, Bounce, WallBounce };
BounceSound ComputeBounceSound(bool skulltagSound, bool onFloor, int bounceFlags, bool wallSoundSet);

// [Doruk-Aksoy] A grounded effect's horizontal speed after a tic's friction: stopped under STOPSPEED, else scaled.
void ComputeGroundFriction(int64_t &velx, int64_t &vely, int64_t frictionRaw);

}} // namespace zx::effects

#endif // ZX_EFFECTS_COMPUTE_H
