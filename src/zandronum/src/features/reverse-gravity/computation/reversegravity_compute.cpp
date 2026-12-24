// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

// [MGOOOOOO] Pure rules for an actor whose gravity is reversed (see reversegravity_compute.h).
#include "features/reverse-gravity/computation/reversegravity_compute.h"

namespace zx { namespace reversegravity {

bool ComputeReversed(bool flag, bool playerPawn, bool quakeMovement, bool spectating)
{
	return flag && playerPawn && !quakeMovement && !spectating;
}

int64_t ComputeGroundGap(bool reversed, int64_t z, int64_t height, int64_t floorZ, int64_t ceilingZ)
{
	return reversed ? ceilingZ - (z + height) : z - floorZ;
}

int64_t ComputeStepRise(bool reversed, int64_t z, int64_t height, int64_t floorZ, int64_t ceilingZ)
{
	return -ComputeGroundGap(reversed, z, height, floorZ, ceilingZ);
}

int64_t ComputeHeadRoom(bool reversed, int64_t z, int64_t height, int64_t floorZ, int64_t ceilingZ)
{
	return reversed ? (z + height) - floorZ : ceilingZ - z;
}

int64_t ComputeRestZ(bool reversed, int64_t height, int64_t floorZ, int64_t ceilingZ)
{
	return reversed ? ceilingZ - height : floorZ;
}

int64_t ComputeGroundVelZ(bool reversed, int64_t velz)
{
	return reversed ? -velz : velz;
}

int64_t ComputeAddGroundVelZ(bool reversed, int64_t velz, int64_t add)
{
	return ComputeGroundVelZ(reversed, ComputeGroundVelZ(reversed, velz) + add);
}

int64_t ComputeCappedLift(bool reversed, int64_t velz, int64_t add, int64_t most)
{
	const int64_t lifted = ComputeGroundVelZ(reversed, velz) + add;
	return ComputeGroundVelZ(reversed, lifted > most ? most : lifted);
}

int64_t ComputeGravityVelZ(const GravityIn &in)
{
	// [MGOOOOOO] Running off a ledge from rest leaves the box at its old ground, now farther than its new one.
	const bool ledge = !in.noLedgeDouble && in.velz == 0 && (in.reversed
		? in.oldCeilingZ < in.ceilingZ && in.z + in.height == in.oldCeilingZ
		: in.oldFloorZ > in.floorZ && in.z == in.oldFloorZ);
	const int64_t pull = ledge ? in.grav + in.grav : in.grav;
	return ComputeAddGroundVelZ(in.reversed, in.velz, -pull);
}

int64_t ComputeHeightFromFeet(bool reversed, int64_t z, int64_t height, int64_t offset)
{
	return reversed ? z + height - offset : z + offset;
}

ThingRest ComputeThingRest(bool reversed, int64_t z, int64_t height, int64_t onZ, int64_t onHeight)
{
	ThingRest r;
	r.rise = reversed ? (z + height) - onZ : (onZ + onHeight) - z;
	r.z = reversed ? onZ - height : onZ + onHeight;
	return r;
}

int64_t ComputeFarGap(bool reversed, int64_t z, int64_t height, int64_t otherZ, int64_t otherHeight)
{
	return reversed ? (otherZ + otherHeight) - z : (z + height) - otherZ;
}

bool ComputeOnmobjPassed(bool reversed, int64_t thingZ, int64_t thingHeight, int64_t onZ, int64_t onHeight)
{
	return reversed ? thingZ > onZ : thingZ + thingHeight < onZ + onHeight;
}

bool ComputeClearOfThing(bool reversed, int64_t z, int64_t height, int64_t thingZ, int64_t thingHeight)
{
	if (reversed)
		return z + height < thingZ || z >= thingZ + thingHeight;
	return z > thingZ + thingHeight || z + height <= thingZ;
}

bool ComputeStepThingOutranks(bool reversed, int64_t z, int64_t height, int64_t keptZ, int64_t keptHeight)
{
	return reversed ? z + height < keptZ + keptHeight : z > keptZ;
}

Box ComputeStepReachBox(bool reversed, int64_t z, int64_t height, int64_t maxStep)
{
	Box b;
	b.z = reversed ? z - maxStep : z;
	b.height = height + maxStep;
	return b;
}

bool ComputePickupInReach(bool reversed, int64_t itemZ, int64_t itemHeight, int64_t boxZ, int64_t boxHeight, int64_t maxStep)
{
	return reversed ? itemZ + itemHeight > boxZ + maxStep : itemZ < boxZ + boxHeight - maxStep;
}

bool ComputeBlockerStepRefused(bool reversed, int64_t z, int64_t height, int64_t maxStep, int64_t blockerZ, int64_t blockerHeight, int64_t blockerSectorFarZ, int64_t moveFarZ)
{
	const int64_t rise = ComputeThingRest(reversed, z, height, blockerZ, blockerHeight).rise;
	// [MGOOOOOO] The room left past the blocker's far face up to a plane, the side a reversed box's head faces being below it.
	const int64_t sectorRoom = reversed ? blockerZ - blockerSectorFarZ : blockerSectorFarZ - (blockerZ + blockerHeight);
	const int64_t moveRoom = reversed ? blockerZ - moveFarZ : moveFarZ - (blockerZ + blockerHeight);
	return rise > maxStep || sectorRoom < height || moveRoom < height;
}

int64_t ComputeGroundFeetZ(bool reversed, int64_t z, int64_t height)
{
	return ComputeGroundZ(reversed, ComputeHeightFromFeet(reversed, z, height, 0));
}

int64_t ComputeFeetOver(bool reversed, int64_t z, int64_t height, int64_t otherZ, int64_t otherHeight)
{
	return ComputeGroundFeetZ(reversed, z, height) - ComputeGroundFeetZ(reversed, otherZ, otherHeight);
}

int64_t ComputeGroundZ(bool reversed, int64_t z)
{
	return reversed ? -z : z;
}

Plane ComputeGroundPlane(bool reversed, const Plane &plane)
{
	Plane p = plane;
	if (reversed)
	{
		p.c = -p.c;
		p.ic = -p.ic;
	}
	return p;
}

int64_t ComputeClampEyeZ(bool reversed, int64_t eyeZ, int64_t floorZ, int64_t ceilingZ, int64_t margin, bool headOnly)
{
	// [MGOOOOOO] Worked in ground space, where the head plane is above and the ground below for both.
	int64_t eye = ComputeGroundZ(reversed, eyeZ);
	const int64_t head = ComputeGroundZ(reversed, ComputeHeadOf(reversed, floorZ, ceilingZ)) - margin;
	const int64_t ground = ComputeGroundZ(reversed, ComputeGroundOf(reversed, floorZ, ceilingZ)) + margin;
	if (eye > head)
		eye = head;
	if (!headOnly && eye < ground)
		eye = ground;
	return ComputeGroundZ(reversed, eye);
}

SpecialReach ComputeSpecialReach(bool touchesFloor, bool harmInAir, bool inWater, bool reversedOnGround)
{
	const bool reached = touchesFloor || harmInAir || inWater;
	SpecialReach r;
	r.damage = reached;
	r.secret = reached || reversedOnGround;
	return r;
}

int64_t ComputeFeetKeptZ(bool reversed, int64_t z, int64_t oldHeight, int64_t newHeight)
{
	return reversed ? z + oldHeight - newHeight : z;
}

int64_t ComputeCrouchedHeight(bool crouches, bool spectating, bool alive, int64_t height, int64_t standing, int64_t crouched)
{
	if (crouches)
		return spectating ? 0 : crouched;
	return alive ? standing : height;
}

int64_t ComputeCrouchStep(int64_t factor, int64_t step, int64_t lowest, int64_t standing)
{
	const int64_t stepped = factor + step;
	return stepped < lowest ? lowest : stepped > standing ? standing : stepped;
}

bool ComputeTakesSurfaceFriction(bool touches, int64_t surfaceFriction, int64_t found, int64_t original)
{
	return touches && surfaceFriction != 0 && (surfaceFriction < found || found == original);
}

bool ComputeHalfTurned(bool reversed, bool keepSprite)
{
	return reversed && !keepSprite;
}

uint32_t ComputeTakenFlags(uint32_t own, uint32_t pawn, bool pawnReversed, uint32_t reverseBit, uint32_t keepSpriteBit)
{
	return (own & ~(reverseBit | keepSpriteBit)) | (pawnReversed ? reverseBit : 0) | (pawn & keepSpriteBit);
}

uint32_t ComputeHalfTurnViewAngle(uint32_t relativeAngle)
{
	return 0u - relativeAngle;
}

Edges ComputeHalfTurnEdges(float top, float bottom, float z, float height)
{
	const float twiceMiddle = z + z + height;
	Edges e;
	e.top = twiceMiddle - bottom;
	e.bottom = twiceMiddle - top;
	return e;
}

Edges ComputeGroundEdges(bool reversed, float top, float bottom)
{
	Edges e;
	e.top = reversed ? -bottom : top;
	e.bottom = reversed ? -top : bottom;
	return e;
}

OpeningSide ComputeOpeningSide(bool noRef, int64_t frontGround, int64_t backGround, bool frontFlat, bool backFlat)
{
	const int64_t gap = frontGround - backGround;
	if (noRef || gap > kOpeningFudge || gap < -kOpeningFudge)
		return frontGround > backGround ? OpeningSide::Front : OpeningSide::Back;
	if (frontFlat)
		return OpeningSide::Front;
	if (backFlat)
		return OpeningSide::Back;
	return OpeningSide::ActorsSide;
}

int64_t ComputeSpawnRise(bool reversed, int64_t height, int64_t fromFeet, int64_t spawnHeight)
{
	return reversed ? height - fromFeet - spawnHeight : fromFeet;
}

int64_t ComputeSpawnZ(bool reversed, int64_t z, int64_t height, int64_t floorclip, int64_t fromFeet, int64_t spawnHeight)
{
	return (reversed ? z : z - floorclip) + ComputeSpawnRise(reversed, height, fromFeet, spawnHeight);
}

int64_t ComputeSpawnClampZ(bool reversed, int64_t z, int64_t spawnHeight, int64_t floorZ, int64_t ceilingZ)
{
	if (reversed)
		return z + spawnHeight > ceilingZ ? ceilingZ - spawnHeight : z;
	return z < floorZ ? floorZ : z;
}

SpawnFrame ComputeSpawnItemExFrame(bool reversed, const SpawnFrame &in, bool absoluteAngle, bool absolutePosition, bool absoluteVelocity)
{
	SpawnFrame out;
	out.side = ComputeBodyAxis(reversed && !absolutePosition, in.side);
	out.sideVel = ComputeBodyAxis(reversed && !absoluteVelocity, in.sideVel);
	out.upVel = ComputeBodyAxis(reversed, in.upVel);
	out.turn = (uint32_t)ComputeBodyAxis(reversed && !absoluteAngle, (int64_t)in.turn);
	return out;
}

BodyVelocity ComputeChangeVelocityFrame(bool reversed, bool relative, const BodyVelocity &in)
{
	const BodyVelocity out = { ComputeBodyAxis(reversed && relative, in.side), ComputeBodyAxis(reversed && relative, in.up) };
	return out;
}

bool ComputeViewTurned(bool reversed, bool viewSetting)
{
	return reversed && viewSetting;
}

double ComputeFlipRollStep(double rollDeg, bool turned, double elapsedMs)
{
	const double target = turned ? 180.0 : 0.0;
	const double step = 180.0 * (elapsedMs > 0.0 ? elapsedMs : 0.0) / kFlipRollMs;
	if (rollDeg < target) return rollDeg + step < target ? rollDeg + step : target;
	return rollDeg - step > target ? rollDeg - step : target;
}

PitchRange ComputePitchRange(bool reversed, int64_t least, int64_t most)
{
	if (reversed) return PitchRange{ -most, -least };
	return PitchRange{ least, most };
}

bool ComputeGroundMoving(bool reversed, bool floorMoving, bool ceilingMoving)
{
	return ComputeGroundOf(reversed, floorMoving, ceilingMoving);
}

bool ComputePredictLeftGround(bool reversed, bool onThing, int64_t groundGap, bool floorMoving, bool ceilingMoving)
{
	return !onThing && groundGap > 0 && !ComputeGroundMoving(reversed, floorMoving, ceilingMoving);
}

bool ComputeOnMovingGround(bool reversed, int64_t groundGap, bool floorMoving, bool ceilingMoving)
{
	return groundGap <= 0 && ComputeGroundMoving(reversed, floorMoving, ceilingMoving);
}

bool ComputeFollowsGround(int64_t velz, bool rides, int64_t moveAmt, int64_t gap)
{
	return velz == 0 && (rides || (moveAmt < kFollowMoveLimit && gap <= moveAmt));
}

int64_t ComputeUnlaggedGroundZ(bool reversed, bool sectorMoved, int64_t z, int64_t height, int64_t velz, int64_t serverFloorZ, int64_t serverCeilingZ, int64_t floorZ, int64_t ceilingZ)
{
	const bool restedOnServerGround = ComputeGroundGap(reversed, z, height, serverFloorZ, serverCeilingZ) == 0;
	const bool groundFurtherThen = ComputeGroundGap(reversed, z, height, floorZ, ceilingZ) > 0;
	if (!sectorMoved || !restedOnServerGround || !groundFurtherThen || ComputeGroundVelZ(reversed, velz) < 0)
		return z;
	return ComputeRestZ(reversed, height, floorZ, ceilingZ);
}

SlabSides ComputeSlabSides(bool reversed, int64_t z, int64_t height, int64_t maxStep, bool steps, const Planes &slab, const Planes &found)
{
	// [MGOOOOOO] Worked in ground space, where the box stands on the slab's near face and its head meets the far one.
	const int64_t feet = ComputeGroundFeetZ(reversed, z, height);
	const int64_t nearFace = ComputeGroundZ(reversed, ComputeHeadOf(reversed, slab.floorZ, slab.ceilingZ));
	const int64_t farFace = ComputeGroundZ(reversed, ComputeGroundOf(reversed, slab.floorZ, slab.ceilingZ));
	const int64_t ground = ComputeGroundZ(reversed, ComputeGroundOf(reversed, found.floorZ, found.ceilingZ));
	const int64_t head = ComputeGroundZ(reversed, ComputeHeadOf(reversed, found.floorZ, found.ceilingZ));
	const bool stands = nearFace > ground && (nearFace <= feet || (steps && farFace < feet && nearFace < feet + maxStep));
	const bool over = farFace <= head && farFace > feet + height;
	SlabSides s;
	s.floor = reversed ? over : stands;
	s.ceiling = reversed ? stands : over;
	return s;
}

Planes ComputeReversedHeldPlanes(bool consolePlayer, int64_t z, int64_t height, const Planes &box, const Planes &old)
{
	if (consolePlayer) return box;
	return Planes{ box.floorZ > z ? old.floorZ : box.floorZ, box.ceilingZ < z + height ? z + height : box.ceilingZ };
}

}} // namespace zx::reversegravity
