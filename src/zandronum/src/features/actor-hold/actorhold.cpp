// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/actor-hold/actorhold.h"

#include "farchive.h"
#include "info.h"
#include "network.h"
#include "r_state.h"
#include "r_data/sprites.h"
#include "features/net-replication/actorstate.h"
#include "features/net-replication/effects.h"
#include "features/net-snapshot/capture.h"	// StateKeeps, NoteHeldTic

namespace zx { namespace actorhold {

namespace {

// [Doruk-Aksoy] The first save version whose actors hold these fields.
const int kSaveVersion = 4585;

Look LookOf(const AActor *actor)
{
	return { actor->sprite, actor->frame };
}

void Show(AActor *actor, const Look &look)
{
	if (ComputeSameLook(LookOf(actor), look))
		return;
	actor->sprite = look.sprite;
	actor->frame = (BYTE)look.frame;
	netreplication::SendCopiedLook(actor, false);
}

// [Doruk-Aksoy] Its picture without the pose it may be shown in.
Look OwnLookOf(const AActor *actor)
{
	const HoldRun &run = actor->Ext().FuaHold;
	if (!Held(actor) || !(run.owes & kOwesLook))
		return LookOf(actor);
	const LookKeeps keeps = netsnapshot::StateKeeps(actor->state);
	return ComputeReleasedLook(LookOf(actor), run.pose, run.own, actor->state == run.state, keeps.sprite, keeps.frame);
}

const FState *NextOf(const FState *state)
{
	return state->GetNextState();
}

StateFace FaceOf(const FState *state)
{
	const LookKeeps keeps = netsnapshot::StateKeeps(state);
	return { { state->sprite, state->GetFrame() }, keeps.sprite, keeps.frame, ComputeStateLasts(state->Tics, state->TicRange) };
}

// [Doruk-Aksoy] Whether a picture is anything but the empty TNT1 and has an image loaded.
bool HasImage(const Look &look)
{
	return look.sprite != SPR_TNT1 && (unsigned)look.sprite < sprites.Size() && look.frame < sprites[look.sprite].numframes
		&& SpriteFrames[sprites[look.sprite].spriteframes + look.frame].Texture[0].isValid();
}

bool FindPose(const AActor *actor, const char *label, const Look &own, Look &out)
{
	if (label == NULL || *label == 0 || ComputePoseRefused(label, !!(actor->flags5 & MF5_NOPAIN)))
		return false;
	const FState *state = actor->GetClass()->ActorInfo->FindStateByString(label, false);
	return ComputePoseLook(state, own, NextOf, FaceOf, HasImage, out);
}

// [Doruk-Aksoy] A held Lost Soul's charge ends where it is, as hitting something ends one, but for its See state, which waits for the release.
bool EndCharge(AActor *actor)
{
	if (!(actor->flags & MF_SKULLFLY))
		return false;
	actor->flags &= ~MF_SKULLFLY;
	actor->velx = actor->vely = actor->velz = 0;
	netreplication::SendThingFlags(actor, FLAGSET_FLAGS);
	netreplication::SendUnstuck(actor);	// [Doruk-Aksoy] its place and whole velocity
	return true;
}

// [Doruk-Aksoy] Lets the actor go, with its own picture; its state clock runs on from here.
HoldRun Release(AActor *actor)
{
	const HoldRun run = actor->Ext().FuaHold;
	const Look own = OwnLookOf(actor);
	actor->fua_flags &= ~FUAF_HELD;
	actor->ExtW().FuaHold = HoldRun();
	Show(actor, own);
	netreplication::SendThingFlags(actor, FLAGSET_FUAFLAGS);
	return run;
}

// [Doruk-Aksoy] The See state a hold put off, unless a script moved the actor on since; true if it went there.
bool PaySee(AActor *actor, const HoldRun &run)
{
	if (!(run.owes & kOwesSee) || actor->state != run.state)
		return false;
	FState *const see = actor->Cls().SeeState;
	if (see == NULL)
	{
		actor->SetIdle();
		return true;
	}
	netreplication::SendThingFrame(actor, see);
	actor->SetState(see);
	return true;
}

} // namespace

bool Hold(AActor *actor, int tics, const char *pose)
{
	// [Doruk-Aksoy] A mirror has no net id and so reads as the client's own, but its server decides for it.
	const HoldTarget target = { actor != NULL, actor != NULL && actor->player != NULL, actor != NULL && actor->health > 0,
		actor != NULL && !(actor->NetworkFlags & NETFL_MIRROR) && !NETWORK_InClientModeAndActorNotClientHandled(actor) };
	if (!ComputeHoldTakes(target, tics))
		return false;
	const bool was = Held(actor);
	if (tics == 0)
	{
		if (was)
			PaySee(actor, Release(actor));
		return true;
	}
	HoldRun run;
	const HoldRun before = actor->Ext().FuaHold;
	const Look own = OwnLookOf(actor);
	run.left = tics;
	run.state = actor->state;
	run.own = run.pose = own;
	if (was && actor->state == before.state)
		run.owes = before.owes & kOwesSee;
	if (EndCharge(actor))
		run.owes |= kOwesSee;
	if (FindPose(actor, pose, own, run.pose))
		run.owes |= kOwesLook;
	actor->ExtW().FuaHold = run;
	Show(actor, run.pose);
	if (!was)
	{
		actor->fua_flags |= FUAF_HELD;
		netreplication::SendThingFlags(actor, FLAGSET_FUAFLAGS);
	}
	return true;
}

int LeftOf(const AActor *actor)
{
	return actor != NULL ? ComputeHoldLeft(Held(actor), actor->Ext().FuaHold.left) : 0;
}

bool SkipsClock(AActor *actor)
{
	const HoldStep step = ComputeHoldStep(actor->Ext().FuaHold.left);
	if (step.ends)
		return PaySee(actor, Release(actor));
	if (step.left != actor->Ext().FuaHold.left)
		actor->ExtW().FuaHold.left = step.left;
	netsnapshot::NoteHeldTic(actor);
	return true;
}

void Forget(AActor *actor)
{
	if (Held(actor))
		Release(actor);
}

bool WakesLater(AActor *actor)
{
	if (!Held(actor))
		return false;
	HoldRun &run = actor->ExtW().FuaHold;
	// [Doruk-Aksoy] A pose from before a script moved it on is not of the state it wakes from.
	if (run.state != actor->state)
		run.owes = 0;
	run.state = actor->state;
	run.owes |= kOwesSee;
	return true;
}

FString SpriteOf(const AActor *actor, const char *state)
{
	Look look;
	if (actor == NULL || !FindPose(actor, state, OwnLookOf(actor), look))
		return "####";
	return FString(sprites[look.sprite].name, 4);
}

char FrameOf(const AActor *actor, const char *state)
{
	Look look;
	if (actor == NULL || !FindPose(actor, state, OwnLookOf(actor), look))
		return '#';
	return ComputeFrameLetter(look.frame);
}

void WearSprite(AActor *actor, int sprite)
{
	const HoldRun run = actor->Ext().FuaHold;
	if (Held(actor) && (run.owes & kOwesLook) && ComputeSameLook(LookOf(actor), run.pose))
	{
		HoldRun &posed = actor->ExtW().FuaHold;
		posed.pose.sprite = sprite;
		if (run.own.sprite == run.pose.sprite)
			posed.own.sprite = sprite;
	}
	actor->sprite = sprite;
}

void Serialize(FArchive &arc, AActor *actor)
{
	if (SaveVersion < kSaveVersion || !Held(actor))
		return;
	HoldRun run = actor->Ext().FuaHold;
	DWORD owes = run.owes;
	arc << run.left << owes << run.state << run.own.frame << run.pose.frame;
	for (int *sprite : { &run.own.sprite, &run.pose.sprite })
	{
		if (arc.IsStoring())
			arc.WriteSprite(*sprite);
		else
			*sprite = arc.ReadSprite();
	}
	run.owes = owes;
	if (arc.IsLoading())
		actor->ExtW().FuaHold = run;
}

}} // namespace zx::actorhold
