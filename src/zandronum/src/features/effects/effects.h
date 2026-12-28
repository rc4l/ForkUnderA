// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] FUA_EFFECT: cosmetic actors kept as records in a pool instead of thinkers, ticked after the thinkers and drawn from the render copy (see README.md).
#ifndef ZX_EFFECTS_H
#define ZX_EFFECTS_H

#include "features/effects/computation/effects_compute.h"

class AActor;
struct PClass;
struct line_t;
struct sector_t;
class DThinker;
class FRandom;

namespace zx { namespace effects {

// [Doruk-Aksoy] The stream every game stream draws from while an effect runs, NULL otherwise, so effects never move the game's draws (m_random.cpp, SFMT.cpp).
extern thread_local FRandom *g_drawStream;

// [Doruk-Aksoy] While open, an effect is running: its draws go to the effects' own stream, nested scopes keeping the outermost.
class RunScope
{
public:
	explicit RunScope(bool effect);
	~RunScope();
	RunScope(const RunScope &) = delete;
	RunScope &operator=(const RunScope &) = delete;

private:
	bool open;
};

// [Doruk-Aksoy] From AActor::Tick, for an FUA_EFFECT actor: whether its draws go to the effects' stream, as an eligible unnamed one's do, or to the game's.
bool DrawsApart(AActor *actor);

// [Doruk-Aksoy] From TickThinkers, at an actor's first tick: true when it became a record and was destroyed, so it must not tick.
bool TryAdopt(DThinker *thinker);

// [Doruk-Aksoy] From P_Ticker after the thinkers: every record's tic.
void Tick();

// [Doruk-Aksoy] From P_ChangeSector after its things: what the sector's move (floorOrCeil, amount, moveAmount as it has them) does to the records in it and in the sectors holding its 3D floors.
void SectorMoved(sector_t *sector, int floorOrCeil, int amount, int moveAmount);

// [Doruk-Aksoy] From DThinker::DestroyAllThinkers and DestroyMostThinkers: every record and stand-in goes with the level.
void Clear();

// [Doruk-Aksoy] features/level-edit: the level's subsectors were made again, so each effect finds its own.
void GeometryChanged();

// [Doruk-Aksoy] From D_DoomMain's restart, before the class data is freed: every verdict forgotten, so the next level judges the new classes.
void Forget();

// [Doruk-Aksoy] From AActor::Destroy: true when the actor is the stand-in of a record running now, whose record ends instead.
bool DestroyStandIn(AActor *actor);

// [Doruk-Aksoy] From P_StartScript: queues a script the running record starts in its first tic for after the pool's next tick, false when it runs now instead.
bool DeferScript(int script, const int *args, int argcount, int flags);

// [Doruk-Aksoy] Whether this actor stands in for a record running now, which A_Countdown and A_Die end by EndStandIn.
bool IsStandIn(const AActor *actor);

// [Doruk-Aksoy] For the inventory actions: true when `self` stands in for a running record, `slot` then that record's amount of token `type`, NULL for one its class does not keep.
bool StandInToken(const AActor *self, const PClass *type, int *&slot);

// [Doruk-Aksoy] Ends the running record as a missile's explosion does: its mark on the line struck or the plane it rests on, stopped, its death sound where it is, then its Death state.
void EndStandIn(AActor *standIn, line_t *line = NULL);

// [Doruk-Aksoy] From AActor::StaticSpawn: an actor spawned while a record runs, which loses any pointer to its stand-in and may become a record at once.
void NoteSpawned(AActor *actor);

}} // namespace zx::effects

#endif // ZX_EFFECTS_H
