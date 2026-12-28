// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Holding an actor still: which calls take, the countdown, the frame a pose shows, and what a release puts back.

#ifndef ZX_HOLD_COMPUTE_H
#define ZX_HOLD_COMPUTE_H

struct FState;

namespace zx { namespace actorhold {

// [Doruk-Aksoy] The ACS function numbers, which compiled scripts hold.
enum { kHoldActor = 24223, kGetActorHold = 24224, kGetStateSprite = 24225, kGetStateFrame = 24226 };

// [Doruk-Aksoy] The tics that hold until released, and what a client reads of a mirror's hold, whose tics no record carries.
const int kHeldUntilReleased = -1;

// [Doruk-Aksoy] How many frames a pose's search follows, past any real sequence, so a loop with no picture ends it.
const int kPoseSteps = 256;

// [Doruk-Aksoy] What fua_HoldActor asks of its actor.
struct HoldTarget
{
	bool exists;
	bool playerPawn;
	bool alive;
	bool ownedHere;	// this process decides for it: a server, single player, or a client's own actor
};

// [Doruk-Aksoy] Whether a call with these tics holds or releases the actor, rather than return 0 and change nothing.
bool ComputeHoldTakes(const HoldTarget &target, int tics);

// [Doruk-Aksoy] One state clock step of a held actor: the tics left after it, and whether it is the first step past the hold, which runs.
struct HoldStep
{
	int left;
	bool ends;
};

// [Doruk-Aksoy] Steps a hold with `left` steps to skip, one with no count (until released, or a mirror's) never ending by itself.
HoldStep ComputeHoldStep(int left);

// [Doruk-Aksoy] fua_GetActorHold's answer: 0 unless held, else the tics left, or kHeldUntilReleased with no count.
int ComputeHoldLeft(bool held, int left);

// [Doruk-Aksoy] A picture: a sprite number and a frame.
struct Look
{
	int sprite;
	int frame;
};

inline bool ComputeSameLook(const Look &a, const Look &b)
{
	return a.sprite == b.sprite && a.frame == b.frame;
}

// [Doruk-Aksoy] What a hold owes its actor as it ends: its own picture back from a pose, and its See state after a hit while asleep or a charge cut short.
enum HoldOwes : unsigned { kOwesLook = 1, kOwesSee = 2 };

// [Doruk-Aksoy] A held actor's rare fields: the steps left, what it owes, the state that was owed in, and its own picture under the pose.
struct HoldRun
{
	int left = kHeldUntilReleased;
	unsigned owes = 0;
	FState *state = nullptr;
	Look own = { 0, 0 };
	Look pose = { 0, 0 };
};

// [Doruk-Aksoy] What a state shows: its own picture, the parts of it that keep the actor's ("####", '#'), and whether it lasts a tic.
struct StateFace
{
	Look look;
	bool keepsSprite;
	bool keepsFrame;
	bool lasts;
};

// [Doruk-Aksoy] Whether a state of these tics and random range ever holds a tic, -1 being forever.
bool ComputeStateLasts(int tics, int range);

// [Doruk-Aksoy] Whether a label asks for a pain state ("Pain", "Pain.Fire") of an actor whose +NOPAIN never enters one.
bool ComputePoseRefused(const char *label, bool noPain);

// [Doruk-Aksoy] A frame number as the letter DECORATE writes, "#" outside the letters a sprite can have.
char ComputeFrameLetter(int frame);

// [Doruk-Aksoy] The first picture from `state` on that lasts a tic, is not all kept and `drawn` accepts, kept parts taken from `own`; false for none.
template <class State, class NextFn, class FaceFn, class DrawnFn>
bool ComputePoseLook(const State *state, const Look &own, NextFn next, FaceFn face, DrawnFn drawn, Look &out)
{
	for (int n = 0; n < kPoseSteps && state != nullptr; ++n, state = next(state))
	{
		const StateFace f = face(state);
		if (!f.lasts || (f.keepsSprite && f.keepsFrame))
			continue;
		const Look look = { f.keepsSprite ? own.sprite : f.look.sprite, f.keepsFrame ? own.frame : f.look.frame };
		if (!drawn(look))
			continue;
		out = look;
		return true;
	}
	return false;
}

// [Doruk-Aksoy] What an actor shows once its pose ends: `own` back if it still shows the pose in the state it was held in, else only the parts its new state keeps.
Look ComputeReleasedLook(const Look &now, const Look &pose, const Look &own, bool sameState, bool keepsSprite, bool keepsFrame);

// [Doruk-Aksoy] A held mirror's tics left: the record's, at least 1, and -1 for a state without end.
int ComputeMirrorHoldTics(int recordTics, int stateTics);

// [Doruk-Aksoy] Whether a client still owes the state it holds since a hold began or ended on `edge`, by frames that wrap at 16 bits, 0 for none.
bool ComputeHoldOwesState(unsigned short edge, unsigned short toldAt);

// [Doruk-Aksoy] The capture frame that finds a hold begun or ended, as its low word, never 0.
unsigned short ComputeHoldEdge(unsigned int frame);

// [Doruk-Aksoy] A state's age without the tics it was held in it, 0 while held, as those left are then told as they stand.
int ComputeUnheldAge(int age, int heldTics, bool held);

// [Doruk-Aksoy] The tics a released mirror runs at once, by the clock tics it would leave the record's state on and the server does (-1 for unknown); -1 where that says nothing.
int ComputeReleasedRun(int mirrorLeaves, int recordLeaves);

}} // namespace zx::actorhold

#endif // ZX_HOLD_COMPUTE_H
