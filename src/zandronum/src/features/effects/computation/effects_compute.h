// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Pure rules for FUA_EFFECT: which classes become effect records, and how a record moves and bounces.
#ifndef ZX_EFFECTS_COMPUTE_H
#define ZX_EFFECTS_COMPUTE_H

#include <cstddef>
#include <cstdint>
#include <vector>

namespace zx { namespace effects {

// [Doruk-Aksoy] What an action does to an effect: refused, run as it is, a spawn of another class, one of the two that end it, a script run, or one on its own inventory tokens.
enum class ActionKind { Refused, Plain, Spawner, Countdown, Die, Script, Token, Special };

// [Doruk-Aksoy] How many inventory token classes a record keeps the amounts of.
const size_t kEffectTokens = 4;

// [Doruk-Aksoy] The arguments a token action names its item and its owner by, item -1 for any other action.
struct TokenArgs { int item; int owner; };

// [Doruk-Aksoy] Those of the token action of this name, case ignored.
TokenArgs ComputeTokenArgs(const char *name);

// [Doruk-Aksoy] Whether a token action's call is one a record can keep: a constant item whose class is plain Inventory, on its own owner (a constant AAPTR_DEFAULT).
bool ComputeTokenUsable(bool itemConstant, bool plainInventory, bool ownerConstant, int owner);

// [Doruk-Aksoy] A token's amount after A_GiveInventory gives `given` (0 gives 1), as a held plain Inventory takes more up to its MaxAmount and a new one starts at what is given.
int ComputeTokenGive(int have, int given, int maxAmount, bool unlimitedPickup);

// [Doruk-Aksoy] A token's amount after A_TakeInventory takes `taken`, 0 or at least what is held taking all.
int ComputeTokenTake(int have, int taken);

// [Doruk-Aksoy] Whether A_JumpIfInventory jumps: a held token of at least `want`, or with `want` 0 of its MaxAmount.
bool ComputeTokenReached(int have, int maxAmount, int want);

// [Doruk-Aksoy] The line specials an effect may call on itself, as actionspecials.h numbers them.
const int kSpecialThrustThing = 72, kSpecialThrustThingZ = 128;

// [Doruk-Aksoy] Which of a special's arguments (from 0) names its TID when an effect may call it on itself, -1 when it may not call it.
int ComputeSelfSpecialTidArg(int special);

// [Doruk-Aksoy] Whether an A_CallSpecial a record can run: a constant special it may call, its TID a constant 0, its own.
bool ComputeSelfSpecial(bool specialConstant, int special, bool tidConstant, int tid);

// [Doruk-Aksoy] The most arguments a record's deferred script keeps, as many as ACS_NamedExecuteAlways passes.
const int kDeferredScriptArgs = 4;

// [Doruk-Aksoy] Whether a record's script waits for the pool's next tick: one started in its first tic, which its actor ticks after the scripts' turn, unless its result is wanted now or it has more arguments than are kept.
bool ComputeDefersScript(bool wantResult, int argcount, bool firstTic);

// [Doruk-Aksoy] Each record's index once the dead are dropped and the rest close up in order, -1 for a dead one.
std::vector<long> ComputeCompactedIndexes(const std::vector<bool> &dead);

// [Doruk-Aksoy] Whether enough of the pool's records are dead, over one in eight, to be worth closing it up.
bool ComputeCompactDue(size_t records, size_t live);

// [Doruk-Aksoy] Which argument (from 0) of a spawner holds the flags whose aim mode decides whether it reads a pointer, -1 when none does.
int ComputeSpawnAimArg(const char *name);

// [Doruk-Aksoy] Whether a spawn with those flags needs a pointer, which a record lacks: any aim mode but CMF_AIMDIRECTION (2) spawns nothing without one.
bool ComputeSpawnNeedsPointer(bool flagsConstant, int flags);

// [Doruk-Aksoy] Which argument (from 0) of an action picks the actor it works on by a pointer, -1 when none does.
int ComputePointerArg(const char *name);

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
	bool loopingSound = false;   // a sound action that may loop
	bool computedScript = false; // a script named by an expression, or run on another map
	bool windThrust = false;     // +WINDTHRUST, which wind and currents push
	bool shootable = false;      // +SHOOTABLE, which shots and blasts hit
};

// [Doruk-Aksoy] Why a class stays an actor, the first that applies in this order.
enum class Refusal { None, NativeBase, Lights, Action, SpawnsActor, SpecialCall, ParticleTrail, LoopingSound, ComputedScript, Pushed, Shootable, SpawnsRefused };

// [Doruk-Aksoy] The arguments a script action names its script and its map by, map -1 for one that runs on this map alone.
struct ScriptArgs { int script; int map; };

// [Doruk-Aksoy] Those of the script action of this name, case ignored, script -1 for any other action.
ScriptArgs ComputeScriptArgs(const char *name);

// [Doruk-Aksoy] Whether a script action's call is one a level's scan can judge: its script a constant, and its map a constant 0 or none.
bool ComputeScriptCallFixed(const ScriptArgs &args, bool scriptConstant, bool mapConstant, int map);

// [Doruk-Aksoy] An argument of a sound action that can make it loop: its index, and the bit that loops it in an int argument, 0 for a bool one.
struct LoopArg { int index; int bit; };

// [Doruk-Aksoy] The arguments that can make the sound action of this name loop, case ignored, none for any other action.
std::vector<LoopArg> ComputeSoundLoopArgs(const char *name);

// [Doruk-Aksoy] Whether that argument loops the sound, one whose value is not constant counted as looping.
bool ComputeArgLoops(const LoopArg &arg, bool constant, int value);

// [Doruk-Aksoy] The class's verdict from its facts.
Refusal ComputeVerdict(const ClassFacts &facts);

// [Doruk-Aksoy] The warning's reason for a refusal, empty for none.
const char *ComputeRefusalText(Refusal refusal);

// [Doruk-Aksoy] Whether a spawned effect actor becomes a record: effects on, not a server, its class eligible, and nothing names it (ComputeNamed).
bool ComputeAdoptable(bool enabled, bool server, bool eligible, bool named);

// [Doruk-Aksoy] Whether an effect actor is named: a TID, a handle or a master could reach it, or its class's actions could follow its tracer.
bool ComputeNamed(bool tid, bool handle, bool master, bool tracer, bool followsPointers);

// [Doruk-Aksoy] Whether an effect actor draws from the effects' stream, as its record would: its class eligible and nothing naming it; any other draws from the game's.
bool ComputeDrawsApart(bool eligible, bool named);

// [Doruk-Aksoy] Whether an actor holds a material of its own (one up, 0 for none) or uniform values of its own (a slot), which a record, drawn with its class's, cannot keep.
bool ComputeOwnMaterial(int material, int slot, int classMaterial);

// [Doruk-Aksoy] Whether AActor::Tick calls Crash after a move: a z move that lands a non-missile on the floor (P_ZMovement), or a rest on the floor without one.
bool ComputeCrashCalled(bool zMoves, bool missile, bool onFloor);

// [Doruk-Aksoy] Whether Crash sends the actor to its crash state, as AActor::Crash checks: a corpse or a killed actor, not crashed yet, no ice corpse, no DONTCORPSE.
bool ComputeCrashes(bool dontCorpse, bool corpse, bool killed, bool crashed, bool iceCorpse);

// [Doruk-Aksoy] Refuses each eligible class that spawns a refused one, spawns[i] holding the indexes class i spawns, until none is left.
void ComputeRefuseSpawners(std::vector<bool> &eligible, const std::vector<std::vector<size_t>> &spawns);

// [Doruk-Aksoy] How many of the oldest records go to make room for one more under the cap.
int ComputeEvictions(int live, int cap);

// [Doruk-Aksoy] Whether the pool holds at most half its cap, when what it holds counts as usual.
bool ComputeHalfEmpty(int live, int cap);

// [Doruk-Aksoy] The index below count with the highest live(index), the first of equals.
template <class Live> size_t ComputeMostLive(size_t count, Live live)
{
	size_t most = 0;
	for (size_t i = 1; i < count; i++)
		if (live(i) > live(most)) most = i;
	return most;
}

// [Doruk-Aksoy] The first index from from on that match accepts, count when none does.
template <class Match> size_t ComputeNextMatch(size_t from, size_t count, Match match)
{
	while (from < count && !match(from)) from++;
	return from;
}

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

// [Doruk-Aksoy] Whether a move skips its line trace: it ends in the subsector it starts in and strictly in front of each of its segs, so inside its convex shape (past a one-sided wall BSP still names that subsector), on a level with no polyobject, whose lines sit inside subsectors.
bool ComputeSkipsLineTrace(bool endsInStartSubsector, bool frontOfEverySeg, bool levelHasPolyobjects);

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

// [Doruk-Aksoy] A solid 3D floor's bottom and top at a point, raw fixed units.
struct XFloor { int64_t bottom, top; };

// [Doruk-Aksoy] A floor and ceiling after the 3D floors, with the index of the 3D floor that set each, -1 for none.
struct XPlanes { int64_t floorz, ceilingz; int floorIndex, ceilingIndex; };

// [Doruk-Aksoy] P_CheckPosition's pass, or P_LineOpening_XFloors' that halves bottom plus top: a solid 3D floor whose middle the thing's bottom is nearer than its top raises the floor to its top, any other lowers the ceiling to its bottom.
XPlanes ComputeXFloorPlanes(int64_t z, int64_t height, int64_t floorz, int64_t ceilingz, const std::vector<XFloor> &solid, bool lineOpening);

// [Doruk-Aksoy] One of P_ChangeSector's PIT_ moves of a thing in a moving sector.
enum class PlaneMove { None, FloorDrop, FloorRaise, CeilingLower, CeilingRaise };

// [Doruk-Aksoy] The moves P_ChangeSector runs on a thing for a floor (0), ceiling (1) or 3D midtex (2) move, a sector holding the moving sector's 3D floor taking one, its floor and ceiling swapped.
struct SectorMoves { PlaneMove first, second; };
SectorMoves ComputeSectorMoves(int floorOrCeil, int amount, bool attached);

// [Doruk-Aksoy] Whether a moving sector moves an effect: it joins sector lists, as LinkToWorld links it, and is in the blockmap or moves with sectors.
bool ComputeRides(bool joinsSectorLists, bool noBlockmap, bool moveWithSector);

// [Doruk-Aksoy] What a rider brings to a PIT_ move: its height and speed, its floor before and both planes after the move, and its flags.
struct RiderFacts
{
	int64_t z = 0, velz = 0, height = 0, oldFloorz = 0, floorz = 0, ceilingz = 0, moveAmount = 0;
	bool noGravity = false, moveWithSector = false, noLiftDrop = false, relativeToFloor = false, actLikeBridge = false;
	bool sectorFloorDrop = false;   // [Doruk-Aksoy] the moving sector's SECF_FLOORDROP
};

// [Doruk-Aksoy] Its height after the move, and whether P_DoCrunch would grind it.
struct RiderMove { int64_t z; bool crunch; };

// [Doruk-Aksoy] PIT_FloorDrop, PIT_FloorRaise, PIT_CeilingLower or PIT_CeilingRaise for a thing that is not solid, so nothing stacked on it or under it is pushed.
RiderMove ComputeRide(PlaneMove move, const RiderFacts &f);

// [Doruk-Aksoy] A sector an effect touches, for its carry: its level.Scrolls values, its floor at the effect, and its height sector's floor there if it has one.
struct ScrollTouch
{
	int64_t scrollx = 0, scrolly = 0, floorHeight = 0, waterHeight = 0;
	bool heightSec = false;
};

// [Doruk-Aksoy] The scroll it is carried by.
struct Scroll { int64_t x, y; };

// [Doruk-Aksoy] AActor::Tick's carry for a thing at z over the sectors it touches: those it rests on (or is under the water of) summed, or averaged when `average`.
Scroll ComputeTouchedScroll(const std::vector<ScrollTouch> &touched, int64_t z, bool noGravity, bool strict, bool average);

// [Doruk-Aksoy] P_XYMovement's CARRYSTOPSPEED, below which a scroll moves a thing without speeding it up.
const int64_t kCarryStopSpeed = 0x1000 * 32 / 3;

// [Doruk-Aksoy] The bytes a class's user variables take past its native base, which DECORATE extends the object by.
struct UserSpan { size_t offset, size; };

// [Doruk-Aksoy] Those of a class of `classSize` bytes over a native base of `baseSize`, none when it adds nothing.
UserSpan ComputeUserSpan(size_t classSize, size_t baseSize);

// [Doruk-Aksoy] Whether a record's tic runs AActor::UpdateWaterLevel: an actor that moves does, and where the sector holds no water and the record stands dry it would change nothing.
bool ComputeUpdatesWater(bool noInteraction, bool underwaterSector, bool heightSector, bool xfloors, int waterlevel, int boomwaterlevel);

}} // namespace zx::effects

#endif // ZX_EFFECTS_COMPUTE_H
