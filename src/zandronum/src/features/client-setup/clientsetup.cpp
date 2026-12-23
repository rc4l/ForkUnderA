// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] The ClientSetup label's engine side: the class cache, the walk and its first-tick run; a snapshot mirror's run is ghostactor.cpp's.

#include "features/client-setup/clientsetup.h"
#include "features/client-setup/computation/clientsetup_compute.h"
#include "features/net-session/netrole.h"

#include "actor.h"
#include "dthinker.h"
#include "info.h"
#include "thingdef/thingdef.h"

using namespace zx::clientsetup;

// [Doruk-Aksoy] Every state a label of the list or its children starts at, but the top-level ClientSetup label's own.
static void cs_LabelStarts(const FStateLabels *pList, bool bTop, TArray<const FState *> &starts)
{
	if (pList == NULL)
		return;
	for (int k = 0; k < pList->NumLabels; ++k)
	{
		const FStateLabel &label = pList->Labels[k];
		if ((label.State != NULL) && ((bTop == false) || (label.Label != NAME_ClientSetup)))
			starts.Push(label.State);
		cs_LabelStarts(label.Children, false, starts);
	}
}

static bool cs_Has(const TArray<const FState *> &starts, const FState *pState)
{
	for (unsigned int i = 0; i < starts.Size(); ++i)
		if (starts[i] == pState)
			return true;
	return false;
}

void zx::clientsetup::CacheClass(FActorInfo *pInfo)
{
	pInfo->FuaClientSetup = NULL;
	pInfo->FuaClientSetupFrames = 0;
	FState *const pFirst = pInfo->FindState(NAME_ClientSetup);
	if (pFirst == NULL)
		return;
	TArray<const FState *> starts;
	cs_LabelStarts(pInfo->StateList, true, starts);
	SetupFrame frames[kMaxFrames];
	int count = 0;
	for (const FState *p = pFirst; (p != NULL) && (count < kMaxFrames); p = p->GetNextState())
	{
		SetupFrame &f = frames[count++];
		f.bTimed = (p->Tics != 0) || (p->TicRange != 0);
		f.bFlows = (p->GetNextState() != p + 1);
		f.bOtherLabel = cs_Has(starts, p);
		f.bInherited = (pInfo->OwnsState(p) == false);
		if (f.bTimed || f.bFlows)
			break;
	}
	const SetupWalk walk = ComputeSetupWalk(frames, count);
	pInfo->FuaClientSetup = pFirst;
	pInfo->FuaClientSetupFrames = walk.frames;
	FState *p = pFirst;
	for (int i = 0; i < walk.frames; ++i, p = p->GetNextState())
		if (ComputeMarksFrame(walk, frames[i]))
			p->FuaClientSetup = 1;
}

bool zx::clientsetup::HasSetup(const AActor *pActor)
{
	const FActorInfo *const pInfo = pActor->GetClass()->ActorInfo;
	return (pInfo != NULL) && (pInfo->FuaClientSetup != NULL);
}

int zx::clientsetup::RunWalk(AActor *pActor, FrameFilter runs)
{
	if (HasSetup(pActor) == false)
		return 0;
	const FActorInfo *const pInfo = pActor->GetClass()->ActorInfo;
	int ran = 0;
	FState *p = pInfo->FuaClientSetup;
	for (int i = 0; (i < pInfo->FuaClientSetupFrames) && (p != NULL); ++i, p = p->GetNextState())
	{
		if ((p->ActionFunc == NULL) || ((runs != NULL) && (runs(p) == false)))
			continue;
		// [Doruk-Aksoy] As an inventory chain's call, a jump its action makes is handed back and dropped, the actor's state untouched.
		StateCallData call = { NULL, false };
		p->CallAction(pActor, pActor, &call);
		++ran;
		if (pActor->ObjectFlags & OF_EuthanizeMe)
			break;
	}
	return ran;
}

void zx::clientsetup::AtFirstTick(DThinker *pThinker)
{
	if ((pThinker == NULL) || (pThinker->IsKindOf(RUNTIME_CLASS(AActor)) == false))
		return;
	AActor *const pActor = static_cast<AActor *>(pThinker);
	if ((HasSetup(pActor) == false) || (pActor->ObjectFlags & OF_EuthanizeMe))
		return;
	const SetupRun run = ComputeSetupAtFirstTick(zx::net::IsServer(), zx::net::InClientMode(),
		(pActor->NetworkFlags & NETFL_MIRROR) != 0, pActor->NetID != 0);
	if (run == kRunAll)
		RunWalk(pActor, NULL);
}
