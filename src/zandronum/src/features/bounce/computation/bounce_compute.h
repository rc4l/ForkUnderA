// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Pure rules for how a bouncing actor's bounce ends, which line it bounced off, and what a client leaves to the server.
#ifndef ZX_BOUNCE_COMPUTE_H
#define ZX_BOUNCE_COMPUTE_H

#include <cstdint>

namespace zx { namespace bounce {

// [Doruk-Aksoy] Mirrors actor.h's BOUNCE_Walls, BOUNCE_Floors and BOUNCE_Ceilings, static_asserted where the engine includes this.
enum { ZX_BOUNCE_Walls = 1 << 0, ZX_BOUNCE_Floors = 1 << 1, ZX_BOUNCE_Ceilings = 1 << 2 };

// [Doruk-Aksoy] uzdoom: the pitch in degrees a +BOUNCEMODIFIESPITCH bouncer takes from its velocity, pointing along it (down positive).
double ComputeBouncePitch(double velX, double velY, double velZ);

// [Doruk-Aksoy] A horizontal vector in raw fixed units.
struct RawVector { int64_t x, y; };

// [Doruk-Aksoy] uzdoom: a velocity's exact horizontal speed in raw fixed units times a raw fixed factor, unrounded.
double ComputeBounceSpeed(int64_t velX, int64_t velY, int64_t factorRaw);

// [Doruk-Aksoy] uzdoom: a wall bounce's speed, as above but never under one unit, which becomes two.
double ComputeWallBounceSpeed(int64_t velX, int64_t velY, int64_t factorRaw);

// [Doruk-Aksoy] uzdoom: a length along an angle in radians with exact trig, each component rounded once, so a bouncer that bounces every tic keeps its speed.
RawVector ComputeAlongAngle(double lengthRaw, double angle);

// [Doruk-Aksoy] uzdoom: the exact angle in radians from one point to another (AActor::AngleTo).
double ComputeAngleTo(int64_t fromX, int64_t fromY, int64_t toX, int64_t toY);

// [Doruk-Aksoy] uzdoom: the angle in radians a wall bounce leaves along, the move mirrored about the line, turned half a circle from its back side.
double ComputeWallBounceAngle(int64_t lineDx, int64_t lineDy, bool backSide, int64_t velX, int64_t velY);

// [Doruk-Aksoy] An angle in radians as a 32-bit binary angle, wrapped onto the circle.
uint32_t ComputeAngleToBam(double angle);

// [Doruk-Aksoy] Whole degrees in radians.
double ComputeDegrees(int degrees);

// [Doruk-Aksoy] Takes one bounce off a limited count and says whether it was the last; a count of 0 is unlimited and stays so.
bool ComputeBounceSpent(int &bouncecount);

// [Doruk-Aksoy] Whether a blocked move tries a wall bounce at all: a wall, or a floor or ceiling it ran into with no line in the way.
bool ComputeTriesWallBounce(int bounceFlags);

// [Doruk-Aksoy] Whether these bounce flags bounce off a ceiling (ceiling true) or a floor.
bool ComputeBouncesOffPlane(int bounceFlags, bool ceiling);

// [Doruk-Aksoy] What an actor coming down on another does: it bounced, or a missile explodes on it, or anything else lands on it.
// [MGOOOOOO] A ripper that can rip the actor it comes down on rips on through it (RipThrough: nothing happens), as Zandronum leaves it and as it rips one it hits side-on.
enum class OnTop { Bounced, Explode, Land, RipThrough };
OnTop ComputeOnTopResult(bool bounced, bool isMissile, bool ripsThrough);

// [Doruk-Aksoy] Whether a client leaves a missile's actor collisions to the server: a bouncer it does not own, whose every bounce off and hit on an actor the server sends with its position.
bool ComputeClientLeavesActorsToServer(bool serverOwned, bool isMissile, int bounceFlags);

// [Doruk-Aksoy] How directly a velocity runs into a line of this direction: its speed across the line, 0 for a line of no length.
double ComputeHeadOn(double lineDx, double lineDy, double velX, double velY);

// [Doruk-Aksoy] Whether a refusing line with this head-on speed replaces the one kept so far, the first refusing line standing on a tie.
bool ComputeKeepsRefusedLine(bool haveOne, double keptHeadOn, double headOn);

// [Doruk-Aksoy] The line a blocked move ran into: the refusing line it ran into most directly, else the one that raised the floor it is below, else the one that lowered the ceiling its top is above, else the last the line walk named.
template <class Line>
Line *ComputeBlockedLine(Line *refused, Line *raisedFloor, Line *loweredCeiling, Line *lastNamed, bool belowFloor, bool aboveCeiling)
{
	if (refused != nullptr)
		return refused;
	if (belowFloor && raisedFloor != nullptr)
		return raisedFloor;
	if (aboveCeiling && loweredCeiling != nullptr)
		return loweredCeiling;
	return lastNamed;
}

}}

#endif
