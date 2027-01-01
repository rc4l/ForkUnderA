// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: clienttrack.cpp
//
// Description: Per-client snapshot state, the acknowledgement fold and
// repair, the priority scheduler, branch events, and the delta build: layout,
// chunking and encoding. See clienttrack.h for the model.
//
//-----------------------------------------------------------------------------

#include <string.h>
#include <math.h>
#include <type_traits>

#include "doomdef.h"
#include "doomstat.h"
#include "features/net-snapshot/computation/heldactor_compute.h"	// [Doruk-Aksoy] held actors
#include "features/net-snapshot/clienttrack.h"
#include "features/net-snapshot/capture.h"		// BranchedThisTic / BranchCensus
#include "features/net-snapshot/computation/ack_compute.h"
#include "features/net-snapshot/computation/ended_compute.h"	// [Kaori-Chani] SNAP_WAY_LEAST
#include "features/net-snapshot/computation/inflight_compute.h"	// [Doruk-Aksoy] EnterInFlight
#include "features/net-snapshot/computation/flags_compute.h"	// [Kaori-Chani] SNAPFW_FLAGS5
#include "features/net-snapshot/computation/groupmarks_compute.h"	// [MGOOOOOO] SnapGroupMarks
#include "features/net-snapshot/computation/budget_compute.h"
#include "features/net-snapshot/computation/freeze_compute.h"	// [Kaori-Chani] frozen tics
#include "features/net-snapshot/computation/detour_compute.h"	// [Doruk-Aksoy] ComputeDetourSends
#include "features/net-snapshot/computation/teleport_compute.h"	// [Kaori-Chani]
#include "sv_main.h"		// [Kaori-Chani] SERVER_IsValidClient, for the health summary

using namespace zx::netsnapshot;

//*****************************************************************************
//	STATE

// One entity as sent in a pending frame, its full post-state, which an ack
// folds by the groups written.
// [Kaori-Chani] File-local, so an engine or module file that one day names the same type
// cannot quietly link against this one.
namespace {
struct SnapSentEntity
{
	WORD				id;
	bool				left;		// this record was a leave tombstone
	DWORD				sentMask;	// groups actually carried
	WORD				holdEdge;	// [Doruk-Aksoy] HoldEdgeOf as it went out, for its APPEAR
	bool				entered;	// an enter: SNAPGRP_ENTER is not in sentMask
	unsigned int		offset;		// where its record starts in the payload
	SnapEntityState		state;
};
}

// One psprite record as sent, in a list of its own, being a handful a frame.
namespace {
struct SnapSentPSprite
{
	WORD				player;
	unsigned int		offset;		// where its record starts in the payload
	SnapPSpriteState	state;
};
}

// One property record as sent, by the generation it carried, which is its whole dirty test.
namespace {
struct SnapSentProps
{
	WORD				slot;	// SNAPPROP_NOSLOT for a set told once a client
	WORD				gen;
	WORD				id;	// the entity, which a told row is all there is to repair by
	unsigned int		offset;		// where its record starts in the payload
};
}

// One mover record as sent, by seq, which is the whole dirty test.
namespace {
struct SnapSentMover
{
	WORD				slot;
	WORD				seq;
	unsigned int		offset;		// where its record starts in the payload
};
}

// [Kaori-Chani] A freeze record a client was sent, by its tic and whether that tic was frozen,
// which is what the client takes each later one for.
namespace {
struct SnapToldFreeze
{
	bool				bTold;
	bool				bFrozen;
	int					tic;
};
}

// One datagram in flight, `seq` its delivery clock and `frame` its scheduling
// clock (clienttrack.md, The model).
struct SnapPendingFrame
{
	unsigned int			seq;
	unsigned int			frame;
	int						gameTic;	// [Kaori-Chani] its header's
	int						afterTic;	// [Kaori-Chani] the last sent before its frame's
	// An ack has seen its bit clear while it was inside SNAP_REORDER_WINDOW:
	// if it is proven delivered later, it arrived late rather than not at all.
	bool					sawUnknown;
	// Resolved lost by the ack being processed; repaired once its folds are done.
	bool					lost;
	// ...without proof, past the ack's history or behind a wider gap, so it
	// may have arrived.
	bool					lostUnproven;
	TArray<SnapSentEntity>	records;
	// Split across chunks by the same offsets, so a lost datagram costs exactly
	// the psprite rows it carried.
	TArray<SnapSentPSprite>	psprRecords;
	TArray<SnapSentMover>	moverRecords;
	TArray<SnapSentProps>	propRecords;
	SnapToldFreeze			freeze;		// [Kaori-Chani] bTold where it carried one
};

// One branch event waiting to go to one client, sent as blind copies and then
// dropped (clienttrack.md, Building a frame).
struct SnapPendingEvent
{
	SnapEntityState	state;		// the fields the event carries
	WORD			id;
	BYTE			type;
	BYTE			sends;		// copies transmitted so far
	unsigned int	queuedFrame;	// for the deadline: a count of DELIVERIES
	// The game tic it was observed on, which goes on the wire (9.2).
	unsigned int	queuedGameTic;
	unsigned int	sentFrame;		// frame the last copy went out on
	// A death (ComputeEventTerminal), emitted first on the terminal copies and
	// spacing.
	bool			bTerminal;
	bool			bFar;		// [Kaori-Chani] past the cull, so on the last pass
	bool			bLeaveHeld;	// [Kaori-Chani] it has held its id's leave, counted once
};

struct SnapClientState
{
	bool					active;
	bool					haveAck;
	// The newest datagram acknowledged, not the newest frame.
	unsigned int			lastAckedSeq;
	// The datagrams declared lost within 32 of lastAckedSeq (ComputeLostMaskMark).
	unsigned int			lostMask;
	// [Kaori-Chani] The game tics of those, however far back (TicsInDoubt).
	SnapTicSet				lostTics;
	// [Kaori-Chani] And what its acks say it heard, which its mirrors may not have walked yet.
	SnapAckTics				ackTics;
	// [Kaori-Chani] The last frame's game tic, as a server running late sends one for several.
	int						sentTic;

	// The sequence the next datagram to this client carries, per client, from 1
	// (sv_main.cpp ignores an ack of 0), never rewound.
	unsigned int			nextSeq;

	// What the client is known to hold as of lastAckedSeq.
	SnapEntityState* believed;		// indexed by entity id

	// What the client will hold once everything in flight arrives, the delta's
	// reference, meaningful only where present[id] is set.
	SnapEntityState* sent;
	BYTE* present;		// parallel presence flags

	// A leave sent for this id and not yet folded, nor an enter after it, so an
	// entity back in the world meanwhile is sent enters (clienttrack.md).
	BYTE* leaving;
	unsigned int* leaveFrame;
	unsigned int			believedCount;

	// The join fill: how long a joining client spends in a world still
	// populating, reported once per fill.
	unsigned int			fillStartMS;	// 0 = not filling
	bool					fillReported;

	// Groups emitted since the newest ack, re-sent even when the value matches
	// once the pending depth plus a frame has passed.
	SnapGroupMarks* unacked;
	// [MGOOOOOO] Groups a datagram lost without proof carried, whose value there the client may hold, re-sent as those are until one delivered after it carries them.
	SnapGroupMarks* doubted;

	// [Kaori-Chani] A last record to send again, all of it the client isn't known to have: on a
	// copy's capture, or once one was lost, whatever of it is still in flight.
	BYTE* endAgain;

	// Psprite state per player slot, the sent and believed pair as for
	// entities, never suppressed.
	SnapPSpriteState* psprSent;
	SnapPSpriteState* psprBelieved;
	BYTE					psprDoubted[MAXPLAYERS];	// [MGOOOOOO] as `doubted`, a player's whole row

	// [Kaori-Chani] The newest freeze record acknowledged, bTold false for a client whose guess
	// isn't known, which is then sent one whatever the level's state.
	SnapToldFreeze			freezeBelieved;

	// Mover seqs per capture slot, the same pair, 0 meaning nothing sent, which
	// no live seq is.
	WORD					moverSentSeq[SNAPMV_MAXSLOTS];
	// Property slots: what this client has been sent and what it has acked, two
	// bytes a slot, which is the whole per-client cost of the channel.
	WORD					propSentGen[SNAPPROP_MAXSLOTS];
	WORD					propBelievedGen[SNAPPROP_MAXSLOTS];
	unsigned int			propCursor;
	// Where the walk of sets to tell stopped, as the slot loop's cursor does.
	unsigned int			propTellCursor;
	WORD					moverBelievedSeq[SNAPMV_MAXSLOTS];

	// Where the capped walk resumes, or it would serve the first slots forever.
	unsigned int			moverCursor;

	// Pending branch events, oldest first, bounded by the deadline.
	TArray<SnapPendingEvent>	events;

	// Where each band's walk resumes, advanced by the entries consumed, never
	// by time.
	unsigned int bandCursor[SNAPCL_TIERS_REPORT];

	// The frame each id's enter went out, stamped as its ack folds, which the
	// sound path's grace counts from.
	WORD* enterFrame;

	TArray<SnapPendingFrame> pending;
	unsigned int			scanStart;		// rotates so no entity is starved

	// Ids the client is believed to hold, compacted when stale entries
	// outnumber the live ones.
	TArray<WORD>			believedIds;
	BYTE* listed;		// id is in believedIds already

	// Ids whose enter rode a datagram lost without proof, which the client may
	// hold, so each is sent a leave once out of the world (clienttrack.md).
	BYTE* maybe;
	TArray<WORD>			maybeIds;
	WORD* lastSentFrame;	// for the aging term (wraps harmlessly)

	// Whether this entity was culled or held at its previous classification,
	// the edge the re-entry census needs.
	BYTE * wasHeld;
	// Whether this client has been told an id's properties, so the walk tells them once
	// and the repair can ask for them again.
	BYTE *		propsTold;

	// How long since the client heard anything of it, bounding a hold, where
	// lastSentFrame is the starvation guard's clock.
	WORD* lastRefreshFrame;
	// The frame position last went out, which missile suppression ages its
	// prediction by.
	WORD* lastPosFrame;
	// [Doruk-Aksoy] The frame of the last position acknowledged, which lastPosFrame goes back to as a record is lost.
	WORD* ackedPosFrame;
	// Same clock for APPEAR: once a group can be withheld, every consumer of
	// "how stale is this" needs the group's own clock.
	WORD* lastAppearFrame;
	// [Doruk-Aksoy] The frame of the last APPEAR acknowledged, which lastAppearFrame goes back to as a record is lost.
	WORD* ackedAppearFrame;
	// [Doruk-Aksoy] features/actor-hold: the hold edge (HoldEdgeOf) that APPEAR last went out with.
	WORD* toldHoldEdge;
	// [Doruk-Aksoy] And the one of the last APPEAR acknowledged, which toldHoldEdge goes back to as a record is lost.
	WORD* ackedHoldEdge;

	// Records the previous frame held as cosmetic, sizing the refresh quota.
	unsigned int lastCosmeticCount;
	// Held records owing appearance only; sizes the TIER_ANIMREFRESH quota.
	unsigned int lastAnimrefCount;
	// This client's own clamp memory, the quota each band wanted while the ceiling cut
	// it and 0 while it did not, with the animref quota the frame actually used.
	unsigned int lastRefreshWanted;
	unsigned int lastAnimrefWanted;
	unsigned int lastAnimrefQuota;
	unsigned int			staleIds;
};

static SnapClientState g_clients[MAXPLAYERS];
static bool g_snapclInitialized = false;

void zx::netsnapshot::ServerInit()
{
	if (g_snapclInitialized)
		return;

	memset(g_clients, 0, sizeof(g_clients));
	g_snapclInitialized = true;
}

// [Kaori-Chani] Every table that starts at zero, one list for taking, clearing and freeing them.
template <typename Visit>
static void snapcl_EachZeroedTable(SnapClientState& cl, Visit visit)
{
	visit(cl.present, SNAP_MAXID);
	visit(cl.leaving, SNAP_MAXID);
	visit(cl.leaveFrame, SNAP_MAXID);
	visit(cl.endAgain, SNAP_MAXID);
	visit(cl.listed, SNAP_MAXID);
	visit(cl.maybe, SNAP_MAXID);
	visit(cl.lastSentFrame, SNAP_MAXID);
	visit(cl.lastRefreshFrame, SNAP_MAXID);
	visit(cl.lastPosFrame, SNAP_MAXID);
	visit(cl.ackedPosFrame, SNAP_MAXID);
	visit(cl.lastAppearFrame, SNAP_MAXID);
	visit(cl.ackedAppearFrame, SNAP_MAXID);
	visit(cl.toldHoldEdge, SNAP_MAXID);
	visit(cl.ackedHoldEdge, SNAP_MAXID);
	visit(cl.enterFrame, SNAP_MAXID);
	visit(cl.wasHeld, SNAP_MAXID);
	visit(cl.propsTold, SNAP_MAXID);
	visit(cl.psprSent, MAXPLAYERS);
	visit(cl.psprBelieved, MAXPLAYERS);
}

static void snapcl_ZeroTables(SnapClientState& cl)
{
	snapcl_EachZeroedTable(cl, [](auto* table, unsigned int count)
		{ memset(table, 0, count * sizeof(*table)); });
}

static void snapcl_EnsureAllocated(SnapClientState& cl)
{
	if (cl.believed == NULL)
	{
		cl.believed = new SnapEntityState[SNAP_MAXID];
		cl.sent = new SnapEntityState[SNAP_MAXID];
		cl.unacked = new SnapGroupMarks(SNAP_MAXID);
		cl.doubted = new SnapGroupMarks(SNAP_MAXID);
		snapcl_EachZeroedTable(cl, [](auto*& table, unsigned int count)
			{ table = new std::remove_reference_t<decltype(*table)>[count]; });
		snapcl_ZeroTables(cl);
		memset(cl.bandCursor, 0, sizeof(cl.bandCursor));
		cl.believedCount = 0;
		cl.fillStartMS = 0;
		cl.fillReported = false;
	}
}

// Drops everything believed of a client's world, for the resets and the forced
// re-baseline, whose caller marks what the client may still hold.
static void snapcl_ForgetWorld(SnapClientState& cl)
{
	// Stale stamps would put a fresh baseline in TIER_OVERDUE, not ENTER, enter
	// stamps have a map's lifetime (9.2), and a zero psprite is no weapon, so the
	// first capture after a forget re-sends one without a special case.
	if (cl.believed != NULL)
	{
		snapcl_ZeroTables(cl);
		cl.unacked->Clear();
		cl.doubted->Clear();
	}
	cl.maybeIds.Clear();

	// Queued events name ids that IDList::clear hands to other actors (9.2).
	cl.events.Clear();

	cl.freezeBelieved.bTold = false;

	// Zero is nothing sent, so every mover goes again, from the first slot.
	memset(cl.moverSentSeq, 0, sizeof(cl.moverSentSeq));
	memset(cl.propSentGen, 0, sizeof(cl.propSentGen));
	memset(cl.propBelievedGen, 0, sizeof(cl.propBelievedGen));
	cl.propCursor = 0;
	cl.propTellCursor = 0;
	memset(cl.moverBelievedSeq, 0, sizeof(cl.moverBelievedSeq));
	cl.moverCursor = 0;

	memset(cl.psprDoubted, 0, sizeof(cl.psprDoubted));

	cl.believedCount = 0;
	cl.believedIds.Clear();
	cl.staleIds = 0;
	cl.pending.Clear();
	cl.lostTics = SnapTicSet();
	cl.ackTics = SnapAckTics();
	cl.sentTic = 0;
	cl.haveAck = false;
}

void zx::netsnapshot::ResetClient(unsigned int client)
{
	if (client >= MAXPLAYERS)
		return;

	SnapClientState& cl = g_clients[client];
	snapcl_ForgetWorld(cl);
	cl.lastCosmeticCount = 0;
	cl.lastAnimrefCount = 0;
	cl.lastRefreshWanted = 0;
	cl.lastAnimrefWanted = 0;
	cl.lastAnimrefQuota = 0;
	cl.lastAckedSeq = 0;
	// Never rewound, since the client's high-water mark survives a map change
	// and a reconnect.
	if (cl.nextSeq == 0)
		cl.nextSeq = 1;
	cl.scanStart = 0;
	// [Kaori-Chani] A slot with no tables waits for its first build to take them.
	cl.active = (cl.believed != NULL);

	// A reconnecting client is a new join, measured again.
	cl.fillStartMS = 0;
	cl.fillReported = false;
	// [Kaori-Chani] And one that is told of no actor destroyed before it came.
	ForgetEnds(client);
}

template <typename T>
static void snapcl_FreeArray(TArray<T>& array)
{
	array.Clear();
	array.ShrinkToFit();
}

// [Kaori-Chani] A slot let go: its memory goes back and the rest resets, nextSeq kept as ever.
void zx::netsnapshot::ReleaseClient(unsigned int client)
{
	if (client >= MAXPLAYERS)
		return;

	SnapClientState& cl = g_clients[client];
	const auto freeTable = [](auto*& table, unsigned int)
	{
		delete[] table;
		table = NULL;
	};
	freeTable(cl.believed, SNAP_MAXID);
	freeTable(cl.sent, SNAP_MAXID);
	snapcl_EachZeroedTable(cl, freeTable);
	for (SnapGroupMarks** const pMarks : { &cl.unacked, &cl.doubted })
	{
		delete *pMarks;
		*pMarks = NULL;
	}
	snapcl_FreeArray(cl.pending);
	snapcl_FreeArray(cl.events);
	snapcl_FreeArray(cl.believedIds);
	snapcl_FreeArray(cl.maybeIds);
	ResetClient(client);
}

// [Kaori-Chani] How many slots hold their tables, for the report.
unsigned int zx::netsnapshot::SlotsWithTables()
{
	unsigned int held = 0;
	for (unsigned int i = 0; i < MAXPLAYERS; ++i)
	{
		if (g_clients[i].believed != NULL)
			++held;
	}
	return held;
}

bool zx::netsnapshot::Believes(unsigned int client, unsigned int id)
{
	if ((client >= MAXPLAYERS) || (id >= SNAP_MAXID))
		return false;
	const SnapClientState& cl = g_clients[client];
	return (cl.present != NULL) && (cl.present[id] != 0);
}

bool zx::netsnapshot::EnterInFlight(unsigned int client, unsigned int id)
{
	if ((client >= MAXPLAYERS) || (id >= SNAP_MAXID))
		return false;
	const SnapClientState& cl = g_clients[client];
	return (cl.pending.Size() > 0) && ComputeEnterInFlight(&cl.pending[0], cl.pending.Size(), id);
}

// Frames since this client began believing in `id`, or 0, wrapping harmlessly
// every 31 minutes.
unsigned int zx::netsnapshot::BelievedFrames(unsigned int client, unsigned int id, unsigned int nowFrame)
{
	if ((client >= MAXPLAYERS) || (id >= SNAP_MAXID))
		return 0;
	const SnapClientState& cl = g_clients[client];
	if ((cl.present == NULL) || (cl.present[id] == 0) || (cl.enterFrame == NULL))
		return 0;
	return (unsigned int)(WORD)((WORD)nowFrame - cl.enterFrame[id]);
}

// The mover table was reset (capture stopped), so no slot a client holds
// survives: nothing sent or believed, and no pending frame's rows.
void zx::netsnapshot::ForgetMovers()
{
	for (unsigned int i = 0; i < MAXPLAYERS; ++i)
	{
		SnapClientState& cl = g_clients[i];
		memset(cl.moverSentSeq, 0, sizeof(cl.moverSentSeq));
		memset(cl.propSentGen, 0, sizeof(cl.propSentGen));
		memset(cl.propBelievedGen, 0, sizeof(cl.propBelievedGen));
		// Capture stopping clears every mark (PropForget), so what was told goes with
		// them, or a re-marked id is skipped by the walk and never told again.
		if (cl.propsTold != NULL)
			memset(cl.propsTold, 0, SNAP_MAXID);
		cl.propCursor = 0;
		cl.propTellCursor = 0;
		memset(cl.moverBelievedSeq, 0, sizeof(cl.moverBelievedSeq));
		cl.moverCursor = 0;
		for (unsigned int f = 0; f < cl.pending.Size(); ++f)
		{
			cl.pending[f].moverRecords.Clear();
			cl.pending[f].propRecords.Clear();
		}
	}
}

void zx::netsnapshot::ResetAllClients()
{
	for (unsigned int i = 0; i < MAXPLAYERS; ++i)
	{
		// Only slots in use: one with no tables was reset as it was let go.
		if (g_clients[i].believed != NULL)
			ResetClient(i);
	}
}

//*****************************************************************************
//	ACKNOWLEDGEMENT

// Enters whose loss was unproven (see `maybe`): ids marked, leaves sent for
// them once out of the world, and marks a confirmed enter cleared.
static unsigned int g_maybeMarked = 0, g_maybeLeaves = 0, g_maybeClearedEnter = 0;

static void snapcl_ApplyFrame(SnapClientState& cl, const SnapPendingFrame& pf)
{
	for (unsigned int i = 0; i < pf.records.Size(); ++i)
	{
		const SnapSentEntity& rec = pf.records[i];
		if (rec.left)
		{
			if (cl.present[rec.id])
			{
				cl.present[rec.id] = 0;
				--cl.believedCount;
				++cl.staleIds;		// entry stays in believedIds until compaction
			}
			cl.unacked->Unmark(rec.id, SNAPGRP_GROUPMASK);
			cl.maybe[rec.id] = 0;
			cl.propsTold[rec.id] = 0;
			// The newest leave folds, so the marker is done (an older one's
			// must not clear a newer leave's).
			if (cl.leaving[rec.id] && (pf.frame >= cl.leaveFrame[rec.id]))
				cl.leaving[rec.id] = 0;
		}
		else
		{
			// An enter sent after the leave clears it, one sent before not.
			if (rec.entered && cl.leaving[rec.id] && (pf.frame > cl.leaveFrame[rec.id]))
				cl.leaving[rec.id] = 0;
			if (cl.present[rec.id] == 0)
			{
				cl.present[rec.id] = 1;
				if (cl.maybe[rec.id])
				{
					cl.maybe[rec.id] = 0;
					++g_maybeClearedEnter;
				}
				// The moment belief begins, which is what the sound path
				// measures its grace window from.
				cl.enterFrame[rec.id] = (WORD)pf.frame;
				++cl.believedCount;
				if (cl.listed[rec.id] == 0)
				{
					cl.listed[rec.id] = 1;
					cl.believedIds.Push(rec.id);
				}
			}
			// Only the groups written, or withheld ones would read as held.
			SnapEntityState & bel = cl.believed[rec.id];
			if (rec.entered)
				StartEnter(bel, rec.state.id, rec.state.classId);
			if ((rec.sentMask & SNAPGRP_POS) != 0)
			{
				bel.qx = rec.state.qx;
				bel.qy = rec.state.qy;
			}
			if ((rec.sentMask & SNAPGRP_POSZ) != 0)
				bel.qz = rec.state.qz;
			// [Kaori-Chani] A height alone dates a place too, here as where it is sent.
			if (CarriesPlace(rec.sentMask))
				cl.ackedPosFrame[rec.id] = (WORD)pf.frame;
			if ((rec.sentMask & SNAPGRP_ANG) != 0)
			{
				bel.qangle = rec.state.qangle;
				bel.qpitch = rec.state.qpitch;
			}
			if ((rec.sentMask & SNAPGRP_VELMISC) != 0)
			{
				bel.qvx = rec.state.qvx;
				bel.qvy = rec.state.qvy;
				bel.qvz = rec.state.qvz;
				bel.misc = rec.state.misc;
				bel.effects = rec.state.effects;
			}
			if ((rec.sentMask & SNAPGRP_APPEAR) != 0)
			{
				bel.qtics = rec.state.qtics;
				bel.qstate = rec.state.qstate;
				cl.ackedAppearFrame[rec.id] = (WORD)pf.frame;
				cl.ackedHoldEdge[rec.id] = rec.holdEdge;
			}
			if ((rec.sentMask & SNAPGRP_RENDER) != 0)
				bel.renderstate = rec.state.renderstate;
			if ((rec.sentMask & SNAPGRP_HEALTH) != 0)
				bel.health = rec.state.health;
			if ((rec.sentMask & SNAPGRP_TID) != 0)
				bel.tid = rec.state.tid;
			if ((rec.sentMask & SNAPGRP_FLAGS) != 0)
			{
				bel.flagMask = rec.state.flagMask;
				bel.flagDigest = rec.state.flagDigest;
			}
			if ((rec.sentMask & SNAPGRP_SIZE) != 0)
			{
				bel.sizeR = rec.state.sizeR;
				bel.sizeH = rec.state.sizeH;
			}
			if ((rec.sentMask & SNAPGRP_FLOORCLIP) != 0)
				bel.floorclip = rec.state.floorclip;
			if ((rec.sentMask & SNAPGRP_TARGET) != 0)
			{
				bel.target = rec.state.target;
				bel.targetGen = rec.state.targetGen;
			}
			if ((rec.sentMask & SNAPGRP_FADE) != 0)
			{
				bel.fadeKind = rec.state.fadeKind;
				bel.fadeDir = rec.state.fadeDir;
				bel.fadeTic = rec.state.fadeTic;
				bel.fadeAlpha = rec.state.fadeAlpha;
			}
			if ((rec.sentMask & SNAPGRP_FUAINDEX) != 0)
				SetFuaIndex(bel, FuaIndexOf(rec.state));
			if ((rec.sentMask & SNAPGRP_SYNCKEYS) != 0)
				CopySyncKeys(bel, rec.state);
			bel.id = rec.state.id;
			bel.classId = rec.state.classId;
		}
	}

	// Psprite rows carried by the same datagram, whole, as they are sent.
	for (unsigned int i = 0; i < pf.psprRecords.Size(); ++i)
	{
		const SnapSentPSprite & pr = pf.psprRecords[i];
		if (pr.player < MAXPLAYERS)
			cl.psprBelieved[pr.player] = pr.state;
	}

	if (pf.freeze.bTold)
		cl.freezeBelieved = pf.freeze;

	// Property rows on the generation they carried, for the same reason: the
	// slot may have changed again since this one went out.
	for (unsigned int i = 0; i < pf.propRecords.Size(); ++i)
	{
		const SnapSentProps & pr = pf.propRecords[i];
		if (pr.slot < SNAPPROP_MAXSLOTS)
			cl.propBelievedGen[pr.slot] = pr.gen;
	}

	// Mover rows likewise, on the seq the record CARRIED: the slot may have
	// transitioned since, and the live value would mark that delivered too.
	for (unsigned int i = 0; i < pf.moverRecords.Size(); ++i)
	{
		const SnapSentMover & mr = pf.moverRecords[i];
		if (mr.slot < SNAPMV_MAXSLOTS)
			cl.moverBelievedSeq[mr.slot] = mr.seq;
	}
}

// Property rows reverted by a repair, and emitted, for the stats line.
static unsigned int g_repairedProps = 0;
static unsigned int g_propsEmitted = 0, g_propsOutOfBytes = 0;
// [Kaori-Chani] The sets sent with user-variable words, the words' bytes, the most one carried,
// and the sets sent past the frame's budget as its first.
static unsigned int g_uvSetsSent = 0, g_uvLargestSent = 0, g_uvOverBudget = 0;
// [Kaori-Chani] The sets with words left unsent, their actor gone as they were written.
static unsigned int g_uvGone = 0;
static QWORD g_uvBytesSent = 0;
namespace zx { namespace netsnapshot {
unsigned int g_propsTold = 0;	// sets told to a client, needing no slot
}} // namespace zx::netsnapshot

// Frames the server sent, confirmed delivered, and confirmed LOST; the ack's
// history bits are what make loss provable.
static unsigned int g_ackFramesSeen = 0;
static unsigned int g_ackFramesLost = 0;
static unsigned int g_ackGapsWide = 0;	// gap wider than the 32-frame window
static unsigned int g_acksAhead = 0;	// naming a datagram not yet sent, ignored

unsigned int zx::netsnapshot::AcksAhead(bool reset)
{
	const unsigned int n = g_acksAhead;
	if (reset)
		g_acksAhead = 0;
	return n;
}
// Frames folded on history evidence rather than as the acked frame.
static unsigned int g_ackFoldedExtra = 0;
// Of the confirmed, those an earlier ack had seen missing: reordered, not lost.
static unsigned int g_ackFramesLate = 0;
// Bits a later ack set for a datagram already declared lost: one that arrived
// after it was, or one declared lost without proof that had arrived.
static unsigned int g_ackSetAfterLost = 0;
// Enters sent to an id still believed present, because its leave is in flight.
static unsigned int g_reentersInFlight = 0;
static unsigned int g_targetEnters = 0;
// Optimistic references walked back because their frame was proven lost.
static unsigned int g_repairedFrames = 0, g_repairedEntities = 0;
// Counted apart from entities: movers are a few records against hundreds, so
// a nonzero frame count says nothing about whether a slot was reverted.
static unsigned int g_repairedMovers = 0;

void zx::netsnapshot::RepairStats(unsigned int& frames, unsigned int& entities,
	unsigned int& movers, unsigned int& props, bool reset)
{
	frames = g_repairedFrames;
	entities = g_repairedEntities;
	movers = g_repairedMovers;
	props = g_repairedProps;
	if (reset)
	{
		g_repairedFrames = g_repairedEntities = g_repairedMovers = 0;
		g_repairedProps = 0;
	}
}

void zx::netsnapshot::PropsTellAgain(WORD netID)
{
	for (unsigned int i = 0; i < MAXPLAYERS; ++i)
		if (g_clients[i].propsTold != NULL)
			g_clients[i].propsTold[netID] = 0;
}

void zx::netsnapshot::PropWalkStats(unsigned int & sent, unsigned int & cutByBudget,
	bool reset)
{
	sent = g_propsEmitted;
	cutByBudget = g_propsOutOfBytes;
	if (reset)
		g_propsEmitted = g_propsOutOfBytes = 0;
}

void zx::netsnapshot::UserWordStats(unsigned int & sets, QWORD & bytes, unsigned int & largest,
	unsigned int & overBudget, unsigned int & gone, bool reset)
{
	sets = g_uvSetsSent;
	bytes = g_uvBytesSent;
	largest = g_uvLargestSent;
	overBudget = g_uvOverBudget;
	gone = g_uvGone;
	if (reset)
	{
		g_uvSetsSent = g_uvLargestSent = g_uvOverBudget = g_uvGone = 0;
		g_uvBytesSent = 0;
	}
}

void zx::netsnapshot::MaybeStats(unsigned int& marked, unsigned int& leaves,
	unsigned int& clearedEnter, bool reset)
{
	marked = g_maybeMarked;
	leaves = g_maybeLeaves;
	clearedEnter = g_maybeClearedEnter;
	if (reset)
		g_maybeMarked = g_maybeLeaves = g_maybeClearedEnter = 0;
}

void zx::netsnapshot::AckLossStats(unsigned int& seen, unsigned int& lost, unsigned int& wide,
	unsigned int& folded, unsigned int& late, unsigned int& setAfterLost, bool reset)
{
	seen = g_ackFramesSeen;
	lost = g_ackFramesLost;
	wide = g_ackGapsWide;
	folded = g_ackFoldedExtra;
	late = g_ackFramesLate;
	setAfterLost = g_ackSetAfterLost;
	if (reset)
		g_ackFramesSeen = g_ackFramesLost = g_ackGapsWide = g_ackFoldedExtra
			= g_ackFramesLate = g_ackSetAfterLost = 0;
}

// Enters forced by a leave in flight, and `onPresent`, the leave markers on ids
// still believed present now, over every client (not a window total).
void zx::netsnapshot::PresenceStats(unsigned int& reenters, unsigned int& onPresent, bool reset)
{
	reenters = g_reentersInFlight;
	onPresent = 0;
	for (unsigned int c = 0; c < MAXPLAYERS; ++c)
	{
		const SnapClientState& cl = g_clients[c];
		if ((cl.active == false) || (cl.leaving == NULL))
			continue;
		for (unsigned int i = 0; i < cl.believedIds.Size(); ++i)
		{
			const WORD id = cl.believedIds[i];
			if (cl.present[id] && cl.leaving[id])
				++onPresent;
		}
	}
	if (reset)
		g_reentersInFlight = 0;
}

void zx::netsnapshot::PresenceLog(unsigned int client, unsigned int frame)
{
	if (client >= MAXPLAYERS)
		return;
	const SnapClientState& cl = g_clients[client];
	if ((cl.active == false) || (cl.present == NULL) || (cl.leaving == NULL)
		|| (cl.maybe == NULL))
		return;

	static TArray<BYTE> s_seen;
	if (s_seen.Size() != SNAP_MAXID)
		s_seen.Resize(SNAP_MAXID);
	memset(&s_seen[0], 0, SNAP_MAXID);
	TArray<WORD> ids;
	for (unsigned int k = 0; k < cl.believedIds.Size(); ++k)
	{
		const WORD id = cl.believedIds[k];
		if ((cl.present[id] || cl.leaving[id]) && (s_seen[id] == 0))
		{
			s_seen[id] = 1;
			ids.Push(id);
		}
	}
	for (unsigned int k = 0; k < cl.maybeIds.Size(); ++k)
	{
		const WORD id = cl.maybeIds[k];
		if ((cl.maybe[id] || cl.leaving[id]) && (s_seen[id] == 0))
		{
			s_seen[id] = 1;
			ids.Push(id);
		}
	}
	for (unsigned int p = 0; p < cl.pending.Size(); ++p)
	{
		const SnapPendingFrame& pf = cl.pending[p];
		for (unsigned int r = 0; r < pf.records.Size(); ++r)
		{
			const WORD id = pf.records[r].id;
			if (pf.records[r].entered && (s_seen[id] == 0))
			{
				s_seen[id] = 1;
				ids.Push(id);
			}
		}
	}

	FILE* f = fopen(SnapFilePath("snappresence-sv.txt").GetChars(), "a");
	if (f == NULL)
		return;
	fprintf(f, "sv %u %u %u", frame, client, ids.Size());
	for (unsigned int k = 0; k < ids.Size(); ++k)
		fprintf(f, " %u", (unsigned int)ids[k]);
	fprintf(f, "\n");
	fclose(f);
}

void zx::netsnapshot::TargetStats(unsigned int& enters, bool reset)
{
	enters = g_targetEnters;
	if (reset)
		g_targetEnters = 0;
}

// Ids and players repaired by the ack being processed, so their references
// can be rebuilt; cleared by the rebuild.
static BYTE g_repairMark[SNAP_MAXID];
static TArray<WORD> g_repairIds;
static bool g_repairPlayer[MAXPLAYERS];

// After a repair, rebuilds each repaired entity's `sent` as `believed` with
// every record still in flight merged over in order, and each repaired
// psprite's as its newest in flight, else `psprBelieved`.
static void snapcl_RebuildRepaired(SnapClientState& cl, unsigned int firstInFlight)
{
	for (unsigned int f = firstInFlight; f < cl.pending.Size(); ++f)
	{
		const SnapPendingFrame& pf = cl.pending[f];
		for (unsigned int r = 0; r < pf.records.Size(); ++r)
		{
			const SnapSentEntity& rec = pf.records[r];
			if (rec.left || (g_repairMark[rec.id] == 0))
				continue;
			MergeGroups(cl.sent[rec.id], ServerMapFrame(), rec.state, rec.sentMask);
			if (CarriesPlace(rec.sentMask))
				cl.lastPosFrame[rec.id] = (WORD)pf.frame;
			if ((rec.sentMask & SNAPGRP_APPEAR) != 0)
			{
				cl.lastAppearFrame[rec.id] = (WORD)pf.frame;
				cl.toldHoldEdge[rec.id] = rec.holdEdge;
			}
		}
		for (unsigned int r = 0; r < pf.psprRecords.Size(); ++r)
		{
			const SnapSentPSprite& prec = pf.psprRecords[r];
			if ((prec.player < MAXPLAYERS) && g_repairPlayer[prec.player])
				cl.psprSent[prec.player] = prec.state;
		}
	}

	for (unsigned int i = 0; i < g_repairIds.Size(); ++i)
		g_repairMark[g_repairIds[i]] = 0;
	g_repairIds.Clear();
	memset(g_repairPlayer, 0, sizeof(g_repairPlayer));
}

// The reference check after every ack (clienttrack.md): each client's `sent`
// against `believed` with the records in flight merged over.
CVAR(Bool, fua_snap_debug_refcheck, false, CVAR_NOSETBYACS | CVAR_FUA_DEV_MODE)
static unsigned int g_refInFlight = 0, g_refInFlightDiffer = 0;
static unsigned int g_refAtRest = 0, g_refAtRestDiffer = 0;
static unsigned int g_refPsprites = 0, g_refPspritesDiffer = 0;
static WORD g_refSlot[SNAP_MAXID];			// 1 + index into g_refExpect, 0 none
// [Doruk-Aksoy] What `sent` should read for an id, with the frames its position and APPEAR went out with and the APPEAR's hold count.
namespace {
struct SnapReference
{
	SnapEntityState	state;
	WORD			posFrame;
	WORD			appearFrame;
	WORD			holdEdge;
};
}
static TArray<SnapReference> g_refExpect;
static TArray<WORD> g_refIds;

void zx::netsnapshot::ReferenceCheckStats(unsigned int& inFlight, unsigned int& inFlightDiffer,
	unsigned int& atRest, unsigned int& atRestDiffer, unsigned int& psprites,
	unsigned int& pspritesDiffer, bool reset)
{
	inFlight = g_refInFlight;
	inFlightDiffer = g_refInFlightDiffer;
	atRest = g_refAtRest;
	atRestDiffer = g_refAtRestDiffer;
	psprites = g_refPsprites;
	pspritesDiffer = g_refPspritesDiffer;
	if (reset)
	{
		g_refInFlight = g_refInFlightDiffer = g_refAtRest = g_refAtRestDiffer = 0;
		g_refPsprites = g_refPspritesDiffer = 0;
	}
}

// Whether two states read the same to the checksum: its fields, pitch as the
// wire carries it and misc without the checksum's own bits.
static bool snapcl_SameHeld(const SnapEntityState& a, const SnapEntityState& b)
{
	return (a.qx == b.qx) && (a.qy == b.qy) && (a.qz == b.qz) && (a.qangle == b.qangle)
		&& (WirePitch(a.qpitch) == WirePitch(b.qpitch))
		&& (a.qvx == b.qvx) && (a.qvy == b.qvy) && (a.qvz == b.qvz)
		&& (a.qstate == b.qstate) && (a.renderstate == b.renderstate)
		&& (a.effects == b.effects)
		&& ((a.misc & SNAP_MISC_CHECKED) == (b.misc & SNAP_MISC_CHECKED));
}

static SnapReference snapcl_BelievedReference(const SnapClientState& cl, WORD id)
{
	return { cl.believed[id], cl.ackedPosFrame[id], cl.ackedAppearFrame[id], cl.ackedHoldEdge[id] };
}

static bool snapcl_SameReference(const SnapClientState& cl, WORD id, const SnapReference& want)
{
	return snapcl_SameHeld(cl.sent[id], want.state) && (cl.lastPosFrame[id] == want.posFrame)
		&& (cl.lastAppearFrame[id] == want.appearFrame) && (cl.toldHoldEdge[id] == want.holdEdge);
}

static void snapcl_CheckReferences(const SnapClientState& cl)
{
	// In flight: `believed` with every pending record merged over in order,
	// the leave tombstones aside.
	for (unsigned int f = 0; f < cl.pending.Size(); ++f)
	{
		const SnapPendingFrame& pf = cl.pending[f];
		for (unsigned int r = 0; r < pf.records.Size(); ++r)
		{
			const SnapSentEntity& rec = pf.records[r];
			if (rec.left)
				continue;
			if (g_refSlot[rec.id] == 0)
			{
				g_refExpect.Push(snapcl_BelievedReference(cl, rec.id));
				g_refIds.Push(rec.id);
				g_refSlot[rec.id] = (WORD)g_refExpect.Size();
			}
			SnapReference& want = g_refExpect[g_refSlot[rec.id] - 1];
			MergeGroups(want.state, ServerMapFrame(), rec.state, rec.sentMask);
			if (CarriesPlace(rec.sentMask))
				want.posFrame = (WORD)pf.frame;
			if ((rec.sentMask & SNAPGRP_APPEAR) != 0)
			{
				want.appearFrame = (WORD)pf.frame;
				want.holdEdge = rec.holdEdge;
			}
		}
	}
	for (unsigned int i = 0; i < g_refIds.Size(); ++i)
	{
		++g_refInFlight;
		if (snapcl_SameReference(cl, g_refIds[i], g_refExpect[i]) == false)
			++g_refInFlightDiffer;
	}

	// At rest: present with nothing in flight, so `sent` is `believed`.
	for (unsigned int i = 0; i < cl.believedIds.Size(); ++i)
	{
		const WORD id = cl.believedIds[i];
		if ((cl.present[id] == 0) || (g_refSlot[id] != 0))
			continue;
		++g_refAtRest;
		if (snapcl_SameReference(cl, id, snapcl_BelievedReference(cl, id)) == false)
			++g_refAtRestDiffer;
	}

	for (unsigned int i = 0; i < g_refIds.Size(); ++i)
		g_refSlot[g_refIds[i]] = 0;
	g_refIds.Clear();
	g_refExpect.Clear();

	// Psprites: the newest record in flight, else `psprBelieved`.
	if ((cl.psprSent == NULL) || (cl.psprBelieved == NULL))
		return;
	for (unsigned int pl = 0; pl < MAXPLAYERS; ++pl)
	{
		const SnapPSpriteState* pWant = &cl.psprBelieved[pl];
		for (unsigned int f = 0; f < cl.pending.Size(); ++f)
		{
			const SnapPendingFrame& pf = cl.pending[f];
			for (unsigned int r = 0; r < pf.psprRecords.Size(); ++r)
			{
				if (pf.psprRecords[r].player == pl)
					pWant = &pf.psprRecords[r].state;
			}
		}
		// The fields the psprite's dirty test compares.
		++g_refPsprites;
		if (PSpriteMoved(*pWant, cl.psprSent[pl]))
			++g_refPspritesDiffer;
	}
}

// [MGOOOOOO] What a datagram the client got leaves of the doubts older ones made: none of a group it carried, nor of any of an entity it entered or left.
static void snapcl_SettleDoubts(SnapClientState& cl, const SnapPendingFrame& pf)
{
	for (unsigned int r = 0; (r < pf.records.Size()) && cl.doubted->Any(); ++r)
	{
		const SnapSentEntity& rec = pf.records[r];
		cl.doubted->Unmark(rec.id, (rec.entered || rec.left) ? (DWORD)SNAPGRP_GROUPMASK : rec.sentMask);
	}
	for (unsigned int r = 0; r < pf.psprRecords.Size(); ++r)
		if (pf.psprRecords[r].player < MAXPLAYERS)
			cl.psprDoubted[pf.psprRecords[r].player] = 0;
}

void zx::netsnapshot::OnAck(unsigned int client, unsigned int seq, unsigned int history)
{
	if (client >= MAXPLAYERS)
		return;

	SnapClientState& cl = g_clients[client];
	if (cl.active == false)
		return;

	// An older ack carries less than one already processed, and one ahead of
	// what was sent would make every true ack stale (ComputeAckRead).
	const SnapAckRead rd = ComputeAckRead(cl.haveAck, cl.lastAckedSeq, seq, cl.nextSeq);
	if (rd.bAhead)
		++g_acksAhead;
	if (rd.bStale || rd.bAhead)
		return;

	if (rd.bWide)
		++g_ackGapsWide;

	// A bit set for a datagram already declared lost, counted once.
	cl.lostMask = ComputeLostMaskAdvance(cl.lostMask, cl.haveAck, cl.lastAckedSeq, seq);
	g_ackSetAfterLost += ComputeSetAfterLost(cl.lostMask, history);
	cl.lostMask &= ~history;

	const bool canReadBits = rd.bCanReadBits;

	// Resolves pending datagrams in sequence order, stopping at the first one
	// that may only be late (clienttrack.md, The model).
	unsigned int resolved = 0;
	unsigned int newestFolded = 0;
	bool haveFolded = false;
	for (unsigned int i = 0; i < cl.pending.Size(); ++i)
	{
		SnapPendingFrame& pf = cl.pending[i];
		const int verdict = ComputeAckVerdict(seq, history, canReadBits, pf.seq);
		if (verdict == SNAP_ACK_AHEAD)
			break;

		if (verdict == SNAP_ACK_DELIVERED)
		{
			snapcl_ApplyFrame(cl, pf);
			ComputeAckTicAdd(cl.ackTics, gametic, pf.gameTic);
			++g_ackFramesSeen;
			if (pf.seq != seq)
				++g_ackFoldedExtra;
			if (pf.sawUnknown)
				++g_ackFramesLate;
			newestFolded = i;
			haveFolded = true;
		}
		else if (verdict == SNAP_ACK_WAIT)
		{
			pf.sawUnknown = true;
			break;
		}
		else
		{
			pf.lost = true;
			pf.lostUnproven = (verdict == SNAP_ACK_LOST_UNPROVEN);
			cl.lostMask = ComputeLostMaskMark(cl.lostMask, seq, pf.seq);
			ComputeTicSpanAdd(cl.lostTics, pf.afterTic, pf.gameTic);
			++g_ackFramesSeen;
			++g_ackFramesLost;
		}
		++resolved;
	}

	// Repair: each entity a lost datagram carried reverts whole to `believed`,
	// then is rebuilt over what is still in flight.
	bool bRepaired = false;
	for (unsigned int i = 0; i < resolved; ++i)
	{
		const SnapPendingFrame& pf = cl.pending[i];
		if (pf.lost == false)
		{
			snapcl_SettleDoubts(cl, pf);
			continue;
		}
		for (unsigned int r = 0; r < pf.records.Size(); ++r)
		{
			const WORD id = pf.records[r].id;
			if (pf.lostUnproven && cl.present[id] && (pf.records[r].left == false))
				cl.doubted->Mark(id, pf.records[r].entered ? (DWORD)SNAPGRP_GROUPMASK : pf.records[r].sentMask);
			cl.sent[id] = cl.believed[id];
			cl.lastPosFrame[id] = cl.ackedPosFrame[id];
			cl.lastAppearFrame[id] = cl.ackedAppearFrame[id];
			cl.toldHoldEdge[id] = cl.ackedHoldEdge[id];
			// [Kaori-Chani] A last record's copies in flight would hide its loss from the diff.
			if ((pf.records[r].left == false)
				&& RecordEnds(id <= MAXPLAYERS, pf.records[r].state.misc))
				cl.endAgain[id] = 1;
			++g_repairedEntities;
			if (g_repairMark[id] == 0)
			{
				g_repairMark[id] = 1;
				g_repairIds.Push(id);
			}
			bRepaired = true;
			// An enter that may have arrived, for an id not believed present.
			if (pf.lostUnproven && pf.records[r].entered && (cl.present[id] == 0)
				&& (cl.maybe[id] == 0))
			{
				cl.maybe[id] = 1;
				cl.maybeIds.Push(id);
				++g_maybeMarked;
			}
		}
		// Same reversion for psprites, or the next diff would be taken against a
		// state the client was never told.
		for (unsigned int r = 0; r < pf.psprRecords.Size(); ++r)
		{
			const WORD pl = pf.psprRecords[r].player;
			if (pl < MAXPLAYERS)
			{
				cl.psprSent[pl] = cl.psprBelieved[pl];
				cl.psprDoubted[pl] |= pf.lostUnproven ? 1 : 0;
				g_repairPlayer[pl] = true;
				bRepaired = true;
			}
		}
		// Properties too, the reverted generation re-sending the set next frame.
		for (unsigned int r = 0; r < pf.propRecords.Size(); ++r)
		{
			const WORD sl = pf.propRecords[r].slot;
			if (sl < SNAPPROP_MAXSLOTS)
			{
				cl.propSentGen[sl] = cl.propBelievedGen[sl];
				++g_repairedProps;
			}
			else
			{
				// A told set holds no generation to revert, so the walk tells it again.
				cl.propsTold[pf.propRecords[r].id] = 0;
				++g_repairedProps;
			}
		}
		// Movers too, the reverted seq re-sending the whole body next frame.
		for (unsigned int r = 0; r < pf.moverRecords.Size(); ++r)
		{
			const WORD sl = pf.moverRecords[r].slot;
			if (sl < SNAPMV_MAXSLOTS)
			{
				cl.moverSentSeq[sl] = cl.moverBelievedSeq[sl];
				++g_repairedMovers;
			}
		}
		++g_repairedFrames;
	}
	if (bRepaired)
		snapcl_RebuildRepaired(cl, resolved);

	// Cleared, not rebuilt, since `sent` describes what is in flight.
	cl.unacked->Clear();

	if (resolved > 0)
	{
		TArray<SnapPendingFrame> remaining;
		for (unsigned int i = resolved; i < cl.pending.Size(); ++i)
			remaining.Push(cl.pending[i]);
		cl.pending = remaining;
	}

	cl.haveAck = true;
	cl.lastAckedSeq = seq;
	if (fua_snap_debug_refcheck)
		snapcl_CheckReferences(cl);
}

//*****************************************************************************
//	PRIORITY SCORING (design doc section 5.2)
//
// The bands, their constants and the classifier are interest_compute's;
// this file reads the settings and the view, counts and drains.

// The interest cull's distance, past which an entity is demoted, never omitted.
EXTERN_CVAR(Int, fua_snap_cull_dist)
EXTERN_CVAR(Int, fua_snap_cull_fov)

// 0 all enters to ENTER, 1 always distance-graded, 2 graded only in the fill.
EXTERN_CVAR(Int, fua_snap_entergrade)

// Missile priority, split from the interest cull; see the cvar definitions in
// capture.cpp.
EXTERN_CVAR(Int, fua_snap_missile_dist)
EXTERN_CVAR(Int, fua_snap_bandreserve)

// Terminal promotion takes any flagged record carrying APPEAR, position too.

// The error in map units the server lets the client's own extrapolation of a
// ballistic missile reach before its position is sent (0: off).
CVAR(Int, fua_snap_missile_predict, 16, CVAR_NOSETBYACS)

// Server-side appearance suppression, a toggle for A/B runs.
CVAR(Bool, fua_snap_appear_predict, true, CVAR_NOSETBYACS)

// Honours the control group, off only to price what it costs.
CVAR(Bool, fua_snap_appear_exempt, true, CVAR_NOSETBYACS)

// Counted at the decision, the complete population, unlike arriving records.
static unsigned int g_apHeld[SNAPCL_APOP_COUNT] = { 0 };		// withheld
static unsigned int g_apDiverged[SNAPCL_APOP_COUNT] = { 0 };	// landed elsewhere
static unsigned int g_apUnwalkable[SNAPCL_APOP_COUNT] = { 0 };	// no route

// Names live beside the counters and the report derives its columns from them,
// so a population added here cannot be silently dropped from the line.
const char * const SNAPCL_AppearPopNames[] = { "player", "other" };

typedef char snapcl_assert_apopnames[
	(sizeof(SNAPCL_AppearPopNames) / sizeof(SNAPCL_AppearPopNames[0])
		== SNAPCL_APOP_COUNT) ? 1 : -1];

// Reserved ids are playernum + 1 (3.1), so this is a comparison rather than a
// lookup and cannot be wrong about which entity it is counting.
static inline unsigned int snapcl_AppearPop(unsigned int id)
{
	return ((id > 0) && (id <= (unsigned int)MAXPLAYERS))
		? (unsigned int)SNAPCL_APOP_PLAYER : (unsigned int)SNAPCL_APOP_OTHER;
}

// Suppression outcomes, held and sent apart, the two halves of the tolerance.
static unsigned int g_predHeld = 0;		// POS withheld
static unsigned int g_predSent = 0;		// error crossed the tolerance
static unsigned int g_predExpired = 0;	// past SNAP_BALLISTIC_MAX_TICS
static unsigned int g_predWorst = 0;	// worst error withheld, map units
// The gravity class (design doc 5.2).
static unsigned int g_lawHeld = 0, g_lawSentPos = 0, g_lawSentVel = 0, g_lawExpired = 0, g_lawWorst = 0;

// cos(fua_snap_cull_fov / 2) cached for the cull, -1 or below for no cone.
double g_cullHalfCos = -1.0;
void zx::netsnapshot::UpdateCullFov(int fovDegrees)
{
	if (fovDegrees >= 360)
	{
		g_cullHalfCos = -1.0;			// never out-of-view by angle
		return;
	}
	if (fovDegrees < 1)
		fovDegrees = 1;
	const double half = (double)fovDegrees * 0.5 * (3.14159265358979 / 180.0);
	g_cullHalfCos = cos(half);
}

// The appearance refresh interval in tics, as SNAPCL_AGE_COSMETIC is for
// position, clamped above 0, which the quota divides by.
CUSTOM_CVAR(Int, fua_snap_animref_interval, TICRATE * 33 / 10, CVAR_NOSETBYACS)
{
	if (self < 1)
		self = 1;
}

// The ceiling on the refresh pass's cost, as a divisor of the budget, binding
// only on a large held set.
#define SNAPCL_REFRESH_CAP_DIV		2

static unsigned int g_lastTierCount[SNAPCL_TIERS];
// Entities ranked into each band, against g_lastTierCount's records sent.
static unsigned int g_lastTierSize[SNAPCL_TIERS];
// The reserve's accounting: bands stopped by their ceiling (`capped`) and
// those that ran out of entities first (`drained`).
static unsigned int g_lastReserveAllowed = 0, g_lastReserveSpent = 0;
static unsigned int g_lastReserveCapped = 0, g_lastReserveDrained = 0;
static unsigned int g_lastDeferred = 0;
static unsigned int g_lastForced = 0;
static unsigned int g_lastFresh = 0;
static unsigned int g_lastResend = 0;
static unsigned int g_lastResendBytes = 0;

// Forced re-baselines this window, a client SNAPCL_MAX_PENDING frames behind.
static unsigned int g_rebaselines = 0;

// Contested-set counts by distance ring and in front, summed over a stats
// window; GetCensus reports them.
static unsigned int g_censusByDist[SNAPCL_DIST_BUCKETS] = { 0 };
static unsigned int g_censusFrontByDist[SNAPCL_DIST_BUCKETS] = { 0 };
static unsigned int g_censusContested = 0;
static unsigned int g_censusFront = 0;
static unsigned int g_lastCosmetic = 0;

// Records carrying SNAPPRI_TERMINAL, and what became of the cosmetic
// exemption's claim on them.
static unsigned int g_terminalSeen = 0;
static unsigned int g_terminalPromoted = 0;	// classified into TIER_ENTER
static unsigned int g_terminalCapped = 0;	// wanted promotion, hit the ceiling
static unsigned int g_terminalEmitted = 0;	// actually written to a packet

// Reset per frame; the ceiling is a per-frame record count.
static unsigned int g_terminalThisFrame = 0;

// Records for entities serviceable again after a hold, by lastRefreshFrame's
// silence, which the guard cannot see.
static unsigned int g_reentrySeen = 0;
// Buckets span seconds: a held entity sits on a multi-second clock, so it
// cannot return having been silent for much less than one.
static unsigned int g_reentryHist[5] = { 0, 0, 0, 0, 0 };	// <35, <105, <210, <420, 420+ tics

// What the contested set owes, by group and by wait, position owed being the
// real queue.
static unsigned int g_owedByGroup[SNAP_GROUP_COUNT] = { 0 };
static unsigned int g_owedStale[4] = { 0, 0, 0, 0 };
static unsigned int g_owedPosStale[4] = { 0, 0, 0, 0 };
static unsigned int g_owedTotal = 0;

void zx::netsnapshot::OwedStats(unsigned int* byGroup, unsigned int* stale, unsigned int* posStale, unsigned int& total, bool reset)
{
	for (unsigned int i = 0; i < SNAP_GROUP_COUNT; ++i)
		byGroup[i] = g_owedByGroup[i];

	for (unsigned int i = 0; i < 4; ++i)
	{
		stale[i] = g_owedStale[i];
		posStale[i] = g_owedPosStale[i];
	}
	total = g_owedTotal;
	if (reset)
	{
		memset(g_owedByGroup, 0, sizeof(g_owedByGroup));
		memset(g_owedStale, 0, sizeof(g_owedStale));
		memset(g_owedPosStale, 0, sizeof(g_owedPosStale));
		g_owedTotal = 0;
	}
}

// Records classified into each band and how many carried POS.
static unsigned int g_bandRecs[SNAPCL_TIERS_REPORT] = { 0 };
static unsigned int g_bandPos[SNAPCL_TIERS_REPORT] = { 0 };

// One record's band from interest_compute, with the settings in force,
// and the terminal counts it returns.
static unsigned int snapcl_Tier(const SnapEntityState& e, BYTE pri, DWORD mask,
	const SnapViewSet& views, unsigned int age,
	unsigned int refreshAge, bool& forced, bool& cosmetic, bool& culled,
	unsigned int& distBucket, bool& inFront, bool fillMode, bool transition)
{
	SnapTierIn in;
	in.qx = e.qx;
	in.qy = e.qy;
	in.pri = pri;
	in.mask = mask;
	in.bView = (views.count > 0);
	// [Kaori-Chani] Ranked from the view point that suits it best, and an enter, which no facing
	// or cull holds back, from the nearest.
	const long long x = PosToUnits(e.qx), y = PosToUnits(e.qy);
	unsigned int best = 0;
	long long distSq = 0;
	if (views.count > 1)
		best = ((mask & SNAPGRP_ENTER) != 0)
			? ComputeNearestView(views.view, views.count, x, y, distSq)
			: ComputeBestView(views.view, views.count, x, y, fua_snap_cull_dist, g_cullHalfCos);
	const SnapView& view = views.view[best];
	in.viewX = view.ux;
	in.viewY = view.uy;
	in.viewCos = view.cosA;
	in.viewSin = view.sinA;
	in.nearest = view.nearest;
	in.eyeX = views.view[0].ux;
	in.eyeY = views.view[0].uy;
	in.age = age;
	in.refreshAge = refreshAge;
	in.bFillMode = fillMode;
	in.bTransition = transition;
	in.enterGrade = fua_snap_entergrade;
	in.missileDist = fua_snap_missile_dist;
	in.cullDist = fua_snap_cull_dist;
	in.cullHalfCos = g_cullHalfCos;
	in.terminalThisFrame = g_terminalThisFrame;
	SnapTierOut out;
	const unsigned int tier = ComputeTier(in, out);
	if (out.terminal != SNAP_TERMINAL_NONE)
		++g_terminalSeen;
	if (out.terminal == SNAP_TERMINAL_PROMOTED)
	{
		++g_terminalThisFrame;
		++g_terminalPromoted;
	}
	else if (out.terminal == SNAP_TERMINAL_CAPPED)
		++g_terminalCapped;
	forced = out.bForced;
	cosmetic = out.bCosmetic;
	culled = out.bCulled;
	distBucket = out.distBucket;
	inFront = out.bInFront;
	return tier;
}

unsigned int zx::netsnapshot::LastTierCount(unsigned int tier)
{
	return (tier < SNAPCL_TIERS) ? g_lastTierCount[tier] : 0;
}

unsigned int zx::netsnapshot::LastTierSize(unsigned int tier)
{
	return (tier < SNAPCL_TIERS) ? g_lastTierSize[tier] : 0;
}

unsigned int zx::netsnapshot::LastReserveAllowed()	{ return g_lastReserveAllowed; }
unsigned int zx::netsnapshot::LastReserveSpent()		{ return g_lastReserveSpent; }
unsigned int zx::netsnapshot::LastReserveCapped()		{ return g_lastReserveCapped; }
unsigned int zx::netsnapshot::LastReserveDrained()	{ return g_lastReserveDrained; }

void zx::netsnapshot::AnimrefQuota(unsigned int& quota, unsigned int& wanted,
	unsigned int& population, unsigned int& client)
{
	// The worst client, since the quota rises with the population: that client has both
	// the longest interval and the clamp, where mixing clients described neither.
	quota = wanted = population = 0;
	client = MAXPLAYERS;
	for (unsigned int i = 0; i < MAXPLAYERS; ++i)
	{
		const SnapClientState& cl = g_clients[i];
		if ((cl.active == false)
			|| ((client < MAXPLAYERS) && (cl.lastAnimrefCount <= population)))
			continue;
		quota = cl.lastAnimrefQuota;
		wanted = cl.lastAnimrefWanted;
		population = cl.lastAnimrefCount;
		client = i;
	}
}

unsigned int zx::netsnapshot::LastDeferred()
{
	return g_lastDeferred;
}

unsigned int zx::netsnapshot::LastFresh()
{
	return g_lastFresh;
}

unsigned int zx::netsnapshot::LastResend()
{
	return g_lastResend;
}

unsigned int zx::netsnapshot::LastResendBytes()
{
	return g_lastResendBytes;
}

unsigned int zx::netsnapshot::LastForced()
{
	return g_lastForced;
}

void zx::netsnapshot::TerminalStats(unsigned int& seen, unsigned int& promoted,
	unsigned int& capped, unsigned int& emitted, bool reset)
{
	seen = g_terminalSeen;
	promoted = g_terminalPromoted;
	capped = g_terminalCapped;
	emitted = g_terminalEmitted;

	if (reset)
		g_terminalSeen = g_terminalPromoted = g_terminalCapped = g_terminalEmitted = 0;
}

void zx::netsnapshot::BandComposition(unsigned int* recs, unsigned int* pos, bool reset)
{
	for (unsigned int t = 0; t < SNAPCL_TIERS_REPORT; ++t)
	{
		recs[t] = g_bandRecs[t];
		pos[t] = g_bandPos[t];
	}
	if (reset)
	{
		memset(g_bandRecs, 0, sizeof(g_bandRecs));
		memset(g_bandPos, 0, sizeof(g_bandPos));
	}
}

void zx::netsnapshot::ReentryStats(unsigned int& seen, unsigned int* hist, bool reset)
{
	seen = g_reentrySeen;
	for (unsigned int i = 0; i < 5; ++i)
		hist[i] = g_reentryHist[i];

	if (reset)
	{
		g_reentrySeen = 0;
		memset(g_reentryHist, 0, sizeof(g_reentryHist));
	}
}

void zx::netsnapshot::AppearStats(unsigned int * held, unsigned int * diverged,
	unsigned int * unwalkable, bool reset)
{
	for (unsigned int i = 0; i < SNAPCL_APOP_COUNT; ++i)
	{
		held[i] = g_apHeld[i];
		diverged[i] = g_apDiverged[i];
		unwalkable[i] = g_apUnwalkable[i];
	}
	if (reset)
	{
		memset(g_apHeld, 0, sizeof(g_apHeld));
		memset(g_apDiverged, 0, sizeof(g_apDiverged));
		memset(g_apUnwalkable, 0, sizeof(g_apUnwalkable));
	}
}

void zx::netsnapshot::PredictStats(unsigned int& held, unsigned int& sent,
	unsigned int& expired, unsigned int& worst, bool reset)
{
	held = g_predHeld;
	sent = g_predSent;
	expired = g_predExpired;
	worst = g_predWorst;
	if (reset)
		g_predHeld = g_predSent = g_predExpired = g_predWorst = 0;
}

void zx::netsnapshot::ServerLawStats(unsigned int& held, unsigned int& sentPos, unsigned int& sentVel,
	unsigned int& expired, unsigned int& worst, bool reset)
{
	held = g_lawHeld;
	sentPos = g_lawSentPos;
	sentVel = g_lawSentVel;
	expired = g_lawExpired;
	worst = g_lawWorst;
	if (reset)
		g_lawHeld = g_lawSentPos = g_lawSentVel = g_lawExpired = g_lawWorst = 0;
}

unsigned int zx::netsnapshot::LastCosmetic()
{
	return g_lastCosmetic;
}

//*****************************************************************************
//	DELTA CONSTRUCTION

//*****************************************************************************
//	BRANCH EVENTS

// [Kaori-Chani] Events take SNAPCL_EVENT_COPIES blind copies on consecutive frames and deaths
// SNAPCL_EVENT_TERMINAL_COPIES spaced apart, since a burst drops consecutive frames together.

// The share of a frame's budget the missile band may take, so a plasma burst
// cannot starve every monster (`bands capped` on the reserve line).
CVAR(Int, fua_snap_missile_share, 20, CVAR_ARCHIVE | CVAR_NOSETBYACS)

// Records a frame the refresh band may take (0: no cap), past which its
// interval stretches rather than the near bands losing records.
CVAR(Int, fua_snap_refresh_max, 40, CVAR_NOSETBYACS)

// Kept apart: an event that never got budget is a different failure from one
// sent and lost, and only the first says the share is too small.
static unsigned int g_evQueued = 0;		// accepted into a client's queue
static unsigned int g_evSent = 0;		// first transmission
static unsigned int g_evRetried = 0;	// any copy after the first
static unsigned int g_evExpUnsent = 0;	// deadline hit having NEVER been sent
static unsigned int g_evExpUnacked = 0;	// sent at least once, then expired
static unsigned int g_evDroppedFull = 0;	// queue cap hit
// Events replaced in the queue before any copy was sent.
static unsigned int g_evSupUnsent = 0;	// replaced before any copy went out
static unsigned int g_evSupSent = 0;	// replaced after delivery - not a loss
static unsigned int g_evBytes = 0;		// bytes actually spent on events

// Why the emit loop passed over an event, per visit rather than per event.
static unsigned int g_evSkipDone = 0;	// all copies already out
static unsigned int g_evSkipSameFrame = 0;	// one copy per frame rule
static unsigned int g_evSkipShare = 0;	// share exhausted: the real "too small"
static unsigned int g_evVisits = 0;		// loop iterations, to size the rest

// Terminal events apart, a missed death being visible where a flinch is not.
static unsigned int g_evTermSent = 0;
static unsigned int g_evTermExpUnsent = 0;
static unsigned int g_evTermRetried = 0;	// spaced copies after the first
// Deaths dropped with copies unsent because the entity's leave went out, none
// sent being a loss and some sent a removal cutting them short.
static unsigned int g_evDroppedLeftUnsent = 0;
static unsigned int g_evDroppedLeftPartial = 0;
// [Kaori-Chani] Deaths whose copies held their id's leave, and the client frames a leave waited.
static unsigned int g_evLeavesHeld = 0;
static unsigned int g_evLeaveHeldFrames = 0;
// [Kaori-Chani] Those deaths by whether the state they named shows a sprite or the empty TNT1, each
// [never sent, cut short], and both kinds by class (B.23).
static unsigned int g_evCutShown[2] = { 0, 0 };
static unsigned int g_evCutEmpty[2] = { 0, 0 };
static unsigned int* g_evCutShownByClass = NULL;
static unsigned int* g_evCutEmptyByClass = NULL;

// What the emitter used, summed over the window's emits with events queued,
// so the event emit line spans the same emits (9.2).
static unsigned int g_evEmits = 0;
static QWORD		g_evBudgetSum = 0;	// budgetBytes as received
static QWORD		g_evShareSum = 0;	// shares derived from them
static QWORD		g_evQueueSum = 0;	// queue depth at each emit
static unsigned int g_evQueueMax = 0;
static unsigned int g_evSpentMax = 0;	// one emit's spend, at most its share
static unsigned int g_evBreaks = 0;		// emits the share stopped

void zx::netsnapshot::ServerEventStats(unsigned int& queued, unsigned int& sent, unsigned int& retried,
	unsigned int& expUnsent, unsigned int& expUnacked, unsigned int& droppedFull,
	unsigned int& bytes, unsigned int& supUnsent, unsigned int& supSent)
{
	queued = g_evQueued; sent = g_evSent; retried = g_evRetried;
	expUnsent = g_evExpUnsent; expUnacked = g_evExpUnacked;
	droppedFull = g_evDroppedFull; bytes = g_evBytes;
	supUnsent = g_evSupUnsent; supSent = g_evSupSent;
}

void zx::netsnapshot::EventEmitStats(unsigned int& emits, QWORD& budgetSum, QWORD& shareSum,
	unsigned int& spentMax, QWORD& queueSum, unsigned int& queueMax, unsigned int& breaks)
{
	emits = g_evEmits;
	budgetSum = g_evBudgetSum;
	shareSum = g_evShareSum;
	spentMax = g_evSpentMax;
	queueSum = g_evQueueSum;
	queueMax = g_evQueueMax;
	breaks = g_evBreaks;
}

void zx::netsnapshot::EventTerminals(unsigned int& sent, unsigned int& expUnsent,
	unsigned int& retried, unsigned int& leftUnsent, unsigned int& leftPartial)
{
	sent = g_evTermSent;
	expUnsent = g_evTermExpUnsent;
	retried = g_evTermRetried;
	leftUnsent = g_evDroppedLeftUnsent;
	leftPartial = g_evDroppedLeftPartial;
}

void zx::netsnapshot::EventLeaveHolds(unsigned int& held, unsigned int& frames)
{
	held = g_evLeavesHeld;
	frames = g_evLeaveHeldFrames;
}

void zx::netsnapshot::EventCutCensus(unsigned int shown[2], unsigned int empty[2],
	const unsigned int*& pShownByClass, const unsigned int*& pEmptyByClass)
{
	for (int k = 0; k < 2; ++k)
	{
		shown[k] = g_evCutShown[k];
		empty[k] = g_evCutEmpty[k];
	}
	pShownByClass = g_evCutShownByClass;
	pEmptyByClass = g_evCutEmptyByClass;
}

// [Kaori-Chani] One death cut at its entity's leave, into the census by its sprite and its class.
static void snapcl_CountCut(const SnapEntityState& st, bool bUnsent)
{
	if (g_evCutShownByClass == NULL)
	{
		g_evCutShownByClass = new unsigned int[SNAP_MAXID];
		memset(g_evCutShownByClass, 0, SNAP_MAXID * sizeof(unsigned int));
		g_evCutEmptyByClass = new unsigned int[SNAP_MAXID];
		memset(g_evCutEmptyByClass, 0, SNAP_MAXID * sizeof(unsigned int));
	}
	const bool bEmpty = SpriteFrameEmpty(st.spriteframe);
	++(bEmpty ? g_evCutEmpty : g_evCutShown)[bUnsent ? 0 : 1];
	if (st.classId < SNAP_MAXID)
		++(bEmpty ? g_evCutEmptyByClass : g_evCutShownByClass)[st.classId];
}

void zx::netsnapshot::EventSkips(unsigned int& visits, unsigned int& done,
	unsigned int& sameFrame, unsigned int& share)
{
	visits = g_evVisits; done = g_evSkipDone;
	sameFrame = g_evSkipSameFrame; share = g_evSkipShare;
}

void zx::netsnapshot::ServerEventStatsReset()
{
	g_evQueued = g_evSent = g_evRetried = 0;
	g_evExpUnsent = g_evExpUnacked = g_evDroppedFull = g_evBytes = 0;
	g_evSupUnsent = g_evSupSent = 0;
	g_evSkipDone = g_evSkipSameFrame = g_evSkipShare = g_evVisits = 0;
	g_evTermSent = g_evTermExpUnsent = 0;
	g_evTermRetried = g_evDroppedLeftUnsent = g_evDroppedLeftPartial = 0;
	g_evLeavesHeld = g_evLeaveHeldFrames = 0;
	g_evCutShown[0] = g_evCutShown[1] = g_evCutEmpty[0] = g_evCutEmpty[1] = 0;
	if (g_evCutShownByClass != NULL)
	{
		memset(g_evCutShownByClass, 0, SNAP_MAXID * sizeof(unsigned int));
		memset(g_evCutEmptyByClass, 0, SNAP_MAXID * sizeof(unsigned int));
	}
	g_evEmits = g_evQueueMax = g_evSpentMax = g_evBreaks = 0;
	g_evBudgetSum = g_evShareSum = g_evQueueSum = 0;
}

// A safety net sized for a group waking together, since the deadline bounds the
// queue, so `dropped full` above 0 is a fault.
#define SNAPCL_EVENT_QUEUE_MAX	2048

// Psprite records one client may be sent in a frame, a valve for every player
// changing weapon state at once.
#define SNAPCL_PSPRITE_MAX		SNAPCL_PSPRITE_MAX_REPORT

static unsigned int g_psprEmitted = 0;	// records written, all clients
static unsigned int g_psprCapped = 0;	// client-frames that hit the valve

static unsigned int g_moverEmitted = 0;	// records written, all clients
static unsigned int g_moverCapped = 0;	// client-frames that hit the ceiling
// Those written with SNAPMVF_BLOCKED, apart from the capture's count.
static unsigned int g_moverEmitBlocked = 0;
// Per class, and the stair shape apart, so a log can say whether the second
// floor shape was ever written.
static unsigned int g_moverEmitCls[SNAPMV_COUNT] = { 0 };
static unsigned int g_moverEmitStair = 0;
// The pass has TWO exits, the ceiling and the byte budget; each is counted.
static unsigned int g_moverOutOfBytes = 0;

void zx::netsnapshot::ServerMoverStats(unsigned int & emitted, unsigned int & capped,
	unsigned int & emitBlocked, unsigned int & stair, unsigned int * perCls,
	unsigned int & outOfBytes, bool reset)
{
	emitted = g_moverEmitted;
	capped = g_moverCapped;
	emitBlocked = g_moverEmitBlocked;
	stair = g_moverEmitStair;
	outOfBytes = g_moverOutOfBytes;
	for (int i = 0; i < SNAPMV_COUNT; i++)
		perCls[i] = g_moverEmitCls[i];
	if (reset)
	{
		g_moverEmitted = g_moverCapped = g_moverEmitBlocked = g_moverEmitStair = 0;
		g_moverOutOfBytes = 0;
		memset(g_moverEmitCls, 0, sizeof(g_moverEmitCls));
	}
}

bool zx::netsnapshot::MoverAcked(unsigned int client, unsigned int slot, WORD seq)
{
	if ((client >= MAXPLAYERS) || (slot >= SNAPMV_MAXSLOTS))
		return true;
	return g_clients[client].moverBelievedSeq[slot] == seq;
}

// Acks of 0 are ignored and sequences start at 1, so a nonzero is an ack.
bool zx::netsnapshot::StreamStarted(unsigned int client)
{
	if (client >= MAXPLAYERS)
		return false;
	return g_clients[client].lastAckedSeq != 0;
}

BYTE zx::netsnapshot::AckLag(unsigned int client, unsigned int seq)
{
	if (client >= MAXPLAYERS)
		return SNAP_ACK_LAG_NONE;
	const SnapClientState& cl = g_clients[client];
	return ComputeAckLag(cl.haveAck, cl.lastAckedSeq, seq);
}

void zx::netsnapshot::ServerPSpriteStats(unsigned int & emitted, unsigned int & capped, bool reset)
{
	emitted = g_psprEmitted;
	capped = g_psprCapped;
	if (reset)
		g_psprEmitted = g_psprCapped = 0;
}

// Encoding census over the EMITTED stream, behind fua_snap_wirecensus. The
// capture's "dirty groups" line counts what was available to send, before
// the per-client pass rations anything; this counts what shipped, where the
// bytes are written (section 9.4).
//   per band  - group frequency, group bytes, record count and total bytes
//   apponly   - records whose only group is APPEAR
//   idgap     - gaps between emitted ids once sorted, bucketed by varint width
//   qstate    - (depth, offset) over emitted APPEAR, and whether qtics fits in
//               seven bits: the narrow form's reach
CVAR(Bool, fua_snap_wirecensus, false, CVAR_NOSETBYACS | CVAR_FUA_DEV_MODE)

#define SNAPCL_CENSUS_IDBUCKETS	3	// varint width a sorted-id gap would need

struct SnapWireCensus
{
	QWORD	recs[SNAPCL_TIERS_REPORT];
	QWORD	bytes[SNAPCL_TIERS_REPORT];
	QWORD	appOnly[SNAPCL_TIERS_REPORT];
	QWORD	grpRecs[SNAP_GROUP_COUNT];
	QWORD	grpBytes[SNAP_GROUP_COUNT];
	QWORD	enters;
	QWORD	headerBytes;
	QWORD	idGap[SNAPCL_CENSUS_IDBUCKETS];
	QWORD	idGapSum;
	QWORD	idGapN;
	QWORD	chunkGap[SNAPCL_CENSUS_IDBUCKETS];
	QWORD	chunkGapSum;
	QWORD	chunkGapN;
	QWORD	chunkFirst;
	// APPEAR's narrow-form reach over every emitted APPEAR group, by the
	// joint condition an encoder takes.
	QWORD	qsAppear;			// every emitted APPEAR, resolvable or not
	QWORD	qsUnresolved;		// qstate 0xFFFF: always wide
	QWORD	qsNarrow8;			// depth 0 AND offset < 256 AND qtics < 128
	QWORD	qsNarrow7;			// depth 0 AND offset < 128 AND qtics < 128
	void Reset() { memset(this, 0, sizeof(*this)); }
};
static SnapWireCensus g_census;

// Ids emitted this frame with their byte offsets, which split them at the
// chunker's cuts for the gap census.
struct SnapCensusId
{
	WORD			id;
	unsigned int	offset;
};
static TArray<SnapCensusId> g_censusIds;

// Which pending row a descriptor owns, none for events and the local block.
enum
{
	SNAPEMIT_ENTITY = 0,
	SNAPEMIT_PSPRITE,
	SNAPEMIT_MOVER,
	SNAPEMIT_PROPS,
	SNAPEMIT_FREEZE,
	SNAPEMIT_NOROW
};

// One emitted record, encoded but not yet laid out, its bytes carried so the
// drain and the layout agree on its length.
struct SnapEmitRec
{
	// The sent row travels with the record, to land in its chunk's entry.
	SnapSentEntity	sent;		// SNAPEMIT_ENTITY
	SnapSentPSprite	psent;		// SNAPEMIT_PSPRITE
	SnapSentMover	msent;		// SNAPEMIT_MOVER
	SnapSentProps	prsent;		// SNAPEMIT_PROPS
	SnapToldFreeze	frsent;		// SNAPEMIT_FREEZE
	WORD			id;
	BYTE			kind;
	// Body bytes, mask and payload, the id written at encode after the cut.
	// [Kaori-Chani] Two bytes, as a props record with a wide length passes 255.
	WORD			len;
	bool			census;		// drain records only; the prefix is not tiered
	BYTE			bytes[SNAP_MAX_EMIT_BYTES];
	unsigned int	wideAt;		// [Kaori-Chani] past `bytes`, a props set's in g_prefixWide
	bool			firstDeath;	// [Kaori-Chani] a death's first copy, which marks its chunk
	bool			firstEnd;	// [Kaori-Chani] a kept last record's first sending
	// The census needs the record's final payload offset to know which chunk
	// it landed in, so that is taken at layout too.
	unsigned int	censusTier;
	DWORD			censusMask;
	SnapEntityState	censusState;
};

// [Kaori-Chani] Whether a record first tells of an end: a death's first copy, that actor's own
// record beside it, or a kept last record's first, which only fua_snap_debug_deathloss asks.
static bool snapcl_TellsEnd(const SnapEmitRec& er, const TArray<WORD>& died)
{
	bool bDied = er.firstDeath || er.firstEnd;
	for (unsigned int k = 0; (er.kind == SNAPEMIT_ENTITY) && (k < died.Size()); ++k)
		bDied = bDied || (died[k] == er.id);
	return bDied;
}

// Everything emitted ahead of the ranked entity records, in order, as
// descriptors for the layout to write.
static TArray<SnapEmitRec> g_prefixRecs;
static TArray<SnapEmitRec> g_emitRecs;
// [Kaori-Chani] The bytes of a prefix record its user-variable words widen past `bytes`, and the
// props sets the frame has staged, the first of which no budget holds back.
static TArray<BYTE> g_prefixWide;
static unsigned int g_prefixProps = 0;

// The bytes the prefix will take, each record charged a raw id, since the gap
// is not known until layout.
static unsigned int g_prefixBytes = 0;

// [Kaori-Chani] A props set's event, sized for its words, which are read from its actor now.
static TArray<BYTE> s_propBuf;

// [Kaori-Chani] Writes a set into s_propBuf with its words and gives the bytes and the words'
// count, or 0 for a set whose words went with their actor.
static unsigned int snapcl_WriteProps(WORD netID, SnapProps & props, unsigned int & words)
{
	SnapUserWords w = { NULL, 0 };
	// [Kaori-Chani] One without them would put the mirror's words back at the class's for its last
	// moments, so it goes unsent.
	words = 0;
	if ((props.flags4 & SNAP_PROPS4_USERWORDS) && (PropUserWords(netID, w) == false))
		return 0;
	words = (props.flags4 & SNAP_PROPS4_USERWORDS) ? w.count : 0u;
	// [Doruk-Aksoy] features/subtic: and its timing values, packed after the words that go.
	SnapTimingBytes t = { NULL, 0 };
	BYTE timing = 0;
	if ((props.flags4 & SNAP_PROPS4_TIMING) && (PropTimingBytes(netID, words, t, timing) == false))
		return 0;
	// [Doruk-Aksoy] Flagged as the bytes are now, a change since the capture going with the next set.
	props.flags4 = (BYTE)((props.flags4 & ~SNAP_PROPS4_TIMING) | timing);
	s_propBuf.Resize(SNAP_MAX_EVENT_BYTES + 6 * w.count + t.count);
	return WritePropsBody(&s_propBuf[0], props, &w, &t);
}

// [Kaori-Chani] Whether a set of `n` bytes waits for the next frame: past what this one has left,
// unless it is the first set of a frame with room for the widest, which no frame would hold.
static bool snapcl_PropsWait(unsigned int n, unsigned int budgetBytes)
{
	if (g_prefixBytes + n + SNAP_REC_IDBYTES_RAW <= budgetBytes)
		return false;
	// [Kaori-Chani] Nothing is reserved ahead of a set, so a frame under the widest takes one that
	// fits (B.39).
	return (g_prefixProps != 0)
		|| (g_prefixBytes + (SNAP_EVENT_HEADER_MAX + SNAP_EVBYTES_PROPS) > budgetBytes);
}

// [Kaori-Chani] Counts a set staged, with its words, and one its words took past the budget.
static void snapcl_PropsStaged(unsigned int words, unsigned int budgetBytes)
{
	++g_prefixProps;
	if (g_prefixBytes > budgetBytes)
		++g_uvOverBudget;
	if (words == 0)
		return;
	++g_uvSetsSent;
	g_uvBytesSent += 2 + 6 * words;
	if (words > g_uvLargestSent)
		g_uvLargestSent = words;
}

// Stages one prefix record and returns it for the caller's pending row, `n`
// bounded at compile time by SNAP_MAX_EMIT_BYTES.
static SnapEmitRec & snapcl_PushPrefix(const BYTE * p, unsigned int n,
	WORD id, BYTE kind)
{
	SnapEmitRec er;
	er.id = id;
	er.kind = kind;
	er.len = (WORD)n;
	er.census = false;
	er.censusTier = 0;
	er.censusMask = 0;
	er.wideAt = 0;
	er.firstDeath = false;
	er.firstEnd = false;
	if (n > SNAP_MAX_EMIT_BYTES)
	{
		er.wideAt = g_prefixWide.Reserve(n);
		memcpy(&g_prefixWide[er.wideAt], p, n);
	}
	else
	{
		for (unsigned int b = 0; b < n; ++b)
			er.bytes[b] = p[b];
	}
	g_prefixRecs.Push(er);
	g_prefixBytes += n + SNAP_REC_IDBYTES_RAW;
	return g_prefixRecs[g_prefixRecs.Size() - 1];
}

// [Kaori-Chani] The freeze record a client will hold once all in flight arrives: the newest not
// lost, so one that is goes again from what its ack leaves, without a repair of its own.
static const SnapToldFreeze& snapcl_FreezeTold(const SnapClientState& cl)
{
	for (unsigned int f = cl.pending.Size(); f > 0; --f)
	{
		if (cl.pending[f - 1].freeze.bTold)
			return cl.pending[f - 1].freeze;
	}
	return cl.freezeBelieved;
}

// [Kaori-Chani] The tics an entity's prediction runs over, of `elapsed` to the capture on
// `gameTic`: those a freezer held it on left out, as its client leaves them out.
static unsigned int snapcl_Thawed(unsigned int id, unsigned int elapsed, unsigned int gameTic)
{
	return FreezeExempted(id) ? elapsed
		: ComputeFreezeThawed(ServerFreeze(), elapsed, (int)gameTic - 1);
}

// `idBytes` is what the encoder actually spent on this record's id; the
// width varies per record.
static void snapcl_CensusRecord(unsigned int tier, WORD id, DWORD mask,
	unsigned int bytes, unsigned int idBytes, unsigned int offset,
	const SnapEntityState & st)
{
	if (tier >= SNAPCL_TIERS_REPORT)
		return;
	++g_census.recs[tier];
	g_census.bytes[tier] += bytes;
	g_census.headerBytes += idBytes + RecordMaskBytes(mask);
	if (mask & SNAPGRP_ENTER)
		++g_census.enters;

	for (unsigned int g = 0; g < SNAP_GROUP_COUNT; ++g)
	{
		if (mask & GroupBit(g))
		{
			++g_census.grpRecs[g];
			g_census.grpBytes[g] += GroupBytesFor(ServerMapFrame(), GroupBit(g), st);
		}
	}

	if ((mask & SNAPGRP_GROUPMASK) == SNAPGRP_APPEAR)
		++g_census.appOnly[tier];

	// The narrow form needs depth, offset and qtics small in the same record,
	// so the joint is counted.
	if (mask & SNAPGRP_APPEAR)
	{
		++g_census.qsAppear;
		if (st.qstate == 0xFFFF)
		{
			++g_census.qsUnresolved;
		}
		else
		{
			const unsigned int depth = (st.qstate >> SNAP_STATE_DEPTH_SHIFT) & 7;
			const unsigned int offset = st.qstate & SNAP_STATE_OFFSET_MASK;
			const bool bTics = (st.qtics < 128);
			if ((depth == 0) && (offset < 256) && bTics)
				++g_census.qsNarrow8;
			if ((depth == 0) && (offset < 128) && bTics)
				++g_census.qsNarrow7;
		}
	}

	SnapCensusId ci;
	ci.id = id;
	ci.offset = offset;
	g_censusIds.Push(ci);
}

// Once per client frame after the cut, buckets the sorted-id gaps over the
// frame and within each chunk the encoder produced.
static void snapcl_CensusFrameEnd(const TArray<SnapChunk> & chunks)
{
	const unsigned int n = g_censusIds.Size();
	if (n > 1)
	{
		// Insertion sort by id: the set is a few hundred and already close to
		// ordered, since the priority walk carries a persistent cursor.
		for (unsigned int i = 1; i < n; ++i)
		{
			const SnapCensusId v = g_censusIds[i];
			unsigned int j = i;
			while ((j > 0) && (g_censusIds[j - 1].id > v.id))
			{
				g_censusIds[j] = g_censusIds[j - 1];
				--j;
			}
			g_censusIds[j] = v;
		}
		for (unsigned int i = 1; i < n; ++i)
		{
			const unsigned int gap =
				(unsigned int)(g_censusIds[i].id - g_censusIds[i - 1].id);
			g_census.idGapSum += gap;
			++g_census.idGapN;
			++g_census.idGap[(gap < 128) ? 0 : ((gap < 16384) ? 1 : 2)];
		}
	}

	// Per chunk, each opener's raw id counted.
	for (unsigned int c = 0; c < chunks.Size(); ++c)
	{
		const unsigned int lo = chunks[c].offset;
		const unsigned int hi = lo + chunks[c].length;
		unsigned int prev = 0;
		bool have = false;
		// g_censusIds is sorted by id, so this walk is in id order within the
		// chunk, the order the encoder emits.
		for (unsigned int i = 0; i < n; ++i)
		{
			if ((g_censusIds[i].offset < lo) || (g_censusIds[i].offset >= hi))
				continue;
			if (have == false)
			{
				++g_census.chunkFirst;	// pays a raw id
				prev = g_censusIds[i].id;
				have = true;
				continue;
			}
			const unsigned int gap = (unsigned int)(g_censusIds[i].id - prev);
			prev = g_censusIds[i].id;
			g_census.chunkGapSum += gap;
			++g_census.chunkGapN;
			++g_census.chunkGap[(gap < 128) ? 0 : ((gap < 16384) ? 1 : 2)];
		}
	}
	g_censusIds.Clear();
}

void zx::netsnapshot::WireCensus(SnapWireCensusOut & out, bool reset)
{
	memset(&out, 0, sizeof(out));
	for (unsigned int t = 0; t < SNAPCL_TIERS_REPORT; ++t)
	{
		out.recs[t] = g_census.recs[t];
		out.bytes[t] = g_census.bytes[t];
		out.appOnly[t] = g_census.appOnly[t];
	}
	for (unsigned int g = 0; g < SNAP_GROUP_COUNT; ++g)
	{
		out.grpRecs[g] = g_census.grpRecs[g];
		out.grpBytes[g] = g_census.grpBytes[g];
	}
	out.enters = g_census.enters;
	out.headerBytes = g_census.headerBytes;
	for (unsigned int i = 0; i < SNAPCL_CENSUS_IDBUCKETS; ++i)
		out.idGap[i] = g_census.idGap[i];
	out.idGapSum = g_census.idGapSum;
	out.idGapN = g_census.idGapN;
	for (unsigned int i = 0; i < SNAPCL_CENSUS_IDBUCKETS; ++i)
		out.chunkGap[i] = g_census.chunkGap[i];
	out.chunkGapSum = g_census.chunkGapSum;
	out.chunkGapN = g_census.chunkGapN;
	out.chunkFirst = g_census.chunkFirst;
	out.qsAppear = g_census.qsAppear;
	out.qsUnresolved = g_census.qsUnresolved;
	out.qsNarrow8 = g_census.qsNarrow8;
	out.qsNarrow7 = g_census.qsNarrow7;
	if (reset)
		g_census.Reset();
}

// Enter-record queue wait for a client's own missiles in tics, read against
// the client's milliseconds as a distribution.
#define SNAPCL_OWNENTER_BUCKETS	6
static unsigned int g_ownEnterHist[SNAPCL_OWNENTER_BUCKETS];
static unsigned int g_ownEnterN = 0;
static unsigned int g_ownEnterWorst = 0;

// The report prints six columns by hand.
typedef char snapcl_assert_ownenter_columns[
	(SNAPCL_OWNENTER_BUCKETS == 6) ? 1 : -1];

void zx::netsnapshot::OwnEnterStats(unsigned int * hist, unsigned int & samples,
	unsigned int & worst, bool reset)
{
	for (unsigned int i = 0; i < SNAPCL_OWNENTER_BUCKETS; ++i)
	{
		hist[i] = g_ownEnterHist[i];
		if (reset)
			g_ownEnterHist[i] = 0;
	}
	samples = g_ownEnterN;
	worst = g_ownEnterWorst;
	if (reset)
		g_ownEnterN = g_ownEnterWorst = 0;
}

// Local-block emission, `emitted` equalling client-frames while each client has
// a pawn, and `auth` read off the records written (10.1).
static unsigned int g_localEmitted = 0;		// records written, all clients
static unsigned int g_localAuth = 0;		// of those, marked authoritative
static unsigned int g_localNoPawn = 0;		// client had no pawn this frame
static unsigned int g_localSpectator = 0;	// excluded on purpose
static unsigned int g_localNoClient = 0;	// no CLIENT_s: should be zero
static unsigned int g_localNoId = 0;		// reserved id unusable: should be zero

void zx::netsnapshot::ServerLocalStats(SnapLocalEmitStats & out, bool reset)
{
	out.emitted = g_localEmitted;
	out.authoritative = g_localAuth;
	out.noPawn = g_localNoPawn;
	out.spectator = g_localSpectator;
	out.noClient = g_localNoClient;
	out.noId = g_localNoId;
	if (reset)
	{
		g_localEmitted = g_localAuth = g_localNoPawn = 0;
		g_localSpectator = g_localNoClient = g_localNoId = 0;
	}
}

// Queues a branch for one client, the caller having culled by distance.
void zx::netsnapshot::QueueEvent(unsigned int client, WORD id, BYTE type,
	const SnapEntityState& st, unsigned int frame, unsigned int gameTic, bool bTerminal,
	bool bFar)
{
	if (client >= MAXPLAYERS)
		return;
	SnapClientState& cl = g_clients[client];
	if (cl.active == false)
		return;

	// A second branch on the same entity supersedes the first.
	for (unsigned int i = 0; i < cl.events.Size(); ++i)
	{
		if ((cl.events[i].id == id) && (cl.events[i].type == type))
		{
			// Superseded, a loss only before any copy went out.
			if (cl.events[i].sends == 0)
				++g_evSupUnsent;
			else
				++g_evSupSent;
			cl.events[i].state = st;
			cl.events[i].queuedFrame = frame;
			cl.events[i].queuedGameTic = gameTic;
			cl.events[i].sends = 0;
			cl.events[i].bTerminal = bTerminal;
			cl.events[i].bFar = bFar;
			cl.events[i].bLeaveHeld = false;
			return;
		}
	}

	if (cl.events.Size() >= SNAPCL_EVENT_QUEUE_MAX)
	{
		++g_evDroppedFull;
		return;
	}
	SnapPendingEvent ev;
	ev.state = st;
	ev.id = id;
	ev.type = type;
	ev.sends = 0;
	ev.queuedFrame = frame;
	ev.queuedGameTic = gameTic;
	ev.sentFrame = 0;
	ev.bTerminal = bTerminal;
	ev.bFar = bFar;
	ev.bLeaveHeld = false;
	cl.events.Push(ev);
	++g_evQueued;
}

// [Doruk-Aksoy] An entity's distance from the client's view in whole units, which the event cull reads.
// [Kaori-Chani] From the nearest place it is seen from, through a portal or in a mirror.
static int snapcl_ViewDist(const SnapViewSet& views, const SnapEntityState& cur)
{
	long long distSq = 0;
	ComputeNearestView(views.view, views.count, PosToUnits(cur.qx), PosToUnits(cur.qy), distSq);
	return (int)sqrt((double)distSq);
}

// [MGOOOOOO] Whether the server keeps an entity from a client: a fighter's body from the dead of last man standing while lms_spectatorview is off, as SERVERCOMMANDS_MovePlayer hides it.
static bool snapcl_KeptFrom(unsigned int client, unsigned int id)
{
	return (id >= 1) && (id <= MAXPLAYERS) && (id - 1 != client) && (SERVER_IsPlayerVisible(client, id - 1) == false);
}

// Copies, spacing and deadline from interest_compute.
static void snapcl_EventDelivery(const SnapPendingEvent& ev, unsigned int& copies,
	unsigned int& spacing, unsigned int& deadline)
{
	ComputeEventDelivery(ev.bTerminal, copies, spacing, deadline);
}

// Drop everything past its deadline, counting the two expiry causes apart.
static void snapcl_ExpireEvents(SnapClientState& cl, unsigned int frame)
{
	for (unsigned int i = 0; i < cl.events.Size(); )
	{
		const SnapPendingEvent& ev = cl.events[i];
		unsigned int copies, spacing, deadline;
		snapcl_EventDelivery(ev, copies, spacing, deadline);
		if ((frame - ev.queuedFrame) >= deadline)
		{
			if (ev.sends == 0)
			{
				++g_evExpUnsent;
				if (ev.bTerminal)
					++g_evTermExpUnsent;
			}
			else				++g_evExpUnacked;
			// Swap-with-last: order within a frame does not matter, and an
			// O(n^2) sweep here froze the server once (9.2).
			cl.events[i] = cl.events[cl.events.Size() - 1];
			cl.events.Pop();
			continue;
		}
		++i;
	}
}

// [Kaori-Chani] The death queued for an id this client holds whose copies hold its leave, or NULL.
static SnapPendingEvent * snapcl_HeldDeath(SnapClientState& cl, WORD id, unsigned int frame)
{
	if ((cl.present == NULL) || (cl.present[id] == 0) || cl.leaving[id])
		return NULL;
	for (unsigned int i = 0; i < cl.events.Size(); ++i)
	{
		SnapPendingEvent & ev = cl.events[i];
		unsigned int copies, spacing, deadline;
		snapcl_EventDelivery(ev, copies, spacing, deadline);
		if ((ev.id == id) && ComputeLeaveHeld(ev.bTerminal, ev.sends, copies,
			frame - ev.queuedFrame, deadline))
			return &ev;
	}
	return NULL;
}

bool zx::netsnapshot::DeathCopiesOwed(unsigned int id, unsigned int frame)
{
	if (id >= SNAP_MAXID)
		return false;
	for (unsigned int c = 0; c < MAXPLAYERS; ++c)
		if (g_clients[c].active && (snapcl_HeldDeath(g_clients[c], (WORD)id, frame) != NULL))
			return true;
	return false;
}

bool zx::netsnapshot::HeldUnleft(unsigned int id)
{
	if (id >= SNAP_MAXID)
		return false;
	for (unsigned int c = 0; c < MAXPLAYERS; ++c)
	{
		const SnapClientState & cl = g_clients[c];
		if (cl.active && (cl.present != NULL) && cl.present[id] && (cl.leaving[id] == 0))
			return true;
	}
	return false;
}

bool zx::netsnapshot::RecordTold(unsigned int client, const SnapEntityState& cur)
{
	if ((client >= MAXPLAYERS) || (cur.id >= SNAP_MAXID) || (g_clients[client].active == false))
		return true;
	const SnapClientState & cl = g_clients[client];
	return (cl.present[cur.id] != 0) && (cl.leaving[cur.id] == 0)
		&& (DiffMask(cl.believed[cur.id], cur) == 0);
}

void zx::netsnapshot::TicsInDoubt(unsigned int client, SnapTicSet& tics)
{
	if ((client >= MAXPLAYERS) || (g_clients[client].active == false))
		return;
	const SnapClientState & cl = g_clients[client];
	ComputeTicsJoin(tics, cl.lostTics);
	ComputeAckUnwalked(tics, cl.ackTics, SNAP_WAY_LEAST);
	for (unsigned int i = 0; i < cl.pending.Size(); ++i)
		ComputeTicSpanAdd(tics, cl.pending[i].afterTic, cl.pending[i].gameTic);
}

// Stages pending events up to the share, before the priority passes, and
// returns the bytes used.
static unsigned int snapcl_WriteEvents(SnapClientState& cl,
	unsigned int budgetBytes, unsigned int frame)
{
	snapcl_ExpireEvents(cl, frame);

	// An entity whose leave is in this frame's prefix ends its copies, which
	// the client would drop as orphans.
	for (unsigned int i = 0; i < cl.events.Size(); )
	{
		const WORD id = cl.events[i].id;
		if ((cl.present[id] == 0) || cl.leaving[id])
		{
			// Deaths only, with copies unsent: one fully sent is merely
			// waiting out its deadline.
			unsigned int copies, spacing, deadline;
			snapcl_EventDelivery(cl.events[i], copies, spacing, deadline);
			if (cl.events[i].bTerminal && (cl.events[i].sends == 0))
				++g_evDroppedLeftUnsent;
			else if (cl.events[i].bTerminal && (cl.events[i].sends < copies))
				++g_evDroppedLeftPartial;
			if (cl.events[i].bTerminal && (cl.events[i].sends < copies))
				snapcl_CountCut(cl.events[i].state, cl.events[i].sends == 0);
			cl.events[i] = cl.events[cl.events.Size() - 1];
			cl.events.Pop();
			continue;
		}
		++i;
	}
	if (cl.events.Size() == 0)
		return 0;

	const unsigned int share = (budgetBytes * SNAPCL_EVENT_SHARE_PCT) / 100;
	unsigned int spent = 0;
	++g_evEmits;
	g_evBudgetSum += budgetBytes;
	g_evShareSum += share;
	g_evQueueSum += cl.events.Size();
	if (cl.events.Size() > g_evQueueMax)
		g_evQueueMax = cl.events.Size();
	BYTE rec[SNAP_MAX_EVENT_BYTES];

	// Deaths first, since in a burst the share stops the loop and the queue's
	// order is scrambled (9.2).
	// [Kaori-Chani] And far ones last (ComputeEventPass).
	bool bShareStopped = false;
	for (unsigned int pass = 0; (pass < SNAPCL_EVENT_PASSES) && (bShareStopped == false); ++pass)
	for (unsigned int i = 0; i < cl.events.Size(); ++i)
	{
		SnapPendingEvent& ev = cl.events[i];
		const bool bTerminal = ev.bTerminal;
		if (ComputeEventPass(bTerminal, ev.bFar) != pass)
			continue;			// counted on the pass that owns it, not twice
		++g_evVisits;
		unsigned int copies, spacing, deadline;
		snapcl_EventDelivery(ev, copies, spacing, deadline);
		if (ev.sends >= copies)
			{ ++g_evSkipDone; continue; }	// all copies out; expires on deadline
		if ((ev.sends > 0) && (frame < ev.sentFrame + spacing))
			{ ++g_evSkipSameFrame; continue; }	// one copy per frame or spacing,
												// never two in a datagram

		// queuedGameTic is when the branch was OBSERVED, which is what the
		// client needs, not when this copy leaves.
		// [Kaori-Chani] A death's branch says it is one, so a client that lost its record ends the
		// flight there.
		const BYTE type = (bTerminal && (ev.type == SNAPEV_BRANCH)) ? (BYTE)SNAPEV_BRANCHDIED
			: ev.type;
		const unsigned int n = WriteEventBody(rec, ServerMapFrame(),
			type, ev.state, ev.queuedGameTic);

		if ((spent + n) > share)
		{
			// The eligible remainder over the whole array, which the passes
			// leave scattered.
			for (unsigned int k = 0; k < cl.events.Size(); ++k)
			{
				const SnapPendingEvent & tail = cl.events[k];
				unsigned int tc, tsp, tdl;
				snapcl_EventDelivery(tail, tc, tsp, tdl);
				if (tail.sends >= tc)
					continue;

				if ((tail.sends > 0) && (frame < tail.sentFrame + tsp))
					continue;

				++g_evSkipShare;
			}
			++g_evBreaks;
			bShareStopped = true;
			break;
		}

		snapcl_PushPrefix(rec, n, ev.id, SNAPEMIT_NOROW).firstDeath = bTerminal && (ev.sends == 0);
		NoteCosmeticRecord(ev.id, n + SNAP_REC_IDBYTES_RAW);
		spent += n;
		ev.sentFrame = frame;
		if (ev.sends == 0)
		{
			++g_evSent;
			if (bTerminal)
				++g_evTermSent;
		}
		else
		{
			++g_evRetried;
			if (bTerminal)
				++g_evTermRetried;
		}
		++ev.sends;
	}
	g_evBytes += spent;
	if (spent > g_evSpentMax)
		g_evSpentMax = spent;
	return spent;
}

// Every record's estimated start, ascending, then the payload's size.
static TArray<unsigned int> s_bounds;

// Emission order for one client frame, the prefix and then the sorted records.
static TArray<SnapEmitRec *> s_emit;

// The record that OPENS each chunk: what the cut walk returns instead of a
// byte offset, which would not survive the encode.
static TArray<unsigned int> s_cuts;

unsigned int zx::netsnapshot::BuildDelta(unsigned int client, const SnapEntityState* world,
	const BYTE* priority, unsigned int worldCount, unsigned int frame,
	unsigned int gameTic,
	TArray<SnapChunk>& chunks, TArray<BYTE>& out, unsigned int budgetBytes,
	unsigned int chunkBytes, const SnapViewSet& views)
{
	out.Clear();
	chunks.Clear();
	s_bounds.Clear();
	g_prefixRecs.Clear();
	g_emitRecs.Clear();
	g_prefixBytes = 0;
	g_prefixWide.Clear();
	g_prefixProps = 0;
	g_terminalThisFrame = 0;	// the promotion ceiling is per frame, per client
	if (client >= MAXPLAYERS)
		return 0;

	SnapClientState& cl = g_clients[client];
	// [Kaori-Chani] The one place a slot takes its tables, so only a client in the map has them.
	if (cl.active == false)
	{
		ResetClient(client);
		snapcl_EnsureAllocated(cl);
		cl.active = true;
	}

	// A client too far behind, by its oldest pending frame, is re-baselined.
	if ((cl.pending.Size() > 0)
		&& ((frame - cl.pending[0].frame) >= SNAPCL_MAX_PENDING))
	{
		// The client keeps its ghosts, so every id it may hold is marked
		// again after the forget, to be re-entered or sent a leave.
		static TArray<WORD> s_held;
		s_held.Clear();
		for (unsigned int k = 0; k < cl.believedIds.Size(); ++k)
		{
			const WORD id = cl.believedIds[k];
			if (cl.present[id] || cl.leaving[id])
				s_held.Push(id);
		}
		for (unsigned int k = 0; k < cl.maybeIds.Size(); ++k)
		{
			const WORD id = cl.maybeIds[k];
			if (cl.maybe[id] || cl.leaving[id])
				s_held.Push(id);
		}
		for (unsigned int f = 0; f < cl.pending.Size(); ++f)
		{
			const SnapPendingFrame & pf = cl.pending[f];
			for (unsigned int r = 0; r < pf.records.Size(); ++r)
			{
				if (pf.records[r].entered)
					s_held.Push(pf.records[r].id);
			}
		}
		snapcl_ForgetWorld(cl);
		for (unsigned int k = 0; k < s_held.Size(); ++k)
		{
			const WORD id = s_held[k];
			if (cl.maybe[id] == 0)
			{
				cl.maybe[id] = 1;
				cl.maybeIds.Push(id);
				++g_maybeMarked;
			}
		}
		++g_rebaselines;
	}

	// [Kaori-Chani] An id the capture found a new occupant on is entered again where this client
	// holds the old one, dated a frame back so this frame's enter, the new one's, folds it (B.11).
	{
		unsigned int reused = 0;
		const WORD * const pReused = ReusedIds(reused);
		for (unsigned int k = 0; k < reused; ++k)
		{
			const WORD id = pReused[k];
			if (cl.present[id] == 0)
				continue;
			cl.leaving[id] = 1;
			cl.leaveFrame[id] = frame - 1;
			cl.propsTold[id] = 0;
		}
	}

	// Compact the believed-id list once stale entries outnumber live ones.
	if (cl.staleIds > cl.believedCount)
	{
		TArray<WORD> live;
		for (unsigned int i = 0; i < cl.believedIds.Size(); ++i)
		{
			const WORD id = cl.believedIds[i];
			if (cl.present[id])
				live.Push(id);
			else
				cl.listed[id] = 0;
		}
		cl.believedIds = live;
		cl.staleIds = 0;
	}

	// Whether the client is still filling (under 3/4 of the world).
	const bool fillMode = ((QWORD)cl.believedCount * 4 < (QWORD)worldCount * 3);

	// The fill clock, from the first frame for a client holding nothing to
	// its holding the world, by acked delivery.
	if ((cl.fillStartMS == 0) && (cl.fillReported == false) && (worldCount > 0)
		&& (cl.believedCount == 0))
		cl.fillStartMS = NowMS();
	else if ((cl.fillStartMS != 0) && (cl.believedCount >= worldCount))
	{
		const unsigned int now = NowMS();
		// [Kaori-Chani] Unsigned subtraction stays right across NowMS's 49.7-day wrap,
		// where a comparison guard would read 0.
		Printf("[snap] JOIN FILL: client %u reached %u of %u entities in %u ms\n",
			client, cl.believedCount, worldCount,
			now - cl.fillStartMS);
		cl.fillStartMS = 0;
		cl.fillReported = true;		// once per fill, not once per frame after it
	}

	// No frame-wide row list: each record's pending row is pushed into the
	// chunk that carries it, at encode.

	// Track which ids are in the world this frame so departures can be found.
	static BYTE* pInWorld = NULL;
	if (pInWorld == NULL)
		pInWorld = new BYTE[SNAP_MAXID];
	memset(pInWorld, 0, SNAP_MAXID);

	BYTE record[SNAP_MAX_RECORD_BYTES];

	for (unsigned int i = 0; i < worldCount; ++i)
		pInWorld[world[i].id] = snapcl_KeptFrom(client, world[i].id) ? 0 : 1;
	// [Kaori-Chani] A kept record is out of the world of a client it isn't for (ended.md).
	const unsigned int ends = EndCount();
	for (unsigned int k = 0; k < ends; ++k)
	{
		WORD id = 0;
		if (EndGoesTo(k, client, id) == false)
			pInWorld[id] = 0;
	}

	// ---- departures first ----
	//
	// Leaves go before the entity loop, which would starve them, on at most
	// half the budget, so a mass extinction cannot starve movement.
	const unsigned int departureReserve = (budgetBytes / 2 > 0) ? (budgetBytes / 2) : budgetBytes;

	for (unsigned int k = 0; k < cl.believedIds.Size(); ++k)
	{
		const unsigned int id = cl.believedIds[k];
		if ((cl.present[id] == 0) || pInWorld[id])
			continue;
		// [Kaori-Chani] A death with copies still to go holds its leave, which would cut them,
		// until they have gone or its deadline passes (B.23).
		SnapPendingEvent * const pHeld = snapcl_HeldDeath(cl, (WORD)id, frame);
		if (pHeld != NULL)
		{
			g_evLeavesHeld += pHeld->bLeaveHeld ? 0 : 1;
			pHeld->bLeaveHeld = true;
			++g_evLeaveHeldFrames;
			continue;
		}
		if (g_prefixBytes + 3 > departureReserve)
			break;

		SnapEntityState dummy;
		memset(&dummy, 0, sizeof(dummy));
		const unsigned int n = WriteRecordBody(record, ServerMapFrame(), 0, 0, dummy);
		SnapEmitRec & er = snapcl_PushPrefix(record, n, (WORD)id, SNAPEMIT_ENTITY);
		NoteCosmeticRecord(id, n + SNAP_REC_IDBYTES_RAW);

		er.sent.id = (WORD)id;
		er.sent.left = true;
		er.sent.entered = false;
		er.sent.sentMask = 0;
		er.sent.offset = 0;		// assigned at layout
		memset(&er.sent.state, 0, sizeof(er.sent.state));

		// Re-sent every frame until it folds, so this is the newest leave.
		cl.leaving[id] = 1;
		cl.leaveFrame[id] = frame;
	}

	// The same leave for a `maybe` id once out of the world, the enter path
	// covering one still in it, cleared marks compacted out.
	for (unsigned int k = 0; k < cl.maybeIds.Size(); )
	{
		const WORD id = cl.maybeIds[k];
		if ((cl.maybe[id] == 0) || cl.present[id])
		{
			cl.maybe[id] = 0;
			cl.maybeIds[k] = cl.maybeIds[cl.maybeIds.Size() - 1];
			cl.maybeIds.Pop();
			continue;
		}
		++k;
		if (pInWorld[id])
			continue;
		if (g_prefixBytes + 3 > departureReserve)
			break;

		SnapEntityState dummy;
		memset(&dummy, 0, sizeof(dummy));
		const unsigned int n = WriteRecordBody(record, ServerMapFrame(), 0, 0, dummy);
		SnapEmitRec & er = snapcl_PushPrefix(record, n, id, SNAPEMIT_ENTITY);
		NoteCosmeticRecord(id, n + SNAP_REC_IDBYTES_RAW);

		er.sent.id = id;
		er.sent.left = true;
		er.sent.entered = false;
		er.sent.sentMask = 0;
		er.sent.offset = 0;		// assigned at layout
		memset(&er.sent.state, 0, sizeof(er.sent.state));

		if (cl.leaving[id] == 0)
			++g_maybeLeaves;
		cl.leaving[id] = 1;
		cl.leaveFrame[id] = frame;
	}

	// [Kaori-Chani] ---- then the level's freeze, where the client's guess is wrong ----
	{
		const SnapToldFreeze& told = snapcl_FreezeTold(cl);
		const int now = (int)gameTic - 1;
		if (((told.bTold == false)
				|| ComputeFreezeSends(ServerFreeze(), told.tic, told.bFrozen, now))
			&& (g_prefixBytes + SNAP_EVENT_HEADER_MAX + SNAP_EVBYTES_FREEZE <= budgetBytes))
		{
			BYTE frec[SNAP_EVENT_MASK_BYTES + SNAP_EVBYTES_FREEZE];
			const unsigned int n = WriteFreezeBody(frec, (unsigned int)now,
				ComputeFreezeMask(ServerFreeze(), now));
			SnapEmitRec & er = snapcl_PushPrefix(frec, n, 0, SNAPEMIT_FREEZE);
			er.frsent.bTold = true;
			er.frsent.bFrozen = ComputeFreezeFrozen(ServerFreeze(), now);
			er.frsent.tic = now;
		}
	}

	// ---- then movers, on a reserved pass with a ceiling ----
	//
	// Ahead of the ranked drain, which would leave it unreachable, with a
	// ceiling that only stops the pass (5.2).
	{
		// [Kaori-Chani] Below the gate a client refuses every one, so none goes: the capture keeps
		// the slots current, and the gate-on's ForgetMovers re-sends each live one from them.
		const unsigned int slots = MoverGate() ? MoverSlotCount() : 0;
		unsigned int emitted = 0;
		unsigned int examined = 0;
		for (unsigned int k = 0; k < slots; ++k)
		{
			if (emitted >= SNAPCL_MOVER_MAX)
				break;
			// Room for this loop's own largest record: SNAP_MAX_EVENT_BYTES sizes buffers, not
			// budgets.
			if (g_prefixBytes + (SNAP_EVENT_HEADER_MAX + SNAP_EVBYTES_MOVER) > budgetBytes)
			{
				++g_moverOutOfBytes;
				break;
			}
			++examined;

			// Resumes where the last walk stopped, not at slot 0.
			const unsigned int slot = (cl.moverCursor + k) % slots;

			BYTE cls = 0, mflags = 0, gen = 0;
			unsigned int index = 0;
			WORD seq = 0;
			BYTE body[SNAPMV_BODY_MAX];
			unsigned int bodyBytes = 0;
			if (MoverSlotRead(slot, cls, mflags, index, gen, seq, body,
				bodyBytes) == false)
				continue;			// free slot, or a class this build cannot write

			// The whole dirty test, the capture bumping a seq only when a
			// compared field moves.
			if (seq == cl.moverSentSeq[slot])
				continue;

			BYTE mrec[SNAP_MAX_EVENT_BYTES];
			const unsigned int n = WriteMoverBody(mrec, cls, mflags, index,
				gen, body, bodyBytes, ServerMapFrame().indexBytes);

			// Id 0, the index riding in the body, so each costs a 1-byte gap.
			SnapEmitRec & er = snapcl_PushPrefix(mrec, n, 0, SNAPEMIT_MOVER);
			er.msent.slot = (WORD)slot;
			er.msent.seq = seq;
			er.msent.offset = 0;		// assigned at layout

			// Optimistic, as psprSent is, and reverted by repair.
			cl.moverSentSeq[slot] = seq;
			++emitted;
			++g_moverEmitted;
			if (( mflags & SNAPMVF_BLOCKED ) != 0 )
				++g_moverEmitBlocked;
			if ( cls < SNAPMV_COUNT )
				++g_moverEmitCls[cls];
			if (( mflags & SNAPMVF_STAIR ) != 0 )
				++g_moverEmitStair;
		}
		if (slots > 0)
			cl.moverCursor = (cl.moverCursor + examined) % slots;
		if (emitted >= SNAPCL_MOVER_MAX)
			++g_moverCapped;
	}

	// ---- then the property sets, which only a script's change makes ----
	//
	// A slot the capture moved on and this client has not been sent, under the
	// entity's own id. Rare, so no cap of its own beyond the budget.
	{
		const unsigned int slots = PropSlots();
		unsigned int examined = 0;
		for (unsigned int k = 0; k < slots; ++k)
		{
			++examined;

			// Resumes where the last walk stopped, as the movers' does.
			const unsigned int slot = (cl.propCursor + k) % slots;

			WORD netID = 0, gen = 0;
			if (PropSlotId(slot, netID, gen) == false)
				continue;			// a free slot
			if (gen == cl.propSentGen[slot])
				continue;
			// [Kaori-Chani] An entity this client does not hold yet, or has a leave or a new
			// occupant's enter in flight for, gets its properties once a record has entered it.
			if ((cl.present == NULL) || (netID >= SNAP_MAXID) || (cl.present[netID] == 0)
				|| cl.leaving[netID])
				continue;

			// The set itself, past the guards: a slot this walk skips copies none of it.
			SnapProps props;
			if (PropSlotRead(slot, netID, props, gen) == false)
				continue;
			unsigned int words = 0;
			const unsigned int n = snapcl_WriteProps(netID, props, words);
			// [Kaori-Chani] A set its actor left with its words is passed over as sent, counted.
			if (n == 0)
			{
				cl.propSentGen[slot] = gen;
				++g_uvGone;
				continue;
			}
			// [Kaori-Chani] A set its words widen past the frame waits in its place for the next.
			if (snapcl_PropsWait(n, budgetBytes))
			{
				--examined;
				++g_propsOutOfBytes;
				break;
			}

			SnapEmitRec & er = snapcl_PushPrefix(&s_propBuf[0], n, netID, SNAPEMIT_PROPS);
			snapcl_PropsStaged(words, budgetBytes);
			er.prsent.slot = (WORD)slot;
			er.prsent.gen = gen;
			er.prsent.id = netID;
			er.prsent.offset = 0;		// assigned at layout

			// Optimistic, as the movers' is, and reverted by repair.
			cl.propSentGen[slot] = gen;
			++g_propsEmitted;
		}
		if (slots > 0)
			cl.propCursor = (cl.propCursor + examined) % slots;
	}

	// ---- then the sets told once a client, which wait on no record of their own ----
	//
	// A settled entity gets no record to carry a set, so the ids with one are walked here.
	//
	// On `present`, the acked belief: an event for an id a client does not hold is dropped
	// as an orphan, and `propsTold` would be set with nothing to bring it back.
	{
		unsigned int marked = 0;
		const WORD * const ids = PropsMarkedIds(marked);
		unsigned int examined = 0;
		for (unsigned int k = 0; (ids != NULL) && (k < marked); ++k)
		{
			++examined;
			const WORD id = ids[(cl.propTellCursor + k) % marked];
			// [Kaori-Chani] Nor while leaving, as the slots' walk, or it lands on the old occupant.
			if ((cl.present == NULL) || (id == 0) || (id >= SNAP_MAXID)
				|| (cl.present[id] == 0) || (cl.propsTold[id] != 0) || cl.leaving[id])
				continue;
			SnapProps tell;
			if (PropsToTell(id, tell) == false)
				continue;
			unsigned int words = 0;
			const unsigned int n = snapcl_WriteProps(id, tell, words);
			// [Kaori-Chani] As the slots' walk, one its actor left is passed over as told.
			if (n == 0)
			{
				cl.propsTold[id] = 1;
				++g_uvGone;
				continue;
			}
			// [Kaori-Chani] As the slots' walk, a set past the frame waits in its place.
			if (snapcl_PropsWait(n, budgetBytes))
			{
				--examined;
				++g_propsOutOfBytes;
				break;
			}
			SnapEmitRec & er = snapcl_PushPrefix(&s_propBuf[0], n, id, SNAPEMIT_PROPS);
			snapcl_PropsStaged(words, budgetBytes);
			er.prsent.slot = SNAPPROP_NOSLOT;
			er.prsent.gen = 0;
			er.prsent.id = id;
			er.prsent.offset = 0;	// assigned at layout
			// Optimistic, as the slot rows are: the repair clears it and the walk tells again.
			cl.propsTold[id] = 1;
			++g_propsTold;
		}
		if (marked > 0)
			cl.propTellCursor = (cl.propTellCursor + examined) % marked;
	}

	// ---- then psprite state, before the priority drain ----
	//
	// Ahead of the ranked drain as departures are, by whole-state inequality,
	// the cap only stopping the pass (9.2).
	{
		const SnapPSpriteState * const pspr = PSpriteCapture();
		unsigned int psprEmitted = 0;
		for (unsigned int pl = 0; pl < MAXPLAYERS; ++pl)
		{
			// The receiving client predicts its own psprites and must never be
			// overwritten by them (section 4.2).
			if (pl == client)
				continue;
			if (psprEmitted >= SNAPCL_PSPRITE_MAX)
				break;
			if (g_prefixBytes + (SNAP_EVENT_HEADER_MAX + SNAP_EVBYTES_PSPRITEHELD) > budgetBytes)
				break;
			// Which state, not how far in, qtics riding as in APPEAR.
			if ((PSpriteMoved(pspr[pl], cl.psprSent[pl]) == false) && (cl.psprDoubted[pl] == 0))
				continue;

			// Only for a client already told of the player's reserved id.
			const unsigned int rid = PlayerReservedId(pl);
			if ((rid == 0) || (rid >= SNAP_MAXID) || (cl.present[rid] == 0))
				continue;

			BYTE prec[SNAP_MAX_EVENT_BYTES];
			const unsigned int n = WritePSpriteBody(prec, pspr[pl]);
			SnapEmitRec & er = snapcl_PushPrefix(prec, n, (WORD)rid,
				SNAPEMIT_PSPRITE);

			er.psent.player = (WORD)pl;
			er.psent.offset = 0;		// assigned at layout
			er.psent.state = pspr[pl];

			cl.psprSent[pl] = pspr[pl];
			++psprEmitted;
			++g_psprEmitted;
		}
		if (psprEmitted >= SNAPCL_PSPRITE_MAX)
			++g_psprCapped;
	}

	// ---- then the local player's authoritative block ----
	//
	// Unconditional while the client has a pawn and staged before the budget
	// test, since a frame without it stalls reconciliation (5.2).
	{
		SnapLocalState local;
		const int cap = LocalCapture(client, local);
		if (cap == SNAPLOCAL_CAP_OK)
		{
			const unsigned int rid = PlayerReservedId(client);
			// The client's own reserved id, which needs no cl.present test.
			if ((rid != 0) && (rid < SNAP_MAXID))
			{
				BYTE lrec[SNAP_MAX_EVENT_BYTES];
				const unsigned int n = WriteLocalBody(lrec, ServerMapFrame(), local);
				snapcl_PushPrefix(lrec, n, (WORD)rid, SNAPEMIT_NOROW);
				++g_localEmitted;
				// Read back off the record written, not recomputed from the
				// cvar: this is the value the client will act on.
				if ((local.flags & SNAPLOCAL_AUTHORITATIVE) != 0)
					++g_localAuth;
			}
			else
			{
				++g_localNoId;
			}
		}
		else if (cap == SNAPLOCAL_CAP_SPECTATOR)
		{
			++g_localSpectator;
		}
		else if (cap == SNAPLOCAL_CAP_NOCLIENT)
		{
			++g_localNoClient;
		}
		else
		{
			++g_localNoPawn;
		}
	}

	// ---- then entity updates, in priority order ----
	//
	// Each dirty entity's band, then the bands drained, in two linear passes.
	static TArray<unsigned int> s_tier[SNAPCL_TIERS];
	static TArray<DWORD> s_mask;
	static TArray<BYTE> s_forced;
	// The change mask before `unacked` widens it, for the fresh metric.
	static TArray<DWORD> s_changed;
	unsigned int cosmeticCount = 0;
	unsigned int cosmeticPosCount = 0;
	unsigned int culledCount = 0;		// demoted by the interest cull

	for (unsigned int t = 0; t < SNAPCL_TIERS; ++t)
	{
		s_tier[t].Clear();
		g_lastTierCount[t] = 0;
		g_lastTierSize[t] = 0;
	}
	if (s_mask.Size() < worldCount)
		s_mask.Resize(worldCount);
	if (s_forced.Size() < worldCount)
		s_forced.Resize(worldCount);
	if (s_changed.Size() < worldCount)
		s_changed.Resize(worldCount);

	const bool bView = (views.count > 0);

	if (worldCount > 0)
		cl.scanStart %= worldCount;
	else
		cl.scanStart = 0;

	for (unsigned int step = 0; step < worldCount; ++step)
	{
		// Rotating start so that, within a band, the same entities do not
		// always sit at the front.
		const unsigned int i = (cl.scanStart + step) % worldCount;
		const SnapEntityState& cur = world[i];
		// [MGOOOOOO] What this client's own player's body made, which its own copy of that body made there, and what the server keeps from it.
		if (OwnMade(client, cur.id) || (pInWorld[cur.id] == 0))
		{
			s_mask[i] = 0;
			continue;
		}

		// Branches first, ahead of the `mask == 0` exit, which would drop one
		// on an entity with nothing else to send.
		if (bView && BranchedThisTic(cur.id))
		{
			const int dist = snapcl_ViewDist(views, cur);
			const int stale = (int)(WORD)((WORD)frame - cl.lastSentFrame[cur.id]);

			// Map units per tic, not fixed_t: the census buckets at 8 units.
			// [Kaori-Chani] The narrowing to int is written out because a 48.16 shifted right by
			// FRACBITS is still a fixed_t, which must not land in the census as if it were units.
			int vel = (int)(DequantVel(cur.qvx) >> FRACBITS); if (vel < 0) vel = -vel;
			int vy = (int)(DequantVel(cur.qvy) >> FRACBITS); if (vy < 0) vy = -vy;

			// The corpse bit alone misses every exploding missile.
			// [Kaori-Chani] And every barrel.
			const bool bTerminal = ComputeEventTerminal((cur.misc & SNAPMISC_CORPSE) != 0,
				(priority != NULL) ? priority[i] : 0);
			BranchCensus(dist, stale, vel + vy, bTerminal);

			// Queued on entity state's radius for an entity the client already
			// believes in, since it could not apply one otherwise.
			// [Kaori-Chani] A death at any distance (ComputeEventSends).
			if ((cl.present[cur.id] != 0)
				&& ComputeEventSends(dist, (int)fua_snap_cull_dist, bTerminal))
			{
				QueueEvent(client, (WORD)cur.id, SNAPEV_BRANCH, cur,
					frame, gameTic, bTerminal, dist > (int)fua_snap_cull_dist);
			}
		}

		// [Doruk-Aksoy] A zero-tic detour, such as Thing_Activate's through Active, named by the state it entered, which a branch to where it landed never names.
		WORD detourQ = SNAP_STATE_UNKNOWN;
		if (bView && DetouredThisTic(cur.id, detourQ)
			&& ComputeDetourSends(true, cl.present[cur.id] != 0,
				snapcl_ViewDist(views, cur) <= (int)fua_snap_cull_dist))
		{
			SnapEntityState detour = cur;
			detour.qstate = detourQ;
			QueueEvent(client, (WORD)cur.id, SNAPEV_DETOUR, detour, frame, gameTic, false);
		}

		// [Kaori-Chani] A teleport, to a client that already believes in the entity, as a branch.
		if (bView && TeleportedThisTic(cur.id) && (cl.present[cur.id] != 0))
		{
			if (ComputeTeleportGoesTo(cur.id <= MAXPLAYERS, snapcl_ViewDist(views, cur),
				(int)fua_snap_cull_dist))
				QueueEvent(client, (WORD)cur.id, SNAPEV_TELEPORT, cur, frame, gameTic, false);
		}

		DWORD mask;
		DWORD changed;
		bool transition = false;
		// Leaving too: back in the world before its leave folded, so the client
		// may already have dropped it (see `leaving`).
		if ((cl.present[cur.id] == 0) || cl.leaving[cur.id])
		{
			mask = EnterMask(cur);
			changed = mask;			// an enter is entirely new information
		}
		else
		{
			const SnapEntityState& was = cl.sent[cur.id];
			mask = DiffMask(was, cur);

			// Position withheld while the client's extrapolation of a missile
			// suppressible in `was` and `cur` stays accurate.
			if ((fua_snap_missile_predict > 0) && ((mask & SNAPGRP_POS) != 0)
				&& IsSuppressible(was.misc)
				&& IsSuppressible(cur.misc))
			{
				const WORD posAt = cl.lastPosFrame[cur.id];
				const unsigned int dt = (posAt == 0) ? 0xFFFF
					: snapcl_Thawed(cur.id, (WORD)((WORD)frame - posAt), gameTic);

				// Never past what the client can extrapolate, or it freezes it.
				if ((dt == 0) || (dt > SNAP_BALLISTIC_MAX_TICS))
				{
					if (dt != 0)
						++g_predExpired;
				}
				else
				{
					double px, py, pz;
					ExtrapBallistic(was, (double)dt, px, py, pz);
					const double dx = px - (double)DequantPos(cur.qx);
					const double dy = py - (double)DequantPos(cur.qy);
					const double dz = pz - (double)DequantPos(cur.qz);
					const double err = sqrt(dx * dx + dy * dy + dz * dz) / 65536.0;

					if (err <= (double)(int)fua_snap_missile_predict)
					{
						mask &= ~(DWORD)(SNAPGRP_POS | SNAPGRP_POSZ);
						++g_predHeld;
						if ((unsigned int)err > g_predWorst)
							g_predWorst = (unsigned int)err;
					}
					else
						++g_predSent;
				}
			}

			mask |= LaunchOwes(was, cur);

			// The gravity class by the law from `was`, velocity within a
			// quantum, elapsed time in frames, which catch-up fails safe on.
			const BYTE lawGroups = SNAPGRP_POS | SNAPGRP_POSZ | SNAPGRP_VELMISC;
			// cur's class: a reference is built by merging groups, which never
			// carry it, so was.classId reads 0.
			double lawG = 0.0;
			bool bOldZ = false;
			if ((fua_snap_missile_predict > 0) && ((mask & lawGroups) != 0)
				&& IsGravBallistic(was.misc) && IsGravBallistic(cur.misc)
				&& LawAt(cur.classId, DequantPos(was.qx), DequantPos(was.qy), lawG, bOldZ))
			{
				const WORD posAt = cl.lastPosFrame[cur.id];
				const unsigned int dt = (posAt == 0) ? 0xFFFF
					: snapcl_Thawed(cur.id, (WORD)((WORD)frame - posAt), gameTic);
				if ((dt == 0) || (dt > SNAP_BALLISTIC_MAX_TICS))
				{
					if (dt != 0)
						++g_lawExpired;
				}
				else
				{
					const double g = lawG;
					const double n = (double)dt;
					const double vz0 = (double)DequantVel(was.qvz);
					double px, py, pz;
					ExtrapLaw(was, vz0, n, g, bOldZ, px, py, pz);
					const double dx = px - (double)DequantPos(cur.qx);
					const double dy = py - (double)DequantPos(cur.qy);
					const double dz = pz - (double)DequantPos(cur.qz);
					const double err = sqrt(dx * dx + dy * dy + dz * dz) / 65536.0;
					const double dvz = (vz0 - g * n) - (double)DequantVel(cur.qvz);
					const bool bVelLaw = (fabs(dvz) <= (double)DequantVel(1))
						&& (was.qvx == cur.qvx) && (was.qvy == cur.qvy)
						&& (was.misc == cur.misc) && (was.effects == cur.effects);
					if (err > (double)(int)fua_snap_missile_predict)
						++g_lawSentPos;
					else if (bVelLaw == false)
						++g_lawSentVel;
					else
					{
						mask &= ~(DWORD)lawGroups;
						++g_lawHeld;
						if ((unsigned int)err > g_lawWorst)
							g_lawWorst = (unsigned int)err;
					}
				}
			}

			// [Doruk-Aksoy] features/actor-hold: a client runs a state on by itself, so it is told the state as a hold begins and ends, and every change while one lasts.
			const SnapFlagWords * const pHeldWords = CapturedFlagWords(cur.id);
			const bool bHeld = (pHeldWords != NULL) && ((pHeldWords->w[SNAPFW_FUAFLAGS] & FUAF_HELD) != 0);
			const bool bHoldOwed = ComputeHoldOwesState(HoldEdgeOf(cur.id), cl.toldHoldEdge[cur.id]);
			if (bHoldOwed)
				mask |= SNAPGRP_APPEAR;

			// Appearance suppression: APPEAR withheld while the walk from what
			// the client holds reaches the server's state.
			// [Kaori-Chani] Never an end's, whose state is one to run and not to be in (ended.md).
			if (fua_snap_appear_predict && ((mask & SNAPGRP_APPEAR) != 0) && (bHeld == false) && (bHoldOwed == false)
				&& (RecordEnds(cur.id <= MAXPLAYERS, cur.misc) == false)
				&& !(fua_snap_appear_exempt && AppearExempt((WORD)cur.id)))
			{
				const WORD apAt = cl.lastAppearFrame[cur.id];
				const int dt = (apAt == 0) ? 0
					: (int)snapcl_Thawed(cur.id, (WORD)((WORD)frame - apAt), gameTic);
				int why = SNAPUW_NONE;
				// [Kaori-Chani] The actor's own ALWAYSFAST and NEVERFAST, as FLAGS carries them.
				const SnapFlagWords * const pWords = CapturedFlagWords(cur.id);
				// [Doruk-Aksoy] features/subtic: the states the actor plays sped, which the walk's whole tics cannot time.
				const int r = AppearDerivable(cur.classId, was.qstate,
					was.qtics, dt, cur.qstate, (pWords != NULL) ? pWords->w[SNAPFW_FLAGS5] : 0,
					&why, TimedActorByNetID(cur.id));
				const unsigned int apop = snapcl_AppearPop(cur.id);
				if (r == SNAP_APPEAR_DERIVABLE)
				{
					mask &= ~(DWORD)SNAPGRP_APPEAR;
					++g_apHeld[apop];
				}
				else if (r == SNAP_APPEAR_DIVERGED)
					++g_apDiverged[apop];
				else
					++g_apUnwalkable[apop];
				// [Kaori-Chani] The unwalkable census takes every decision, by class and reason.
				NoteAppearDecision(cur.classId, why);
			}

			// The corpse bit newly set: a death, the one branch promoted.
			if ((cur.misc & 1) && ((was.misc & 1) == 0))
				transition = true;

			if (RecordEnds(cur.id <= MAXPLAYERS, cur.misc))
			{
				if ((priority != NULL) && (priority[i] & SNAPPRI_ENDCOPY))
					cl.endAgain[cur.id] = 1;
				const DWORD owed = cl.endAgain[cur.id] ? EndOwes(cl.believed[cur.id], cur) : 0;
				cl.endAgain[cur.id] = (owed != 0) ? 1 : 0;
				mask |= owed | EndOwes(was, cur);
			}

			changed = mask;

			// Re-send any group left in doubt by an unacknowledged frame, even
			// if it currently matches what the client acknowledged.
			mask |= cl.unacked->Of(cur.id) | cl.doubted->Of(cur.id);

			// The gravity class's position and velocity travel together, so
			// lastPosFrame is both groups' reference tic.
			if (IsGravBallistic(cur.misc) && (mask & lawGroups))
				mask |= lawGroups;

			// ...but not every frame, or unacked re-sends would spin on an idle
			// budget (lastSentFrame not stamped, which this reads).
			if (((changed & SNAPGRP_GROUPMASK) == 0) && (mask != 0))
			{
				const WORD sentAt = cl.lastSentFrame[cur.id];
				// Never sent: not a re-send, let it through.
				if (sentAt != 0)
				{
					const unsigned int sinceSent =
						(unsigned int)(WORD)((WORD)frame - sentAt);
					// One frame of margin over the pending depth, so a client
					// whose acks are merely slow is not treated as lossy.
					const unsigned int ackWindow = cl.pending.Size() + 1;
					if (sinceSent <= ackWindow)
						continue;
				}
			}

			if (mask == 0)
			{
				// Nothing outstanding, so its age, frames spent wanting to be
				// sent and losing, is stamped.
				cl.lastSentFrame[cur.id] = (WORD)frame;
				continue;			// unchanged, and nothing in doubt
			}
		}

		s_mask[i] = mask;
		s_changed[i] = changed;

		++g_owedTotal;
		for (unsigned int g = 0; g < SNAP_GROUP_COUNT; ++g)
			if (mask & GroupBit(g))
				++g_owedByGroup[g];

		// Frames since this entity was last emitted, in 1, 3 and 10 s buckets.
		const WORD emitAt = cl.lastSentFrame[cur.id];
		const unsigned int since = (emitAt == 0) ? 0xFFFF : (unsigned int)((WORD)((WORD)frame - emitAt));
		const int sb = (since < 35) ? 0 : (since < 105) ? 1 : (since < 350) ? 2 : 3;
		++g_owedStale[sb];
		if (mask & (SNAPGRP_POS | SNAPGRP_POSZ))
			++g_owedPosStale[sb];

		const WORD sentAt = cl.lastSentFrame[cur.id];
		const unsigned int age = (sentAt == 0) ? SNAPCL_AGE_FORCE
			: (unsigned int)(WORD)((WORD)frame - sentAt);

		// Never actually refreshed reads as overdue for refresh, which is the
		// safe direction: it costs one record, not a permanently frozen ghost.
		const WORD refreshAt = cl.lastRefreshFrame[cur.id];
		const unsigned int refreshAge = (refreshAt == 0) ? SNAPCL_AGE_COSMETIC
			: (unsigned int)(WORD)((WORD)frame - refreshAt);

		const BYTE pri = (priority != NULL) ? priority[i] : 0;
		bool forced = false, cosmetic = false, culled = false;
		unsigned int distBucket = 0;
		bool inFront = true;
		unsigned int tier = snapcl_Tier(cur, pri, mask,
			views, age, refreshAge, forced, cosmetic, culled,
			distBucket, inFront, fillMode, transition);

		if (tier < SNAPCL_TIERS_REPORT)
		{
			++g_bandRecs[tier];
			if (mask & (SNAPGRP_POS | SNAPGRP_POSZ))
				++g_bandPos[tier];
		}

		// Re-entry, an edge from held (the last three bands, or culled) to
		// serviceable, read from the resulting band.
		{
			const BYTE heldNow = (culled || (tier >= SNAPCL_TIER_REFRESH)) ? 1 : 0;
			const BYTE heldBefore = cl.wasHeld[cur.id];
			cl.wasHeld[cur.id] = heldNow;

			if (heldBefore && (heldNow == 0))
			{
				++g_reentrySeen;
				const unsigned int a = refreshAge;
				const int rb = (a < 35) ? 0 : (a < 105) ? 1 : (a < 210) ? 2 : (a < 420) ? 3 : 4;
				++g_reentryHist[rb];
			}
		}

		// The contested set by ring and in front, withheld ones left out.
		if (bView && (cosmetic == false))
		{
			if (distBucket < (unsigned int)SNAPCL_DIST_BUCKETS)
			{
				g_censusByDist[distBucket]++;
				if (inFront)
					g_censusFrontByDist[distBucket]++;
			}
			g_censusContested++;
			if (inFront)
				g_censusFront++;
		}
		s_forced[i] = forced ? 1 : 0;

		// The quota's denominator: held entities owing position.
		const bool owesPos = ((mask & (SNAPGRP_POS | SNAPGRP_POSZ)) != 0);
		if (owesPos && (cosmetic || (culled && (cosmetic == false))))
			++cosmeticPosCount;

		if (cosmetic)
		{
			++cosmeticCount;

			// A cosmetic record was declined, not refused, so it earns no
			// starvation credit.
			cl.lastSentFrame[cur.id] = (WORD)frame;
		}

		// The same for the cull, counted once into `withheld`.
		if (culled && (cosmetic == false))
		{
			++culledCount;
			cl.lastSentFrame[cur.id] = (WORD)frame;
		}
		s_tier[tier].Push(i);
	}

	// Pass 2: drain bands in order.
	unsigned int emitted = 0, considered = 0, forcedEmitted = 0;

	// Records telling the client something new, not a re-send awaiting an ack.
	unsigned int freshEmitted = 0;
	unsigned int resendEmitted = 0;		// records carrying nothing new
	unsigned int resendBytes = 0;		// group bytes present only for the ack
	bool budgetHit = false;

	// The refresh bands drain first on quotas sized to cycle their population
	// in their interval, clamped, past which the interval stretches.
	const SnapBandQuota refresh = ComputeBandQuota(cl.lastCosmeticCount, SNAPCL_AGE_COSMETIC,
		(fua_snap_refresh_max > 0) ? (unsigned int)fua_snap_refresh_max : 0,
		cl.lastRefreshWanted);
	unsigned int refreshQuota = refresh.quota;
	// Clamped, so the interval is not met, which is reported once per client.
	if (refresh.bWarn)
		Printf("[snap] refresh clamped: client %u wanted %u/frame, capped at %d - its"
			" cosmetic interval is now ~%.1f s, not %d s\n",
			client, refresh.wanted, (int)fua_snap_refresh_max,
			(double)SNAPCL_AGE_COSMETIC * (double)refresh.wanted
			/ (double)(int)fua_snap_refresh_max / (double)TICRATE,
			SNAPCL_AGE_COSMETIC / TICRATE);

	// The same for appearance, capped at SNAPCL_ANIMREF_MAX (5.1).
	const SnapBandQuota animref = ComputeBandQuota(cl.lastAnimrefCount,
		(unsigned int)(int)fua_snap_animref_interval, (unsigned int)SNAPCL_ANIMREF_MAX,
		cl.lastAnimrefWanted);
	unsigned int animrefQuota = animref.quota;
	if (animref.bWarn)
		Printf("[snap] animref clamped: client %u wanted %u/frame, capped at %d - its"
			" appearance interval is now ~%.1f s, not %.1f s\n",
			client, animref.wanted, (int)SNAPCL_ANIMREF_MAX,
			(double)(int)fua_snap_animref_interval * (double)animref.wanted
			/ (double)SNAPCL_ANIMREF_MAX / (double)TICRATE,
			(double)(int)fua_snap_animref_interval / (double)TICRATE);

	// The cvar may clamp this band, never close it: at zero the far tier freezes
	// and appearance suppression loses its only unbiased sample.
	if (animrefQuota == 0)
		animrefQuota = 1;
	cl.lastAnimrefQuota = animrefQuota;

	const unsigned int refreshCeiling = g_prefixBytes + (budgetBytes / SNAPCL_REFRESH_CAP_DIV);
	unsigned int refreshEmitted = 0;
	unsigned int animrefEmitted = 0;

	// The forced and absence bands take at most half the budget.
	const unsigned int agingCap = g_prefixBytes + (budgetBytes / 2);

	// The reserve for the bands below d0, each held to a slice by population
	// and then spent again unrestricted (9.2; 0 off).
	unsigned int reservePop = 0;
	for (unsigned int t = SNAPCL_TIER_DIST + 1; t <= SNAPCL_TIER_DISTLAST; ++t)
		reservePop += s_tier[t].Size();

	unsigned int reservedBytes = 0;
	unsigned int reservedBase = 0;
	g_lastReserveAllowed = g_lastReserveSpent = 0;
	g_lastReserveCapped = g_lastReserveDrained = 0;
	if ((fua_snap_bandreserve > 0) && (reservePop > 0))
	{
		unsigned int pct = (unsigned int)fua_snap_bandreserve;
		if (pct > 100)
			pct = 100;
		reservedBytes = (budgetBytes * pct) / 100;
	}

	// Events first, within their share, so a brief transition keeps its frame.
	snapcl_WriteEvents(cl, budgetBytes, frame);

	// The cursor starts at what the staged prefix will occupy.
	unsigned int emitBytes = g_prefixBytes;

	for (unsigned int pass = 0; (pass < 4) && (budgetHit == false); ++pass)
	{
		// The four passes of clienttrack.md's step 7, the reserve after
		// pass 1, whose aging cap it would otherwise spend through.
		if ((pass == 2) && (reservedBytes == 0))
			continue;

		// Taken at the start of the reserved pass, so its ceilings measure from
		// what the earlier passes already spent.
		unsigned int cumReservePop = 0;
		if (pass == 2)
		{
			reservedBase = emitBytes;
			g_lastReserveAllowed = reservedBytes;
		}

		unsigned int tFirst, tLast;
		switch (pass)
		{
		case 0:  tFirst = SNAPCL_TIER_REFRESH; tLast = SNAPCL_TIER_ANIMREFRESH; break;
		case 1:  tFirst = SNAPCL_TIER_OVERDUE; tLast = SNAPCL_TIER_MISSILE;  break;
		case 2:  tFirst = SNAPCL_TIER_DIST + 1; tLast = SNAPCL_TIER_DISTLAST; break;
		default: tFirst = SNAPCL_TIER_OVERDUE; tLast = SNAPCL_TIER_COSMETIC; break;
		}

		for (unsigned int t = tFirst; (t <= tLast) && (budgetHit == false); ++t)
		{
			if ((pass != 0) && ((t == SNAPCL_TIER_REFRESH) || (t == SNAPCL_TIER_ANIMREFRESH)))
				continue;			// already drained above

			// The missile band's ceiling, against a burst taking the frame.
			unsigned int tierCeiling = 0;
			if ((t == SNAPCL_TIER_MISSILE) && (fua_snap_missile_share > 0))
			{
				unsigned int pctM = (unsigned int)fua_snap_missile_share;
				if (pctM > 100)
					pctM = 100;
				tierCeiling = emitBytes + (budgetBytes * pctM) / 100;
			}

			// The reserved pass covers the DISTANCE bands only; its range
			// already excludes everything else, so no skip is needed here.

			// The absence bands, ENTER too, capped so they cannot starve d0.
			unsigned int cap = (pass == 0) ? refreshCeiling : budgetBytes;
			if ((tierCeiling > 0) && (tierCeiling < cap))
				cap = tierCeiling;		// missile band ceiling, see above
			if ((pass != 0) && (t <= SNAPCL_TIER_ENTER) && (agingCap < cap))
				cap = agingCap;

			// The reserved pass's cumulative ceiling, growing by each band's
			// slice, so a band's surplus passes to the next.
			if (pass == 2)
			{
				cumReservePop += s_tier[t].Size();
				const unsigned int ceiling = reservedBase
					+ (unsigned int)(((QWORD)reservedBytes * cumReservePop) / reservePop);
				if (ceiling < cap)
					cap = ceiling;
			}

			bool bandStoppedOnCap = false;

			// Each band is walked from its persistent cursor, so late spawns
			// are not served last.
			const unsigned int bandSize = s_tier[t].Size();
			const unsigned int startAt = (bandSize > 0)
				? (cl.bandCursor[t] % bandSize) : 0;
			unsigned int walked = 0;

			for (unsigned int kk = 0; kk < bandSize; ++kk)
			{
				const unsigned int k = (startAt + kk) % bandSize;
				const unsigned int i = s_tier[t][k];
				++walked;
				const SnapEntityState& cur = world[i];
				DWORD mask = s_mask[i];

				// Served already, s_mask being cleared on emit.
				if (mask == 0)
					continue;

				++considered;

				// A quota per refresh band in pass 0.
				if (pass == 0)
				{
					if ((t == SNAPCL_TIER_REFRESH) && (refreshEmitted >= refreshQuota))
						break;
					if ((t == SNAPCL_TIER_ANIMREFRESH) && (animrefEmitted >= animrefQuota))
						break;
				}

				// [Kaori-Chani] The record's own bytes, with the widest id, as FLAGS's worst case
				// would stop most records short.
				const WORD classId = (mask & SNAPGRP_ENTER) ? cur.classId : 0;
				const WORD targetId = (mask & SNAPGRP_ENTER) ? EnterTarget(cur.id) : 0;
				const BYTE shooterGen = (mask & SNAPGRP_ENTER) ? EnterTargetGen(cur.id) : 0;
				const SnapVelFrac* const pFrac = (mask & SNAPGRP_ENTER)
					? EnterVelFrac(cur.id) : NULL;
				if (emitBytes + SNAP_IDGAP_MAXBYTES
					+ RecordBodyBytes(ServerMapFrame(), mask, cur, targetId, pFrac) > cap)
				{
					// Each cap means what clienttrack.md's rule says, the
					// budget alone stopping everything.
					const bool agingCapped = (pass != 0) && (t <= SNAPCL_TIER_ENTER)
						&& (cap == agingCap) && (agingCap < budgetBytes);
					const bool sliceCapped = (pass == 2) && (cap < budgetBytes);

					// The missile ceiling stops that band only.
					const bool missileCapped = (t == SNAPCL_TIER_MISSILE)
						&& (tierCeiling > 0) && (cap == tierCeiling);
					if (sliceCapped)
					{
						++g_lastReserveCapped;	// band stopped by its own ceiling
						bandStoppedOnCap = true;
					}
					if ((pass != 0) && (agingCapped == false) && (sliceCapped == false)
						&& (missileCapped == false))
						budgetHit = true;
					break;			// next band (or done, if budgetHit)
				}

				if ((priority != NULL) && (priority[i] & SNAPPRI_TERMINAL))
					++g_terminalEmitted;

				if (targetId != 0)
					++g_targetEnters;

				// The wait of this client's own missile from spawn to its enter
				// leaving, measured at the emit.
				if (mask & SNAPGRP_ENTER)
				{
					int spawnTic = 0;
					if (OwnMissileFirstEnter(cur.id, client, spawnTic))
					{
						const int wait = (int)gameTic - spawnTic;
						++g_ownEnterN;
						if (wait > (int)g_ownEnterWorst)
							g_ownEnterWorst = (unsigned int)wait;
						++g_ownEnterHist[ComputeOwnEnterBucket(wait)];
					}
				}

				// What the client will hold once this lands, which the checksum
				// is stamped from, so a withheld group is no desync.
				const DWORD sentMask = mask & SNAPGRP_GROUPMASK;
				SnapEntityState willHold = cl.sent[cur.id];
				if (mask & SNAPGRP_ENTER)
					StartEnter(willHold, cur.id, cur.classId);
				MergeGroups(willHold, ServerMapFrame(), cur, sentMask);

				// Encoded now, laid out later: the payload offset is not known
				// until emission order is fixed, so it is patched at layout.
				SnapEmitRec er;
				const unsigned int n = WriteRecordBody(er.bytes, ServerMapFrame(),
					mask, classId, cur, &willHold, targetId, CapturedFlagWords(cur.id), pFrac,
					shooterGen, CapturedSyncValues(cur.id, mask));
				er.id = cur.id;
				er.kind = SNAPEMIT_ENTITY;
				er.len = (WORD)n;
				er.firstDeath = false;
				er.firstEnd = (priority != NULL) && ((priority[i] & SNAPPRI_FIRSTEND) != 0);
				er.census = true;
				er.censusTier = t;
				er.censusMask = mask;
				er.censusState = cur;
				er.sent.id = cur.id;
				er.sent.left = false;
				er.sent.entered = ((mask & SNAPGRP_ENTER) != 0);
				er.sent.sentMask = sentMask;
				er.sent.holdEdge = HoldEdgeOf(cur.id);
				if (er.sent.entered && cl.present[cur.id])
					++g_reentersInFlight;
				er.sent.offset = 0;		// assigned at layout
				er.sent.state = cur;
				g_emitRecs.Push(er);
				emitBytes += n + SNAP_REC_IDBYTES_RAW;	// see g_prefixBytes
				NoteCosmeticRecord(cur.id, n + SNAP_REC_IDBYTES_RAW);
				s_mask[i] = 0;			// served; do not revisit in the mop-up pass
				cl.unacked->Mark(cur.id, sentMask);
				cl.endAgain[cur.id] = 0;

				// The same merge the checksum was stamped from, assigned.
				cl.sent[cur.id] = willHold;

				// Fresh unless its change mask before widening was empty.
				const DWORD chg = s_changed[i];
				if ((chg & SNAPGRP_GROUPMASK) != 0)
					++freshEmitted;
				else
					++resendEmitted;

				// The bytes of groups present only because unacked, sized from
				// the state written.
				{
					const DWORD widened = mask & SNAPGRP_GROUPMASK
						& ~(chg & SNAPGRP_GROUPMASK);
					if (widened != 0)
						resendBytes += GroupBytesFor(ServerMapFrame(), widened, cur);
				}

				cl.lastSentFrame[cur.id] = (WORD)frame;

				// Only a real emit clears the refresh clock; this is the one place
				// the client has actually been told something.
				cl.lastRefreshFrame[cur.id] = (WORD)frame;

				// Stamped from sentMask, so a withheld group cannot claim to have
				// travelled.
				if (CarriesPlace(sentMask))
					cl.lastPosFrame[cur.id] = (WORD)frame;
				if (sentMask & SNAPGRP_APPEAR)
				{
					cl.lastAppearFrame[cur.id] = (WORD)frame;
					cl.toldHoldEdge[cur.id] = HoldEdgeOf(cur.id);
				}

				++emitted;
				if (pass == 0)
				{
					if (t == SNAPCL_TIER_ANIMREFRESH)
						++animrefEmitted;
					else
						++refreshEmitted;
				}
				++g_lastTierCount[t];
				if (s_forced[i])
					++forcedEmitted;
			}

			// Resumes next frame past what was walked, skips included.
			if (bandSize > 0)
				cl.bandCursor[t] = (startAt + walked) % bandSize;

			// A band walked through without a cap was drained, not capped.
			if ((pass == 2) && (budgetHit == false) && (bandStoppedOnCap == false))
				++g_lastReserveDrained;
		}

		if (pass == 2)
			g_lastReserveSpent = emitBytes - reservedBase;
	}

	// Count everything the budget could not carry, for diagnostics.
	unsigned int dirtyTotal = 0;
	for (unsigned int t = 0; t < SNAPCL_TIERS; ++t)
	{
		g_lastTierSize[t] = s_tier[t].Size();
		dirtyTotal += s_tier[t].Size();
	}
	g_lastDeferred = dirtyTotal - emitted;
	g_lastForced = forcedEmitted;
	g_lastFresh = freshEmitted;
	g_lastResend = resendEmitted;
	g_lastResendBytes = resendBytes;

	// The whole withheld set, or the quota would shrink as its backlog grew.
	const unsigned int withheld = cosmeticCount + culledCount
		+ s_tier[SNAPCL_TIER_REFRESH].Size();
	g_lastCosmetic = withheld;

	// Sized by the holds owing position, whose staleness it bounds.
	cl.lastCosmeticCount = cosmeticPosCount +s_tier[SNAPCL_TIER_REFRESH].Size();

	cl.lastAnimrefCount = s_tier[SNAPCL_TIER_ANIMREFRESH].Size();

	// ---- layout: sort, estimate, cut, encode ----
	//
	// Emission order is decided here alone, the entity records sorted by id
	// (insertion sort over a partly ordered few hundred).
	for (unsigned int i = 1; i < g_emitRecs.Size(); ++i)
	{
		const SnapEmitRec v = g_emitRecs[i];
		unsigned int j = i;
		while ((j > 0) && (g_emitRecs[j - 1].id > v.id))
		{
			g_emitRecs[j] = g_emitRecs[j - 1];
			--j;
		}
		g_emitRecs[j] = v;
	}

	// Emission order in one list of pointers, the prefix then the records.
	s_emit.Clear();
	for (unsigned int e = 0; e < g_prefixRecs.Size(); ++e)
		s_emit.Push(&g_prefixRecs[e]);
	for (unsigned int e = 0; e < g_emitRecs.Size(); ++e)
		s_emit.Push(&g_emitRecs[e]);

	// Each record's estimated start, every id a gap, which the cut at
	// chunkBytes - 1 bounds (capture.md).
	unsigned int estBytes = 0;
	{
		SnapIdCursor est;
		IdCursorReset(est);
		for (unsigned int e = 0; e < s_emit.Size(); ++e)
		{
			s_bounds.Push(estBytes);
			estBytes += RecordIdBytes(s_emit[e]->id, est) + s_emit[e]->len;
			est.prev = s_emit[e]->id;
			est.first = false;
		}
	}

	// Resume the rotation past what we looked at, so a budgeted scan cannot
	// keep examining the same slice.
	if (worldCount > 0)
		cl.scanStart = (cl.scanStart + (considered ? considered : 1)) % worldCount;

	// A frame with no bytes is never recorded as pending, as nothing acks it.
	if (estBytes == 0)
		return 0;

	// ---- split into datagrams ----
	//
	// Cuts on records, each chunk's pending entry holding its own records, and
	// sequences consumed only here.
	s_bounds.Push(estBytes);		// terminator: the last record ends here

	// The cut (ComputeChunkCuts): one pass over the boundaries, by record.
	s_cuts.Resize(s_emit.Size());
	s_cuts.Resize(ComputeChunkCuts(&s_bounds[0], s_bounds.Size(), chunkBytes, &s_cuts[0]));

	// [Kaori-Chani] The ids whose death's first copy this frame carries, all of them in the prefix.
	static TArray<WORD> s_died;
	s_died.Clear();
	for (unsigned int e = 0; e < g_prefixRecs.Size(); ++e)
	{
		if (g_prefixRecs[e].firstDeath)
			s_died.Push(g_prefixRecs[e].id);
	}

	// ---- encode: lay the records into the payload, chunk by chunk ----
	//
	// Each pending row goes to the chunk being written, whose range is taken
	// from the bytes written.
	const int afterTic = cl.sentTic;
	cl.sentTic = (int)gameTic;
	for (unsigned int c = 0; c < s_cuts.Size(); ++c)
	{
		const unsigned int firstRec = s_cuts[c];
		const unsigned int lastRec =
			(c + 1 < s_cuts.Size()) ? s_cuts[c + 1] : s_emit.Size();

		SnapPendingFrame pf;
		pf.seq = cl.nextSeq++;
		pf.frame = frame;
		pf.gameTic = (int)gameTic;
		pf.afterTic = afterTic;
		pf.sawUnknown = false;
		pf.lost = false;
		pf.lostUnproven = false;
		pf.freeze.bTold = false;

		SnapChunk ch;
		ch.offset = out.Size();
		ch.seq = pf.seq;
		ch.firstDeath = false;
		ch.tellsEnd = false;

		// The id base restarts here alone, so a chunk decodes on its own.
		SnapIdCursor ids;
		IdCursorReset(ids);

		for (unsigned int e = firstRec; e < lastRec; ++e)
		{
			SnapEmitRec & er = *s_emit[e];
			const unsigned int recOffset = out.Size();
			BYTE idbuf[SNAP_IDGAP_MAXBYTES];
			const unsigned int idBytes = WriteRecordId(idbuf, er.id, ids);
			for (unsigned int b = 0; b < idBytes; ++b)
				out.Push(idbuf[b]);
			const BYTE * const pBytes = (er.len > SNAP_MAX_EMIT_BYTES)
				? &g_prefixWide[er.wideAt] : er.bytes;
			for (unsigned int b = 0; b < er.len; ++b)
				out.Push(pBytes[b]);
			if (er.firstDeath)
				ch.firstDeath = true;
			if (snapcl_TellsEnd(er, s_died))
				ch.tellsEnd = true;
			if (er.kind == SNAPEMIT_ENTITY)
			{
				er.sent.offset = recOffset;
				pf.records.Push(er.sent);
			}
			else if (er.kind == SNAPEMIT_PSPRITE)
			{
				er.psent.offset = recOffset;
				pf.psprRecords.Push(er.psent);
			}
			else if (er.kind == SNAPEMIT_MOVER)
			{
				er.msent.offset = recOffset;
				pf.moverRecords.Push(er.msent);
			}
			else if (er.kind == SNAPEMIT_PROPS)
			{
				er.prsent.offset = recOffset;
				pf.propRecords.Push(er.prsent);
			}
			else if (er.kind == SNAPEMIT_FREEZE)
				pf.freeze = er.frsent;
			if (fua_snap_wirecensus && er.census)
				snapcl_CensusRecord(er.censusTier, er.id, er.censusMask,
					idBytes + er.len, idBytes, recOffset, er.censusState);
		}

		ch.length = out.Size() - ch.offset;
		chunks.Push(ch);
		cl.pending.Push(pf);
	}

	// One client frame's emitted ids are complete, which the sorted-gap census
	// needs.
	if (fua_snap_wirecensus)
		snapcl_CensusFrameEnd(chunks);

	return out.Size();
}

//*****************************************************************************
//	DIAGNOSTICS

unsigned int zx::netsnapshot::PendingFrames(unsigned int client)
{
	return (client < MAXPLAYERS) ? g_clients[client].pending.Size() : 0;
}

unsigned int zx::netsnapshot::BelievedCount(unsigned int client)
{
	return (client < MAXPLAYERS) ? g_clients[client].believedCount : 0;
}

unsigned int zx::netsnapshot::LastAckedSeq(unsigned int client)
{
	return (client < MAXPLAYERS) ? g_clients[client].lastAckedSeq : 0;
}

// [Kaori-Chani] The newest sequence given out, which an ack lag is measured
// back from; nextSeq is the one the next datagram will take.
unsigned int zx::netsnapshot::NewestSentSeq(unsigned int client)
{
	if (client >= MAXPLAYERS)
		return 0;
	const unsigned int next = g_clients[client].nextSeq;
	return (next > 0) ? (next - 1) : 0;
}

// Every active client's health, the max pending depth being the signal.
void zx::netsnapshot::AggregateHealth(SnapClientHealth& out)
{
	out.activeClients = 0;
	out.believedAvg = 0;
	out.believedMax = 0;
	out.pendingAvg = 0;
	out.pendingMax = 0;
	out.rebaselines = g_rebaselines;

	QWORD believedSum = 0, pendingSum = 0;
	for (unsigned int i = 0; i < MAXPLAYERS; ++i)
	{
		const SnapClientState& cl = g_clients[i];
		// [Kaori-Chani] A slot the server has let go is inactive, and one it is letting go would
		// skew every average.
		if ((cl.believed == NULL) || (cl.active == false)
			|| (SERVER_IsValidClient(i) == false))
			continue;

		++out.activeClients;
		const unsigned int bel = cl.believedCount;
		const unsigned int pend = cl.pending.Size();
		believedSum += bel;
		pendingSum += pend;
		if (bel > out.believedMax)
			out.believedMax = bel;
		if (pend > out.pendingMax)
			out.pendingMax = pend;
	}

	if (out.activeClients > 0)
	{
		out.believedAvg = (unsigned int)(believedSum / out.activeClients);
		out.pendingAvg = (double)(QWORD)pendingSum / (double)out.activeClients;
	}
}

// The window's census totals over every BuildDelta call, which the caller
// divides by frames.
void zx::netsnapshot::GetCensus(SnapVisibilityCensus& out)
{
	out.buckets = SNAPCL_DIST_BUCKETS;
	out.contested = g_censusContested;
	out.front = g_censusFront;
	for (int i = 0; i < SNAPCL_DIST_BUCKETS; ++i)
	{
		out.byDist[i] = g_censusByDist[i];
		out.frontByDist[i] = g_censusFrontByDist[i];
	}
}

void zx::netsnapshot::ResetWindowStats()
{
	g_rebaselines = 0;
	g_censusContested = 0;
	g_censusFront = 0;
	for (int i = 0; i < SNAPCL_DIST_BUCKETS; ++i)
	{
		g_censusByDist[i] = 0;
		g_censusFrontByDist[i] = 0;
	}
}
