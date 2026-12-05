// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Q-Zandronum's standalone ACS functions, at numbers of our own since Q-Zandronum's collide with Zandronum's.

#ifndef ZX_ACSQZANDRONUM_COMPUTE_H
#define ZX_ACSQZANDRONUM_COMPUTE_H

#include <cstdint>

namespace zx { namespace acsqz {

// [Doruk-Aksoy] Our numbers for them; Q-Zandronum's own (149, 150, 154, 155, 157, 158, 168) are Zandronum's other functions here.
enum
{
	kCheckSolidFooting = 24090,
	kGetNetworkState = 24091,
	kUnlaggedReconcile = 24092,
	kUnlaggedRestore = 24093,
	kTagActive = 24094,
	kInCampaign = 24095,
	kVelIntercept = 24096,
};

// [Doruk-Aksoy] CheckSolidFooting's answers, as Q-Zandronum's CSF_ constants number them.
enum
{
	kFootingInAir = 0,
	kFootingSolidGround = 1,
	kFootingSolidActors = 2,
};

// [Doruk-Aksoy] GetNetworkState's answers, as the NETSTATE_ constants mods compile against number them.
enum
{
	kNetStateSingle = 0,
	kNetStateLocalMultiplayer = 1,
	kNetStateClient = 2,
	kNetStateServer = 3,
};

// [Doruk-Aksoy] The machine's role as GetNetworkState numbers it: a server, a client, an offline multiplayer game, else single player.
int ComputeNetworkState(bool server, bool client, bool localMultiplayer);

// [Doruk-Aksoy] Where an actor stands: on its floor when within `threshold` above it, else on another actor, else in the air.
int ComputeSolidFooting(int64_t z, int64_t floorz, int64_t threshold, bool onActor);

// [Doruk-Aksoy] The tics an unlagged rewind went back, 0 when it did not happen.
int ComputeUnlaggedRewind(bool rewound, int gametic, int unlaggedGametic);

// [Doruk-Aksoy] Whether a script may rewind the world: only a server, and only when neither a script nor a weapon already has.
bool ComputeMayReconcile(bool server, bool held, bool reconciled);

// [Doruk-Aksoy] Whether a script run ending at nesting `runDepth` puts back a rewind held since nesting `heldDepth`, so no rewind outlives the run that took it.
bool ComputeReleaseOnRunEnd(bool held, int heldDepth, int runDepth);

// [Doruk-Aksoy] What VelIntercept aims with: the vector to the target's middle, the target's velocity, the shot's speed in the same units, and its lead jitter.
struct InterceptIn
{
	double ax, ay, az;
	double vx, vy, vz;
	double speed;
	bool gravity;      // [Doruk-Aksoy] the target falls and is not under water, so its vertical speed is ignored
	double multiplier; // [Doruk-Aksoy] how much faster than it is the target is assumed to move, 1.0 to 1.2
};

// [Doruk-Aksoy] The horizontal direction to face to meet the target, leading a moving one as Q-Zandronum's VelIntercept does.
struct InterceptOut
{
	double dx, dy;
	bool lead;
};
InterceptOut ComputeVelIntercept(const InterceptIn &in);

// [Doruk-Aksoy] The multiplier from one FRandom::Random2 draw (-255 to 255), as Q-Zandronum scales it.
double ComputeInterceptMultiplier(int random2);

// [Doruk-Aksoy] A direction as a Doom angle, 0 east and a quarter turn north per 0x40000000.
uint32_t ComputeDirectionAngle(double dx, double dy);

}} // namespace zx::acsqz

#endif // ZX_ACSQZANDRONUM_COMPUTE_H
