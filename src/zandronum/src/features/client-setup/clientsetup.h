// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] The ClientSetup state label: a walk of frames each client copy of an actor runs once as it comes into being, and single player once before its first tick.

#ifndef ZX_CLIENTSETUP_H
#define ZX_CLIENTSETUP_H

class AActor;
class DThinker;
struct FActorInfo;
struct FState;

namespace zx { namespace clientsetup {

// [Doruk-Aksoy] Finds the class's ClientSetup label and its walk, marking the frames it alone owns, once its states are installed.
void CacheClass(FActorInfo *pInfo);

// [Doruk-Aksoy] Whether the actor's class has a ClientSetup walk.
bool HasSetup(const AActor *pActor);

// [Doruk-Aksoy] Decides which of a walk's frames run their action.
typedef bool (*FrameFilter)(const FState *pState);

// [Doruk-Aksoy] Runs the actions of the actor's walk that the filter takes (all with none), its state untouched and no jump followed; returns how many ran.
int RunWalk(AActor *pActor, FrameFilter runs);

// [Doruk-Aksoy] A new thinker's walk before its first Tick, where ComputeSetupAtFirstTick says it runs one.
void AtFirstTick(DThinker *pThinker);

}} // namespace zx::clientsetup

#endif
