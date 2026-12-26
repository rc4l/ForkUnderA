// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/effects/computation/effects_compute.h"

#include "features/compat-rules/computation/compatrules_compute.h"

#include <cctype>
#include <climits>
#include <cstddef>
#include <vector>

namespace zx { namespace effects {

namespace {

struct NamedKind { const char *name; ActionKind kind; };

// [Doruk-Aksoy] Each changes only how the effect looks, sounds or moves, picks its next state by what it reads, or spawns another effect.
const NamedKind kActions[] =
{
	{ "A_FadeOut", ActionKind::Plain }, { "A_FadeIn", ActionKind::Plain }, { "A_FadeTo", ActionKind::Plain },
	{ "A_SetScale", ActionKind::Plain }, { "A_SetRoll", ActionKind::Plain }, { "A_SetAngle", ActionKind::Plain },
	{ "A_SetPitch", ActionKind::Plain }, { "A_SetRenderStyle", ActionKind::Plain }, { "A_SetTranslucent", ActionKind::Plain },
	{ "A_ChangeVelocity", ActionKind::Plain }, { "A_ScaleVelocity", ActionKind::Plain }, { "A_Stop", ActionKind::Plain },
	{ "A_Jump", ActionKind::Plain }, { "A_JumpIf", ActionKind::Plain }, { "A_SetTics", ActionKind::Plain },
	{ "A_SpawnParticle", ActionKind::Plain },
	{ "A_CheckSight", ActionKind::Plain }, { "A_CheckSightOrRange", ActionKind::Plain }, { "A_CheckRange", ActionKind::Plain },
	{ "A_CheckFloor", ActionKind::Plain }, { "A_CheckCeiling", ActionKind::Plain },
	{ "A_PlaySound", ActionKind::Plain }, { "A_PlaySoundEx", ActionKind::Plain }, { "A_StartSound", ActionKind::Plain },
	{ "A_StartSoundIfNotSame", ActionKind::Plain }, { "A_StopSound", ActionKind::Plain }, { "A_StopSoundEx", ActionKind::Plain },
	{ "A_StopSounds", ActionKind::Plain },
	{ "A_SpawnItem", ActionKind::Spawner }, { "A_SpawnItemEx", ActionKind::Spawner }, { "A_CustomMissile", ActionKind::Spawner }, { "A_SpawnObject", ActionKind::Spawner },
	{ "A_Countdown", ActionKind::Countdown }, { "A_Die", ActionKind::Die },
	{ "ACS_NamedExecuteAlways", ActionKind::Script },
	{ "ACS_NamedExecuteWithResult", ActionKind::Script },
	{ "A_SetGravity", ActionKind::Plain }, { "A_Gravity", ActionKind::Plain }, { "A_LowGravity", ActionKind::Plain },
	{ "A_NoGravity", ActionKind::Plain },
	{ "A_GiveInventory", ActionKind::Token }, { "A_TakeInventory", ActionKind::Token }, { "A_JumpIfInventory", ActionKind::Token },
	{ "A_CallSpecial", ActionKind::Special },
};

struct NamedPointer { const char *name; int arg; };

const NamedPointer kPointers[] =
{
	{ "A_SetScale", 2 }, { "A_SetAngle", 2 }, { "A_SetPitch", 2 }, { "A_SetRoll", 2 }, { "A_ScaleVelocity", 1 }, { "A_ChangeVelocity", 4 },
};

struct NamedToken { const char *name; TokenArgs args; };

// [Doruk-Aksoy] Each takes its item first, and its owner after the amount, the jump's state or the take's flags.
const NamedToken kTokens[] =
{
	{ "A_GiveInventory", { 0, 2 } }, { "A_TakeInventory", { 0, 3 } }, { "A_JumpIfInventory", { 0, 3 } },
};

struct NamedScript { const char *name; ScriptArgs args; };

// [Doruk-Aksoy] Each takes the script's name first, and the Always form the map second; ACS_NamedExecute is refused, its one-at-a-time rule shared with every actor.
const NamedScript kScripts[] =
{
	{ "ACS_NamedExecuteAlways", { 0, 1 } }, { "ACS_NamedExecuteWithResult", { 0, -1 } },
};

bool SameName(const char *a, const char *b)
{
	for (; *a != '\0' && *b != '\0'; a++, b++)
		if (std::tolower((unsigned char)*a) != std::tolower((unsigned char)*b)) return false;
	return *a == *b;
}

// [Doruk-Aksoy] CHAN_LOOP, and CHANF_LOOP, which has the same value.
const int kLoopBit = 256;

struct NamedLoops { const char *name; LoopArg args[2]; int count; };

// [Doruk-Aksoy] A_PlaySound's slot and looping, A_PlaySoundEx's looping, and each A_StartSound's slot and flags.
const NamedLoops kSoundLoops[] =
{
	{ "A_PlaySound", { { 1, kLoopBit }, { 3, 0 } }, 2 },
	{ "A_PlaySoundEx", { { 2, 0 }, { 0, 0 } }, 1 },
	{ "A_StartSound", { { 1, kLoopBit }, { 2, kLoopBit } }, 2 },
	{ "A_StartSoundIfNotSame", { { 2, kLoopBit }, { 3, kLoopBit } }, 2 },
};

const int64_t kUnit = 65536;
const int64_t kStopSpeed = 0x1000;

} // namespace

ActionKind ComputeActionKind(const char *name)
{
	if (name == NULL) return ActionKind::Refused;
	for (const NamedKind &k : kActions)
		if (SameName(name, k.name)) return k.kind;
	return ActionKind::Refused;
}

std::vector<LoopArg> ComputeSoundLoopArgs(const char *name)
{
	if (name != NULL)
		for (const NamedLoops &n : kSoundLoops)
			if (SameName(name, n.name)) return std::vector<LoopArg>(n.args, n.args + n.count);
	return {};
}

bool ComputeArgLoops(const LoopArg &arg, bool constant, int value)
{
	if (!constant) return true;
	return arg.bit == 0 ? value != 0 : (value & arg.bit) != 0;
}

ScriptArgs ComputeScriptArgs(const char *name)
{
	if (name != NULL)
		for (const NamedScript &n : kScripts)
			if (SameName(name, n.name)) return n.args;
	return { -1, -1 };
}

bool ComputeScriptCallFixed(const ScriptArgs &args, bool scriptConstant, bool mapConstant, int map)
{
	return scriptConstant && (args.map < 0 || (mapConstant && map == 0));
}

TokenArgs ComputeTokenArgs(const char *name)
{
	if (name != NULL)
		for (const NamedToken &n : kTokens)
			if (SameName(name, n.name)) return n.args;
	return { -1, -1 };
}

int ComputeSelfSpecialTidArg(int special)
{
	if (special == kSpecialThrustThing) return 3;
	if (special == kSpecialThrustThingZ) return 0;
	return -1;
}

bool ComputeSelfSpecial(bool specialConstant, int special, bool tidConstant, int tid)
{
	return specialConstant && ComputeSelfSpecialTidArg(special) >= 0 && tidConstant && tid == 0;
}

bool ComputeDefersScript(bool wantResult, int argcount, bool firstTic)
{
	return firstTic && !wantResult && argcount >= 0 && argcount <= kDeferredScriptArgs;
}

std::vector<long> ComputeCompactedIndexes(const std::vector<bool> &dead)
{
	std::vector<long> out(dead.size(), -1);
	long kept = 0;
	for (size_t i = 0; i < dead.size(); i++)
		if (!dead[i]) out[i] = kept++;
	return out;
}

bool ComputeCompactDue(size_t records, size_t live)
{
	return (records - live) * 8 > records;
}

int ComputeSpawnAimArg(const char *name)
{
	return name != NULL && SameName(name, "A_CustomMissile") ? 4 : -1;
}

bool ComputeSpawnNeedsPointer(bool flagsConstant, int flags)
{
	return !flagsConstant || (flags & 3) != 2;
}

int ComputePointerArg(const char *name)
{
	if (name != NULL)
		for (const NamedPointer &n : kPointers)
			if (SameName(name, n.name)) return n.arg;
	return -1;
}

bool ComputeTokenUsable(bool itemConstant, bool plainInventory, bool ownerConstant, int owner)
{
	return itemConstant && plainInventory && ownerConstant && owner == 0;
}

int ComputeTokenGive(int have, int given, int maxAmount, bool unlimitedPickup)
{
	if (given == 0) given = 1;
	if (have <= 0) return maxAmount == 0 ? 0 : given;
	if (have >= maxAmount && !unlimitedPickup) return have;
	const int sum = (given > 0 && have > INT_MAX - given) ? INT_MAX : have + given;
	return (sum > maxAmount && !unlimitedPickup) ? maxAmount : sum;
}

int ComputeTokenTake(int have, int taken)
{
	return (taken == 0 || taken >= have) ? 0 : have - taken;
}

bool ComputeTokenReached(int have, int maxAmount, int want)
{
	return have > 0 && (want > 0 ? have >= want : have >= maxAmount);
}

Refusal ComputeVerdict(const ClassFacts &facts)
{
	if (facts.nativeBase) return Refusal::NativeBase;
	if (facts.hasLights) return Refusal::Lights;
	if (facts.refusedAction) return Refusal::Action;
	if (facts.spawnsActor) return Refusal::SpawnsActor;
	if (facts.callsSpecial) return Refusal::SpecialCall;
	if (facts.particleTrail) return Refusal::ParticleTrail;
	if (facts.loopingSound) return Refusal::LoopingSound;
	if (facts.computedScript) return Refusal::ComputedScript;
	if (facts.windThrust) return Refusal::Pushed;
	if (facts.shootable) return Refusal::Shootable;
	return Refusal::None;
}

const char *ComputeRefusalText(Refusal refusal)
{
	switch (refusal)
	{
	case Refusal::NativeBase: return "it inherits from a native class other than Actor";
	case Refusal::Lights: return "it has a dynamic light";
	case Refusal::Action: return "it calls an action effects cannot run";
	case Refusal::SpawnsActor: return "it spawns a class that is not FUA_EFFECT, or one named by an expression";
	case Refusal::SpecialCall: return "an argument runs a line special or a script";
	case Refusal::ParticleTrail: return "it has a rocket or grenade trail";
	case Refusal::LoopingSound: return "it plays a sound that may loop";
	case Refusal::ComputedScript: return "it runs a script named by an expression, or on another map";
	case Refusal::Pushed: return "wind and currents push it (+WINDTHRUST)";
	case Refusal::Shootable: return "shots and blasts hit it (+SHOOTABLE)";
	case Refusal::SpawnsRefused: return "it spawns an FUA_EFFECT class that stays an actor";
	case Refusal::None: break;
	}
	return "";
}

bool ComputeAdoptable(bool enabled, bool server, bool eligible, bool named)
{
	return enabled && !server && eligible && !named;
}

bool ComputeNamed(bool tid, bool handle, bool master, bool tracer, bool followsPointers)
{
	return tid || handle || master || (tracer && followsPointers);
}

bool ComputeDrawsApart(bool eligible, bool named)
{
	return eligible && !named;
}

bool ComputeOwnMaterial(int material, int slot, int classMaterial)
{
	return slot != 0 || material != classMaterial;
}

bool ComputeCrashCalled(bool zMoves, bool missile, bool onFloor)
{
	return onFloor && (!zMoves || !missile);
}

bool ComputeCrashes(bool dontCorpse, bool corpse, bool killed, bool crashed, bool iceCorpse)
{
	return !dontCorpse && (corpse || killed) && !crashed && !iceCorpse;
}

void ComputeRefuseSpawners(std::vector<bool> &eligible, const std::vector<std::vector<size_t>> &spawns)
{
	for (bool changed = true; changed;)
	{
		changed = false;
		for (size_t i = 0; i < eligible.size(); i++)
			for (size_t j : spawns[i])
				if (eligible[i] && !eligible[j])
				{
					eligible[i] = false;
					changed = true;
				}
	}
}

bool ComputeHalfEmpty(int live, int cap)
{
	return live <= cap / 2;
}

int ComputeEvictions(int live, int cap)
{
	const int over = live + 1 - cap;
	return over > 0 ? over : 0;
}

Opening ComputeOpening(int64_t frontFloor, int64_t frontCeiling, int64_t backFloor, int64_t backCeiling)
{
	Opening o;
	o.bottom = frontFloor > backFloor ? frontFloor : backFloor;
	o.top = frontCeiling < backCeiling ? frontCeiling : backCeiling;
	return o;
}

LineHit ComputeLineHit(const LineFacts &line, const Mover &mover)
{
	if (mover.missile && line.horizon && !mover.skyExplode) return LineHit::Sky;
	if (line.oneSided || line.blockEverything) return LineHit::Block;
	if (mover.missile ? line.blockProjectiles : line.blocking) return LineHit::Block;
	if (mover.missile)
	{
		if (mover.z + mover.height <= line.open.top && mover.z >= line.open.bottom) return LineHit::Pass;
		// [Doruk-Aksoy] P_XYMovement's hack: a missile above the sky ceiling beyond vanishes instead of exploding on the upper wall.
		if (line.skyBeyond && !mover.skyExplode && mover.z >= line.skyCeiling) return LineHit::Sky;
		return LineHit::Block;
	}
	int64_t base = mover.z;
	if (line.open.bottom > mover.z)
	{
		if (!mover.onFloor || line.open.bottom - mover.z > mover.maxStep) return LineHit::Block;
		base = line.open.bottom;
	}
	return base + mover.height <= line.open.top ? LineHit::Pass : LineHit::Block;
}

bool ComputeSkipsLineTrace(bool endsInStartSubsector, bool frontOfEverySeg, bool levelHasPolyobjects)
{
	return endsInStartSubsector && frontOfEverySeg && !levelHasPolyobjects;
}

int64_t ComputeBackedFrac(int64_t fracRaw, int64_t moveLengthRaw)
{
	if (moveLengthRaw <= 0) return 0;
	const int64_t back = fracRaw - kUnit * kUnit / moveLengthRaw;
	return back > 0 ? back : 0;
}

PlaneHit ComputeZMove(ZState &s, int64_t gravity, bool noGravity, int64_t floorz, int64_t ceilingz, int64_t height, int64_t oldFloorz)
{
	// [Doruk-Aksoy] AActor::Tick runs no Z move for one at rest on its floor.
	if (s.velz == 0 && s.z == floorz) return PlaneHit::None;
	s.z += s.velz;
	if (s.z > floorz && !noGravity)
	{
		if (s.velz == 0 && oldFloorz > floorz && s.z == oldFloorz) s.velz -= gravity + gravity;
		else s.velz -= gravity;
	}
	if (s.z <= floorz) return PlaneHit::Floor;
	if (s.z + height > ceilingz) return PlaneHit::Ceiling;
	return PlaneHit::None;
}

Vel3 ComputePlaneBounce(Vel3 v, int64_t a, int64_t b, int64_t c, int64_t factorRaw)
{
	const int64_t dot = (v.x * a + v.y * b + v.z * c) >> 16;
	Vel3 out;
	out.x = ((v.x - ((a * dot) >> 15)) * factorRaw) >> 16;
	out.y = ((v.y - ((b * dot) >> 15)) * factorRaw) >> 16;
	out.z = ((v.z - ((c * dot) >> 15)) * factorRaw) >> 16;
	return out;
}

int ComputeAutoOff(int bounceFlags, bool floor, bool noGravity, int64_t velzRaw)
{
	if (bounceFlags & ZX_EFFECT_BOUNCE_MBF) return bounceFlags;
	if (!(bounceFlags & (ZX_EFFECT_BOUNCE_AutoOff | ZX_EFFECT_BOUNCE_AutoOffFloorOnly))) return bounceFlags;
	if (!floor && !(bounceFlags & ZX_EFFECT_BOUNCE_AutoOff)) return bounceFlags;
	if (noGravity || velzRaw >= 3 * kUnit) return bounceFlags;
	return bounceFlags & ~ZX_EFFECT_BOUNCE_TypeMask;
}

BounceSound ComputeBounceSound(bool skulltagSound, bool onFloor, int bounceFlags, bool wallSoundSet)
{
	if (skulltagSound) return BounceSound::Grenade;
	if (!onFloor && (bounceFlags & ZX_EFFECT_BOUNCE_NoWallSound)) return BounceSound::None;
	if (bounceFlags & ZX_EFFECT_BOUNCE_Quiet) return BounceSound::None;
	if (bounceFlags & ZX_EFFECT_BOUNCE_UseSeeSound) return BounceSound::See;
	if (onFloor || !wallSoundSet) return BounceSound::Bounce;
	return BounceSound::WallBounce;
}

void ComputeGroundFriction(int64_t &velx, int64_t &vely, int64_t frictionRaw)
{
	if (velx > -kStopSpeed && velx < kStopSpeed && vely > -kStopSpeed && vely < kStopSpeed)
	{
		velx = vely = 0;
		return;
	}
	velx = (velx * frictionRaw) >> 16;
	vely = (vely * frictionRaw) >> 16;
}

XPlanes ComputeXFloorPlanes(int64_t z, int64_t height, int64_t floorz, int64_t ceilingz, const std::vector<XFloor> &solid, bool lineOpening)
{
	XPlanes p = { floorz, ceilingz, -1, -1 };
	const int64_t top = z + (height == 0 ? kUnit : height);
	for (size_t i = 0; i < solid.size(); i++)
	{
		const XFloor &f = solid[i];
		const int64_t middle = lineOpening ? (f.bottom + f.top) / 2 : f.bottom + (f.top - f.bottom) / 2;
		const int64_t below = z - middle, above = top - middle;
		const bool nearerBottom = (below < 0 ? -below : below) < (above < 0 ? -above : above);
		if (nearerBottom && f.top > p.floorz) { p.floorz = f.top; p.floorIndex = int(i); }
		if (!nearerBottom && f.bottom < p.ceilingz) { p.ceilingz = f.bottom; p.ceilingIndex = int(i); }
	}
	return p;
}

SectorMoves ComputeSectorMoves(int floorOrCeil, int amount, bool attached)
{
	if (attached)
	{
		if (floorOrCeil == 1) return { amount >= 0 ? PlaneMove::FloorRaise : PlaneMove::FloorDrop, PlaneMove::None };
		return { amount >= 0 ? PlaneMove::CeilingRaise : PlaneMove::CeilingLower, PlaneMove::None };
	}
	const PlaneMove floor = amount < 0 ? PlaneMove::FloorDrop : PlaneMove::FloorRaise;
	const PlaneMove ceiling = amount < 0 ? PlaneMove::CeilingLower : PlaneMove::CeilingRaise;
	if (floorOrCeil == 0) return { floor, PlaneMove::None };
	if (floorOrCeil == 1) return { ceiling, PlaneMove::None };
	if (floorOrCeil == 2) return { floor, ceiling };
	return { PlaneMove::None, PlaneMove::None };
}

bool ComputeRides(bool joinsSectorLists, bool noBlockmap, bool moveWithSector)
{
	return joinsSectorLists && (!noBlockmap || moveWithSector);
}

RiderMove ComputeRide(PlaneMove move, const RiderFacts &f)
{
	RiderMove r = { f.z, false };
	switch (move)
	{
	case PlaneMove::FloorDrop:
		if (f.oldFloorz == f.floorz || f.actLikeBridge) return r;
		if (f.velz == 0 && (!f.noGravity || (f.z == f.oldFloorz && !f.noLiftDrop)))
		{
			if (f.noGravity || f.moveWithSector || ((f.sectorFloorDrop || f.moveAmount < 9 * kUnit) && f.z - f.floorz <= f.moveAmount)) r.z = f.floorz;
		}
		else if (f.z != f.oldFloorz && !f.noLiftDrop && f.noGravity && f.relativeToFloor) r.z = f.z - f.oldFloorz + f.floorz;
		return r;
	case PlaneMove::FloorRaise:
		if (f.oldFloorz == f.floorz) return r;
		if (f.z <= f.floorz)
		{
			if (f.actLikeBridge) return r;
			r.z = f.floorz;
		}
		else if (f.noGravity && f.relativeToFloor) r.z = f.z - f.oldFloorz + f.floorz;
		else return r;
		// [Doruk-Aksoy] P_PushUp's ceiling test, all it does for a thing that is not solid.
		r.crunch = r.z + f.height > f.ceilingz;
		return r;
	case PlaneMove::CeilingLower:
		if (f.z + f.height <= f.ceilingz || f.actLikeBridge) return r;
		r.z = f.ceilingz - f.height >= f.floorz ? f.ceilingz - f.height : f.floorz;
		// [Doruk-Aksoy] P_PushDown's floor test, all it does for a thing that is not solid, which an onfloor reset could only set to the floor it is on.
		r.crunch = r.z <= f.floorz;
		return r;
	case PlaneMove::CeilingRaise:
		if (f.actLikeBridge) return r;
		if (f.z < f.floorz && f.z + f.height >= f.ceilingz - f.moveAmount && !f.noLiftDrop)
		{
			r.z = f.floorz;
			if (r.z + f.height > f.ceilingz) r.z = f.ceilingz - f.height;
		}
		return r;
	default:
		return r;
	}
}

Scroll ComputeTouchedScroll(const std::vector<ScrollTouch> &touched, int64_t z, bool noGravity, bool strict, bool average)
{
	Scroll sum = { 0, 0 };
	int countx = 0, county = 0;
	for (size_t i = 0; i < touched.size(); i++)
	{
		const ScrollTouch &t = touched[i];
		if (t.scrollx == 0 && t.scrolly == 0) continue;
		if (noGravity && !t.heightSec) continue;
		if (z > t.floorHeight && (!t.heightSec || zx::compatrules::ComputeScrollSkipsAboveFloor(strict, t.waterHeight, t.floorHeight, z))) continue;
		sum.x += t.scrollx;
		sum.y += t.scrolly;
		if (t.scrollx != 0) countx++;
		if (t.scrolly != 0) county++;
	}
	if (average)
	{
		if (countx > 1) sum.x /= countx;
		if (county > 1) sum.y /= county;
	}
	return sum;
}

UserSpan ComputeUserSpan(size_t classSize, size_t baseSize)
{
	if (classSize <= baseSize) return UserSpan{ baseSize, 0 };
	return UserSpan{ baseSize, classSize - baseSize };
}

bool ComputeUpdatesWater(bool noInteraction, bool underwaterSector, bool heightSector, bool xfloors, int waterlevel, int boomwaterlevel)
{
	if (noInteraction) return false;
	return underwaterSector || heightSector || xfloors || waterlevel != 0 || boomwaterlevel != 0;
}

}} // namespace zx::effects
