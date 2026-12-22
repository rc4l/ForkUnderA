// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] A monster's current melee or missile move and the log of what its own states changed since it began.

#ifndef ZX_MOVERECORD_H
#define ZX_MOVERECORD_H

#include <cstdint>

#include "features/move-record/computation/moverecord_compute.h"

class AActor;
struct FState;

namespace zx { namespace moverecord {

// [Doruk-Aksoy] A_DoChase sends the actor to its melee or missile state: open its record, or keep the log of one still open.
void Start(AActor *actor, int kind);

// [Doruk-Aksoy] SetState entered state on an actor with a record: its See, Spawn or Idle sequence ends the record.
void NoteState(AActor *actor, FState *state);

// [Doruk-Aksoy] The actor died or is going: its record goes without being put back.
void Forget(AActor *actor);

// [Doruk-Aksoy] fua_GetActorMove: the open move's kind, kMoveNone for none.
int KindOf(const AActor *actor);

// [Doruk-Aksoy] fua_GetActorMoveTic: the tic the open move started, in Timer()'s count, -1 for none.
int StartTicOf(const AActor *actor);

// [Doruk-Aksoy] fua_InterruptActorMove: puts back what the open move changed and ends it, telling the clients; false with none open.
bool Interrupt(AActor *actor);

// [Doruk-Aksoy] The actor whose own action is being compared, so actions nested in it count as part of it.
extern AActor *g_diffing;

// [Doruk-Aksoy] Around one of the actor's own actions in SetState: what the action changed goes in the log.
class ActionScope
{
	AActor *m_actor;
	AActor *m_saved;
	uint64_t m_before[kFieldCount];
	bool m_active;

	void Begin();
	void End();

public:
	ActionScope(AActor *actor, bool tracked) : m_actor(actor), m_active(false)
	{
		if (tracked && g_diffing != actor)
			Begin();
	}
	~ActionScope()
	{
		if (m_active)
			End();
	}
	ActionScope(const ActionScope &) = delete;
	ActionScope &operator=(const ActionScope &) = delete;
};

}} // namespace zx::moverecord

#endif // ZX_MOVERECORD_H
