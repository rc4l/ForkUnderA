// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/move-record/moverecord.h"

#include <cstddef>
#include <cstdint>
#include <deque>

#include "actor.h"
#include "g_level.h"
#include "info.h"
#include "features/net-session/netrole.h"
#include "tarray.h"
#include "p_acs.h"			// APROP_Alpha, APROP_RenderStyle
#include "features/actor-flags/actorflags.h"
#include "features/net-replication/actorstate.h"
#include "features/net-snapshot/capture.h"	// ReadFlagWords

namespace zx { namespace moverecord {

static_assert(kMF_JUSTHIT == MF_JUSTHIT && kMF_JUSTATTACKED == MF_JUSTATTACKED && kMF_INCHASE == MF_INCHASE
	&& kMF_INFLOAT == MF_INFLOAT && kMF4_INCOMBAT == MF4_INCOMBAT && kFUAF_HELD == FUAF_HELD, "the log's bookkeeping bits are actor.h's");

// [Doruk-Aksoy] ComputeFlagWordSet's numbers are network.h's FlagSet, entry for entry and in full.
static_assert(kSetFlags == FLAGSET_FLAGS && kSetFlags2 == FLAGSET_FLAGS2 && kSetFlags3 == FLAGSET_FLAGS3 && kSetFlags4 == FLAGSET_FLAGS4
	&& kSetFlags5 == FLAGSET_FLAGS5 && kSetFlags6 == FLAGSET_FLAGS6 && kSetFlags7 == FLAGSET_FLAGS7 && kSetFlagsST == FLAGSET_FLAGSST
	&& kSetFlags8 == FLAGSET_FLAGS8 && kSetFlags9 == FLAGSET_FLAGS9 && kSetMvFlags == FLAGSET_MVFLAGS && kSetFuaFlags == FLAGSET_FUAFLAGS
	&& kSetRenderFlags == FLAGSET_RENDERFLAGS && kSetBounceFlags == FLAGSET_BOUNCEFLAGS && kSetRenderFlags2 == FLAGSET_RENDERFLAGS2
	&& kSetCount == FLAGSET_RENDERFLAGS2 + 1, "the move log writes flag words back by network.h's FlagSet numbers");

AActor *g_diffing = NULL;

namespace {

const int kSpanCap = 256;

// [Doruk-Aksoy] A sequence whose entry ends a move.
struct Span
{
	const FState *first;
	int length;
};

// [Doruk-Aksoy] A class's See, Spawn and Idle sequences, found at its first move and reached through its FActorInfo.
struct ClassSpans
{
	Span ends[3];
};

// [Doruk-Aksoy] Kept here, as features/effects keeps its classes, so a restart's new FActorInfo starts unfound.
std::deque<ClassSpans> g_classSpans;

struct OpenMove
{
	int kind;
	int startTic;
};

// [Doruk-Aksoy] Every open move, and a log only for those whose own states changed something.
TMap<const AActor *, OpenMove> g_records;
TMap<const AActor *, MoveLog> g_logs;


const FState *NextOf(const FState *s)
{
	return s->NextState;
}

Span SpanOf(const FState *first)
{
	const Span span = { first, ComputeRunLength(first, NextOf, kSpanCap) };
	return span;
}

const ClassSpans &SpansOf(const AActor *actor)
{
	FActorInfo *info = actor->GetClass()->ActorInfo;
	if (info->FuaMoveSpans == nullptr)
	{
		const FState *idle = actor->FindState(NAME_Idle);
		const AActor *defaults = actor->GetDefault();
		const ClassSpans spans = { { SpanOf(actor->Cls().SeeState), SpanOf(defaults->SpawnState),
			SpanOf(idle != NULL ? idle : defaults->SpawnState) } };
		g_classSpans.push_back(spans);
		info->FuaMoveSpans = &g_classSpans.back();
	}
	return *static_cast<const ClassSpans *>(info->FuaMoveSpans);
}

bool InSpan(const Span &span, const FState *state)
{
	const ptrdiff_t bytes = (const char *)state - (const char *)span.first;
	return span.first != NULL && ComputeInSpan(bytes >= 0 ? bytes / (ptrdiff_t)sizeof(FState) : -1, span.length);
}

void ReadFields(const AActor *actor, uint64_t out[kFieldCount])
{
	DWORD words[SNAP_FLAGWORDS];
	netsnapshot::ReadFlagWords(actor, words);
	for (int i = 0; i < SNAP_FLAGWORDS; ++i)
		out[i] = words[i];
	out[kFieldAlpha] = (uint64_t)actor->alpha.Raw();
	out[kFieldRenderStyle] = actor->RenderStyle.AsDWORD;
	out[kFieldGravity] = (uint64_t)actor->gravity.Raw();
}

// [Doruk-Aksoy] Writes one field put back, telling the clients as A_ChangeFlag, A_SetTranslucent and SetActorProperty do; a record only opens where this process decides.
void WriteField(AActor *actor, int field, uint64_t value)
{
	if (field < SNAP_FLAGWORDS)
	{
		const bool clipBefore = (actor->flags2 & MF2_FLOORCLIP) != 0;
		actorflags::SetFlagWord(actor, ComputeFlagWordSet(field), (unsigned int)value);
		// [Doruk-Aksoy] A_SetFloorClip and A_UnSetFloorClip set the flag and the clip together, so the clip follows the flag back.
		const bool clipAfter = (actor->flags2 & MF2_FLOORCLIP) != 0;
		if (clipAfter == clipBefore)
			return;
		if (clipAfter)
			actor->AdjustFloorClip();
		else
			actor->floorclip = 0;
		netreplication::SendFloorClip(actor);
	}
	else if (field == kFieldAlpha)
	{
		actor->alpha = fixed_t::FromRaw((int64_t)value);
		netreplication::SendThingProperty(actor, APROP_Alpha);
	}
	else if (field == kFieldRenderStyle)
	{
		actor->RenderStyle.AsDWORD = (uint32)value;
		netreplication::SendThingProperty(actor, APROP_RenderStyle);
	}
	else
	{
		actor->gravity = fixed_t::FromRaw((int64_t)value);
		netreplication::SendThingGravity(actor);
	}
}

void Close(AActor *actor)
{
	g_records.Remove(actor);
	g_logs.Remove(actor);
	actor->ObjectFlags &= ~OF_FuaMoveRecord;
}

} // namespace

void Start(AActor *actor, int kind)
{
	if (!(actor->fua_flags & FUAF_RECORDSTATEBITS) || zx::net::InClientMode())
		return;
	// [Doruk-Aksoy] A move chained to an open one keeps its log, so an interrupt puts back both.
	const OpenMove move = { kind, level.time };
	g_records[actor] = move;
	SpansOf(actor);
	actor->ObjectFlags |= OF_FuaMoveRecord;
}

void NoteState(AActor *actor, FState *state)
{
	const ClassSpans &spans = SpansOf(actor);
	if (InSpan(spans.ends[0], state) || InSpan(spans.ends[1], state) || InSpan(spans.ends[2], state))
		Close(actor);
}

void Forget(AActor *actor)
{
	if (actor->ObjectFlags & OF_FuaMoveRecord)
		Close(actor);
}

int KindOf(const AActor *actor)
{
	const OpenMove *move = actor != NULL ? g_records.CheckKey(actor) : NULL;
	return move != NULL ? move->kind : kMoveNone;
}

int StartTicOf(const AActor *actor)
{
	const OpenMove *move = actor != NULL ? g_records.CheckKey(actor) : NULL;
	return move != NULL ? move->startTic : -1;
}

bool Interrupt(AActor *actor)
{
	if (actor == NULL || !(actor->ObjectFlags & OF_FuaMoveRecord))
		return false;
	const MoveLog *log = g_logs.CheckKey(actor);
	if (log != NULL)
	{
		const MoveLog entries = *log;
		uint64_t live[kFieldCount];
		ReadFields(actor, live);
		for (int i = 0; i < entries.count; ++i)
		{
			const MoveLogEntry &entry = entries.entries[i];
			const uint64_t value = ComputeRestoredValue(entry, live[entry.field]);
			if (value != live[entry.field])
				WriteField(actor, entry.field, value);
		}
	}
	Close(actor);
	return true;
}

void ActionScope::Begin()
{
	m_active = true;
	m_saved = g_diffing;
	g_diffing = m_actor;
	ReadFields(m_actor, m_before);
}

void ActionScope::End()
{
	g_diffing = m_saved;
	if (!(m_actor->ObjectFlags & OF_FuaMoveRecord))
		return;
	uint64_t after[kFieldCount];
	ReadFields(m_actor, after);
	MoveLog *log = NULL;
	for (int i = 0; i < kFieldCount; ++i)
	{
		const uint64_t diff = after[i] ^ m_before[i];
		if (diff == 0 || (!ComputeFieldIsWhole(i) && (diff & ComputeFieldLoggable(i)) == 0))
			continue;
		if (log == NULL)
		{
			log = g_logs.CheckKey(m_actor);
			if (log == NULL)
			{
				log = &g_logs[m_actor];
				log->count = 0;
			}
		}
		ComputeNoteChange(*log, i, m_before[i], after[i]);
	}
}

}} // namespace zx::moverecord
