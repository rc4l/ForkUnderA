// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/subtic/subtic.h"

#include "actor.h"
#include "c_cvars.h"
#include "a_pickups.h"
#include "c_console.h"
#include "d_player.h"
#include "farchive.h"
#include "features/net-session/netrole.h"
#include "info.h"
#include "name.h"
#include "p_pspr.h"
#include "tarray.h"

#include <algorithm>
#include <cstdint>
#include <cstring>

// [Doruk-Aksoy] Speeds up (above 1) or slows down (below 1) every weapon's Fire, AltFire, Hold and AltHold frames.
// [Doruk-Aksoy] Weapon layers show the frames they passed through between tics, each for its own time.
CVAR(Bool, cl_fua_subtic_frames, true, CVAR_ARCHIVE)

CUSTOM_CVAR(Float, sv_fua_weaponanimspeed, 1.f, CVAR_ARCHIVE | CVAR_SERVERINFO | CVAR_GAMEPLAYSETTING)
{
	const float clamped = self < 0.05f ? 0.05f : self > 20.f ? 20.f : (float)self;
	if (clamped != self)
		self = clamped;
}

namespace zx { namespace subtic {

namespace {

// [Doruk-Aksoy] A class's own DECORATE lines: fua_AnimSpeed as factors, fua_MinAnimTics, and fua_AnimPhase's custom labels.
struct ClassLines
{
	TArray<PhaseValue> speeds;
	TArray<PhaseValue> minTics;
	TArray<FName> customLabels;
	TArray<uint8_t> customPhases;
};

// [Doruk-Aksoy] What a class works out at first use: the frames its labels point at with their runs, and each phase's factor and minimum, its ancestors' lines under its own.
struct ClassRuntime
{
	TArray<PhaseEntry> entries;
	int32_t factor[PHASE_Count];
	int32_t minTics[PHASE_Count];
	bool anyFactor;
};

// [Doruk-Aksoy] An actor's timing: its carry, and once a speed can touch it, its phase, the run that phase's label started, its own speeds (factors) and own minimums (kNoOwnMinTics for none), each NULL for none.
struct ActorTiming
{
	int carry;
	uint8_t phase;
	bool tracked;
	int32_t runLength;
	int32_t *speeds;
	int32_t *minTics;
	// [Doruk-Aksoy] Speeds' and minimums' phases a frame set last, which a client whose own frame set them keeps over the server's, and those a client holds from its server.
	uint32_t frameSet[2];
	uint32_t told[2];
};

// [Doruk-Aksoy] Each actor's timing that holds any, keyed by the actor, so the actor itself grows by nothing.
TMap<const AActor *, ActorTiming> g_actors;

ClassLines *LinesOf(FActorInfo *info, bool create)
{
	if (info->FuaAnimLines == nullptr && create)
		info->FuaAnimLines = new ClassLines;
	return static_cast<ClassLines *>(info->FuaAnimLines);
}

Phase ParsePhase(const char *name)
{
	return name != NULL && strcmp(name, "*") == 0 ? PHASE_All : ComputeLabelPhase(name);
}

// [Doruk-Aksoy] The phase a label sets in a class: a custom label the class or an ancestor declared, else a known label's.
Phase LabelPhase(const PClass *cls, FName label)
{
	for (; cls != NULL && cls->ActorInfo != NULL; cls = cls->ParentClass)
	{
		const ClassLines *lines = LinesOf(cls->ActorInfo, false);
		if (lines == NULL)
			continue;
		for (unsigned i = lines->customLabels.Size(); i-- > 0; )
		{
			if (lines->customLabels[i] == label)
				return (Phase)lines->customPhases[i];
		}
	}
	return ComputeLabelPhase(label.GetChars());
}

void AddLabels(TArray<PhaseEntry> &entries, const PClass *cls, const FStateLabels *labels, Phase inherited)
{
	if (labels == NULL)
		return;
	for (int i = 0; i < labels->NumLabels; i++)
	{
		const FStateLabel &label = labels->Labels[i];
		const Phase phase = inherited != PHASE_None ? inherited : LabelPhase(cls, label.Label);
		if (phase == PHASE_None)
			continue;
		if (label.State != NULL)
		{
			PhaseEntry e = { (uintptr_t)label.State, phase, 0 };
			entries.Push(e);
		}
		AddLabels(entries, cls, label.Children, phase);
	}
}

const PhaseEntry *EntriesOf(const ClassRuntime &rt)
{
	return rt.entries.Size() > 0 ? &rt.entries[0] : nullptr;
}

// [Doruk-Aksoy] Walks a run's frames by NextState for ComputeRunLength.
struct RunWalk
{
	const ClassRuntime *rt;
	const FState *frame;
};

RunStep StepRun(void *context, int index)
{
	RunWalk &walk = *static_cast<RunWalk *>(context);
	if (index > 0)
		walk.frame = walk.frame->NextState;
	if (walk.frame == NULL)
		return RunStep{ 0, false, true };
	const bool labelled = ComputeEnteredPhase(EntriesOf(*walk.rt), walk.rt->entries.Size(), (uintptr_t)walk.frame, PHASE_None) != PHASE_None;
	return RunStep{ ComputeRawDuration(walk.frame->Tics, walk.frame->TicFrac), labelled, false };
}

const ClassRuntime &RuntimeOf(const PClass *cls)
{
	FActorInfo *info = cls->ActorInfo;
	if (info->FuaPhases == nullptr)
	{
		ClassRuntime *rt = new ClassRuntime;
		AddLabels(rt->entries, cls, info->StateList, PHASE_None);
		ComputeSortPhaseEntries(rt->entries.Size() > 0 ? &rt->entries[0] : nullptr, rt->entries.Size());
		rt->entries.Resize((unsigned)ComputeMergePhaseEntries(rt->entries.Size() > 0 ? &rt->entries[0] : nullptr, rt->entries.Size()));
		for (unsigned i = 0; i < rt->entries.Size(); i++)
		{
			RunWalk walk = { rt, reinterpret_cast<const FState *>(rt->entries[i].frame) };
			rt->entries[i].runLength = ComputeRunLength(StepRun, &walk);
		}
		const PClass *parent = cls->ParentClass;
		if (parent != NULL && parent->ActorInfo != NULL)
		{
			const ClassRuntime &prt = RuntimeOf(parent);
			memcpy(rt->factor, prt.factor, sizeof(rt->factor));
			memcpy(rt->minTics, prt.minTics, sizeof(rt->minTics));
		}
		else
		{
			for (int p = 0; p < PHASE_Count; p++)
			{
				rt->factor[p] = kOne;
				rt->minTics[p] = kDefaultMinAnimTics;
			}
		}
		const ClassLines *lines = LinesOf(info, false);
		if (lines != NULL)
		{
			ComputeResolvePhaseValues(lines->speeds.Size() > 0 ? &lines->speeds[0] : nullptr, lines->speeds.Size(), rt->factor);
			ComputeResolvePhaseValues(lines->minTics.Size() > 0 ? &lines->minTics[0] : nullptr, lines->minTics.Size(), rt->minTics);
		}
		rt->anyFactor = false;
		for (int p = 0; p < PHASE_Count; p++)
			rt->anyFactor |= rt->factor[p] != kOne;
		info->FuaPhases = rt;
	}
	return *static_cast<const ClassRuntime *>(info->FuaPhases);
}

ActorTiming *TimingOf(const AActor *actor)
{
	return (actor->ObjectFlags & OF_FuaSubTicCarry) ? g_actors.CheckKey(actor) : NULL;
}

ActorTiming &TimingW(AActor *actor)
{
	ActorTiming *t = TimingOf(actor);
	if (t != NULL)
		return *t;
	actor->ObjectFlags |= OF_FuaSubTicCarry;
	ActorTiming &n = g_actors[actor];
	n = ActorTiming{ 0, PHASE_None, false, 0, nullptr, nullptr, { 0, 0 }, { 0, 0 } };
	return n;
}

// [Doruk-Aksoy] Drops an actor's timing once nothing in it is needed: no carry, no speeds or minimums of its own, and a class without factors.
void DropIfIdle(AActor *actor)
{
	ActorTiming *t = TimingOf(actor);
	if (t == NULL || t->carry != 0 || t->speeds != nullptr || t->minTics != nullptr || RuntimeOf(actor->GetClass()).anyFactor
		|| (t->frameSet[0] | t->frameSet[1] | t->told[0] | t->told[1]) != 0)
		return;
	g_actors.Remove(actor);
	actor->ObjectFlags &= ~OF_FuaSubTicCarry;
}

// [Doruk-Aksoy] An actor's class runtime and timing, to ask a phase's factor while deciding between labels on one frame.
struct ActorPhases
{
	const ClassRuntime *rt;
	const ActorTiming *t;
};

int32_t ActorPhaseFactor(const void *context, Phase phase)
{
	const ActorPhases &a = *static_cast<const ActorPhases *>(context);
	return ComputeMulFactor(a.rt->factor[phase], a.t->speeds != nullptr ? a.t->speeds[phase] : kOne);
}

// [Doruk-Aksoy] An actor's own minimum in phase, kNoOwnMinTics for none.
int32_t OwnMinTics(const ActorTiming *t, Phase phase)
{
	return t != NULL && t->minTics != nullptr ? t->minTics[phase] : kNoOwnMinTics;
}

// [Doruk-Aksoy] Sets value for phase, or every phase for PHASE_All, in an actor's own per-phase values, made on first use and freed once all are back to neutral.
void SetPhaseValues(int32_t *&values, Phase phase, int32_t value, int32_t neutral)
{
	if (values == nullptr)
	{
		values = new int32_t[PHASE_Count];
		for (int p = 0; p < PHASE_Count; p++)
			values[p] = neutral;
	}
	bool any = false;
	for (int p = 0; p < PHASE_Count; p++)
	{
		if (phase == PHASE_All || p == phase)
			values[p] = value;
		any |= values[p] != neutral;
	}
	if (!any)
	{
		delete[] values;
		values = nullptr;
	}
}

// [Doruk-Aksoy] Saves or loads one of an actor's own per-phase arrays: its count, then its values, each loaded one passed through sanitise.
void SerializePhaseValues(FArchive &arc, int32_t *&values, int32_t neutral, int32_t (*sanitise)(int32_t))
{
	BYTE count = values != nullptr ? PHASE_Count : 0;
	arc << count;
	int32_t loaded[256];
	for (int p = 0; p < count; p++)
	{
		int32_t v = values != nullptr ? values[p] : neutral;
		arc << v;
		loaded[p] = v;
	}
	if (!arc.IsLoading())
		return;
	values = nullptr;
	if (count == 0)
		return;
	values = new int32_t[PHASE_Count];
	for (int p = 0; p < PHASE_Count; p++)
		values[p] = p < count ? sanitise(loaded[p]) : neutral;
}

int32_t SanitiseFactor(int32_t v)
{
	return ComputeClampFactor(v);
}

int32_t SanitiseOwnMinTics(int32_t v)
{
	return ComputeOwnMinTicsFromFixed(v);
}

// [Doruk-Aksoy] Starts tracking an actor's phase from the nearest label at or before the frame it is in.
void StartTracking(ActorTiming &t, const ClassRuntime &rt, const FState *frame)
{
	if (t.tracked)
		return;
	const int i = ComputePrecedingEntry(EntriesOf(rt), rt.entries.Size(), (uintptr_t)frame);
	const ActorPhases context = { &rt, &t };
	t.phase = i >= 0 ? ComputeDecidingPhase(rt.entries[i], ActorPhaseFactor, &context) : PHASE_None;
	t.runLength = i >= 0 ? rt.entries[i].runLength : 0;
	t.tracked = true;
}

// [Doruk-Aksoy] Sets the phase and run of a labelled frame, its labels decided by factorOf.
void EnterLabel(uint8_t &phase, int32_t &runLength, const ClassRuntime &rt, const FState *frame, int32_t (*factorOf)(const void *, Phase), const void *context)
{
	const PhaseEntry *entries = EntriesOf(rt);
	const PhaseEntry *end = entries + rt.entries.Size();
	const PhaseEntry *it = std::lower_bound(entries, end, (uintptr_t)frame, [](const PhaseEntry &e, uintptr_t f) { return e.frame < f; });
	if (it != end && it->frame == (uintptr_t)frame)
	{
		phase = ComputeDecidingPhase(*it, factorOf, context);
		runLength = it->runLength;
	}
}

const AActor *LayerOwner(const player_t *player, const pspdef_t *psp)
{
	return psp->pawnOwned ? static_cast<const AActor *>(player->mo) : static_cast<const AActor *>(player->ReadyWeapon);
}

bool AddLine(TArray<PhaseValue> ClassLines::*list, FActorInfo *info, const char *phaseName, int64_t value)
{
	const Phase phase = ParsePhase(phaseName);
	if (phase == PHASE_None)
		return false;
	PhaseValue v = { (uint8_t)phase, (int32_t)value };
	(LinesOf(info, true)->*list).Push(v);
	return true;
}

} // namespace

void SetActorCarry(AActor *actor, int carry)
{
	if (carry != 0)
		TimingW(actor).carry = carry;
	else if (ActorTiming *t = TimingOf(actor))
	{
		t->carry = 0;
		DropIfIdle(actor);
	}
}

bool ActorNeedsSubTic(const AActor *actor, const FState *state)
{
	return state->TicFrac != 0 || (actor->ObjectFlags & OF_FuaSubTicCarry) || RuntimeOf(actor->GetClass()).anyFactor;
}

int ActorCarry(const AActor *actor)
{
	const ActorTiming *t = TimingOf(actor);
	return t != NULL ? t->carry : 0;
}

bool ActorTimingNow(const AActor *actor, bool &tracked, uint8_t &phase, int &carry)
{
	const ActorTiming *t = TimingOf(actor);
	if (t == NULL)
		return false;
	tracked = t->tracked;
	phase = t->phase;
	carry = t->carry;
	return true;
}

void SetActorPhase(AActor *actor, uint8_t phase)
{
	if (phase >= PHASE_Count)
	{
		if (ActorTiming *t = TimingOf(actor))
		{
			t->tracked = false;
			t->phase = PHASE_None;
			t->runLength = 0;
			DropIfIdle(actor);
		}
		return;
	}
	ActorTiming &t = TimingW(actor);
	t.tracked = false;
	StartTracking(t, RuntimeOf(actor->GetClass()), actor->state);
	t.phase = phase;
	DropIfIdle(actor);
}

bool ActorSendsTiming(const AActor *actor)
{
	const ActorTiming *t = TimingOf(actor);
	return t != NULL && (t->speeds != nullptr || t->minTics != nullptr);
}

const int32_t *ActorOwnSpeeds(const AActor *actor)
{
	const ActorTiming *t = TimingOf(actor);
	return t != NULL ? t->speeds : nullptr;
}

const int32_t *ActorOwnMinTics(const AActor *actor)
{
	const ActorTiming *t = TimingOf(actor);
	return t != NULL ? t->minTics : nullptr;
}

namespace {

// [Doruk-Aksoy] Replaces one of an actor's own per-phase arrays with a copy of values, NULL for none.
void CopyPhaseValues(int32_t *&own, const int32_t *values)
{
	if (values == nullptr)
	{
		delete[] own;
		own = nullptr;
		return;
	}
	if (own == nullptr)
		own = new int32_t[PHASE_Count];
	memcpy(own, values, sizeof(int32_t) * PHASE_Count);
}

} // namespace

uint32_t ActorFrameSet(const AActor *actor, bool minimums)
{
	const ActorTiming *t = TimingOf(actor);
	return t != NULL ? t->frameSet[minimums ? 1 : 0] : 0u;
}

void SetServerTiming(AActor *actor, const TimingTold &speeds, const TimingTold &minTics)
{
	const ActorTiming *was = TimingOf(actor);
	if ((speeds.set | minTics.set) == 0 && (was == NULL || (was->told[0] | was->told[1]) == 0))
		return;
	ActorTiming &t = TimingW(actor);
	int32_t *const own[2] = { t.speeds, t.minTics };
	const TimingTold *const blocks[2] = { &speeds, &minTics };
	const int32_t neutral[2] = { kOne, kNoOwnMinTics };
	for (int b = 0; b < 2; b++)
	{
		int32_t values[PHASE_Count];
		for (int p = 0; p < PHASE_Count; p++)
			values[p] = own[b] != nullptr ? own[b][p] : neutral[b];
		const bool any = ComputeTakeTold(values, t.told[b], t.frameSet[b], *blocks[b], neutral[b]);
		CopyPhaseValues(b == 0 ? t.speeds : t.minTics, any ? values : nullptr);
	}
	if (t.speeds != nullptr)
		StartTracking(t, RuntimeOf(actor->GetClass()), actor->state);
	DropIfIdle(actor);
}

namespace {

// [Doruk-Aksoy] The factor entering state gives, t's phase and run moved on to it.
int32_t EnterFactor(ActorTiming &t, const ClassRuntime &rt, const FState *state)
{
	StartTracking(t, rt, state);
	const ActorPhases context = { &rt, &t };
	EnterLabel(t.phase, t.runLength, rt, state, ActorPhaseFactor, &context);
	if (state->NoScale)
		return kOne;
	const int32_t factor = ActorPhaseFactor(&context, (Phase)t.phase);
	if (factor >= kOne)
		return factor;
	return ComputeMinTicsFactor(factor, t.runLength, ComputeEffectiveMinTics(OwnMinTics(&t, (Phase)t.phase), kNoOwnMinTics, rt.minTics[t.phase]));
}

// [Doruk-Aksoy] Whether an actor's frames are scaled at all, its class's speeds or its own.
bool Scaled(const ClassRuntime &rt, const ActorTiming *seen)
{
	return rt.anyFactor || (seen != NULL && seen->speeds != nullptr);
}

// [Doruk-Aksoy] A state's authored duration for actor, fast and slow included.
int64_t AuthoredDuration(AActor *actor, const FState *state, int tics)
{
	return ComputeFastSlowDuration(tics, state->TicFrac, actor->isFast() && state->Fast, actor->isSlow() && state->Slow);
}

} // namespace

FrameTics EnterActorFrame(AActor *actor, const FState *state, int rolledTics)
{
	const ClassRuntime &rt = RuntimeOf(actor->GetClass());
	const int32_t factor = Scaled(rt, TimingOf(actor)) ? EnterFactor(TimingW(actor), rt, state) : kOne;
	return ComputeFrameTics(AuthoredDuration(actor, state, rolledTics), factor, ActorCarry(actor));
}

int64_t ActorStateRaw(const AActor *actor, const FState *state)
{
	const int64_t raw = ComputeRawDuration(state->Tics, state->TicFrac);
	const ClassRuntime &rt = RuntimeOf(actor->GetClass());
	const ActorTiming *seen = TimingOf(actor);
	if (!Scaled(rt, seen) || state->NoScale)
		return raw;
	ActorTiming t = { 0, PHASE_None, false, 0, seen != NULL ? seen->speeds : nullptr, seen != NULL ? seen->minTics : nullptr };
	return ComputeScaledDuration(raw, EnterFactor(t, rt, state));
}

bool ActorStateSped(const AActor *actor, const FState *state)
{
	if (actor == NULL || state == NULL)
		return false;
	const ClassRuntime &rt = RuntimeOf(actor->GetClass());
	const ActorTiming *seen = TimingOf(actor);
	if (!Scaled(rt, seen) || state->NoScale)
		return false;
	if (seen != NULL && seen->tracked)
	{
		const ActorPhases context = { &rt, seen };
		if (ActorPhaseFactor(&context, (Phase)seen->phase) != kOne)
			return true;
	}
	return ActorStateRaw(actor, state) != ComputeRawDuration(state->Tics, state->TicFrac);
}

FrameWalk::FrameWalk(const AActor *a, Start start)
	: actor(const_cast<AActor *>(a)), scaled(false), carry(0), phase(PHASE_None), tracked(false), runLength(0), speeds(nullptr), minTics(nullptr)
{
	const ActorTiming *seen = TimingOf(actor);
	scaled = Scaled(RuntimeOf(actor->GetClass()), seen);
	carry = (start == MostATic) ? kMostCarry : (start == FromCarry) ? ActorCarry(actor) : 0;
	if (seen != NULL)
	{
		phase = seen->phase;
		tracked = seen->tracked;
		runLength = seen->runLength;
		speeds = seen->speeds;
		minTics = seen->minTics;
	}
}

int32_t FrameWalk::Enter(const FState *state)
{
	if (!scaled)
		return kOne;
	ActorTiming t = { carry, phase, tracked, runLength, speeds, minTics };
	const int32_t factor = EnterFactor(t, RuntimeOf(actor->GetClass()), state);
	phase = t.phase;
	tracked = t.tracked;
	runLength = t.runLength;
	return factor;
}

int FrameWalk::Rests(const FState *state)
{
	const int32_t factor = Enter(state);
	const FrameTics ft = ComputeFrameTics(AuthoredDuration(actor, state, state->Tics), factor, carry);
	carry = ft.carry;
	return ft.tics;
}

bool FrameWalk::Passes(const FState *state, bool rangeHolds)
{
	const int32_t factor = Enter(state);
	const WalkStep step = ComputeWalkStep(AuthoredDuration(actor, state, state->Tics), factor, carry, rangeHolds && (state->TicRange != 0));
	carry = step.carry;
	return step.passes;
}

FrameTics EnterLayerFrame(const pspdef_t *psp, const FState *state, int rolledTics, int32_t factor)
{
	return ComputeFrameTics(ComputeRawDuration(rolledTics, state->TicFrac), factor, psp->ticCarry);
}

namespace {

// [Doruk-Aksoy] A layer's player and owner, to ask a phase's factor while deciding between labels on one frame.
struct LayerPhases
{
	const player_t *player;
	const AActor *owner;
};

// [Doruk-Aksoy] A layer's factor in phase: sv_fua_weaponanimspeed when firing, the owner class's, the owner's own speeds, then the pawn's for a weapon's.
int32_t LayerPhaseFactor(const void *context, Phase phase)
{
	const LayerPhases &l = *static_cast<const LayerPhases *>(context);
	int32_t factor = ComputeIsFiringPhase(phase) ? ComputeFactorFromSpeed(sv_fua_weaponanimspeed) : kOne;
	factor = ComputeMulFactor(factor, RuntimeOf(l.owner->GetClass()).factor[phase]);
	const ActorTiming *own = TimingOf(l.owner);
	if (own != NULL && own->speeds != nullptr)
		factor = ComputeMulFactor(factor, own->speeds[phase]);
	const ActorTiming *pawn = l.player->mo != NULL && l.player->mo != l.owner ? TimingOf(l.player->mo) : NULL;
	if (pawn != NULL && pawn->speeds != nullptr)
		factor = ComputeMulFactor(factor, pawn->speeds[phase]);
	return factor;
}

// [Doruk-Aksoy] A layer's factor in phase over a run of runLength, held to its minimum: the layer's own actor's, then the pawn's for a weapon's, then the owner class's.
int32_t LayerRunFactor(const player_t *player, const AActor *owner, Phase phase, int32_t runLength)
{
	const LayerPhases context = { player, owner };
	const int32_t factor = LayerPhaseFactor(&context, phase);
	if (factor >= kOne)
		return factor;
	const int32_t pawnMin = player->mo != NULL && player->mo != owner ? OwnMinTics(TimingOf(player->mo), phase) : kNoOwnMinTics;
	const int32_t minTics = ComputeEffectiveMinTics(OwnMinTics(TimingOf(owner), phase), pawnMin, RuntimeOf(owner->GetClass()).minTics[phase]);
	return ComputeMinTicsFactor(factor, runLength, minTics);
}

} // namespace

void EnterLayerPhase(const player_t *player, pspdef_t *psp, int position, const FState *state, bool chainStart, int startedBy)
{
	if (chainStart && startedBy != position)
	{
		const pspdef_t *starter = player->psprites.Find(startedBy);
		if (starter != NULL)
		{
			psp->phase = starter->phase;
			psp->runLength = starter->runLength;
		}
	}
	const AActor *owner = LayerOwner(player, psp);
	if (owner == NULL || state == NULL)
		return;
	uint8_t phase = psp->phase;
	int32_t run = psp->runLength;
	const LayerPhases context = { player, owner };
	EnterLabel(phase, run, RuntimeOf(owner->GetClass()), state, LayerPhaseFactor, &context);
	psp->phase = phase;
	psp->runLength = run;
}

int32_t LayerFactor(const player_t *player, const pspdef_t *psp, const FState *state)
{
	if (state->NoScale)
		return kOne;
	const Phase phase = (Phase)psp->phase;
	const AActor *owner = LayerOwner(player, psp);
	if (owner == NULL)
		return ComputeIsFiringPhase(phase) ? ComputeFactorFromSpeed(sv_fua_weaponanimspeed) : kOne;
	return LayerRunFactor(player, owner, phase, psp->runLength);
}

int32_t LayerStateFactor(const player_t *player, int position, const FState *state)
{
	const pspdef_t *psp = player->psprites.Find(position);
	const AActor *owner = (psp != NULL) ? LayerOwner(player, psp) : NULL;
	if ((owner == NULL) || state->NoScale)
		return kOne;
	const ClassRuntime &rt = RuntimeOf(owner->GetClass());
	const int i = ComputePrecedingEntry(EntriesOf(rt), rt.entries.Size(), (uintptr_t)state);
	if (i < 0)
		return kOne;
	const LayerPhases context = { player, owner };
	return LayerRunFactor(player, owner, ComputeDecidingPhase(rt.entries[i], LayerPhaseFactor, &context), rt.entries[i].runLength);
}

bool AddAnimSpeed(FActorInfo *info, const char *phaseName, double speed)
{
	return speed > 0 && AddLine(&ClassLines::speeds, info, phaseName, ComputeFactorFromSpeed(speed));
}

bool AddMinAnimTics(FActorInfo *info, const char *phaseName, double tics)
{
	const Duration d = ComputeDurationFromTics(tics);
	return d.ok && d.tics >= 0 && AddLine(&ClassLines::minTics, info, phaseName, ComputeRawDuration(d.tics, d.frac));
}

bool AddAnimPhase(FActorInfo *info, const char *label, const char *phaseName)
{
	const Phase phase = ComputeLabelPhase(phaseName);
	if (label == NULL || label[0] == 0 || phase == PHASE_None)
		return false;
	ClassLines *lines = LinesOf(info, true);
	lines->customLabels.Push(FName(label));
	lines->customPhases.Push((uint8_t)phase);
	return true;
}

AActor *AnimSpeedTarget(AActor *actor, const PClass *weapon)
{
	if (actor == NULL || weapon == NULL)
		return actor;
	if (!weapon->IsDescendantOf(RUNTIME_CLASS(AWeapon)))
		return NULL;
	return actor->FindInventory(weapon);
}

PassedReport *g_passedReport = NULL;
int g_enteredPlace = -1;

PassedReport::PassedReport(const AActor *a)
	: actor(a), outer(g_passedReport)
{
	list.count = 0;
	list.overflow = false;
	list.subTic = false;
	g_passedReport = this;
}

PassedReport::~PassedReport()
{
	g_passedReport = outer;
}

void NotePassedOpen(const AActor *actor, const FState *state, int32_t position, bool subTic)
{
	for (PassedReport *r = g_passedReport; r != NULL; r = r->outer)
	{
		if (r->actor == actor)
		{
			ComputePassedAppend(r->list, state, position, subTic);
			return;
		}
	}
}

// [Doruk-Aksoy] Whether this session already warned of a client script setting what the server sends.
static bool s_warnedClientSet = false;

bool ScriptSetRefused(AActor *actor)
{
	const auto serverSent = [](const AActor *a) { return a != NULL && (a->NetID != 0 || (a->NetworkFlags & NETFL_MIRROR)); };
	const AActor *owner = NULL;
	if (actor->IsKindOf(RUNTIME_CLASS(AInventory)))
		owner = static_cast<AInventory *>(actor)->Owner;
	if (!ComputeAnimSetRefused(zx::net::InClientMode(), serverSent(actor), serverSent(owner)))
		return false;
	if (!s_warnedClientSet)
		Printf("fua_SetAnimSpeed, fua_SetMinAnimTics: a client script sets only its own client-side actors; the server's come with the server's speeds.\n");
	s_warnedClientSet = true;
	return true;
}

bool SetActorSpeed(AActor *actor, const char *phaseName, double speed, bool scripted)
{
	const Phase phase = ParsePhase(phaseName);
	if (phase == PHASE_None || !(speed > 0))
		return false;
	ActorTiming &t = TimingW(actor);
	t.frameSet[0] = ComputeFrameSetAfter(t.frameSet[0], phase, scripted);
	t.told[0] = ComputeToldAfterOwnSet(t.told[0], phase);
	SetPhaseValues(t.speeds, phase, ComputeFactorFromSpeed(speed), kOne);
	StartTracking(t, RuntimeOf(actor->GetClass()), actor->state);
	DropIfIdle(actor);
	return true;
}

bool SetActorMinTics(AActor *actor, const char *phaseName, int32_t fixedTics, bool scripted)
{
	const Phase phase = ParsePhase(phaseName);
	if (phase == PHASE_None)
		return false;
	ActorTiming &t = TimingW(actor);
	t.frameSet[1] = ComputeFrameSetAfter(t.frameSet[1], phase, scripted);
	t.told[1] = ComputeToldAfterOwnSet(t.told[1], phase);
	SetPhaseValues(t.minTics, phase, ComputeOwnMinTicsFromFixed(fixedTics), kNoOwnMinTics);
	DropIfIdle(actor);
	return true;
}

int32_t ActorMinTicsFixed(const AActor *actor, const char *phaseName)
{
	const Phase phase = ParsePhase(phaseName);
	if (phase == PHASE_None || phase == PHASE_All)
		return kNoOwnMinTics;
	return ComputeEffectiveMinTics(OwnMinTics(TimingOf(actor), phase), kNoOwnMinTics, RuntimeOf(actor->GetClass()).minTics[phase]);
}

int32_t ActorSpeedFixed(const AActor *actor, const char *phaseName)
{
	const Phase phase = ParsePhase(phaseName);
	const ActorTiming *t = TimingOf(actor);
	if (phase == PHASE_None || phase == PHASE_All || t == NULL || t->speeds == nullptr)
		return kOne;
	return ComputeFixedSpeed(t->speeds[phase]);
}

void FreePhases(FActorInfo *info)
{
	delete static_cast<ClassRuntime *>(info->FuaPhases);
	info->FuaPhases = nullptr;
}

void FreeClass(FActorInfo *info)
{
	FreePhases(info);
	delete static_cast<ClassLines *>(info->FuaAnimLines);
	info->FuaAnimLines = nullptr;
}

void ForgetActor(AActor *actor)
{
	ActorTiming *t = TimingOf(actor);
	if (t == NULL)
		return;
	delete[] t->speeds;
	delete[] t->minTics;
	g_actors.Remove(actor);
	actor->ObjectFlags &= ~OF_FuaSubTicCarry;
}

void SerializeActor(FArchive &arc, AActor *actor)
{
	const ActorTiming *t = TimingOf(actor);
	ActorTiming saved = t != NULL ? *t : ActorTiming{ 0, PHASE_None, false, 0, nullptr, nullptr, { 0, 0 }, { 0, 0 } };
	BYTE tracked = saved.tracked;
	arc << saved.carry << saved.phase << tracked << saved.runLength;
	// [Doruk-Aksoy] Saving reads the live arrays, loading makes new ones into saved.
	SerializePhaseValues(arc, saved.speeds, kOne, SanitiseFactor);
	SerializePhaseValues(arc, saved.minTics, kNoOwnMinTics, SanitiseOwnMinTics);
	// [Doruk-Aksoy] Which phases a frame set, so a map the game returns to still tells a client which values its own frames keep.
	DWORD frameSet[2] = { saved.frameSet[0], saved.frameSet[1] };
	arc << frameSet[0] << frameSet[1];
	if (!arc.IsLoading())
		return;
	ForgetActor(actor);
	if (saved.carry == 0 && !tracked && saved.speeds == nullptr && saved.minTics == nullptr && (frameSet[0] | frameSet[1]) == 0)
		return;
	ActorTiming &n = TimingW(actor);
	n.carry = saved.carry > 0 && saved.carry < kOne ? saved.carry : 0;
	n.phase = saved.phase < PHASE_Count ? saved.phase : PHASE_None;
	n.tracked = tracked != 0;
	n.runLength = saved.runLength;
	n.speeds = saved.speeds;
	n.minTics = saved.minTics;
	n.frameSet[0] = frameSet[0] & kAllPhaseBits;
	n.frameSet[1] = frameSet[1] & kAllPhaseBits;
}

void BeginLayerTics(player_t *player)
{
	for (unsigned n = 0; n < player->psprites.Size(); n++)
		player->psprites.Element(n).timeline.count = 0;
}

void NoteLayerEntered(pspdef_t *psp)
{
	ComputeTimelinePush(psp->timeline, psp->state, psp->sprite, psp->frame, psp->ticCarry);
}

const pspdef_t &ShownLayer(const pspdef_t &psp, int32_t fracRaw, std::vector<pspdef_t> &copies)
{
	const int at = ComputeTimelineShown(psp.timeline, psp.state, cl_fua_subtic_frames, fracRaw);
	if (at < 0)
		return psp;
	const TimelineEntry &e = psp.timeline.entries[at];
	copies.push_back(psp);
	copies.back().state = (FState *)e.state;
	copies.back().sprite = e.sprite;
	copies.back().frame = e.frame;
	return copies.back();
}

void BeginReadyWindow(player_t *player)
{
	player->fua_tickReadyBits = 0;
}

void NoteWeaponSet(player_t *player)
{
	player->fua_weaponSets++;
}

void NoteWeaponFrame(player_t *player, const FState *state, int computedTics, unsigned weaponSetsBefore, unsigned readyMask)
{
	// [Doruk-Aksoy] A code pointer that entered a frame of its own left the flags to that frame.
	if (player->fua_weaponSets != weaponSetsBefore || !ComputeFeedsReadyWindow(state->Tics, state->TicFrac, computedTics))
		return;
	player->fua_tickReadyBits |= player->WeaponState & readyMask;
	player->WeaponState &= ~readyMask;
}

ChecksScope BeginChecks(player_t *player)
{
	ChecksScope scope = { player->WeaponState, player->fua_tickReadyBits, player->fua_weaponSets };
	player->WeaponState |= player->fua_tickReadyBits;
	return scope;
}

void EndChecks(player_t *player, const ChecksScope &scope)
{
	if (scope.tick == 0)
		return;
	player->WeaponState = (WORD)ComputeRestingBits(player->WeaponState, scope.tick, scope.own, player->fua_weaponSets != scope.sets);
}

}} // namespace zx::subtic
