// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

// [MGOOOOOO] Pure rules for an actor whose gravity is reversed: it stands on its ceiling, falls up, and every height from its feet is measured down from its top (see ../README.md).
#ifndef ZX_REVERSEGRAVITY_COMPUTE_H
#define ZX_REVERSEGRAVITY_COMPUTE_H

#include <cstdint>

namespace zx { namespace reversegravity {

// [MGOOOOOO] Whether an actor's gravity is reversed: the flag on a player's own body that walks the Doom way and is not spectating.
bool ComputeReversed(bool flag, bool playerPawn, bool quakeMovement, bool spectating);

// [MGOOOOOO] Of a floor's and a ceiling's like (sector, plane, height), the one a body stands on: the ceiling's when reversed.
template <class T> T ComputeGroundOf(bool reversed, T floor, T ceiling)
{
	return reversed ? ceiling : floor;
}

// [MGOOOOOO] Of a floor's and a ceiling's like, the one over a body's head: the floor's when reversed.
template <class T> T ComputeHeadOf(bool reversed, T floor, T ceiling)
{
	return reversed ? floor : ceiling;
}

// [MGOOOOOO] How far a box at z, this tall, is clear of what it stands on (the floor, the ceiling when reversed), at or below 0 once it touches or presses past it.
int64_t ComputeGroundGap(bool reversed, int64_t z, int64_t height, int64_t floorZ, int64_t ceilingZ);

// [MGOOOOOO] How far a box at z, this tall, must rise toward its ground to stand on a ground at these heights, the step it would take.
int64_t ComputeStepRise(bool reversed, int64_t z, int64_t height, int64_t floorZ, int64_t ceilingZ);

// [MGOOOOOO] How much room a box at z, this tall, has from its feet to the plane over its head (the ceiling, the floor when reversed), less than its height when it does not fit.
int64_t ComputeHeadRoom(bool reversed, int64_t z, int64_t height, int64_t floorZ, int64_t ceilingZ);

// [MGOOOOOO] The z a box this tall rests at on its ground.
int64_t ComputeRestZ(bool reversed, int64_t height, int64_t floorZ, int64_t ceilingZ);

// [MGOOOOOO] A vertical speed as its ground sees it, below 0 falling toward it; the same rule turns it back.
int64_t ComputeGroundVelZ(bool reversed, int64_t velz);

// [MGOOOOOO] A vertical speed with this much added away from its ground (a jump, a swim stroke), so a reversed actor's goes down.
int64_t ComputeAddGroundVelZ(bool reversed, int64_t velz, int64_t add);

// [MGOOOOOO] A vertical speed lifted by add away from its ground to most at the fastest, as a whirlwind lifts what it holds.
int64_t ComputeCappedLift(bool reversed, int64_t velz, int64_t add, int64_t most);

// [MGOOOOOO] What gravity's pull this tic reads: the box, its planes now and before its move this tic, and whether old ZDoom physics left out the ledge's double pull.
struct GravityIn
{
	bool reversed, noLedgeDouble;
	int64_t velz, grav, z, height, floorZ, ceilingZ, oldFloorZ, oldCeilingZ;
};

// [MGOOOOOO] Its vertical speed after gravity's pull, doubled on the tic it ran off a ledge from rest, as P_ZMovement has it.
int64_t ComputeGravityVelZ(const GravityIn &in);

// [MGOOOOOO] A height measured from a box's feet, from its top when reversed: an eye, a shot's origin, a spawn's height.
int64_t ComputeHeightFromFeet(bool reversed, int64_t z, int64_t height, int64_t offset);

// [MGOOOOOO] Where a box standing on another (under it when reversed) rests, and how far it rises to get there.
struct ThingRest
{
	int64_t rise, z;
};

// [MGOOOOOO] The rest on a thing at onZ, onHeight tall, for a box at z, this tall.
ThingRest ComputeThingRest(bool reversed, int64_t z, int64_t height, int64_t onZ, int64_t onHeight);

// [MGOOOOOO] How far a thing at otherZ, otherHeight tall, lies past a box's far end (its head, its feet when reversed), at or below 0 once wholly past it.
int64_t ComputeFarGap(bool reversed, int64_t z, int64_t height, int64_t otherZ, int64_t otherHeight);

// [MGOOOOOO] Whether a thing in the way of what a box stands on is passed over for one already found: lower topped normally, higher bottomed when reversed.
bool ComputeOnmobjPassed(bool reversed, int64_t thingZ, int64_t thingHeight, int64_t onZ, int64_t onHeight);

// [MGOOOOOO] Whether a box is clear of a thing above or below it, touching the face it stands against counting as on the thing: the thing's top normally, its underside when reversed.
bool ComputeClearOfThing(bool reversed, int64_t z, int64_t height, int64_t thingZ, int64_t thingHeight);

// [MGOOOOOO] Whether a thing a box could step onto outranks the one already kept, higher based normally as Doom picks, lower topped when reversed.
bool ComputeStepThingOutranks(bool reversed, int64_t z, int64_t height, int64_t keptZ, int64_t keptHeight);

// [MGOOOOOO] A box's z and height.
struct Box
{
	int64_t z, height;
};

// [MGOOOOOO] A player's box stretched by its step height past its head, downward when reversed, so P_CheckPosition meets what it would bump once stepped up.
Box ComputeStepReachBox(bool reversed, int64_t z, int64_t height, int64_t maxStep);

// [MGOOOOOO] Whether an item at itemZ, itemHeight tall, lies within a player's real box and not only its step reach (box z and height as stretched).
bool ComputePickupInReach(bool reversed, int64_t itemZ, int64_t itemHeight, int64_t boxZ, int64_t boxHeight, int64_t maxStep);

// [MGOOOOOO] Whether a player at z, this tall, cannot step onto a blocking thing: too big a step, or too little room past it under its sector's far plane or the move's (ceilings, floors when reversed).
bool ComputeBlockerStepRefused(bool reversed, int64_t z, int64_t height, int64_t maxStep, int64_t blockerZ, int64_t blockerHeight, int64_t blockerSectorFarZ, int64_t moveFarZ);

// [MGOOOOOO] A box's feet in ground space, the world turned over for a reversed box so its ceiling reads as a floor and its top as its feet.
int64_t ComputeGroundFeetZ(bool reversed, int64_t z, int64_t height);

// [MGOOOOOO] How far a box's feet are over the end of another box that faces its ground (its bottom, its top when reversed), below 0 under it.
int64_t ComputeFeetOver(bool reversed, int64_t z, int64_t height, int64_t otherZ, int64_t otherHeight);

// [MGOOOOOO] A height in ground space, negated when reversed; a plane's is its real ZatPoint so turned, which stays exact where a turned plane's own ZatPoint can round.
int64_t ComputeGroundZ(bool reversed, int64_t z);

// [MGOOOOOO] A sector plane's coefficients, as secplane_t holds them.
struct Plane
{
	int64_t a, b, c, d, ic;
};

// [MGOOOOOO] A plane in ground space, turned over when reversed: which side a ground-space point lies on, and its slope, read as a floor's.
Plane ComputeGroundPlane(bool reversed, const Plane &plane);

// [MGOOOOOO] An eye kept margin off its head plane and then off its ground (the head plane only when headOnly), as P_CalcHeight clamps it.
int64_t ComputeClampEyeZ(bool reversed, int64_t eyeZ, int64_t floorZ, int64_t ceilingZ, int64_t margin, bool headOnly);

// [MGOOOOOO] What a sector's special does to an actor in it: hurt it, and find its secret.
struct SpecialReach
{
	bool damage, secret;
};

// [MGOOOOOO] A sector's special reaches an actor on its floor, in its water, or anywhere when it harms in the air; a reversed actor on its ceiling finds the secret but takes no floor damage.
SpecialReach ComputeSpecialReach(bool touchesFloor, bool harmInAir, bool inWater, bool reversedOnGround);

// [MGOOOOOO] The z of a box newHeight tall sharing the feet of one oldHeight tall at z, its top when reversed: a crouch, a death, a morph, or the part of it a hit height covers.
int64_t ComputeFeetKeptZ(bool reversed, int64_t z, int64_t oldHeight, int64_t newHeight);

// [MGOOOOOO] The height a player's tic gives its body: crouched where it can crouch (none while spectating), else standing while alive, and the one it has once dead.
int64_t ComputeCrouchedHeight(bool crouches, bool spectating, bool alive, int64_t height, int64_t standing, int64_t crouched);

// [MGOOOOOO] A crouch factor one step further, held between its class's lowest and standing.
int64_t ComputeCrouchStep(int64_t factor, int64_t step, int64_t lowest, int64_t standing);

// [MGOOOOOO] Whether a reversed actor's friction comes from a surface: one it touches with friction of its own, lower than what was found or the first found.
bool ComputeTakesSurfaceFriction(bool touches, int64_t surfaceFriction, int64_t found, int64_t original);

// [MGOOOOOO] Whether a reversed actor is drawn turned over, which +REVERSEGRAVITYKEEPSPRITE leaves to the mod's own art.
bool ComputeHalfTurned(bool reversed, bool keepSprite);

// [MGOOOOOO] An actor's flag word with the reversal bit set where the pawn it shows is reversed, the keep-sprite bit the pawn's, and every other bit its own.
uint32_t ComputeTakenFlags(uint32_t own, uint32_t pawn, bool pawnReversed, uint32_t reverseBit, uint32_t keepSpriteBit);

// [MGOOOOOO] The angle a half-turned sprite's rotation is picked by, from the view's angle to it about its facing: the other side's.
uint32_t ComputeHalfTurnViewAngle(uint32_t relativeAngle);

// [MGOOOOOO] A sprite's top and bottom edges, turned over about the middle of its actor at z, this tall, so it hangs from the actor's top.
struct Edges
{
	float top, bottom;
};

// [MGOOOOOO] The half-turned edges of a sprite whose edges were top and bottom.
Edges ComputeHalfTurnEdges(float top, float bottom, float z, float height);

// [MGOOOOOO] A top and bottom in ground space, negated and swapped when reversed so a floor's clip reads a ceiling; the same call turns them back.
Edges ComputeGroundEdges(bool reversed, float top, float bottom);

// [MGOOOOOO] The side of a line whose plane an actor crossing it stands on: the higher in ground space, or near where a slope meets another plane, a flat one or the side the actor is on.
enum class OpeningSide
{
	Front,
	Back,
	ActorsSide,
};

// [MGOOOOOO] P_LineOpening's [RH] fudge: within this many raw units a slope and the plane it meets at a line are taken as one.
const int64_t kOpeningFudge = 256;

// [MGOOOOOO] The side an actor standing on these ground-space planes takes; noRef when the opening has no actor's spot to judge by.
OpeningSide ComputeOpeningSide(bool noRef, int64_t frontGround, int64_t backGround, bool frontFlat, bool backFlat);

// [MGOOOOOO] How far over a caller's z a box spawnHeight tall is spawned for a height from its feet: that far up, or hanging with its top that far under the caller's top when reversed.
int64_t ComputeSpawnRise(bool reversed, int64_t height, int64_t fromFeet, int64_t spawnHeight);

// [MGOOOOOO] The z a box spawnHeight tall is spawned at for a height from a caller's feet, which its floorclip sinks unless reversed; a point (a shot's origin) is a box of no height.
int64_t ComputeSpawnZ(bool reversed, int64_t z, int64_t height, int64_t floorclip, int64_t fromFeet, int64_t spawnHeight);

// [MGOOOOOO] A player's missile at z kept from its caller's ground: its bottom not under the floor, or its top not over the ceiling when reversed.
int64_t ComputeSpawnClampZ(bool reversed, int64_t z, int64_t spawnHeight, int64_t floorZ, int64_t ceilingZ);

// [MGOOOOOO] A side, up or turning offset or a pitch in a caller's own frame as the world reads it, and back, negated when reversed since its half-turned body's right and up point the other way.
template <class T> T ComputeBodyAxis(bool reversed, T offset)
{
	return reversed ? -offset : offset;
}

// [MGOOOOOO] What A_SpawnItemEx takes in its caller's frame: a side offset, a side and a vertical speed, and a turn.
struct SpawnFrame
{
	int64_t side, sideVel, upVel;
	uint32_t turn;
};

// [MGOOOOOO] That frame as the world reads it from a half-turned caller: its side offset, side speed and turn turned over unless given absolute, its vertical speed always.
SpawnFrame ComputeSpawnItemExFrame(bool reversed, const SpawnFrame &in, bool absoluteAngle, bool absolutePosition, bool absoluteVelocity);

// [MGOOOOOO] A_ChangeVelocity's side and vertical speeds.
struct BodyVelocity
{
	int64_t side;
	int64_t up;
};

// [MGOOOOOO] Those speeds as the world reads them: turned over for a half-turned caller when given relative to it (CVF_RELATIVE), the world's own otherwise.
BodyVelocity ComputeChangeVelocityFrame(bool reversed, bool relative, const BodyVelocity &in);

// [MGOOOOOO] Whether a view turns over, and its player's turning, looking and strafing with it: a reversed body whose player keeps the upside-down view on.
bool ComputeViewTurned(bool reversed, bool viewSetting);

// [MGOOOOOO] How long a view takes to turn over or back, in milliseconds: ten tics.
constexpr double kFlipRollMs = 10.0 * 1000.0 / 35.0;

// [MGOOOOOO] A view's turning-over roll in degrees after elapsedMs more, eased toward half a turn when turned or back to level, a half turn every kFlipRollMs.
double ComputeFlipRollStep(double rollDeg, bool turned, double elapsedMs);

// [MGOOOOOO] The least and most pitch a player may look to, as BAM read signed.
struct PitchRange
{
	int64_t least, most;
};

// [MGOOOOOO] A player's pitch range as the world reads it, turned over when reversed so its body's down keeps the down limit.
PitchRange ComputePitchRange(bool reversed, int64_t least, int64_t most);

// [MGOOOOOO] Whether a body's ground is moving: its floor's sector, or its ceiling's when reversed.
bool ComputeGroundMoving(bool reversed, bool floorMoving, bool ceilingMoving);

// [MGOOOOOO] Whether client prediction keeps a body off its ground for a tic: on no thing, groundGap above a ground that is not moving.
bool ComputePredictLeftGround(bool reversed, bool onThing, int64_t groundGap, bool floorMoving, bool ceilingMoving);

// [MGOOOOOO] Whether the server tells clients a player rides a lift: touching a ground that is moving.
bool ComputeOnMovingGround(bool reversed, int64_t groundGap, bool floorMoving, bool ceilingMoving);

// [MGOOOOOO] The slowest move a ground leaves a still body behind on, as PIT_FloorDrop's nine units.
constexpr int64_t kFollowMoveLimit = 9 * 65536;

// [MGOOOOOO] Whether a still body follows its ground that moved moveAmt away to gap off: a slow move, or one it rides, within the move.
bool ComputeFollowsGround(int64_t velz, bool rides, int64_t moveAmt, int64_t gap);

// [MGOOOOOO] Where unlagged puts a shooter it moved back: on its ground as it stood then, when it rested on the server's, that ground stood further off then, its sector moved, and it was not falling.
int64_t ComputeUnlaggedGroundZ(bool reversed, bool sectorMoved, int64_t z, int64_t height, int64_t velz, int64_t serverFloorZ, int64_t serverCeilingZ, int64_t floorZ, int64_t ceilingZ);

// [MGOOOOOO] An actor's floor and ceiling heights.
struct Planes
{
	int64_t floorZ, ceilingZ;
};

// [MGOOOOOO] What a solid 3D floor is to a box: a nearer floor (its top), a nearer ceiling (its underside), or neither.
struct SlabSides
{
	bool floor, ceiling;
};

// [MGOOOOOO] The 3D floor from slab.floorZ to slab.ceilingZ is a box's ground when its near face is at or past the feet, or within a step of them when steps are allowed and the box's feet are inside it, and is over its head when wholly past the head, each only where nearer than the planes found so far; ground and head are the floor and ceiling, swapped when reversed.
SlabSides ComputeSlabSides(bool reversed, int64_t z, int64_t height, int64_t maxStep, bool steps, const Planes &slab, const Planes &found);

// [MGOOOOOO] A reversed remote actor's planes after a box check at the server's position: its ceiling held at its top where the box's lies below it, and its old floor kept where the box's cuts into it, as a client holds an upright one's floor and keeps its ceiling; the console player takes the box's.
Planes ComputeReversedHeldPlanes(bool consolePlayer, int64_t z, int64_t height, const Planes &box, const Planes &old);

}} // namespace zx::reversegravity

#endif // ZX_REVERSEGRAVITY_COMPUTE_H
