// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Sub-tic frame durations' engine glue: carries, phases and speed factors of actors (kept off the actor) and of weapon layers.

#ifndef ZX_SUBTIC_H
#define ZX_SUBTIC_H

#include "features/subtic/computation/subtic_compute.h"
#include "features/subtic/computation/phase_compute.h"
#include "features/subtic/computation/told_compute.h"

#include <cstdint>
#include <vector>

class AActor;
class FArchive;
class FName;
struct PClass;
struct FActorInfo;
struct FState;
struct pspdef_t;
class player_t;

namespace zx { namespace subtic {

// [Doruk-Aksoy] The first SAVEVER whose actors and weapon layers save their carry, phase and run.
const int kSubTicSaveVersion = 4584;

// [Doruk-Aksoy] Whether whole tics alone cannot time state for this actor: its phase now is sped, or so is the phase of state's own label.
bool ActorStateSped(const AActor *actor, const FState *state);

// [Doruk-Aksoy] Whether entering state needs the sub-tic path for this actor: a fractional frame, timing it holds, or a class with speed factors.
bool ActorNeedsSubTic(const AActor *actor, const FState *state);

// [Doruk-Aksoy] Enters state on the sub-tic path, rolled to rolledTics: sets the actor's phase, and gives the tics it rests and the carry to keep once its code pointer did not jump.
FrameTics EnterActorFrame(AActor *actor, const FState *state, int rolledTics);

// [Doruk-Aksoy] Keeps the actor's carry, after the frame's code pointer ran without jumping.
void SetActorCarry(AActor *actor, int carry);

// [Doruk-Aksoy] The tics a weapon layer rests in state, rolled to rolledTics, under factor and after its carry, and the carry to keep once its code pointer did not jump.
FrameTics EnterLayerFrame(const pspdef_t *psp, const FState *state, int rolledTics, int32_t factor);

// [Doruk-Aksoy] Sets a weapon layer's phase and run length on entering state: a new chain started by another layer's code pointer takes that layer's, then a known label's.
void EnterLayerPhase(const player_t *player, pspdef_t *psp, int position, const FState *state, bool chainStart, int startedBy);

// [Doruk-Aksoy] A weapon layer's factor in state: sv_fua_weaponanimspeed while firing, times its class's and its pawn's speeds, held to the run's minimum; 1 for a fua_NoScale frame.
int32_t LayerFactor(const player_t *player, const pspdef_t *psp, const FState *state);

// [Doruk-Aksoy] A state's 16.16 time at actor's speeds, its phase the nearest label's at or before it, fast and slow left out as a spawn's replay counts them.
int64_t ActorStateRaw(const AActor *actor, const FState *state);

// [Doruk-Aksoy] LayerFactor for any state of a player's layer at position, its phase the nearest label's at or before it, for a walk that has not entered it.
int32_t LayerStateFactor(const player_t *player, int position, const FState *state);

// [Doruk-Aksoy] DECORATE fua_AnimSpeed, fua_MinAnimTics and fua_AnimPhase lines of a class; false for an unknown phase or a value out of range.
bool AddAnimSpeed(FActorInfo *info, const char *phaseName, double speed);
bool AddMinAnimTics(FActorInfo *info, const char *phaseName, double tics);
bool AddAnimPhase(FActorInfo *info, const char *label, const char *phaseName);

// [Doruk-Aksoy] The weapon of class weapon in actor's inventory, actor itself for no class, NULL for a class that is no weapon or that it does not hold.
AActor *AnimSpeedTarget(AActor *actor, const PClass *weapon);

// [Doruk-Aksoy] Walks the frames one SetState on an actor would pass, by their time at its speeds, leaving the actor untouched.
class FrameWalk
{
public:
	// [Doruk-Aksoy] Where a walk's carry starts: the actor's own, none (a spawn), or the most one tic can pass, for a chain whose carry is not known.
	enum Start { FromCarry, FromNone, MostATic };
	FrameWalk(const AActor *actor, Start start);
	// [Doruk-Aksoy] Whether SetState passes state, entered next, without its time running out (a random stay holding unless rangeHolds is false, then its shortest); the walk moves past it.
	bool Passes(const FState *state, bool rangeHolds = true);
	// [Doruk-Aksoy] The tics state rests entered next, its shortest stay for a random one and -1 for good; the walk moves past it.
	int Rests(const FState *state);
	// [MGOOOOOO] The carry the next state is entered with, which is its place in its tic (g_enteredPlace).
	int Carry() const { return carry; }

private:
	// [Doruk-Aksoy] The factor state is entered under, the walk's phase and run moving on to it.
	int32_t Enter(const FState *state);
	AActor *actor;
	bool scaled;
	int carry;
	uint8_t phase;
	bool tracked;
	int32_t runLength;
	int32_t *speeds;
	int32_t *minTics;
};

// [Doruk-Aksoy] While alive, collects the frames SetState enters on one actor, an inner report for another actor leaving it be.
class PassedReport
{
public:
	explicit PassedReport(const AActor *actor);
	~PassedReport();
	const PassedList &List() const { return list; }

private:
	PassedReport(const PassedReport &);
	PassedReport &operator=(const PassedReport &);
	friend void NotePassedOpen(const AActor *actor, const FState *state, int32_t position, bool subTic);
	const AActor *actor;
	PassedReport *outer;
	PassedList list;
};

// [Doruk-Aksoy] The innermost open report, NULL while none is, so SetState's note costs one test.
extern PassedReport *g_passedReport;

// [Doruk-Aksoy] The place in its tic of the frame SetState entered last (its carry before entry), -1 for a whole-tic entry, read while its action runs.
extern int g_enteredPlace;
void NotePassedOpen(const AActor *actor, const FState *state, int32_t position, bool subTic);

// [Doruk-Aksoy] SetState's note of each frame it enters on actor, with its carry before entry and whether the sub-tic path timed it, for the report open on it.
inline void NotePassed(const AActor *actor, const FState *state, int32_t position, bool subTic)
{
	g_enteredPlace = subTic ? position : -1;
	if (g_passedReport != NULL)
		NotePassedOpen(actor, state, position, subTic);
}

// [Doruk-Aksoy] Whether a script's speed or minimum set on actor is refused, as on a client for what the server sends; warns once a session.
bool ScriptSetRefused(AActor *actor);

// [Doruk-Aksoy] An actor's own speed for a phase name or "*" (1 clears it), and its own 16.16 speed for a phase; false or 1 for an unknown phase.
// [Doruk-Aksoy] A script's set (scripted) is the server's word to its clients, a frame's one a client whose own frame set it keeps.
bool SetActorSpeed(AActor *actor, const char *phaseName, double speed, bool scripted = false);
int32_t ActorSpeedFixed(const AActor *actor, const char *phaseName);

// [Doruk-Aksoy] An actor's own minimum run for a phase name or "*" in fixed tics (negative clears it), and the minimum a phase is held to; false or -1 for an unknown phase.
bool SetActorMinTics(AActor *actor, const char *phaseName, int32_t fixedTics, bool scripted = false);
int32_t ActorMinTicsFixed(const AActor *actor, const char *phaseName);

// [Doruk-Aksoy] Frees the class's label table and resolved values, as its labels change.
void FreePhases(FActorInfo *info);

// [Doruk-Aksoy] Frees everything the feature keeps on the class, as the class goes.
void FreeClass(FActorInfo *info);

// [Doruk-Aksoy] The actor's carry in 1/65536 tic, 0 for none.
int ActorCarry(const AActor *actor);

// [Doruk-Aksoy] Whether the actor tracks a phase, the phase, and its carry, for a record to tell; false for an actor that keeps no timing.
bool ActorTimingNow(const AActor *actor, bool &tracked, uint8_t &phase, int &carry);

// [Doruk-Aksoy] Sets the actor's phase as the server told it, PHASE_Count for none tracked yet, its run the nearest label's at or before its frame.
void SetActorPhase(AActor *actor, uint8_t phase);

// [Doruk-Aksoy] Whether a server sends the actor's own values: it has any, a script's or a frame's.
bool ActorSendsTiming(const AActor *actor);

// [Doruk-Aksoy] The phases of the actor's own speeds, or its minimums, that a frame set last.
uint32_t ActorFrameSet(const AActor *actor, bool minimums);

// [Doruk-Aksoy] The actor's own speeds and minimums, PHASE_Count values each, NULL for none.
const int32_t *ActorOwnSpeeds(const AActor *actor);
const int32_t *ActorOwnMinTics(const AActor *actor);

// [Doruk-Aksoy] Takes the server's speeds and minimums as the actor's own (ComputeTakeTold), which no client refusal holds back: a frame's value stays the client's where its own frame set it, and a phase no longer told clears only where the server told it.
void SetServerTiming(AActor *actor, const TimingTold &speeds, const TimingTold &minTics);

// [Doruk-Aksoy] Drops the actor's timing, as it is destroyed.
void ForgetActor(AActor *actor);

// [Doruk-Aksoy] Saves or loads the actor's timing.
void SerializeActor(FArchive &arc, AActor *actor);

// [Doruk-Aksoy] The ready window: clears it as a tic's layers start ticking.
void BeginReadyWindow(player_t *player);

// [Doruk-Aksoy] After a weapon frame's code pointer ran: a frame passed through moves its ready flags into this tic's window.
void NoteWeaponFrame(player_t *player, const FState *state, int computedTics, unsigned weaponSetsBefore, unsigned readyMask);

// [Doruk-Aksoy] Counts a weapon-layer frame change, so the window knows when a check entered a new frame.
void NoteWeaponSet(player_t *player);

// [Doruk-Aksoy] Merges the window into the ready flags for the tic's checks, returning what to pass to EndChecks.
struct ChecksScope
{
	unsigned own;
	unsigned tick;
	unsigned sets;
};
ChecksScope BeginChecks(player_t *player);

// [Doruk-Aksoy] Takes the window's flags off again once the checks ran.
void EndChecks(player_t *player, const ChecksScope &scope);

// [Doruk-Aksoy] Frames between tics: clears every layer's frames as the tic's layers start ticking.
void BeginLayerTics(player_t *player);

// [Doruk-Aksoy] Adds the frame a layer just entered to its timeline, with the carry it entered with.
void NoteLayerEntered(pspdef_t *psp);

// [Doruk-Aksoy] The layer as drawn at fracRaw of the tic: psp itself, or a copy added to copies (room reserved for every layer) showing a frame it passed through.
const pspdef_t &ShownLayer(const pspdef_t &psp, int32_t fracRaw, std::vector<pspdef_t> &copies);

}} // namespace zx::subtic

#endif
