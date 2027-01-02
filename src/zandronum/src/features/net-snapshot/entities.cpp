// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: entities.cpp
//
// Description: The client entity layer: the snapshot decoder, the ghost
// table and its sampler, the censuses behind the client report, the server
// clock model and the layer's self-tests. See entities.h.
//
//-----------------------------------------------------------------------------

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include <zstd.h>

#include "doomdef.h"
#include "c_cvars.h"
#include "c_dispatch.h"
#include "c_console.h"
#include "features/net-snapshot/format.h"
#include "features/net-snapshot/computation/heldactor_compute.h"	// [Doruk-Aksoy] held actors
#include "features/net-snapshot/computation/clock_compute.h"
#include "features/net-snapshot/computation/join_compute.h"
#include "features/net-snapshot/computation/turn_compute.h"
#include "features/net-snapshot/computation/ownfire_compute.h"
#include "features/net-snapshot/computation/follow_compute.h"	// [Kaori-Chani] ComputeMirrorHidden
#include "features/net-snapshot/computation/census_compute.h"
#include "features/net-snapshot/computation/detour_compute.h"	// [Doruk-Aksoy] ComputeDetourTic
#include "features/net-snapshot/computation/generation_compute.h"
#include "features/net-snapshot/computation/freeze_compute.h"	// [Kaori-Chani] frozen tics
#include "features/net-snapshot/computation/drawntic_compute.h"	// [Kaori-Chani] players' places
#include "features/net-snapshot/computation/lead_compute.h"	// [Kaori-Chani] and a tic on
#include "features/net-snapshot/computation/teleport_compute.h"	// [Kaori-Chani] a place landed at
#include "features/net-snapshot/computation/missilerun_compute.h"	// [Kaori-Chani] flights
#include "features/net-snapshot/computation/ended_compute.h"	// [Kaori-Chani] an actor's end
#include "features/net-snapshot/computation/entryage_compute.h"	// [Kaori-Chani] a head's second
#include "features/net-snapshot/computation/flags_compute.h"	// [Kaori-Chani] SNAPFW_*
#include "features/net-snapshot/computation/interest_compute.h"	// ComputeEventDelivery
#include "features/move-record/computation/moverecord_compute.h"	// [Kaori-Chani] kFUAF_HELD
#include "features/net-snapshot/entities.h"
#include "features/net-snapshot/capture.h"	// NowMS, the clock the arrival is on
#include "features/net-snapshot/record.h"
#include "features/net-snapshot/selftest.h"
#include "networkshared.h"	// BYTESTREAM_s, for the point sound's position

using namespace zx::netsnapshot;

//*****************************************************************************
//	GHOST TABLE

// Compile-time invariant: the ghost table covers every id the wire format
// can express, so an untrusted id can never index past it.
typedef char snap_assert_id_space[(SNAP_MAXID >= 0x10000) ? 1 : -1];

// The data groups that carry a frame stamp, one stamp each.
#define CLENT_GROUPS SNAP_GROUP_COUNT
static const DWORD g_stampGroups[CLENT_GROUPS] = {
	SNAPGRP_POS, SNAPGRP_ANG, SNAPGRP_POSZ,
	SNAPGRP_APPEAR, SNAPGRP_VELMISC, SNAPGRP_RENDER, SNAPGRP_HEALTH, SNAPGRP_TID, SNAPGRP_FLAGS,
	SNAPGRP_SIZE, SNAPGRP_FLOORCLIP, SNAPGRP_TARGET, SNAPGRP_FADE, SNAPGRP_FUAINDEX,
	SNAPGRP_SYNCKEYS };
typedef char clent_assert_stamp_groups[((SNAPGRP_POS | SNAPGRP_ANG | SNAPGRP_POSZ
	| SNAPGRP_APPEAR | SNAPGRP_VELMISC | SNAPGRP_RENDER | SNAPGRP_HEALTH | SNAPGRP_TID
	| SNAPGRP_FLAGS | SNAPGRP_SIZE | SNAPGRP_FLOORCLIP | SNAPGRP_TARGET | SNAPGRP_FADE
	| SNAPGRP_FUAINDEX | SNAPGRP_SYNCKEYS) == SNAPGRP_ALL) ? 1 : -1];

struct SnapGhost
{
	bool			present;
	// [Kaori-Chani] A client script removed its mirror, which stays gone until the entity leaves.
	bool			hiddenByScript;

	// Z acceleration in units per tic per tic, measured from two velocity
	// samples, the law's check and its fallback without the engine-side lookup.
	double			accelZ;
	// The measurement awaiting a second, agreeing reading before accelZ
	// adopts it.
	double			accelPending;
	bool			haveAccel;
	SWORD			velZSample;		// quantised velz when it was last applied
	int				velZTic;		// its GAME tic: the law runs from it
	bool			haveVelZ;
	// [Kaori-Chani] Its heading's last turns, which a homing missile is carried along.
	SnapTurnLog		turns;
	SnapGhostSample	hist[CLENT_GHOST_HISTORY];
	unsigned int	head;		// index of the newest sample
	unsigned int	count;		// valid samples, up to CLENT_GHOST_HISTORY

	// Bumped by each event applied, which the mirror resyncs on, since an
	// event changes no sprite frame.
	BYTE			eventSeq;
	// The last event applied, its observation tic and state, against copies.
	int				lastEventTic;
	WORD			lastEventState;
	bool			haveEvent;
	// [Kaori-Chani] The game tic of the last teleport told, which the sampler and smoothing land.
	int				teleportTic;
	bool			haveTeleport;
	// [MGOOOOOO] The tic a missile ended on in flight and that of its velocity before (clent_LeadToEnd).
	bool			haveLead;
	int				leadTo;
	int				leadVelTic;
	// [MGOOOOOO] And that of the snapshot whose property set was taken last.
	int				propsTic;
	bool			haveProps;
	// [Kaori-Chani] And of the last death told, which ends its flight until a newer velocity or an
	// enter (clent_FlightOver).
	int				diedTic;
	bool			haveDied;
	// [Doruk-Aksoy] features/actor-hold: the game tic of the flag words it holds, which a death may come ahead of (GhostHeld).
	int				flagsTic;

	// The last pose rendered and its position clock, for the jumps.
	fixed_t			lastRX, lastRY, lastRZ;
	int				lastRPosTic;
	unsigned int	lastRPosMS;
	unsigned int	recsSinceRender;	// applied to this ghost since that render
	bool			haveLastR;

	// Retained aliases for the debug accessor and existing bookkeeping.
	SnapEntityState	prevState, nextState;
	int				prevTic, nextTic;
	unsigned int	prevMS, nextMS;

	// Arrival time of this ghost's FIRST sample, so it is not drawn before
	// the delayed render clock reaches the moment it came into existence.
	unsigned int	enterMS;
	// [Kaori-Chani] The game tic its actor spawned on, its enter's less the spawn age (v42).
	int				spawnTic;

	// Whether this ghost ever carried a missile bit, which a detonation
	// clears before the leave.
	bool			everMissile;

	// The shooter NetID from the enter, never a pointer, and whether the
	// mirror resolved it.
	WORD			targetNetID;
	bool			targetResolved;
	bool			targetChanged;	// one-shot: the mirror drops its old target
	// [Kaori-Chani] The enter's shooter, and one a property set told since, standing over it.
	WORD			enterTargetNetID;
	WORD			toldShooterNetID;
	bool			shooterTold;
	// [Kaori-Chani] A monster's target as its record's TARGET group last carried it, 0 for none.
	WORD			stateTarget;

	// [Kaori-Chani] The exact velocity the enter's remainders gave, and whether the mirror has yet
	// to take it.
	fixed_t			exactVel[3];
	bool			haveExactVel;
	bool			exactVelFresh;
	// [Kaori-Chani] And its flight from its muzzle, 0 tics for none.
	SnapGhostFlight	flight;

	// The frame that last wrote each group, which an older record leaves
	// alone; a leave sets all seven.
	int				groupFrame[CLENT_GROUPS];
	// Whether any record has stamped the groups, a leave for an id not held
	// included, and whether the newest stamp is such a leave's.
	bool			stamped;
	bool			leftUnheld;
	// [Kaori-Chani] The occupant's generation, the tic its occupancy is dated from, and how many
	// occupancies the id has had here, which a mirror is made for (B.11).
	BYTE			generation;
	int				occupantTic;
	WORD			occupancy;
	int				leftTic;		// [Kaori-Chani] the game tic of the snapshot it last left by
	// [Kaori-Chani] The generation each reference above was sent with, and the chosen one's.
	BYTE			enterTargetGen, toldShooterGen, stateTargetGen, targetGen;
};

static SnapGhost* g_ghosts = NULL;

// [Kaori-Chani] Whether a death event ended a ghost's flight, its record not here yet.
static bool clent_FlightOver(const SnapGhost& g)
{
	return ComputeFlightOver(g.haveDied, g.diedTic, g.velZTic, g.hist[g.head].state.misc);
}
static unsigned int	g_presentCount = 0;

// Signed difference, so a wrapping frame counter still compares.
static inline bool clent_FrameAtOrAfter(int frame, int stamp)
{
	return (int)((unsigned int)frame - (unsigned int)stamp) >= 0;
}

// The groups in `mask` whose stamp is after `frame`.
static DWORD clent_LateGroups(const SnapGhost& g, DWORD mask, int frame)
{
	DWORD late = 0;
	for (unsigned int i = 0; i < CLENT_GROUPS; ++i)
		if (((mask & g_stampGroups[i]) != 0) && !clent_FrameAtOrAfter(frame, g.groupFrame[i]))
			late |= g_stampGroups[i];
	return late;
}

static void clent_StampGroups(SnapGhost& g, DWORD mask, int frame)
{
	g.stamped = true;
	g.leftUnheld = false;
	for (unsigned int i = 0; i < CLENT_GROUPS; ++i)
		if ((mask & g_stampGroups[i]) != 0)
			g.groupFrame[i] = frame;
}

static unsigned int clent_GroupCount(DWORD mask)
{
	unsigned int n = 0;
	for (unsigned int i = 0; i < CLENT_GROUPS; ++i)
		if ((mask & g_stampGroups[i]) != 0)
			++n;
	return n;
}

// The newest server tic in any applied record, the client's tic clock, which
// ages in exact tics.
static int			g_newestServerTic = 0;
// The newest game tic beside the newest frame, for elapsed world time.
static int			g_newestGameTic = 0;
static unsigned int	g_newestMS = 0;	// [Kaori-Chani] when it came, which fua_csnap_pauselog tells
static SnapHeard	g_heard = {};	// [Kaori-Chani] which frames came whole, by their datagrams
static bool			g_haveServerTic = false;
static int			g_firstGameTic = 0;	// [Kaori-Chani] the stream's first snapshot's
// Bumped with every g_haveServerTic reset: a new stream, whose frame numbers
// owe nothing to the last one's.
static unsigned int	g_streamEpoch = 0;

// Ids that entered on the latest ApplyDelta.
static unsigned int* g_enteredIds = NULL;
// [Kaori-Chani] And every id a record of it was applied to, an update as much as an
// enter, since a mirror's smoothing folds the same either way.
static unsigned int* g_touchedIds = NULL;
static unsigned int  g_touchedCount = 0;
// [Kaori-Chani] The payload each id was last listed for, so an event and a record list it once.
static unsigned int* g_touchedPayload = NULL;
static unsigned int  g_touchPayload = 1;
// [Kaori-Chani] Every id touched since the last TakePassTouched, once, and each one's kinds.
static unsigned int* g_passIds = NULL;
static unsigned int  g_passCount = 0;
static BYTE* g_passKinds = NULL;
#define SNAPPASS_RECORD		1
#define SNAPPASS_EVENT		2
#define SNAPPASS_ENTER		4
#define SNAPPASS_LEAVE		8
#define SNAPPASS_COMMAND	16
// [Kaori-Chani] Each id's flag words as the newest FLAGS taken left them, beside the state, which
// holds their summary, one entry since a mirror takes them from the newest record.
static SnapFlagWords* g_flagWords = NULL;
// [Doruk-Aksoy] features/actor-sync: each id's synced keys as the newest SYNCKEYS taken left them,
// kept past its mirrors and their handle slots, and made at the first one taken.
struct SnapGhostSync
{
	SnapSyncValues	values;
	BYTE			set;
	bool			bListed;	// in g_syncChanged
};
static SnapGhostSync* g_syncKeys = NULL;
// [Doruk-Aksoy] The ids whose synced keys changed since their mirrors last took them, each once, apart
// from the touched ids, which a late record must not join as the pose fold visits them.
static TArray<unsigned int> g_syncChanged;

static void clent_ListSyncChange(unsigned int id)
{
	if (g_syncKeys[id].bListed)
		return;
	g_syncKeys[id].bListed = true;
	g_syncChanged.Push(id);
}

// [Doruk-Aksoy] Keeps an id's synced keys as a record gave them.
static void clent_TakeSyncKeys(unsigned int id, const SnapEntityState& st, const SnapSyncValues& sv)
{
	if (g_syncKeys == NULL)
		g_syncKeys = new SnapGhostSync[SNAP_MAXID]();
	g_syncKeys[id].values = sv;
	g_syncKeys[id].set = st.syncSet;
	clent_ListSyncChange(id);
}

// [Doruk-Aksoy] Forgets an id's synced keys, which its mirror is to drop too when `bTellMirror`.
static void clent_ForgetSyncKeys(unsigned int id, bool bTellMirror)
{
	if (g_syncKeys == NULL)
		return;
	const bool bHad = (g_syncKeys[id].set != 0);
	memset(&g_syncKeys[id].values, 0, sizeof(g_syncKeys[id].values));
	g_syncKeys[id].set = 0;
	if (bTellMirror && bHad)
		clent_ListSyncChange(id);
}

const SnapSyncValues* zx::netsnapshot::GhostSyncValues(unsigned int id, BYTE& set)
{
	if ((g_syncKeys == NULL) || (id >= SNAP_MAXID))
		return NULL;
	set = g_syncKeys[id].set;
	return &g_syncKeys[id].values;
}

bool zx::netsnapshot::TakeGhostSyncChange(unsigned int& id)
{
	if (g_syncChanged.Pop(id) == false)
		return false;
	g_syncKeys[id].bListed = false;
	return true;
}
// Each id's last leave and the newest packet time on the arrival clock, the
// stamp cleared on enter.
static unsigned int* g_leftAtMS = NULL;
static unsigned int g_lastApplyMS = 0;
static unsigned int  g_enteredCount = 0;

// The fire-to-draw census's match radius, the wire carrying no owner, so the
// local player's missile is the one entering near the camera.
#define CLENT_FIRE_MATCH_UNITS   96
#define CLENT_FIRE_MATCH_MS      1000    // past this, no shot explains it

// [Kaori-Chani] Shots and nearby missiles held for pairing by tic (ownfire_compute), and the client
// tic the newest local block said its server had processed.
static SnapOwnFire   g_ownFire;
static bool         g_ownFireReady = false;
static unsigned int g_ownFireServed = 0;
static unsigned int g_fireDoubles = 0;    // second arms at a tic already held
static unsigned int  g_fireHist[CLENT_FIRE_BUCKETS] = { 0, 0, 0, 0, 0 };
static unsigned int  g_fireSamples = 0, g_fireWorstMS = 0;
static unsigned int  g_fireUnmatched = 0;   // shots no enter was paired with
static unsigned int  g_fireUntimed = 0;     // pairs whose served tic's time had gone
static unsigned int  g_fireWindSum = 0, g_fireWindWorst = 0;   // fire to served tics
static unsigned int  g_fireTrackId = 0;     // the matched shot, still being watched
static unsigned int  g_fireTrackRecs = 0;   // POS records it has received
// Kept per ordinal record, in units a tic, not summed.
static double        g_fireJumpAcc[4] = { 0.0, 0.0, 0.0, 0.0 };
static unsigned int  g_fireJumpN[4] = { 0, 0, 0, 0 };
static double        g_fireJumpWorst[4] = { 0.0, 0.0, 0.0, 0.0 };

void zx::netsnapshot::LocalFireStats(unsigned int* hist, unsigned int& samples,
	unsigned int& worstMS, unsigned int& unmatched, unsigned int& doubles,
	unsigned int& windSum, unsigned int& windWorst, unsigned int& untimed,
	double* jumpAcc, unsigned int* jumpN, double* jumpWorst)
{
	doubles = g_fireDoubles;
	g_fireDoubles = 0;
	windSum = g_fireWindSum;
	windWorst = g_fireWindWorst;
	untimed = g_fireUntimed;
	g_fireWindSum = g_fireWindWorst = g_fireUntimed = 0;
	for (unsigned int i = 0; i < CLENT_FIRE_BUCKETS; ++i)
	{
		hist[i] = g_fireHist[i];
		g_fireHist[i] = 0;
	}
	for (unsigned int i = 0; i < 4; ++i)
	{
		jumpAcc[i] = g_fireJumpAcc[i];
		jumpN[i] = g_fireJumpN[i];
		jumpWorst[i] = g_fireJumpWorst[i];
		g_fireJumpAcc[i] = g_fireJumpWorst[i] = 0.0;
		g_fireJumpN[i] = 0;
	}
	samples = g_fireSamples;
	worstMS = g_fireWorstMS;
	unmatched = g_fireUnmatched;
	g_fireSamples = g_fireWorstMS = g_fireUnmatched = 0;
}

// [Kaori-Chani] A pairing's outcome counted: the shots given up unmatched, and a pair's wait
// bucketed with its missile watched for the speed of its next records.
static void clent_OwnFireCount(const SnapOwnFireOut& o)
{
	g_fireUnmatched += o.expired;
	if (o.paired == false)
		return;
	// [Kaori-Chani] One whose served tic's predicted time had gone is still watched, but untimed.
	if (o.timed == false)
	{
		++g_fireUntimed;
		g_fireTrackId = o.id;
		g_fireTrackRecs = 0;
		return;
	}
	const unsigned int waited = o.waitMS;
	const int b = (waited < 35) ? 0 : (waited < 70) ? 1 : (waited < 105) ? 2
		: (waited < 175) ? 3 : 4;
	++g_fireHist[b];
	++g_fireSamples;
	if (waited > g_fireWorstMS)
		g_fireWorstMS = waited;
	g_fireWindSum += o.windupTics;
	if (o.windupTics > g_fireWindWorst)
		g_fireWindWorst = o.windupTics;
	// Its next few position records, whose catch-up tells enter latency from the bit's
	// warm-up (9.3).
	g_fireTrackId = o.id;
	g_fireTrackRecs = 0;
}

static void clent_OwnFireInit()
{
	if (g_ownFireReady == false)
	{
		ComputeOwnFireReset(g_ownFire, CLENT_FIRE_MATCH_UNITS, CLENT_FIRE_MATCH_MS);
		g_ownFireReady = true;
	}
}

void zx::netsnapshot::NoteLocalFire(int x, int y, unsigned int tic)
{
	clent_OwnFireInit();
	// Taken here, not passed in: the matcher subtracts it from an arrival on this clock.
	SnapOwnShot s;
	s.tic = tic;
	s.ms = NowMS();
	s.x = x;
	s.y = y;
	SnapOwnFireOut o;
	if (ComputeOwnFireArm(g_ownFire, s, o) == false)
		++g_fireDoubles;
	clent_OwnFireCount(o);
}

void zx::netsnapshot::NoteLocalTic(unsigned int tic)
{
	clent_OwnFireInit();
	ComputeOwnFireTic(g_ownFire, tic, NowMS());
}

// Sampler exits, as SnapSampleCensus in the header describes them.
static unsigned int g_sampHeld = 0, g_sampHeldNew = 0;
static unsigned int g_sampHeldMoving = 0;

static inline unsigned int clent_Population(unsigned int id);

// The heldMoving split (HeldMoveCensus), keyed on class id by open
// addressing; a class past the table's capacity counts as overflow.
#define CLENT_HM_CLASSES	512
static SnapHeldMoveClass g_hmClass[CLENT_HM_CLASSES];
static bool g_hmUsed[CLENT_HM_CLASSES];
static unsigned int g_hmOverflow[CLENT_HM_COUNT];
static unsigned int g_hmPlayers = 0;

static void clent_NoteHeldMove(const SnapGhost& g, unsigned int id)
{
	if (clent_Population(id) != CLENT_POP_OTHER)
	{
		++g_hmPlayers;
		return;
	}
	const SnapEntityState& s = g.hist[g.head].state;
	int bucket = CLENT_HM_POSONLY;
	if ((g_newestGameTic - g.hist[g.head].posTic) > CLENT_HM_REST_TICS)
		bucket = CLENT_HM_RESTED;
	else if (IsSteering(s.misc))
		bucket = CLENT_HM_UNPROVEN;
	else if ((s.qvx | s.qvy | s.qvz) != 0)
		bucket = CLENT_HM_VEL;

	unsigned int k = ((unsigned int)s.classId * 2654435761u) % CLENT_HM_CLASSES;
	for (unsigned int probe = 0; probe < CLENT_HM_CLASSES; ++probe)
	{
		if (g_hmUsed[k] == false)
		{
			g_hmUsed[k] = true;
			memset(&g_hmClass[k], 0, sizeof(g_hmClass[k]));
			g_hmClass[k].classId = (unsigned short)s.classId;
		}
		if (g_hmClass[k].classId == s.classId)
		{
			++g_hmClass[k].n[bucket];
			return;
		}
		k = (k + 1) % CLENT_HM_CLASSES;
	}
	++g_hmOverflow[bucket];
}

unsigned int zx::netsnapshot::HeldMoveCensus(SnapHeldMoveClass* out, unsigned int max,
	unsigned int overflow[CLENT_HM_COUNT], unsigned int& players, bool reset)
{
	unsigned int n = 0;
	for (unsigned int k = 0; k < CLENT_HM_CLASSES; ++k)
	{
		if (g_hmUsed[k] && (n < max))
			out[n++] = g_hmClass[k];
	}
	memcpy(overflow, g_hmOverflow, sizeof(g_hmOverflow));
	players = g_hmPlayers;
	if (reset)
	{
		memset(g_hmUsed, 0, sizeof(g_hmUsed));
		memset(g_hmOverflow, 0, sizeof(g_hmOverflow));
		g_hmPlayers = 0;
	}
	return n;
}
static unsigned int g_delayBucket[5] = { 0, 0, 0, 0, 0 };
// The largest Z acceleration a measurement may report, and how far two
// readings may differ and still agree, which a landing's outlier fails.
#define CLENT_MAX_GRAV_ACCEL	(2.0 * 65536.0)
#define CLENT_GRAV_AGREE		(0.25 * 65536.0)

static unsigned int g_ballisticUpdates = 0, g_steeringUpdates = 0;
// The third class, counted: a classification with no counter cannot be
// told from one that never fires.
static unsigned int g_gravUpdates = 0;		// records naming the gravity class
static unsigned int g_gravExtrap = 0;		// samples extrapolated with a term
static unsigned int g_gravZeroAccel = 0;	// ...of which the term was zero
static unsigned int g_gravRejected = 0;		// refused: magnitude implausible
static unsigned int g_gravUnconfirmed = 0;	// held: awaiting a second, agreeing reading
static double g_gravAccelSum = 0.0;			// mean |accel|, units/tic/tic
static double g_gravAccelWorst = 0.0;

void zx::netsnapshot::GravStats(unsigned int & updates, unsigned int & extrap,
	unsigned int & zeroAccel, double & meanAccel, double & worstAccel,
	unsigned int & rejected, unsigned int & unconfirmed, bool reset)
{
	updates = g_gravUpdates; extrap = g_gravExtrap; zeroAccel = g_gravZeroAccel;
	rejected = g_gravRejected;
	unconfirmed = g_gravUnconfirmed;
	meanAccel = (g_gravExtrap > 0)
		? (g_gravAccelSum / (double)g_gravExtrap / 65536.0) : 0.0;
	worstAccel = g_gravAccelWorst / 65536.0;
	if (reset)
	{
		g_gravUpdates = g_gravExtrap = g_gravZeroAccel = 0;
		g_gravRejected = g_gravUnconfirmed = 0;
		g_gravAccelSum = 0.0; g_gravAccelWorst = 0.0;
	}
}
static unsigned int g_classEnded = 0, g_classBegan = 0, g_classChanged = 0;

// Installed by ghostactor.cpp; NULL in the self-tests.
static ClentLawGravityFn g_lawGravity = NULL;
static unsigned int g_lawExtrap = 0, g_lawNoFn = 0, g_lawDisagree = 0;

ClentLawGravityFn zx::netsnapshot::SetLawGravity(ClentLawGravityFn fn)
{
	const ClentLawGravityFn was = g_lawGravity;
	g_lawGravity = fn;
	return was;
}

// [Kaori-Chani] Installed by ghostactor.cpp; NULL in the self-tests, a replay and the fuzzer.
static ClentRiddenFn g_ridden = NULL;

ClentRiddenFn zx::netsnapshot::SetRiddenLookup(ClentRiddenFn fn)
{
	const ClentRiddenFn was = g_ridden;
	g_ridden = fn;
	return was;
}

// [Kaori-Chani] As above.
static ClentHomingFn g_homing = NULL;

ClentHomingFn zx::netsnapshot::SetHomingLookup(ClentHomingFn fn)
{
	const ClentHomingFn was = g_homing;
	g_homing = fn;
	return was;
}

// [Kaori-Chani] Installed by ghostactor.cpp; without one nothing is exempt.
static ClentFreezeExemptFn g_freezeExemptFn = NULL;
static SnapFreezeHist g_freeze = { false, 0, 0, { 0 } };

ClentFreezeExemptFn zx::netsnapshot::SetFreezeExemptLookup(ClentFreezeExemptFn fn)
{
	const ClentFreezeExemptFn was = g_freezeExemptFn;
	g_freezeExemptFn = fn;
	return was;
}

// [Kaori-Chani] Installed by ghostactor.cpp; without one each height is the record's.
static ClentStandFn g_standFn = NULL;

ClentStandFn zx::netsnapshot::SetStandLookup(ClentStandFn fn)
{
	const ClentStandFn was = g_standFn;
	g_standFn = fn;
	return was;
}

// [Kaori-Chani] Installed by ghostactor.cpp; without one there is no map to stop at.
static ClentLeadFn g_leadFn = NULL;

ClentLeadFn zx::netsnapshot::SetLeadLookup(ClentLeadFn fn)
{
	const ClentLeadFn was = g_leadFn;
	g_leadFn = fn;
	return was;
}

const SnapFreezeHist& zx::netsnapshot::ClientFreeze()
{
	return g_freeze;
}

static SnapPast g_playerPast[MAXPLAYERS];

static void clent_ForgetPast()
{
	for (int p = 0; p < MAXPLAYERS; ++p)
		ComputePastReset(g_playerPast[p]);
}

const SnapPast& zx::netsnapshot::ClientPlayerPast(int player)
{
	return g_playerPast[player];
}

// [Kaori-Chani] Each player's place a tic on from the newest snapshot, as it is drawn, after each
// of its payloads, so the one that carries a player's record has the last word.
static void clent_NotePast(int gameTic)
{
	for (int p = 0; p < MAXPLAYERS; ++p)
	{
		const SnapGhost& g = g_ghosts[p + 1];	// ids 1 to MAXPLAYERS are the players'
		SnapPast& past = g_playerPast[p];
		if (g.present == false)
		{
			past.bHave = false;
			continue;
		}
		const SnapEntityState& st = g.hist[g.head].state;
		SnapLeadTold told = { gameTic,
			{ DequantPos(st.qx), DequantPos(st.qy), DequantPos(st.qz) }, DequantPos(st.qz),
			{ DequantVel(st.qvx), DequantVel(st.qvy), DequantVel(st.qvz) }, st.misc, 0 };
		if (g_standFn != NULL)
			g_standFn(p + 1, told, g.hist[g.head].serverTic);
		SnapLeadPlace lead = ComputeLeadFree(told);
		if (g_leadFn != NULL)
			g_leadFn(p + 1, told, lead);
		// [Kaori-Chani] The newest noted is under the tic after its snapshot's.
		const SnapPastPlace at = { lead.at[0], lead.at[1], lead.at[2], 0, past.bHave
			&& ComputeTeleportSplits(g.haveTeleport, g.teleportTic, past.newest - 1, gameTic),
			{ lead.ahead[0], lead.ahead[1], lead.ahead[2] }, lead.hang,
			(st.misc & SNAPMISC_CORPSE) != 0 };
		ComputePastNote(past, gameTic + 1, at);
	}
}

// [Kaori-Chani] The tics past `from` to `to` that a freezer held this entity on.
static int clent_FrozenTics(unsigned int id, unsigned int classId, int from, int to)
{
	const int frozen = ComputeFreezeCount(g_freeze, from, to);
	return ((frozen != 0) && (g_freezeExemptFn != NULL) && g_freezeExemptFn(id, classId))
		? 0 : frozen;
}

// [Kaori-Chani] An age's origin moved on by the time a freezer held the entity since `recTic`,
// whose capture came before that tic ran.
static unsigned int clent_ThawedFrom(unsigned int id, unsigned int classId, int recTic,
	unsigned int at, unsigned int renderMS)
{
	if (renderMS <= at)
		return at;
	const unsigned int frozen = ComputeFreezeAgeMS(g_freeze, recTic, renderMS - at, TICRATE);
	return ((frozen != 0) && (g_freezeExemptFn != NULL) && g_freezeExemptFn(id, classId))
		? at : at + frozen;
}

void zx::netsnapshot::ClientLawStats(unsigned int & extrap, unsigned int & noLaw, unsigned int & disagree, bool reset)
{
	extrap = g_lawExtrap;
	noLaw = g_lawNoFn;
	disagree = g_lawDisagree;
	if (reset)
		g_lawExtrap = g_lawNoFn = g_lawDisagree = 0;
}
static ClentAnimatesFn g_animates = NULL;

ClentAnimatesFn zx::netsnapshot::SetAnimatesLookup(ClentAnimatesFn fn)
{
	const ClentAnimatesFn was = g_animates;
	g_animates = fn;
	return was;
}

// The window's worst rendered jumps, largest first, with entity, class, exit
// and gap.
#define CLENT_JUMPLOG	5
struct SnapJumpRec
{
	unsigned int units, id, classId;
	int gapTics;
	unsigned int posGapMS, recs;
	const char* branch;
};
static SnapJumpRec g_jumpLog[CLENT_JUMPLOG];
static const char* g_lastBranch = "?";
// Jumps by how long the entity had gone without a record, telling starvation
// from a culled entity's return.
static unsigned int g_jumpGapHist[CLENT_POP_COUNT][CLENT_INTERVAL_BUCKETS] = { { 0 } };
static unsigned int g_jumpGapUnits[CLENT_POP_COUNT][CLENT_INTERVAL_BUCKETS] = { { 0 } };
static unsigned int g_jumpCounted[CLENT_POP_COUNT] = { 0 };

// Record intervals, counted on arrival rather than on a jump. g_recTotal counts
// every arriving record; g_intervalTotal only those carrying position.
static unsigned int g_intervalHist[CLENT_POP_COUNT][CLENT_INTERVAL_BUCKETS] = { { 0 } };
static unsigned int g_intervalTotal[CLENT_POP_COUNT] = { 0 };
static unsigned int g_recTotal[CLENT_POP_COUNT] = { 0 };

static unsigned int g_localPlayerId = 0;

// Unbounded, so these initialisers set the sizes the assertions check.
const char* const CLENT_PopNames[] = { "other", "remote", "local" };
const char* const CLENT_IntervalNames[] = { "<4t", "<9t", "<18t", "<36t", "36t+" };

typedef char clent_assert_popnames[
	(sizeof(CLENT_PopNames) / sizeof(CLENT_PopNames[0]) == CLENT_POP_COUNT) ? 1 : -1];
typedef char clent_assert_intervalnames[
	(sizeof(CLENT_IntervalNames) / sizeof(CLENT_IntervalNames[0]) == CLENT_INTERVAL_BUCKETS) ? 1 : -1];

// Ids 1..MAXPLAYERS are player pawns by construction, so this costs a
// comparison rather than a findPointerByID per sample.
static inline unsigned int clent_Population(unsigned int id)
{
	if ((id == 0) || (id > MAXPLAYERS))
		return CLENT_POP_OTHER;
	return (id == g_localPlayerId) ? CLENT_POP_LOCAL : CLENT_POP_REMOTE;
}

// Frame arrival order from ApplyDelta's clock test, `sameNumber` counting
// a frame's later chunks, not duplicates.
static unsigned int g_frameOlder = 0;
static unsigned int g_frameOlderWorst = 0;
static unsigned int g_frameSameNumber = 0;

void zx::netsnapshot::FrameOrderStats(unsigned int& older, unsigned int& worst,
	unsigned int& sameNumber, bool reset)
{
	older = g_frameOlder;
	worst = g_frameOlderWorst;
	sameNumber = g_frameSameNumber;
	if (reset)
		g_frameOlder = g_frameOlderWorst = g_frameSameNumber = 0;
}

// Checksum verification, `failed` a divergence from what the server believes.
static unsigned int g_sumChecked = 0;
static unsigned int g_sumFailed = 0;
static unsigned int g_sumFirstBadId = 0;
// Newest for the entity, but a loss behind it may be unrepaired yet.
static unsigned int g_sumUnsettled = 0;
static unsigned int g_sumUnsettledFailed = 0;
// Older than a group the entity holds: describes a state no longer held.
static unsigned int g_sumLate = 0;

void zx::netsnapshot::ChecksumStats(unsigned int& checked, unsigned int& failed, unsigned int& firstBadId,
	unsigned int& unsettled, unsigned int& unsettledFailed, unsigned int& late, bool reset)
{
	checked = g_sumChecked;
	failed = g_sumFailed;
	firstBadId = g_sumFirstBadId;
	unsettled = g_sumUnsettled;
	unsettledFailed = g_sumUnsettledFailed;
	late = g_sumLate;
	if (reset)
	{
		g_sumChecked = g_sumFailed = 0;
		g_sumFirstBadId = 0;
		g_sumUnsettled = g_sumUnsettledFailed = g_sumLate = 0;
	}
}

// Set by the caller for the next ApplyDelta only.
static bool g_datagramGapBehind = false;

void zx::netsnapshot::SetDatagramGapBehind(bool gap)
{
	g_datagramGapBehind = gap;
}

static SnapDatagramMark g_datagramMark = {};

void zx::netsnapshot::SetDatagramMark(const SnapDatagramMark& mark)
{
	g_datagramMark = mark;
}

// Frame-stamp refusals.
static unsigned int g_stampKept = 0;		// groups skipped by the frame rule
static unsigned int g_stampHeldBack = 0;	// taken into the model, not drawn
static unsigned int g_lateLeaves = 0;
static unsigned int g_lateEnters = 0;
static unsigned int g_lateEntersUnheld = 0;	// by a leave for an id not held
static unsigned int g_lateAbsent = 0;		// update older than the id's leave
static unsigned int g_absentAfterLeave = 0;	// update at or after it, or never seen

unsigned int zx::netsnapshot::LateEntersUnheld(bool reset)
{
	const unsigned int n = g_lateEntersUnheld;
	if (reset)
		g_lateEntersUnheld = 0;
	return n;
}

void zx::netsnapshot::StampStats(unsigned int& kept, unsigned int& heldBack, unsigned int& lateLeaves,
	unsigned int& lateEnters, unsigned int& lateAbsent, unsigned int& absentAfterLeave, bool reset)
{
	kept = g_stampKept;
	heldBack = g_stampHeldBack;
	lateLeaves = g_lateLeaves;
	lateEnters = g_lateEnters;
	lateAbsent = g_lateAbsent;
	absentAfterLeave = g_absentAfterLeave;
	if (reset)
		g_stampKept = g_stampHeldBack = g_lateLeaves = g_lateEnters
			= g_lateAbsent = g_absentAfterLeave = 0;
}
static unsigned int g_sampExtrap = 0, g_sampJump = 0;

static unsigned int g_sampExtrapBallistic = 0;
static unsigned int g_sampExtrapVel = 0, g_sampExtrapVelCapped = 0, g_sampExtrapVelMissile = 0;
static unsigned int g_sampExtrapVelCell = 0, g_sampExtrapVelCellEdge = 0;

// The present ids, and each id's slot in the list, for O(1) removal.
static unsigned int* g_presentIds = NULL;	// g_presentCount entries are valid
static int* g_presentSlot = NULL;			// -1 when the id is absent

static void clent_MarkPresent(unsigned int id)
{
	if (g_presentSlot[id] >= 0)
		return;
	g_presentSlot[id] = (int)g_presentCount;
	g_presentIds[g_presentCount++] = id;
}

static void clent_MarkAbsent(unsigned int id)
{
	const int slot = g_presentSlot[id];
	if (slot < 0)
		return;

	// Swap-remove: order is not meaningful to any consumer.
	const unsigned int last = g_presentIds[--g_presentCount];
	g_presentIds[slot] = last;
	g_presentSlot[last] = slot;
	g_presentSlot[id] = -1;
}
static unsigned int	g_streamVersion = ZSNAP_VERSION;
static void clent_FrameTakeStream();

void zx::netsnapshot::SetStreamVersion(unsigned int version)
{
	g_streamVersion = version;
	clent_FrameTakeStream();
}

static unsigned int g_propsLate = 0;	// [MGOOOOOO] property sets older than the one held, over the map

static void clent_Init()
{
	if (g_ghosts == NULL)
	{
		g_ghosts = new SnapGhost[SNAP_MAXID];
		memset(g_ghosts, 0, SNAP_MAXID * sizeof(SnapGhost));
		g_presentIds = new unsigned int[SNAP_MAXID];
		g_presentSlot = new int[SNAP_MAXID];
		g_enteredIds = new unsigned int[SNAP_MAXID];
		g_touchedIds = new unsigned int[SNAP_MAXID];
		g_touchedPayload = new unsigned int[SNAP_MAXID];
		memset(g_touchedPayload, 0, SNAP_MAXID * sizeof(unsigned int));
		g_passIds = new unsigned int[SNAP_MAXID];
		g_passKinds = new BYTE[SNAP_MAXID];
		memset(g_passKinds, 0, SNAP_MAXID * sizeof(BYTE));
		g_flagWords = new SnapFlagWords[SNAP_MAXID];
		memset(g_flagWords, 0, SNAP_MAXID * sizeof(SnapFlagWords));
		g_leftAtMS = new unsigned int[SNAP_MAXID];
		memset(g_leftAtMS, 0, SNAP_MAXID * sizeof(unsigned int));
		memset(g_presentSlot, 0xFF, SNAP_MAXID * sizeof(int));	// all -1
	}
}

void zx::netsnapshot::ClientReset()
{
	// [Kaori-Chani] The table starts over, so GhostFrame's next run is a full one.
	BumpGhostFull();
	clent_Init();
	g_propsLate = 0;
	memset(g_ghosts, 0, SNAP_MAXID * sizeof(SnapGhost));
	memset(g_presentSlot, 0xFF, SNAP_MAXID * sizeof(int));
	memset(g_flagWords, 0, SNAP_MAXID * sizeof(SnapFlagWords));
	if (g_syncKeys != NULL)
		memset(g_syncKeys, 0, SNAP_MAXID * sizeof(SnapGhostSync));
	g_syncChanged.Clear();
	if (g_leftAtMS != NULL)
		memset(g_leftAtMS, 0, SNAP_MAXID * sizeof(unsigned int));
	g_presentCount = 0;
	g_enteredCount = 0;
	g_touchedCount = 0;
	g_streamVersion = ZSNAP_VERSION;
	ComputeFreezeReset(g_freeze);
	clent_ForgetPast();
	g_haveServerTic = false;	// tic numbering does not carry across a map
	++g_streamEpoch;
	ClockReset();
}

// The joined map's stamp from SnapJoin, the only one accepted, since the next
// map's frames can arrive before this one is torn down.
static BYTE			g_joinedStamp = 0;
static bool			g_mapJoined = false;
// Set when SnapJoin announced a frame width this build has no encoding for,
// so the map's payloads are refused rather than misread.
static bool			g_mapFrameUnknown = false;
static BYTE			g_mapFrameWire[3] = { SNAP_FRAME_NARROW, SNAP_FRAME_NARROW, SNAP_FRAME_NARROW };
static unsigned int	g_mapStampStale = 0;	// from a map already torn down
static unsigned int	g_mapStampAhead = 0;	// from a map not yet loaded
static unsigned int	g_beforeJoin = 0;

// The joined map's sound-table answer, cleared with the map stamp.
static bool			g_soundIdsKnown = false;
static bool			g_soundIdsMatch = false;
static unsigned int	g_soundIdsServerCount = 0, g_soundIdsLocalCount = 0;
static unsigned int	g_soundIdsPlayed = 0, g_soundIdsDropped = 0;
// Sounds stamped for another map, which carry that map's table and its mirrors.
static unsigned int	g_soundOtherMap = 0;

bool zx::netsnapshot::AcceptMapStamp(BYTE stamp)
{
	if (g_mapJoined == false)
	{
		++g_beforeJoin;
		return false;
	}
	if (g_mapFrameUnknown)
		return false;
	const int ahead = ComputeMapStampAhead(stamp, g_joinedStamp);
	if (ahead < 0)
		++g_mapStampStale;
	else if (ahead > 0)
		++g_mapStampAhead;
	return ahead == 0;
}

// Set by this connection's first SnapJoin and cleared only at a connect, unlike g_mapJoined,
// which every map change clears too.
static bool g_connectionJoined = false;

bool zx::netsnapshot::ConnectionJoined()
{
	return g_connectionJoined;
}

bool zx::netsnapshot::MapStampCurrent(BYTE stamp)
{
	return g_mapJoined && (g_mapFrameUnknown == false) && (stamp == g_joinedStamp);
}

// The configuration line at a connection's first delta, armed by a connect or
// a demo playback only.
namespace zx { namespace netsnapshot {
void ReportCvars();	// capture.cpp, both ends
}} // namespace zx::netsnapshot
static bool g_cvarsReported = true;

// The joined map's position frame; codec calls on the client read it.
static SnapFrame g_mapFrame = FrameNarrow();

// [Kaori-Chani] The generation bytes the stream's version carries, which a frame from SnapJoin or a
// reset leaves at this build's (B.11).
static void clent_FrameTakeStream()
{
	FrameTakeVersion(g_mapFrame, g_streamVersion);
}

void zx::netsnapshot::ResetMapStamp()
{
	// [Kaori-Chani] A connect's or a demo's reset is new input, so GhostFrame's next run isn't
	// skipped.
	BumpGhostInput();
	// [Kaori-Chani] And a full one.
	BumpGhostFull();
	g_cvarsReported = false;
	g_mapJoined = false;
	g_connectionJoined = false;
	g_mapFrame = FrameNarrow();
	g_mapFrameUnknown = false;
	for (unsigned int k = 0; k < 3; ++k)
		g_mapFrameWire[k] = SNAP_FRAME_NARROW;
	g_soundIdsKnown = false;
	g_soundIdsMatch = false;
}

// Bumped by every SnapJoin, where a new stream begins.
static unsigned int g_joinCount = 0;

unsigned int zx::netsnapshot::JoinCount()
{
	return g_joinCount;
}

// [Kaori-Chani] GhostFrame's skip key beside the gametic, only ever compared for equality, so its
// wrap is harmless.
static unsigned int g_ghostInput = 0;

void zx::netsnapshot::BumpGhostInput()
{
	++g_ghostInput;
}

unsigned int zx::netsnapshot::GhostInputStamp()
{
	return g_ghostInput;
}

// [Kaori-Chani] The full-run stamp beside it, compared for equality as it is.
static unsigned int g_ghostFull = 0;

void zx::netsnapshot::BumpGhostFull()
{
	++g_ghostFull;
}

unsigned int zx::netsnapshot::GhostFullStamp()
{
	return g_ghostFull;
}

void zx::netsnapshot::AnchorMapStamp(BYTE stamp)
{
	// [Kaori-Chani] A join is new input, so GhostFrame's next run isn't skipped.
	BumpGhostInput();
	// [Kaori-Chani] And a full one.
	BumpGhostFull();
	++g_joinCount;
	g_joinedStamp = stamp;
	g_mapJoined = true;
	g_connectionJoined = true;
	RecorderMapJoined();
}

void zx::netsnapshot::SetMapFrame(int originX, int originY, int originZ, int widthX, int widthY,
	int widthZ, int widthSector)
{
	// [Kaori-Chani] A map's frame is new input, so GhostFrame's next run isn't skipped.
	BumpGhostInput();
	// [Kaori-Chani] And a full one.
	BumpGhostFull();
	SnapFrame f = FrameNarrow();
	const int origin[3] = { originX, originY, originZ };
	const int width[3] = { widthX, widthY, widthZ };
	g_mapFrameUnknown = false;
	for (unsigned int k = 0; k < 3; ++k)
	{
		f.origin[k] = origin[k];
		g_mapFrameWire[k] = (BYTE)width[k];
		if (FrameWidthKnown((unsigned int)width[k]))
			f.width[k] = (BYTE)width[k];
		else
			g_mapFrameUnknown = true;
	}
	// The sector index's width the same way: an unknown one would misread every mover
	// record's envelope, so the map is refused rather than read at the wrong stride.
	if ((widthSector == SNAPMV_INDEX_NARROW) || (widthSector == SNAPMV_INDEX_WIDE))
		f.indexBytes = (BYTE)widthSector;
	else
	{
		g_mapFrameUnknown = true;
		Printf("snapshot: the server's mover index is %d bytes, which this build "
			"does not read; this map's snapshots are refused\n", widthSector);
	}

	// No reader can size an unknown width, so the map is refused: an empty world
	// rather than every position misread.
	if (g_mapFrameUnknown)
	{
		Printf("snapshot: the server's frame is %u %u %u bytes an axis, which this build "
			"does not read; this map's snapshots are refused\n", g_mapFrameWire[0],
			g_mapFrameWire[1], g_mapFrameWire[2]);
	}
	UseMapFrame(f);
}

void zx::netsnapshot::UseMapFrame(const SnapFrame& frame)
{
	g_mapFrame = frame;
	g_mapFrame.pClamped = NULL;
	clent_FrameTakeStream();
}

const SnapFrame& zx::netsnapshot::ClientMapFrame()
{
	return g_mapFrame;
}

void zx::netsnapshot::ClientFrameWire(BYTE w[3])
{
	for (unsigned int k = 0; k < 3; ++k)
		w[k] = g_mapFrameWire[k];
}

bool zx::netsnapshot::JoinedStamp(BYTE& stamp)
{
	stamp = g_joinedStamp;
	return g_mapJoined;
}

void zx::netsnapshot::SetJoinedStamp(bool bJoined, BYTE stamp)
{
	g_joinedStamp = stamp;
	g_mapJoined = bJoined;
}

void zx::netsnapshot::SetSoundTable(BYTE stamp, bool match, unsigned int serverCount, unsigned int localCount)
{
	// It follows SnapJoin on the reliable stream; a table for any other map
	// says nothing about this one.
	if ((g_mapJoined == false) || (stamp != g_joinedStamp))
		return;
	g_soundIdsKnown = true;
	g_soundIdsMatch = match;
	g_soundIdsServerCount = serverCount;
	g_soundIdsLocalCount = localCount;
}

BYTE zx::netsnapshot::SoundIdsAnswer()
{
	if ((g_mapJoined == false) || (g_soundIdsKnown == false))
		return 0;
	return (BYTE)(SNAP_SOUNDIDS_ANSWERED | (g_soundIdsMatch ? SNAP_SOUNDIDS_MATCH : 0)
		| (g_joinedStamp & SNAP_SOUNDIDS_STAMP));
}

bool zx::netsnapshot::SoundIdUsable(unsigned int id)
{
	// At or above the hashed count is where this client's own additions sit, and
	// a refused map's sounds have no mirrors and no positions to play at.
	return g_mapJoined && (g_mapFrameUnknown == false) && g_soundIdsKnown
		&& g_soundIdsMatch && (id > 0) && (id < g_soundIdsServerCount);
}

void zx::netsnapshot::CountSoundId(bool bPlayed)
{
	if (bPlayed)
		++g_soundIdsPlayed;
	else
		++g_soundIdsDropped;
}

void zx::netsnapshot::SoundIdStats(unsigned int& played, unsigned int& dropped, unsigned int& serverCount,
	unsigned int& localCount, bool& known, bool& match, bool reset)
{
	played = g_soundIdsPlayed;
	dropped = g_soundIdsDropped;
	serverCount = g_soundIdsServerCount;
	localCount = g_soundIdsLocalCount;
	known = g_soundIdsKnown;
	match = g_soundIdsMatch;
	if (reset)
		g_soundIdsPlayed = g_soundIdsDropped = 0;
}

void zx::netsnapshot::CountSoundOtherMap()
{
	++g_soundOtherMap;
}

unsigned int zx::netsnapshot::SoundOtherMap(bool reset)
{
	const unsigned int n = g_soundOtherMap;
	if (reset)
		g_soundOtherMap = 0;
	return n;
}

unsigned int zx::netsnapshot::MapStampStale(bool reset)
{
	const unsigned int n = g_mapStampStale;
	if (reset)
		g_mapStampStale = 0;
	return n;
}

unsigned int zx::netsnapshot::MapStampAhead(bool reset)
{
	const unsigned int n = g_mapStampAhead;
	if (reset)
		g_mapStampAhead = 0;
	return n;
}

unsigned int zx::netsnapshot::BeforeJoin(bool reset)
{
	const unsigned int n = g_beforeJoin;
	if (reset)
		g_beforeJoin = 0;
	return n;
}

void zx::netsnapshot::ForgetWorld()
{
	// Before the early return: no ghost table says nothing about the stream.
	g_mapJoined = false;
	// [Kaori-Chani] And the own-fire census, whose held shots, missiles and served tic name the old
	// map's tics and ids: emptied on the next arm or missile, the doubles and watch cleared now.
	g_ownFireReady = false;
	g_ownFireServed = 0;
	g_fireDoubles = 0;
	g_fireTrackId = 0;

	// No clent_Init(), since the teardown also runs where no table exists.
	if (g_ghosts == NULL)
		return;

	memset(g_ghosts, 0, SNAP_MAXID * sizeof(SnapGhost));
	memset(g_presentSlot, 0xFF, SNAP_MAXID * sizeof(int));
	if (g_leftAtMS != NULL)
		memset(g_leftAtMS, 0, SNAP_MAXID * sizeof(unsigned int));
	g_presentCount = 0;
	g_enteredCount = 0;
	g_touchedCount = 0;
	g_streamVersion = ZSNAP_VERSION;
	ComputeFreezeReset(g_freeze);
	clent_ForgetPast();
	g_haveServerTic = false;	// tic numbering does not carry across a map
	++g_streamEpoch;
	ClockReset();

	// Jump entries name an id and a class and the next map reuses both, so a
	// surviving entry reports a position delta between two different actors.
	memset(g_jumpLog, 0, sizeof(g_jumpLog));
}

unsigned int zx::netsnapshot::PresentCount()
{
	return g_presentCount;
}

// The newest GAME tic this client has been told about: a frame counts
// pumps, and anything measuring elapsed world time takes this one.
int zx::netsnapshot::NewestGameTic()
{
	return g_newestGameTic;
}

bool zx::netsnapshot::HaveGameTic()
{
	return g_haveServerTic;
}

bool zx::netsnapshot::HeardGameTic(int tic)
{
	return ComputeHeardWhole(g_heard, tic);
}

int zx::netsnapshot::FirstGameTic()
{
	return g_firstGameTic;
}

int zx::netsnapshot::SettledGameTic(int hold)
{
	return ComputeHeardSettled(g_heard, g_newestGameTic, hold);
}

int zx::netsnapshot::EndedGameTic()
{
	return ComputeHeardEnd(g_heard);
}

bool zx::netsnapshot::PresentIds(const unsigned int*& ids, unsigned int& count, int& newestFrame)
{
	ids = g_presentIds;
	count = (g_presentIds != NULL) ? g_presentCount : 0;
	newestFrame = g_newestServerTic;
	return g_haveServerTic && (g_presentIds != NULL);
}

// Writes the present ghosts as enter records, a recording's baseline, through
// WriteRecord; it has no history, so a replay's first moments differ.
unsigned int zx::netsnapshot::ExportBaseline(BYTE * pOut, unsigned int maxBytes, int& serverTic)
{
	unsigned int written = 0;
	serverTic = 0;
	if ((g_ghosts == NULL) || (pOut == NULL))
		return 0;

	// One payload, so one id base, starting fresh - the replay decodes this
	// with a cursor reset the same way.
	SnapIdCursor ids;
	IdCursorReset(ids);

		for (unsigned int k = 0; k < g_presentCount; ++k)
		{
			const unsigned int id = g_presentIds[k];
			if (id >= SNAP_MAXID)
				continue;
			
			const SnapGhost & g = g_ghosts[id];
			if (g.present == false)
				continue;
			
			if (written + SNAP_MAX_RECORD_BYTES > maxBytes)
				break;
			
			const SnapGhostSample & newest = g.hist[g.head];
			// [Kaori-Chani] The exact velocity on each axis whose step still holds it.
			SnapVelFrac frac = SnapVelFrac();
			const SWORD steps[3] = { newest.state.qvx, newest.state.qvy, newest.state.qvz };
			bool anyFrac = false;
			for (unsigned int k = 0; k < 3; ++k)
			{
				const bool held = g.haveExactVel && (QuantVel(g.exactVel[k]) == steps[k]);
				frac.v[k] = held ? QuantVelFrac(g.exactVel[k]) : (SWORD)0;
				anyFrac = anyFrac || (frac.v[k] != 0);
			}
			written += WriteRecord(pOut + written, g_mapFrame, (WORD)id, ids,
			EnterMask(newest.state), newest.state.classId, newest.state,
			NULL, g.targetNetID, &g_flagWords[id], anyFrac ? &frac : NULL, 0,
			(g_syncKeys != NULL) ? &g_syncKeys[id].values : NULL);
			// The newest server tic seen, so the replay's first record carries a
			// plausible frame number rather than zero.
			if (newest.serverTic > serverTic)
				serverTic = newest.serverTic;
	}
	return written;
}

const SnapFlagWords* zx::netsnapshot::GhostFlagWords(unsigned int id)
{
	return ((g_flagWords != NULL) && (id < SNAP_MAXID)) ? &g_flagWords[id] : NULL;
}

const unsigned int* zx::netsnapshot::PresentIds(unsigned int& count)
{
	clent_Init();
	count = g_presentCount;
	return g_presentIds;
}

// Whether this id left within the last `withinMS` of packet time.
bool zx::netsnapshot::LeftWithin(unsigned int id, unsigned int withinMS)
{
	if ((g_leftAtMS == NULL) || (id >= SNAP_MAXID) || (g_leftAtMS[id] == 0))
		return false;

	// Both sides carry the +1 bias, and the >= guard keeps a reordered
	// packet's leave from wrapping.
	const unsigned int now = g_lastApplyMS + 1u;
	return (now >= g_leftAtMS[id]) && ((now - g_leftAtMS[id]) <= withinMS);
}

// [Kaori-Chani] The ghost that left whose records are read as a present one's, 0 for none.
static unsigned int g_readLeft = 0;

void zx::netsnapshot::ReadLeftGhost(unsigned int id)
{
	g_readLeft = id;
}

int zx::netsnapshot::ReadLeftFor()
{
	return (g_readLeft != 0) ? g_newestGameTic - (g_ghosts[g_readLeft].leftTic - 1) : 0;
}

static bool clent_Reads(unsigned int id)
{
	return g_ghosts[id].present || ((id != 0) && (id == g_readLeft));
}

int zx::netsnapshot::GhostLeftTic(unsigned int id)
{
	return ((g_ghosts != NULL) && (id < SNAP_MAXID)) ? g_ghosts[id].leftTic : 0;
}

int zx::netsnapshot::GhostLastOver(unsigned int id, int overTic)
{
	if ((g_ghosts == NULL) || (id >= SNAP_MAXID))
		return overTic;
	const SnapGhost& g = g_ghosts[id];
	unsigned int copies, spacing, deadline;
	ComputeEventDelivery(true, copies, spacing, deadline);
	return ComputeLastOver(g_heard, overTic, g.leftTic - 1,
		g.haveDied ? (g.diedTic + (int)deadline) : 0);
}

int zx::netsnapshot::GhostUnheardBefore(int tic)
{
	return tic - 1 - ComputeHeardSettled(g_heard, tic - 1, 0);
}

void zx::netsnapshot::HideGhostByScript(unsigned int id)
{
	clent_Init();
	if (id >= SNAP_MAXID)
		return;
	SnapGhost& g = g_ghosts[id];
	g.hiddenByScript = ComputeMirrorHidden(g.hiddenByScript, SNAPHIDE_REMOVED_BY_SCRIPT, g.present);
}

bool zx::netsnapshot::GhostHiddenByScript(unsigned int id)
{
	clent_Init();
	return (id < SNAP_MAXID) && g_ghosts[id].hiddenByScript;
}

bool zx::netsnapshot::GhostPresent(unsigned int id)
{
	clent_Init();
	return (id < SNAP_MAXID) && (g_ghosts[id].present != false);
}

bool zx::netsnapshot::GhostCorpse(unsigned int id)
{
	clent_Init();
	return (id < SNAP_MAXID) && g_ghosts[id].present
		&& ((g_ghosts[id].nextState.misc & SNAPMISC_CORPSE) != 0);
}

bool zx::netsnapshot::GhostPosition(unsigned int id, fixed_t& x, fixed_t& y, fixed_t& z)
{
	clent_Init();
	if ((id >= SNAP_MAXID) || (g_ghosts[id].present == false))
		return false;

	const SnapGhost& g = g_ghosts[id];
	x = DequantPos(g.nextState.qx);
	y = DequantPos(g.nextState.qy);
	z = DequantPos(g.nextState.qz);
	return true;
}

unsigned int zx::netsnapshot::GhostStateHistory(unsigned int id, WORD* stateIdx, int* gameTic,
	unsigned int max)
{
	clent_Init();
	if ((id >= SNAP_MAXID) || (clent_Reads(id) == false))
		return 0;

	const SnapGhost& g = g_ghosts[id];
	const unsigned int n = (g.count < max) ? g.count : max;
	for (unsigned int k = 0; k < n; ++k)
	{
		const SnapGhostSample& s = g.hist[(g.head + CLENT_GHOST_HISTORY - k)
			& CLENT_GHOST_HISTORY_MASK];
		stateIdx[k] = s.recordQState;
		gameTic[k] = s.gameTic;
	}
	return n;
}

unsigned int zx::netsnapshot::GhostLooksHistory(unsigned int id, SnapGhostPose* poses,
	int* gameTic, unsigned int max)
{
	clent_Init();
	if ((id >= SNAP_MAXID) || (g_ghosts[id].present == false))
		return 0;
	const SnapGhost& g = g_ghosts[id];
	const unsigned int n = (g.count < max) ? g.count : max;
	for (unsigned int k = 0; k < n; ++k)
	{
		const SnapGhostSample& s = g.hist[(g.head + CLENT_GHOST_HISTORY - k)
			& CLENT_GHOST_HISTORY_MASK];
		ComputePoseFromState(s.state, poses[k]);
		// [Kaori-Chani] Its alpha's 63rds, which ComputePoseFromState leaves to the sampler.
		poses[k].renderstate = s.state.renderstate;
		gameTic[k] = s.gameTic;
	}
	return n;
}

bool zx::netsnapshot::GhostPathAt(unsigned int id, int tic, fixed_t& x, fixed_t& y, fixed_t& z,
	bool bLeft)
{
	clent_Init();
	if ((id >= SNAP_MAXID) || (bLeft ? g_ghosts[id].present : (clent_Reads(id) == false)))
		return false;
	SnapSampleGhost sg;
	memset(&sg, 0, sizeof(sg));
	sg.hist = g_ghosts[id].hist;
	sg.head = g_ghosts[id].head;
	sg.count = g_ghosts[id].count;
	sg.bFlightOver = clent_FlightOver(g_ghosts[id]);
	sg.haveTeleport = g_ghosts[id].haveTeleport;
	sg.teleportTic = g_ghosts[id].teleportTic;
	sg.haveLead = g_ghosts[id].haveLead;
	sg.leadTo = g_ghosts[id].leadTo;
	sg.leadVelTic = g_ghosts[id].leadVelTic;
	// [Kaori-Chani] Past its newest position it stood still on the tics a freezer held it.
	const SnapGhostSample& s = g_ghosts[id].hist[g_ghosts[id].head];
	const int held = clent_FrozenTics(id, s.state.classId, s.posTic - 1, tic - 1);
	// [Kaori-Chani] A missile's Death is where it stopped, from its head's tic or else its state's.
	// [MGOOOOOO] But one whose last record tells a way from an earlier tic flew on till the tic it ended on, its place's.
	const int dead = (ComputeSpanTics(GhostEndSpan(id)) > 0) ? s.posTic
		: (s.headQState != SNAP_STATE_UNKNOWN) ? s.headTic : s.appearTic;
	return ComputeGhostPathAt(sg, &g_heard, ComputeDeadPlaceTic(g_ghosts[id].everMissile, s.state,
		dead, s.posTic, tic - held), x, y, z, g_lawGravity);
}

bool zx::netsnapshot::GhostPathTic(unsigned int id, int& tic)
{
	clent_Init();
	if ((id >= SNAP_MAXID) || (g_ghosts[id].present == false))
		return false;
	const SnapGhostSample& s = g_ghosts[id].hist[g_ghosts[id].head];
	tic = s.posTic + clent_FrozenTics(id, s.state.classId, s.posTic - 1, g_newestGameTic - 1);
	return true;
}

bool zx::netsnapshot::GhostFlightOver(unsigned int id)
{
	clent_Init();
	return (id < SNAP_MAXID) && g_ghosts[id].present && clent_FlightOver(g_ghosts[id]);
}

bool zx::netsnapshot::GhostHeld(unsigned int id, bool flagged)
{
	clent_Init();
	return (id < SNAP_MAXID) && ComputeMirrorHeld(flagged, g_ghosts[id].haveDied, g_ghosts[id].diedTic, g_ghosts[id].flagsTic);
}

bool zx::netsnapshot::GhostHeadEntry(unsigned int id, WORD& stateIdx, int& entryTic)
{
	clent_Init();
	if ((id >= SNAP_MAXID) || (clent_Reads(id) == false))
		return false;
	const SnapGhostSample& s = g_ghosts[id].hist[g_ghosts[id].head];
	if ((s.headQState == SNAP_STATE_UNKNOWN) || RecordEnds(id <= MAXPLAYERS, s.state.misc))
		return false;
	stateIdx = s.headQState;
	// [Kaori-Chani] The server tic, a tic before as an entry's is its appearTic's (c44d15).
	entryTic = s.headTic - 1;
	return true;
}

bool zx::netsnapshot::GhostStateEntry(unsigned int id, WORD& stateIdx, int& entryTic)
{
	clent_Init();
	if ((id >= SNAP_MAXID) || (clent_Reads(id) == false))
		return false;
	const SnapGhostSample& s = g_ghosts[id].hist[g_ghosts[id].head];
	if (RecordEnds(id <= MAXPLAYERS, s.state.misc))
		return false;
	stateIdx = s.state.qstate;
	entryTic = s.appearTic - 1;
	return true;
}

bool zx::netsnapshot::GhostAngleAt(unsigned int id, int tic, angle_t& angle, fixed_t& pitch, int& toldTic,
	bool bLeft)
{
	clent_Init();
	if ((id >= SNAP_MAXID) || (bLeft ? g_ghosts[id].present : (clent_Reads(id) == false)))
		return false;
	const SnapGhost& g = g_ghosts[id];
	const SnapGhostSample& s = g.hist[ComputeAngleRecord(g.hist, g.head, g.count, tic)];
	SnapGhostPose pose;
	ComputePoseFromState(s.state, pose);
	angle = pose.angle;
	pitch = pose.pitch;
	toldTic = s.angleTic;
	return true;
}

bool zx::netsnapshot::GhostDied(unsigned int id, int tic)
{
	clent_Init();
	if ((id >= SNAP_MAXID) || (clent_Reads(id) == false))
		return false;
	const SnapGhost& g = g_ghosts[id];
	return ((g.hist[g.head].state.misc & SNAPMISC_CORPSE) != 0)
		|| (g.haveDied && (g.diedTic > tic) && (g.diedTic <= tic + SNAP_HEAD_HORIZON));
}

bool zx::netsnapshot::GhostEndTurns(unsigned int id, unsigned int& turns)
{
	clent_Init();
	if ((id >= SNAP_MAXID) || (clent_Reads(id) == false))
		return false;
	const SnapGhostSample& s = g_ghosts[id].hist[g_ghosts[id].head];
	turns = s.headQState;
	return (s.headQState != SNAP_STATE_UNKNOWN) && RecordEnds(id <= MAXPLAYERS, s.state.misc);
}

unsigned int zx::netsnapshot::GhostEndSpan(unsigned int id)
{
	clent_Init();
	if ((id >= SNAP_MAXID) || (clent_Reads(id) == false))
		return 0;
	const SnapGhostSample& s = g_ghosts[id].hist[g_ghosts[id].head];
	return RecordEnds(id <= MAXPLAYERS, s.state.misc) ? s.wayTurns : 0;
}

bool zx::netsnapshot::GhostWayTurns(unsigned int id, unsigned int& turns)
{
	WORD head = SNAP_STATE_UNKNOWN;
	int tic = 0;
	if (GhostHeadEntry(id, head, tic) == false)
		return false;
	turns = g_ghosts[id].hist[g_ghosts[id].head].wayTurns;
	return turns != 0;
}

bool zx::netsnapshot::GhostDebug(unsigned int id, SnapGhostDebug& out)
{
	clent_Init();
	if ((id >= SNAP_MAXID) || (g_ghosts[id].present == false))
		return false;

	const SnapGhost& g = g_ghosts[id];
	out.classId = g.nextState.classId;
	out.spriteframe = g.nextState.spriteframe;
	out.qstate = g.nextState.qstate;
	out.prevMS = g.prevMS;
	out.nextMS = g.nextMS;
	out.prevTic = g.prevTic;
	out.nextTic = g.nextTic;
	out.x = DequantPos(g.nextState.qx);
	out.y = DequantPos(g.nextState.qy);
	out.z = DequantPos(g.nextState.qz);
	out.effects = g.nextState.effects;
	out.misc = g.nextState.misc;
	out.posX = DequantPos(g.hist[g.head].state.qx);
	out.posY = DequantPos(g.hist[g.head].state.qy);
	out.posZ = DequantPos(g.hist[g.head].state.qz);
	out.posTic = g.hist[g.head].posTic;
	out.velX = DequantVel(g.hist[g.head].state.qvx);
	out.velY = DequantVel(g.hist[g.head].state.qvy);
	out.velZ = DequantVel(g.hist[g.head].state.qvz);
	return true;
}

unsigned int zx::netsnapshot::GhostsWithEffects()
{
	clent_Init();
	unsigned int n = 0;
	for (unsigned int i = 0; i < g_presentCount; ++i)
	{
		const unsigned int id = g_presentIds[i];
		if ((id < SNAP_MAXID) && g_ghosts[id].present
			&& (g_ghosts[id].nextState.effects != 0))
			++n;
	}
	return n;
}

unsigned short zx::netsnapshot::GhostClassId(unsigned int id)
{
	clent_Init();
	if ((id >= SNAP_MAXID) || (g_ghosts[id].present == false))
		return 0;
	return g_ghosts[id].nextState.classId;
}

// [Kaori-Chani] How a reference's generation stands to the ghost its id holds here (B.11).
static ESnapGeneration clent_GenerationOf(WORD tid, BYTE refGen)
{
	const SnapGhost & t = g_ghosts[tid];
	return ComputeGenerationOf(refGen, t.generation, t.stamped);
}

unsigned short zx::netsnapshot::GhostTarget(unsigned int id, bool& resolved, bool& changed)
{
	clent_Init();
	resolved = false;
	changed = false;
	if (id >= SNAP_MAXID)
		return 0;
	resolved = g_ghosts[id].targetResolved;
	changed = g_ghosts[id].targetChanged;
	g_ghosts[id].targetChanged = false;
	const SnapGhost & g = g_ghosts[id];
	// [Kaori-Chani] None to resolve while its occupant's enter is pending, or once it has gone.
	if ((g.targetNetID != 0) && (clent_GenerationOf(g.targetNetID, g.targetGen) != SNAPGEN_SAME))
		return 0;
	return g.targetNetID;
}

bool zx::netsnapshot::TakeGhostExactVelocity(unsigned int id, fixed_t& vx, fixed_t& vy,
	fixed_t& vz)
{
	if ((id >= SNAP_MAXID) || (g_ghosts == NULL) || (g_ghosts[id].exactVelFresh == false))
		return false;
	g_ghosts[id].exactVelFresh = false;
	vx = g_ghosts[id].exactVel[0];
	vy = g_ghosts[id].exactVel[1];
	vz = g_ghosts[id].exactVel[2];
	return true;
}

bool zx::netsnapshot::TakeGhostFlight(unsigned int id, SnapGhostFlight& out)
{
	if ((id >= SNAP_MAXID) || (g_ghosts == NULL) || (g_ghosts[id].present == false)
		|| (g_ghosts[id].flight.tics == 0))
		return false;
	out = g_ghosts[id].flight;
	g_ghosts[id].flight.tics = 0;
	return true;
}

int zx::netsnapshot::GhostSpawnCut(unsigned int id)
{
	return ((id < SNAP_MAXID) && (g_ghosts != NULL) && g_ghosts[id].present) ? g_ghosts[id].flight.cut : 0;
}

void zx::netsnapshot::GhostTargetResolved(unsigned int id)
{
	if ((g_ghosts != NULL) && (id < SNAP_MAXID))
		g_ghosts[id].targetResolved = true;
}

unsigned short zx::netsnapshot::GhostShooterSent(unsigned int id)
{
	if ((g_ghosts == NULL) || (id >= SNAP_MAXID))
		return 0;
	const SnapGhost & g = g_ghosts[id];
	// [Kaori-Chani] A shooter gone before its id's ghost took another is known to be none (B.11).
	if ((g.targetNetID != 0) && (clent_GenerationOf(g.targetNetID, g.targetGen) == SNAPGEN_GONE))
		return 0;
	return g.targetNetID;
}

WORD zx::netsnapshot::GhostOccupancy(unsigned int id)
{
	return ((g_ghosts != NULL) && (id < SNAP_MAXID)) ? g_ghosts[id].occupancy : (WORD)0;
}

ESnapGeneration zx::netsnapshot::GhostGenerationOf(unsigned int id, unsigned int refGen)
{
	if ((g_ghosts == NULL) || (id >= SNAP_MAXID))
		return SNAPGEN_SAME;
	return clent_GenerationOf((WORD)id, (BYTE)refGen);
}

bool zx::netsnapshot::GhostGeneration(unsigned int id, unsigned int &gen)
{
	gen = 0;
	if ((g_ghosts == NULL) || (id >= SNAP_MAXID) || (g_ghosts[id].stamped == false))
		return false;
	gen = g_ghosts[id].generation;
	return true;
}

bool zx::netsnapshot::GhostFade(unsigned int id, SnapFade& out)
{
	out.kind = kSnapFadeNone;
	if ((g_ghosts == NULL) || (id >= SNAP_MAXID) || (g_ghosts[id].present == false))
		return false;
	const SnapEntityState & st = g_ghosts[id].nextState;
	out.kind = st.fadeKind;
	out.dir = st.fadeDir;
	out.tic = st.fadeTic;
	out.alpha = st.fadeAlpha;
	return out.kind != kSnapFadeNone;
}

// [Kaori-Chani] A missile's flight off its enter, none where it carries none, its first tic the one
// its spawn age dates its spawn to.
static void clent_TakeFlight(SnapGhost& g, const SnapEntityState& st, const SnapVelFrac& frac,
	int gameTic)
{
	g.flight.tics = ComputeFlightPackedTics(frac.tics);
	g.flight.cut = ComputeFlightPackedCut(frac.tics);
	g.flight.origin = gameTic - (int)st.spawnAge;
	g.flight.bEnded = g.flight.tics < (int)st.spawnAge;
	g.flight.told[0] = DequantPos(st.qx);
	g.flight.told[1] = DequantPos(st.qy);
	g.flight.told[2] = DequantPos(st.qz);
	for (int a = 0; a < 3; ++a)
		g.flight.muzzle[a] = g.flight.told[a] + fixed_t::FromRaw(ComputeFlightRaw(frac.from[a]));
}

// [Kaori-Chani] Dates an end's place by when its actor came to stand there (ComputeEndTic).
// [MGOOOOOO] Which is the tic it ended on, not the one a way it tells began on.
static void clent_DateEnd(SnapGhostSample& h, int heldTic)
{
	h.posTic = ComputeEndTic(h.gameTic, h.appearTic + ComputeSpanTics(h.wayTurns), heldTic);
	const unsigned int backMS = (unsigned int)(h.gameTic - h.posTic) * 1000 / TICRATE;
	h.posMS -= (backMS < h.posMS) ? backMS : h.posMS;
}

// [MGOOOOOO] Whether an actor ended off where its record before leads (ComputeLastMoved), its path up to there being that lead for a missile still in flight, whose places its records leave out.
static bool clent_LeadToEnd(unsigned int id, SnapGhost& g, unsigned int prevHead)
{
	const SnapGhostSample& was = g.hist[prevHead];
	const SnapGhostSample& end = g.hist[g.head];
	const int placed = ComputePlacedTic(was);
	const int frozen = clent_FrozenTics(id, was.state.classId, placed - 1, end.posTic - 1);
	if (MissileFlagged(was.state.misc) && ((end.wayTurns & SNAP_END_DIED) == 0) && (frozen == 0))
	{
		g.haveLead = true;
		g.leadTo = end.posTic;
		g.leadVelTic = g.velZTic;
	}
	const int tics = end.posTic - placed - frozen;
	double at[3];
	ComputeLead(was.state, (tics > 0) ? tics : 0, placed - g.velZTic, g_lawGravity, at);
	const fixed_t lead[3] = { (fixed_t)at[0], (fixed_t)at[1], (fixed_t)at[2] }, still[3] = { 0, 0, 0 };
	const fixed_t stands[3] = { DequantPos(end.state.qx), DequantPos(end.state.qy), DequantPos(end.state.qz) };
	return ComputeLastMoved(lead, still, stands);
}

// [Kaori-Chani] A record telling the state its ghost was last told, entered anew, counts as an
// event does, or its mirror would take it for the entry it had and stay where its walk is.
static void clent_NoteToldAgain(SnapGhost& g, unsigned int id, const SnapGhostSample& last,
	const SnapEntityState& st, int gameTic)
{
	const DWORD flags = g_flagWords[id].w[SNAPFW_FUAFLAGS];
	const bool bHeld = GhostHeld(id, (flags & zx::moverecord::kFUAF_HELD) != 0);
	if (ComputeStateToldAgain((st.qstate == last.state.qstate) && (st.qstate != SNAP_STATE_UNKNOWN),
		last.appearTic, gameTic - (int)st.appearAge, st.qtics == 255, bHeld,
		ComputeAppearAgeHeld((int)st.appearAge, st.qtics, 0)))
		++g.eventSeq;
}

// [Kaori-Chani] A ghost's target, a monster's from its record or else the shooter from its enter's
// and a told one, a change dropping the old target.
static void clent_TakeShooter(SnapGhost& g)
{
	const WORD want = (g.stateTarget != 0) ? g.stateTarget
		: (WORD)ComputeGhostShooter(g.enterTargetNetID, g.shooterTold, g.toldShooterNetID);
	// [Kaori-Chani] With the generation of the reference it came from, a new one a change (B.11).
	const BYTE wantGen = (g.stateTarget != 0) ? g.stateTargetGen
		: (g.shooterTold ? g.toldShooterGen : g.enterTargetGen);
	if ((g.targetNetID != want) || (g.targetGen != wantGen))
	{
		g.targetResolved = false;
		g.targetChanged = true;
	}
	g.targetNetID = want;
	g.targetGen = wantGen;
}

//*****************************************************************************
//	DELTA APPLICATION (the decoder state machine)

static void clent_SetError(char* pszError, unsigned int errorLen, unsigned int errorCount,
	const char* pszFormat, unsigned int a, unsigned int b)
{
	// Only the first error is captured in text form.
	if ((pszError == NULL) || (errorLen == 0) || (errorCount != 0))
		return;
	snprintf(pszError, errorLen, pszFormat, a, b);
	pszError[errorLen - 1] = '\0';
}

// Branch events received, by whether the ghost existed (orphans: 0).
static unsigned int g_evApplied = 0;
static unsigned int g_evStale = 0;	// dropped: older than the state it would overwrite
// Events whose STATE was newer than what the ghost held while their POSITION
// was not: applied for the state only.
static unsigned int g_evStalePos = 0;
static unsigned int g_evNotAnimated = 0;	// dropped: mirror cannot animate out of it
static unsigned int g_evDuplicate = 0;	// dropped: a copy of one already applied
// [Kaori-Chani] Ghosts a new occupant's enter remade, and events dated before their ghost's
// occupancy began, refused as an earlier occupant's (B.11).
static unsigned int g_remakes = 0, g_evBeforeOccupant = 0;

// An event overlays the drawn sample, not the model, until a record carries
// those groups.

// Pushes where that kept a value differing from the model: what reverted
// before.
static unsigned int g_evCarried = 0;
static unsigned int g_evCarriedPos = 0;
static unsigned int g_evCarriedState = 0;

// Applied events by age and by the duration their state had left, `expired`
// counting those over before they arrived.
static unsigned int g_evAge[5] = { 0, 0, 0, 0, 0 };
static unsigned int g_evDuration[4] = { 0, 0, 0, 0 };
static unsigned int g_evExpired = 0;
void zx::netsnapshot::EventAgeStats(unsigned int* age, unsigned int* duration, unsigned int& expired)
{
	for (unsigned int i = 0; i < 5; ++i)
		age[i] = g_evAge[i];

	for (unsigned int i = 0; i < 4; ++i)
		duration[i] = g_evDuration[i];

	expired = g_evExpired;
}

static unsigned int g_evOrphan = 0;

// Payloads abandoned on an unknown fixed-length event type, records lost.
static unsigned int g_evUnknownType = 0;

// Self-describing records skipped as newer than this build.
static unsigned int g_evSkippedNewer = 0;

// Each missile's branch: stepped, extrapolating, or frozen at the cap.
static unsigned int g_misHeldNoBit = 0;
static unsigned int g_misExtrap = 0;
static unsigned int g_misExtrapCapped = 0;
static unsigned int g_misMaxAgeMS = 0;

// Freshest age seen, split by whether the missile carried the ballistic bit.
// 0xFFFFFFFF = none seen.
static unsigned int g_misMinAgeBit = 0xFFFFFFFF;
static unsigned int g_misMinAgeNoBit = 0xFFFFFFFF;

// Where the staleness comes from, since "capped" alone cannot say.
static SnapMissileCensus g_misCensus = { { 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0 };
static fixed_t g_viewX = 0, g_viewY = 0;
static bool g_viewValid = false;

static ClentPSpriteFn g_psprSink = NULL;
static ClentPropsFn g_propsSink = NULL;
static unsigned int g_propsApplied = 0, g_propsBad = 0;
static unsigned int g_subTicRecords = 0, g_subTicSets = 0, g_subTicSetBytes = 0;
static ClentDetourFn g_detourSink = NULL;

ClentDetourFn zx::netsnapshot::SetDetourSink(ClentDetourFn fn)
{
	const ClentDetourFn was = g_detourSink;
	g_detourSink = fn;
	return was;
}

ClentPropsFn zx::netsnapshot::SetPropsSink(ClentPropsFn fn)
{
	const ClentPropsFn was = g_propsSink;
	g_propsSink = fn;
	return was;
}

unsigned int zx::netsnapshot::PropsLate()
{
	return g_propsLate;
}

void zx::netsnapshot::PropsEventStats(unsigned int & applied, unsigned int & bad, bool reset)
{
	applied = g_propsApplied;
	bad = g_propsBad;
	if (reset)
		g_propsApplied = g_propsBad = 0;
}

void zx::netsnapshot::SubTicWireStats(unsigned int & records, unsigned int & sets, unsigned int & setBytes, bool reset)
{
	records = g_subTicRecords;
	sets = g_subTicSets;
	setBytes = g_subTicSetBytes;
	if (reset)
		g_subTicRecords = g_subTicSets = g_subTicSetBytes = 0;
}

ClentPSpriteFn zx::netsnapshot::SetPSpriteSink(ClentPSpriteFn fn)
{
	const ClentPSpriteFn was = g_psprSink;
	g_psprSink = fn;
	return was;
}

static ClentLocalFn g_localSink = NULL;
static unsigned int g_localApplied = 0, g_localNoSink = 0;

// The game tic of the frame being applied now, not g_newestGameTic, which the
// local sink's ordering guard needs (entities.md).
static int			g_applyingGameTic = 0;
// Its frame number, the ordering clock (9.2), for the mover sink.
static int			g_applyingServerTic = 0;

ClentLocalFn zx::netsnapshot::SetLocalSink(ClentLocalFn fn)
{
	const ClentLocalFn was = g_localSink;
	g_localSink = fn;
	return was;
}

static ClentMoverFn g_moverSink = NULL;
static unsigned int g_moverApplied = 0;
static unsigned int g_moverNoSink = 0;
static unsigned int g_moverBad = 0;

ClentMoverFn zx::netsnapshot::SetMoverSink(ClentMoverFn fn)
{
	const ClentMoverFn was = g_moverSink;
	g_moverSink = fn;
	return was;
}

int zx::netsnapshot::ApplyingServerTic(void)
{
	return g_applyingServerTic;
}

unsigned int zx::netsnapshot::StreamEpoch(void)
{
	return g_streamEpoch;
}

void zx::netsnapshot::ClientMoverStats(unsigned int & applied, unsigned int & noSink,
	unsigned int & bad, bool reset)
{
	applied = g_moverApplied;
	noSink = g_moverNoSink;
	bad = g_moverBad;
	if (reset)
		g_moverApplied = g_moverNoSink = g_moverBad = 0;
}

void zx::netsnapshot::ClientLocalStats(unsigned int & applied, unsigned int & noSink, bool reset)
{
	applied = g_localApplied;
	noSink = g_localNoSink;
	if (reset)
		g_localApplied = g_localNoSink = 0;
}

// Psprite records with no sink installed, and those for a player not held.
static unsigned int g_psprApplied = 0, g_psprNoSink = 0;

void zx::netsnapshot::ClientPSpriteStats(unsigned int & applied, unsigned int & noSink, bool reset)
{
	applied = g_psprApplied;
	noSink = g_psprNoSink;
	if (reset)
		g_psprApplied = g_psprNoSink = 0;
}

void zx::netsnapshot::SetLocalPlayerId(unsigned int id)
{
	g_localPlayerId = id;
}

void zx::netsnapshot::SetViewPoint(fixed_t x, fixed_t y)
{
	g_viewX = x; g_viewY = y; g_viewValid = true;
}

void zx::netsnapshot::MissileCensus(SnapMissileCensus & out, bool reset)
{
	out = g_misCensus;
	if (reset)
		memset(&g_misCensus, 0, sizeof(g_misCensus));
}

void zx::netsnapshot::MissileStats(unsigned int& heldNoBit, unsigned int& extrap, unsigned int& capped, unsigned int& maxAgeMS,
	unsigned int& minBit, unsigned int& minNoBit, unsigned int& sampBallistic)
{
	heldNoBit = g_misHeldNoBit; extrap = g_misExtrap;
	capped = g_misExtrapCapped; maxAgeMS = g_misMaxAgeMS;
	sampBallistic = g_sampExtrapBallistic;
	// 0xFFFFFFFF means none seen; the printer shows that as "none".
	minBit = g_misMinAgeBit;
	minNoBit = g_misMinAgeNoBit;
}

static SnapBlindPredict g_blind;

void zx::netsnapshot::BlindPredict(SnapBlindPredict & out, bool reset)
{
	out = g_blind;
	if (reset)
		memset(&g_blind, 0, sizeof(g_blind));
}

void zx::netsnapshot::MissileStatsReset()
{
	g_misHeldNoBit = g_misExtrap = g_misExtrapCapped = g_misMaxAgeMS = 0;
	g_misMinAgeBit = g_misMinAgeNoBit = 0xFFFFFFFF;
	memset(&g_misCensus, 0, sizeof(g_misCensus));
}

// EVERY out-parameter is assigned here, unconditionally: a reference
// out-param never written produces no diagnostic and prints a plausible
// figure.
void zx::netsnapshot::ClientEventStats(unsigned int& applied, unsigned int& orphan, unsigned int& unknown, unsigned int& stale, unsigned int& notAnimated, unsigned int& stalePos, unsigned int& duplicate)
{
	duplicate = g_evDuplicate;
	applied = g_evApplied; orphan = g_evOrphan;
	// Reported together, the lost and the skipped apart on the line.
	unknown = g_evUnknownType + g_evSkippedNewer;
	stale = g_evStale;
	notAnimated = g_evNotAnimated;
	stalePos = g_evStalePos;
}

void zx::netsnapshot::OccupantStats(unsigned int& remakes, unsigned int& refused)
{
	remakes = g_remakes;
	refused = g_evBeforeOccupant;
}

void zx::netsnapshot::EventCarryStats(unsigned int& carried, unsigned int& pos, unsigned int& state)
{
	carried = g_evCarried;
	pos = g_evCarriedPos;
	state = g_evCarriedState;
}

void zx::netsnapshot::ClientEventStatsReset()
{
	g_evApplied = g_evOrphan = g_evUnknownType = g_evStale = 0;
	g_evSkippedNewer = 0;
	g_evStalePos = 0;
	g_evNotAnimated = 0;
	g_evDuplicate = 0;
	g_remakes = g_evBeforeOccupant = 0;
	g_evCarried = g_evCarriedPos = g_evCarriedState = 0;
	memset(g_evAge, 0, sizeof(g_evAge));
	memset(g_evDuration, 0, sizeof(g_evDuration));
	g_evExpired = 0;
}

// [Kaori-Chani] Whether an event dated `date` is an earlier occupant's, counted (B.11).
static bool clent_BeforeOccupant(const SnapGhost& g, int date)
{
	if (ComputeEventBeforeOccupant(date, g.occupantTic) == false)
		return false;
	++g_evBeforeOccupant;
	return true;
}

// [Kaori-Chani] Lists id for the mirrors' fold, once in a payload.
static void clent_Touch(unsigned int id)
{
	if ((g_touchedIds == NULL) || (g_touchedCount >= SNAP_MAXID)
		|| (g_touchedPayload[id] == g_touchPayload))
		return;
	g_touchedPayload[id] = g_touchPayload;
	g_touchedIds[g_touchedCount++] = id;
}

// [Kaori-Chani] Notes id in the set the next pass takes, listed the first time, with its kind.
static void clent_PassNote(unsigned int id, BYTE kind)
{
	if ((g_passKinds == NULL) || (id >= SNAP_MAXID))
		return;
	if (g_passKinds[id] == 0)
		g_passIds[g_passCount++] = id;
	g_passKinds[id] |= kind;
}

void zx::netsnapshot::TakePassTouched(SnapPassTouched& out)
{
	memset(&out, 0, sizeof(out));
	if (g_passKinds == NULL)
		return;
	out.ids = g_passCount;
	for (unsigned int k = 0; k < g_passCount; ++k)
	{
		const BYTE kinds = g_passKinds[g_passIds[k]];
		out.records += ((kinds & SNAPPASS_RECORD) != 0) ? 1u : 0u;
		out.events += ((kinds & SNAPPASS_EVENT) != 0) ? 1u : 0u;
		out.enters += ((kinds & SNAPPASS_ENTER) != 0) ? 1u : 0u;
		out.leaves += ((kinds & SNAPPASS_LEAVE) != 0) ? 1u : 0u;
		out.commands += ((kinds & SNAPPASS_COMMAND) != 0) ? 1u : 0u;
		g_passKinds[g_passIds[k]] = 0;
	}
	g_passCount = 0;
}

const unsigned int* zx::netsnapshot::PassTouchedIds(unsigned int& count)
{
	count = (g_passIds != NULL) ? g_passCount : 0;
	return g_passIds;
}

void zx::netsnapshot::NotePassCommand(unsigned int id)
{
	clent_PassNote(id, SNAPPASS_COMMAND);
}

bool zx::netsnapshot::PassTouchedRecord(unsigned int id)
{
	return (g_passKinds != NULL) && (id < SNAP_MAXID)
		&& ((g_passKinds[id] & (SNAPPASS_RECORD | SNAPPASS_ENTER | SNAPPASS_EVENT)) != 0);
}

bool zx::netsnapshot::PassTouchedAny(unsigned int id)
{
	return (g_passKinds != NULL) && (id < SNAP_MAXID) && (g_passKinds[id] != 0);
}

// Applies one event to the ghost's newest sample, overwriting rather than
// pushing, `pPayload` being past any length byte.
static void clent_ApplyEvent(WORD id, BYTE type, const BYTE * pPayload,
	unsigned int payloadBytes, unsigned int wallMS)
{
	// AHEAD of the id and presence tests: a mover names no entity, its id field
	// is zero by design, and either test would refuse every record.
	if ((type & SNAPEV_TYPEMASK) == SNAPEV_MOVER)
	{
		if (g_moverSink == NULL)
		{
			++g_moverNoSink;
			return;
		}
		const unsigned int hdrBytes = MoverHeaderBytes(g_streamVersion,
			g_mapFrame.indexBytes);
		if (payloadBytes < hdrBytes)
		{
			++g_moverBad;
			return;
		}
		BYTE cls = 0, mflags = 0, gen = 0;
		unsigned int index = 0;
		ReadMoverHeader(pPayload, hdrBytes, g_mapFrame.indexBytes, cls, mflags, index,
			gen);
		// A polyobject's length is walked from its body, bounded by the payload.
		const unsigned int bodyBytes = MoverRecordBodyBytes(g_mapFrame, cls, mflags,
			pPayload + hdrBytes, payloadBytes - hdrBytes);
		// An unknown class or a disagreeing length loses this record only,
		// checked here so the sink need not bound the body.
		if ((bodyBytes == 0)
			|| ((hdrBytes + bodyBytes) != payloadBytes))
		{
			++g_moverBad;
			return;
		}
		g_moverSink(cls, mflags, gen, index, pPayload + hdrBytes, bodyBytes);
		++g_moverApplied;
		return;
	}

	// [Kaori-Chani] The level's as a mover is, its tic within half a WORD of the snapshot's.
	if ((type & SNAPEV_TYPEMASK) == SNAPEV_FREEZE)
	{
		WORD evTic = 0;
		DWORD bits = 0;
		if (ReadFreeze(pPayload, payloadBytes, evTic, bits))
			ComputeFreezeTake(g_freeze, g_applyingGameTic
				- (int)(SWORD)((WORD)g_applyingGameTic - evTic), bits);
		return;
	}

	if (id >= SNAP_MAXID)
		return;

	// Ahead of the presence test, as the local player has no ghost to test.
	if ((type & SNAPEV_TYPEMASK) == SNAPEV_LOCAL)
	{
		SnapLocalState st;
		ReadLocal(pPayload, g_mapFrame, st);
		// [Kaori-Chani] In the payload's prefix, so ahead of the missiles it carries, which the
		// own-fire census pairs by the client tic it says its server had processed.
		g_ownFireServed = st.clientTic;
		if (g_localSink == NULL)
		{
			++g_localNoSink;
			return;
		}
		g_localSink(id, st, g_applyingGameTic);
		++g_localApplied;
		return;
	}

	SnapGhost & g = g_ghosts[id];
	if (g.present == false)
	{
		++g_evOrphan;
		return;
	}
	// [Kaori-Chani] An event of any kind is the next pass's, as each changes what its mirror reads.
	clent_PassNote(id, SNAPPASS_EVENT);

	// [Kaori-Chani] A teleport's tic, on the game clock as a branch's is, a later one standing.
	if ((type & SNAPEV_TYPEMASK) == SNAPEV_TELEPORT)
	{
		WORD evTic = 0;
		if (ReadTeleport(pPayload, payloadBytes, evTic) == false)
			return;
		const int at = (int)g_newestGameTic - (int)(SWORD)((WORD)g_newestGameTic - evTic);
		// [Kaori-Chani] One dated before its occupant's enter is an earlier occupant's (B.11).
		if (clent_BeforeOccupant(g, at))
			return;
		if ((g.haveTeleport == false) || (at > g.teleportTic))
			g.teleportTic = at;
		g.haveTeleport = true;
		return;
	}

	if ((type & SNAPEV_TYPEMASK) == SNAPEV_PROPS)
	{
		// The length byte is behind the caller, so `bytes` is the body alone.
		SnapProps props;
		SnapUserWords words;
		SnapTimingBytes timing = { NULL, 0 };
		if (ReadProps(pPayload, payloadBytes, props, &words, &timing) == false)
		{
			++g_propsBad;
			return;
		}
		// [Kaori-Chani] Dated as the sink dates it, one before its occupant's enter refused (B.11).
		if (clent_BeforeOccupant(g, g_applyingGameTic - 1))
			return;
		// [MGOOOOOO] A set of an older snapshot that a datagram overtaken on its way brings late is no news.
		if (g.haveProps && (g_applyingGameTic < g.propsTic))
		{
			++g_propsLate;
			return;
		}
		g.propsTic = g_applyingGameTic;
		g.haveProps = true;
		// [Kaori-Chani] A shooter the set tells stands over the enter's until a set leaves it out.
		g.shooterTold = (props.flags3 & SNAP_PROPS3_SHOOTER) != 0;
		g.toldShooterNetID = props.shooter;
		g.toldShooterGen = props.shooterGen;
		clent_TakeShooter(g);
		// [Kaori-Chani] Dated at the last tic its words hold, as the server reads them after its
		// tic's increment, so a step on the snapshot's own tic is still the mirror's to run.
		if (g_propsSink != NULL)
			g_propsSink(id, props, words, timing, g_applyingGameTic - 1);
		++g_propsApplied;
		g_subTicSets += (timing.count != 0) ? 1u : 0u;
		g_subTicSetBytes += timing.count;
		return;
	}

	// [Doruk-Aksoy] A detour runs only on a mirror running the state machine, as a branch does.
	if ((type & SNAPEV_TYPEMASK) == SNAPEV_DETOUR)
	{
		WORD evTic = 0, qstate = 0;
		if ((ReadDetour(pPayload, payloadBytes, evTic, qstate) == false) || (g_detourSink == NULL)
			|| ((g_animates != NULL) && (g_animates(id) == false)))
			return;
		const int detourTic = ComputeDetourTic((int)g_newestGameTic, evTic);
		// [Kaori-Chani] One dated before its occupant's enter is an earlier occupant's (B.11).
		if (clent_BeforeOccupant(g, detourTic))
			return;
		// [Doruk-Aksoy] Dated at the tic its server copy ran it, as a props set is.
		g_detourSink(id, qstate, detourTic);
		return;
	}

	if (EventIsPSprite(type))
	{
		if (g_psprSink == NULL)
		{
			++g_psprNoSink;
			return;
		}
		SnapPSpriteState st;
		ReadPSprite(type, pPayload, st);
		// [Kaori-Chani] A record is its frame's own capture, as old as the newest frame is past it.
		const int age = g_newestGameTic - g_applyingGameTic;
		g_psprSink(id, st, (age > 0) ? (unsigned int)age : 0);
		++g_psprApplied;
		return;
	}

	if (EventIsBranch(type) == false)
		return;
	// Only a mirror running the state machine can leave an event's state.
	if ((g_animates != NULL) && (g_animates(id) == false))
	{
		++g_evNotAnimated;
		return;
	}

	SnapEntityState probe;
	const WORD evTic = ReadEvent(pPayload, g_mapFrame, type, probe);

	// An event older than a group's state leaves that group alone, judged
	// per group on the game clock in a signed 16-bit difference.
	const int evAt = (int)g_newestGameTic
		- (int)(SWORD)((WORD)g_newestGameTic - evTic);
	// [Kaori-Chani] One dated before its occupant's enter is an earlier occupant's (B.11).
	if (clent_BeforeOccupant(g, evAt))
		return;
	// [Kaori-Chani] Its state's entry, the age a late one carries before its tic (v43).
	const int stateAt = evAt - (int)probe.appearAge;
	// [Kaori-Chani] A death ends its flight there, whatever of its state a newer record has told.
	if (EventIsDeath(type)
		&& ((g.haveDied == false) || (evAt > g.diedTic)))
	{
		g.diedTic = evAt;
		g.haveDied = true;
		clent_Touch(id);
	}
	// A copy of the last event applied is dropped, or it would resync a
	// death that has played out.
	if (g.haveEvent && (evAt == g.lastEventTic) && (probe.qstate == g.lastEventState))
	{
		++g_evDuplicate;
		return;
	}
	// [Kaori-Chani] Nor does one change an actor's last record, which tells what came after it too
	// (ended.md).
	const bool bEnded = RecordEnds(id <= MAXPLAYERS, g.hist[g.head].state.misc);
	const bool bPosFresh = (evAt >= g.hist[g.head].posTic) && (bEnded == false);
	const bool bStateFresh = (stateAt >= g.hist[g.head].appearTic) && (bEnded == false);
	if ((bPosFresh == false) && (bStateFresh == false))
	{
		++g_evStale;
		return;
	}

	// The age census, against the state's own duration, since an event may
	// describe a state already over.
	{
		const int age = ComputeEventAge(g_newestGameTic, evTic);
		const unsigned int b = ComputeEventAgeBucket(age);
		++g_evAge[b];
		// qtics is what REMAINED of the state when the branch was observed, so
		// age >= qtics means the state has expired by the time it lands.
		if (age >= (int)probe.qtics)
			++g_evExpired;

		const unsigned int t = (probe.qtics < 3) ? 0 : (probe.qtics < 7) ? 1 : (probe.qtics < 15) ? 2 : 3;
		++g_evDuration[t];
	}
	// [Kaori-Chani] Its tics as at that entry, as a late APPEAR's are (v43).
	StampAppearTics(probe, SNAPGRP_APPEAR);

	SnapEntityState & st = g.hist[g.head].state;
	if (bStateFresh)
	{
		st.qstate = probe.qstate;
		st.qtics = probe.qtics;
		g.hist[g.head].appearToldTic = evAt;
	}
	if (bPosFresh)
	{
		st.qx = probe.qx;
		st.qy = probe.qy;
		st.qz = probe.qz;
		// The position clock moves with the position, or the next event would
		// be judged against the moment a record last carried one.
		g.hist[g.head].posTic = evAt;
		g.hist[g.head].eventTic = evAt;
		// posMS too, back-dated by the event's age and clamped, or the
		// ballistic exit adds the withheld stretch.
		const int ageTics = g_applyingGameTic - evAt;
		long long atMS = (long long)wallMS - (long long)ageTics * 1000 / TICRATE;
		if (atMS < (long long)g.hist[g.head].posMS)
			atMS = (long long)g.hist[g.head].posMS;
		if (atMS > (long long)wallMS)
			atMS = (long long)wallMS;
		g.hist[g.head].posMS = (unsigned int)atMS;
	}
	else
	{
		++g_evStalePos;
	}
	// The appearance clock takes the event's state's entry, monotonically.
	if (bStateFresh && (stateAt > g.hist[g.head].appearTic))
		g.hist[g.head].appearTic = stateAt;
	// [Kaori-Chani] Its head, or none, as the branch it tells is newer than what the sample held.
	if (bStateFresh)
	{
		g.hist[g.head].headQState = (probe.headAge != 0) ? probe.headQState
			: (WORD)SNAP_STATE_UNKNOWN;
		g.hist[g.head].headTic = evAt - HeadAgeTics(probe.headAge, g_streamVersion);
		g.hist[g.head].wayTurns = probe.wayTurns;
	}
	++g.eventSeq;
	g.lastEventTic = evAt;
	g.lastEventState = probe.qstate;
	g.haveEvent = true;
	++g_evApplied;
	// [Kaori-Chani] Its move is the fold's as a record's is, or each frame would start it again
	// (B.51).
	clent_Touch(id);
}

static void clent_ClockFeed(int gameTic, unsigned int wallMS);

// [Kaori-Chani] A present ghost's leave, and a remake's first half: every group stamped, so an
// older record is late, and nothing its occupant held kept for the next.
static void clent_Leave(SnapGhost& g, unsigned int id, int serverTic, unsigned int wallMS)
{
	clent_StampGroups(g, SNAPGRP_ALL, serverTic);
	g.hiddenByScript = ComputeMirrorHidden(g.hiddenByScript, SNAPHIDE_LEFT, true);
	g.present = false;
	g.leftTic = g_newestGameTic;
	// Ids recycle, and the next occupant inherits none.
	g.accelZ = 0.0;
	g.accelPending = 0.0;
	g.haveAccel = false;
	g.haveVelZ = false;
	g.haveEvent = false;
	g.haveTeleport = false;
	g.haveProps = false;
	clent_MarkAbsent(id);
	clent_ForgetSyncKeys(id, false);
	if (g_leftAtMS != NULL)
		g_leftAtMS[id] = wallMS + 1u;	// biased by 1 so 0 means "never"
	clent_PassNote(id, SNAPPASS_LEAVE);
}

const unsigned int* zx::netsnapshot::TouchedIds(unsigned int& count)
{
	count = (g_touchedIds != NULL) ? g_touchedCount : 0;
	return g_touchedIds;
}

unsigned int zx::netsnapshot::ApplyDelta(const BYTE* pData, unsigned int size,
	int serverTic, int gameTic, unsigned int wallMS, char* pszError, unsigned int errorLen,
	SnapApplyStats* pStats)
{
	clent_Init();
	if (g_cvarsReported == false)
	{
		g_cvarsReported = true;
		ReportCvars();
	}

	// This payload's own clock, captured before the monotonic newest-seen
	// update below can diverge from it.
	g_applyingGameTic = gameTic;
	g_applyingServerTic = serverTic;
	clent_FrameTakeStream();

	// One-shot, so an offline caller never inherits a live datagram's flag.
	const bool gapBehind = g_datagramGapBehind;
	g_datagramGapBehind = false;

	// The newest arrival time for LeftWithin, monotonic.
	if (wallMS > g_lastApplyMS)
		g_lastApplyMS = wallMS;

	// The clock stays monotonic, older and same-number payloads counted.
	if (g_haveServerTic && (serverTic < g_newestServerTic))
	{
		++g_frameOlder;
		const unsigned int lag = (unsigned int)(g_newestServerTic - serverTic);
		if (lag > g_frameOlderWorst)
			g_frameOlderWorst = lag;
	}
	else if (g_haveServerTic && (serverTic == g_newestServerTic))
	{
		++g_frameSameNumber;
	}
	// [Kaori-Chani] One-shot as the gap's flag is, so an offline payload has no number.
	const SnapDatagramMark mark = g_datagramMark;
	g_datagramMark = SnapDatagramMark();
	if (g_haveServerTic)
		ComputeHeardTake(g_heard, mark, gameTic);
	else
	{
		ComputeHeardStart(g_heard, mark, gameTic);
		g_firstGameTic = gameTic;
	}
	if ((g_haveServerTic == false) || (serverTic > g_newestServerTic))
	{
		g_newestServerTic = serverTic;
		g_newestGameTic = gameTic;
		g_newestMS = wallMS;
		g_haveServerTic = true;
	}
	clent_ClockFeed(gameTic, wallMS);

	if (pszError != NULL && errorLen > 0)
		pszError[0] = '\0';
	if (pStats != NULL)
		*pStats = SnapApplyStats();

	// The entered list describes this payload only, as the touched list does.
	g_enteredCount = 0;
	g_touchedCount = 0;
	// [Kaori-Chani] A wrapped count would match a stamp from long ago, so they start over.
	if (++g_touchPayload == 0)
	{
		if (g_touchedPayload != NULL)
			memset(g_touchedPayload, 0, SNAP_MAXID * sizeof(unsigned int));
		g_touchPayload = 1;
	}

	unsigned int errors = 0;
	unsigned int off = 0;

	// The id base for this payload, which restarts with each datagram.
	SnapIdCursor ids;
	IdCursorReset(ids);

	while (off < size)
	{
		WORD id = 0;
		const unsigned int idBytes = ReadRecordId(pData + off, size - off,
			id, ids);
		if (idBytes == 0)
		{
			// A bad id leaves the rest of the payload unparseable.
			clent_SetError(pszError, errorLen, errors,
				"malformed entity id at offset %u", off, 0);
			++errors;
			return errors;
		}
		off += idBytes;
		if (off + 1 > size)
		{
			clent_SetError(pszError, errorLen, errors, "truncated entity header at offset %u", off, 0);
			++errors;
			return errors;
		}
		const BYTE rawMask = pData[off];
		off += 1;

		// Every record naming this id, events included, so a still entity
		// does not read as absent.
		++g_recTotal[clent_Population(id)];

		// The event bit before the groups, whose flags its type overlaps.
		if ((rawMask & SNAPGRP_EVENT) != 0)
		{
			const BYTE evType = (BYTE)(rawMask & SNAPEV_TYPEMASK);
			unsigned int evBytes = 0;
			bool bSkip = false;
			const int evLen = EventRecordBytes(g_mapFrame, evType, pData + off,
				size - off, evBytes, bSkip);
			if (evLen == SNAPEVLEN_UNKNOWN)
			{
				// An unknown fixed-length type abandons the payload, which
				// cannot resume.
				++g_evUnknownType;
				clent_SetError(pszError, errorLen, errors,
					"unknown event type %u at offset %u", evType, off);
				++errors;
				return errors;
			}
			if (evLen == SNAPEVLEN_BAD)
			{
				clent_SetError(pszError, errorLen, errors,
					"truncated event payload at offset %u", off, 0);
				++errors;
				return errors;
			}
			if (bSkip)
			{
				++g_evSkippedNewer;	// self-describing, and newer than this build
			}
			else
			{
				// A self-describing payload starts past its length byte, which
				// evBytes counts.
				// [Kaori-Chani] Three bytes where the length is wide.
				const unsigned int lead = EventSelfDescribing(evType)
					? EventLengthLead(pData + off, size - off) : 0u;
				clent_ApplyEvent(id, evType, pData + off + lead,
					evBytes - lead, wallMS);
			}
			off += evBytes;
			continue;
		}


		// [Kaori-Chani] The rest of the mask, the second byte from v36 and the third from v41.
		// [Kaori-Chani] A bit no reader here knows leaves the record's length unknown.
		DWORD fullMask = 0;
		const int extBytes = ReadRecordMask(rawMask, pData + off, size - off, g_streamVersion,
			fullMask);
		if (extBytes < 0)
		{
			clent_SetError(pszError, errorLen, errors, (extBytes == SNAPMASK_TRUNCATED)
				? "truncated mask for id %u" : "unknown mask bits for id %u", id, 0);
			++errors;
			return errors;
		}
		off += (unsigned int)extBytes;
		const DWORD mask = fullMask & SNAPGRP_GROUPMASK;
		// Whether a record carries a classId has ONE rule, shared with the
		// writer, or the parse misaligns: the SNAPGRP_ENTER flag.
		const bool entering = (fullMask & SNAPGRP_ENTER) != 0;
		// [Kaori-Chani] Remainders complete an enter's VELMISC steps, so on any other record the
		// parse would misalign.
		if ((((fullMask & SNAPGRP_EXACTVEL) != 0)
			&& ((entering == false) || ((mask & SNAPGRP_VELMISC) == 0)))
			|| (((fullMask & SNAPGRP_SPAWNAGE) != 0) && (entering == false))
			|| ((fullMask & (SNAPGRP_FLIGHT | SNAPGRP_EXACTVEL)) == SNAPGRP_FLIGHT))
		{
			clent_SetError(pszError, errorLen, errors,
				"velocity remainders, a spawn age or a flight off an enter for id %u", id, 0);
			++errors;
			return errors;
		}
		// [Kaori-Chani] A head is its APPEAR's chain's, so on another record the writer erred.
		if (((fullMask & SNAPGRP_HEAD) != 0) && ((mask & SNAPGRP_APPEAR) == 0))
		{
			clent_SetError(pszError, errorLen, errors, "a head off an APPEAR for id %u", id, 0);
			++errors;
			return errors;
		}
		// [Doruk-Aksoy] features/subtic: a phase and carry are their APPEAR's state's, so on another record the writer erred.
		if (((fullMask & SNAPGRP_SUBTIC) != 0) && ((mask & SNAPGRP_APPEAR) == 0))
		{
			clent_SetError(pszError, errorLen, errors, "a phase and carry off an APPEAR for id %u", id, 0);
			++errors;
			return errors;
		}

		// The wire id indexes g_ghosts directly, which snap_assert_id_space
		// guarantees, this net acting only on a shrunk table.
#if SNAP_MAXID < 0x10000
		if (id >= SNAP_MAXID)
		{
			clent_SetError(pszError, errorLen, errors, "entity id %u out of range (max %u)",
				id, SNAP_MAXID - 1);
			++errors;
			return errors;
		}
#endif

		SnapGhost& g = g_ghosts[id];

		if (mask == 0)
		{
			// A leave, idempotent as the server re-sends it until acked.
			if (g.present == false)
			{
				if (pStats != NULL)
					pStats->redundant++;
				// Stamped all the same, so an enter it overtook is refused.
				if ((g.stamped == false) || (clent_LateGroups(g, SNAPGRP_ALL, serverTic) == 0))
				{
					clent_StampGroups(g, SNAPGRP_ALL, serverTic);
					g.leftUnheld = true;
				}
			}
			else if (clent_LateGroups(g, SNAPGRP_ALL, serverTic) != 0)
			{
				// A group stamped after this leave makes it a re-sent copy
				// overtaken by newer records.
				++g_lateLeaves;
				if (pStats != NULL)
					pStats->late++;
			}
			else
				clent_Leave(g, id, serverTic, wallMS);
			if (pStats != NULL)
				pStats->leaves++;
			continue;
		}

		// A repeat enter is idempotent, applied as a full update and counted.
		if (entering && g.present && (pStats != NULL))
			pStats->redundant++;

		// An absent ghost takes only an enter at or after its leave, anything
		// else read past by its known length.
		if (g.present == false)
		{
			const bool lateHere = g.stamped
				&& (clent_LateGroups(g, SNAPGRP_ALL, serverTic) != 0);
			if ((entering == false) || lateHere)
			{
				if (entering)
				{
					// [Kaori-Chani] Each id with its generation after it from v46.
					const unsigned int headBytes = 2u + g_mapFrame.genBytes;
					if (off + headBytes > size)
					{
						clent_SetError(pszError, errorLen, errors, "truncated classId for id %u", id, 0);
						++errors;
						return errors;
					}
					const bool hasTarget = (Read16(pData + off) & SNAP_CLASS_TARGET) != 0;
					off += headBytes;
					if (hasTarget)
					{
						if (off + headBytes > size)
						{
							clent_SetError(pszError, errorLen, errors, "truncated target for id %u", id, 0);
							++errors;
							return errors;
						}
						off += headBytes;
					}
					if (fullMask & SNAPGRP_EXACTVEL)
					{
						if (off + SNAP_ENTER_VELFRAC_BYTES > size)
						{
							clent_SetError(pszError, errorLen, errors,
								"truncated velocity remainders for id %u", id, 0);
							++errors;
							return errors;
						}
						off += SNAP_ENTER_VELFRAC_BYTES;
					}
					if (fullMask & SNAPGRP_SPAWNAGE)
					{
						if (off + SNAP_ENTER_SPAWNAGE_BYTES > size)
						{
							clent_SetError(pszError, errorLen, errors,
								"truncated spawn age for id %u", id, 0);
							++errors;
							return errors;
						}
						off += SNAP_ENTER_SPAWNAGE_BYTES;
					}
					if (fullMask & SNAPGRP_FLIGHT)
					{
						if (off + SNAP_ENTER_FLIGHT_BYTES > size)
						{
							clent_SetError(pszError, errorLen, errors, "truncated flight for id %u",
								id, 0);
							++errors;
							return errors;
						}
						off += SNAP_ENTER_FLIGHT_BYTES;
					}
				}
				if (fullMask & SNAPGRP_HEAD)
				{
					SnapEntityState skipped;
					const unsigned int headBytes = ReadHead(pData + off, size - off, g_streamVersion, skipped);
					if (headBytes == 0)
					{
						clent_SetError(pszError, errorLen, errors, "truncated head for id %u", id,
							0);
						++errors;
						return errors;
					}
					off += headBytes;
				}
				if (fullMask & SNAPGRP_SUBTIC)
				{
					if (off + SNAP_RECORD_SUBTIC_BYTES > size)
					{
						clent_SetError(pszError, errorLen, errors, "truncated phase and carry for id %u", id,
							0);
						++errors;
						return errors;
					}
					off += SNAP_RECORD_SUBTIC_BYTES;
				}
				unsigned int skip = 0;
				if (!GroupBytesRead(g_mapFrame, mask, pData + off, size - off, skip))
				{
					clent_SetError(pszError, errorLen, errors,
						"truncated groups for id %u at offset %u", id, off);
					++errors;
					return errors;
				}
				off += skip;

				if (lateHere && (pStats != NULL))
					pStats->late++;
				if (entering && g.leftUnheld)
					++g_lateEntersUnheld;	// by a leave for an id not held
				else if (entering)
					++g_lateEnters;			// a resent enter overtaken by the leave
				else if (lateHere)
					++g_lateAbsent;			// sent before the leave, arrived after
				else
				{
					// At or after the leave, or for an id never seen: the server
					// believes it present and this client does not.
					++g_absentAfterLeave;
					clent_SetError(pszError, errorLen, errors,
						"update for unknown id %u without an enter flag (mask %u)", id, mask);
					++errors;
				}
				continue;
			}
		}

		SnapEntityState st;
		WORD targetId = 0;
		BYTE targetGen = 0;
		SnapVelFrac frac = SnapVelFrac();
		const bool hasFrac = (fullMask & SNAPGRP_EXACTVEL) != 0;

		if (entering)
		{
			if (off + 2 + g_mapFrame.genBytes > size)
			{
				clent_SetError(pszError, errorLen, errors, "truncated classId for id %u", id, 0);
				++errors;
				return errors;
			}
			StartEnter(st, id, Read16(pData + off));
			off += 2;
			// [Kaori-Chani] The occupant's generation after its class from v46, 0 before.
			if (g_mapFrame.genBytes != 0)
				st.generation = pData[off++];
			if (st.classId & SNAP_CLASS_TARGET)
			{
				if (off + 2 + g_mapFrame.genBytes > size)
				{
					clent_SetError(pszError, errorLen, errors, "truncated target for id %u", id, 0);
					++errors;
					return errors;
				}
				st.classId &= SNAP_CLASS_MASK;
				targetId = Read16(pData + off);
				off += 2;
				// [Kaori-Chani] And the shooter's after its id.
				if (g_mapFrame.genBytes != 0)
					targetGen = pData[off++];
			}
			if (hasFrac)
			{
				if (!ReadVelFrac(pData + off, size - off, frac))
				{
					clent_SetError(pszError, errorLen, errors,
						"truncated velocity remainders for id %u", id, 0);
					++errors;
					return errors;
				}
				off += SNAP_ENTER_VELFRAC_BYTES;
			}
			if (fullMask & SNAPGRP_SPAWNAGE)
			{
				if (off + SNAP_ENTER_SPAWNAGE_BYTES > size)
				{
					clent_SetError(pszError, errorLen, errors, "truncated spawn age for id %u", id,
						0);
					++errors;
					return errors;
				}
				st.spawnAge = pData[off];
				off += SNAP_ENTER_SPAWNAGE_BYTES;
			}
			if (fullMask & SNAPGRP_FLIGHT)
			{
				if (!ReadFlight(pData + off, size - off, frac))
				{
					clent_SetError(pszError, errorLen, errors, "truncated flight for id %u", id, 0);
					++errors;
					return errors;
				}
				off += SNAP_ENTER_FLIGHT_BYTES;
			}
		}
		else
		{
			// Dirty: unchanged groups carry forward from the newest state.
			st = g.nextState;
		}
		// [Kaori-Chani] A head is this record's own, none where it carries none (v45).
		st.headQState = SNAP_STATE_UNKNOWN;
		st.headAge = 0;
		st.wayTurns = 0;
		if (fullMask & SNAPGRP_HEAD)
		{
			const unsigned int headBytes = ReadHead(pData + off, size - off, g_streamVersion, st);
			if (headBytes == 0)
			{
				clent_SetError(pszError, errorLen, errors, "truncated head for id %u", id, 0);
				++errors;
				return errors;
			}
			off += headBytes;
		}
		// [Doruk-Aksoy] features/subtic: an APPEAR's phase and carry are its own, none where it carries none.
		if (mask & SNAPGRP_APPEAR)
		{
			st.subPhase = 0;
			st.subCarry = 0;
		}
		if (fullMask & SNAPGRP_SUBTIC)
		{
			if (off + SNAP_RECORD_SUBTIC_BYTES > size)
			{
				clent_SetError(pszError, errorLen, errors, "truncated phase and carry for id %u", id, 0);
				++errors;
				return errors;
			}
			ReadRecordSubTic(pData + off, st);
			off += SNAP_RECORD_SUBTIC_BYTES;
			++g_subTicRecords;
		}

		// The length comes from the bytes in hand, not the mask alone.
		unsigned int need = 0;
		if (!GroupBytesRead(g_mapFrame, mask, pData + off, size - off, need))
		{
			clent_SetError(pszError, errorLen, errors,
				"truncated groups for id %u at offset %u", id, off);
			++errors;
			return errors;
		}
		SnapFlagWords fw;
		SnapSyncValues sv;
		ReadGroups(pData + off, g_mapFrame, st, mask, &fw, &sv);
		// [Kaori-Chani] A late APPEAR's tics as at its stamp, its entry's tic being dated from it.
		StampAppearTics(st, mask);
		off += need;

		// The checksum, stashed for after the merge, as it is checked against
		// the state held.
		const bool haveSum = ((mask & SNAPGRP_VELMISC) != 0);
		const BYTE wantSum = haveSum
			? (BYTE)((st.misc & SNAP_MISC_CHECKSUM) >> SNAP_MISC_CHECKSUM_SHIFT)
			: (BYTE)0;

		// Late: each carried group taken only where no newer frame wrote it,
		// into the drawn sample only where the game clock allows.
		if (g.present && (clent_LateGroups(g, SNAPGRP_ALL, serverTic) != 0))
		{
			if (pStats != NULL)
				pStats->late++;
			const DWORD taken = mask & ~clent_LateGroups(g, mask, serverTic);
			g_stampKept += clent_GroupCount(mask & ~taken);
			if (haveSum)
				++g_sumLate;
			if (taken != 0)
			{
				MergeGroups(g.nextState, g_mapFrame, st, taken);
				clent_StampGroups(g, taken, serverTic);
				if (taken & SNAPGRP_TARGET)
				{
					g.stateTarget = g.nextState.target;
					g.stateTargetGen = g.nextState.targetGen;
					clent_TakeShooter(g);
				}
				if (taken & SNAPGRP_FLAGS)
				{
					g_flagWords[id] = fw;
					g.flagsTic = gameTic;
				}
				if (taken & SNAPGRP_SYNCKEYS)
					clent_TakeSyncKeys(id, st, sv);

				SnapGhostSample& h = g.hist[g.head];
				DWORD shown = ComputeLateShown(taken, gameTic, h.eventTic);
				if (gameTic - (int)st.appearAge < h.appearTic)
					shown &= ~(DWORD)SNAPGRP_APPEAR;
				g_stampHeldBack += clent_GroupCount(taken & ~shown);
				if (shown & SNAPGRP_APPEAR)
					clent_NoteToldAgain(g, id, h, st, gameTic);
				if (shown != 0)
					MergeGroups(h.state, g_mapFrame, st, shown);
				// Applied, so the law and the measurement run from it.
				if ((shown & SNAPGRP_VELMISC) && (gameTic > g.velZTic))
				{
					ComputeTurnTake(g.turns, h.state.qvx, h.state.qvy, gameTic);
					g.velZSample = h.state.qvz;
					g.velZTic = gameTic;
					g.haveVelZ = true;
				}
				if ((shown & SNAPGRP_ANG) && (gameTic > h.angleTic))
					h.angleTic = gameTic;
				// [MGOOOOOO] A place a newer record told part of keeps that one's date.
				if (CarriesPlace(shown) && (gameTic >= h.posTic))
				{
					h.posMS = wallMS;
					h.posTic = gameTic;
				}
				// [Kaori-Chani] Dated by the server's stamp, not by the snapshot carrying it (v42).
				if (shown & SNAPGRP_APPEAR)
				{
					h.appearTic = gameTic - (int)st.appearAge;
					h.appearToldTic = gameTic;
				}
				if ((taken & SNAPGRP_VELMISC) && MissileFlagged(g.nextState.misc))
					g.everMissile = true;
			}
			if (pStats != NULL)
				pStats->dirty++;
			continue;
		}

		// [Kaori-Chani] An enter of another generation on a present ghost is a new occupant's: the
		// old one leaves first, and this enters as on an absent ghost (B.11).
		if (entering && g.present && (st.generation != g.generation))
		{
			clent_Leave(g, id, serverTic, wallMS);
			++g_remakes;
		}

		// Not late: every carried group is taken, an enter defining all.
		clent_StampGroups(g, (g.present && (entering == false)) ? mask : (DWORD)SNAPGRP_ALL, serverTic);
		// [Kaori-Chani] The flag words with them, an enter's from none, as StartEnter's state is.
		if (entering)
			memset(&g_flagWords[id], 0, sizeof(SnapFlagWords));
		if (mask & SNAPGRP_FLAGS)
		{
			g_flagWords[id] = fw;
			g.flagsTic = gameTic;
		}
		// [Doruk-Aksoy] And the synced keys, on the same terms.
		if (mask & SNAPGRP_SYNCKEYS)
			clent_TakeSyncKeys(id, st, sv);
		else if (entering)
			clent_ForgetSyncKeys(id, true);

		// The previous occupant's render history clears on `entering`, which
		// a lost leave would skip inside the branch below.
		if (entering)
		{
			g.haveLastR = false;
			g.recsSinceRender = 0;
			// [Kaori-Chani] A new occupant, or an enter naming another shooter, drops a told one.
			if ((g.present == false) || (g.enterTargetNetID != targetId))
				g.shooterTold = false;
			g.enterTargetNetID = targetId;
			g.enterTargetGen = targetGen;
			g.stateTarget = st.target;
			g.stateTargetGen = st.targetGen;
			// A different shooter is a different missile in a reused slot
			// (a lost leave); a re-sent enter carries the same one.
			clent_TakeShooter(g);
			// [Kaori-Chani] The exact velocity, each step its remainder completes, for the mirror.
			g.haveExactVel = hasFrac;
			g.exactVelFresh = hasFrac;
			clent_TakeFlight(g, st, frac, gameTic);
			if (hasFrac)
			{
				g.exactVel[0] = VelFromWire(st.qvx, frac.v[0]);
				g.exactVel[1] = VelFromWire(st.qvy, frac.v[1]);
				g.exactVel[2] = VelFromWire(st.qvz, frac.v[2]);
			}
		}

		// [Kaori-Chani] Past every guard, so this id is one the fold must visit.
		clent_Touch(id);
		// [Kaori-Chani] And the next pass, as an update or, on an absent ghost, an enter.
		clent_PassNote(id, g.present ? SNAPPASS_RECORD : SNAPPASS_ENTER);

		if (g.present == false)
		{
			g.hiddenByScript = ComputeMirrorHidden(g.hiddenByScript, SNAPHIDE_ENTERED, false);
			g.present = true;
			clent_MarkPresent(id);
			g.targetResolved = false;
			// [Kaori-Chani] Its occupancy begins, dated as this datagram's events are (B.11).
			g.generation = st.generation;
			g.occupantTic = g_applyingGameTic - 1;
			++g.occupancy;

			// A fresh ghost has no history; seed the whole ring with the
			// entering state so the first render is stable.
			if (g_leftAtMS != NULL)
				g_leftAtMS[id] = 0;		// a reused slot has not "just left"
			g.head = 0;
			g.count = 1;
			g.everMissile = MissileFlagged(st.misc);
			g.hist[0].state = st;
			g.hist[0].wallMS = wallMS;
			g.hist[0].gameTic = gameTic;
			g.hist[0].serverTic = serverTic;
			// An enter carries position, set here as this path has no carry.
			g.hist[0].posMS = wallMS;
			g.hist[0].posTic = gameTic;
			g.hist[0].angleTic = gameTic;
			g.hist[0].eventTic = gameTic;
			g.hist[0].appearTic = gameTic - (int)st.appearAge;
			g.hist[0].appearToldTic = gameTic;
			g.hist[0].recordQState = st.qstate;
			g.hist[0].headQState = (st.headAge != 0) ? st.headQState : (WORD)SNAP_STATE_UNKNOWN;
			g.hist[0].headTic = gameTic - HeadAgeTics(st.headAge, g_streamVersion);
			g.hist[0].wayTurns = st.wayTurns;
			if (RecordEnds(id <= MAXPLAYERS, st.misc))
				clent_DateEnd(g.hist[0], g.hist[0].appearTic);
			// A fresh entity: nothing to difference against yet, and the
			// previous occupant of this slot is not it.
			g.accelZ = 0.0;
			g.accelPending = 0.0;
			g.haveAccel = false;
			memset(&g.turns, 0, sizeof(g.turns));
			ComputeTurnTake(g.turns, g.hist[0].state.qvx, g.hist[0].state.qvy, gameTic);
			g.velZSample = g.hist[0].state.qvz;
			g.velZTic = gameTic;
			g.haveVelZ = true;
			g.haveEvent = false;
			g.haveTeleport = false;
			g.haveLead = false;
			g.haveProps = false;
			g.haveDied = false;
			g.enterMS = wallMS;
			g.spawnTic = ComputeEnterSpawnTic(gameTic, (int)st.spawnAge, (int)st.appearAge,
				SNAP_SPAWNAGE_HORIZON);
			if (pStats != NULL)
				pStats->enters++;

			// The arrival, for consumers on the packet clock.
			if ((g_enteredIds != NULL) && (g_enteredCount < SNAP_MAXID))
				g_enteredIds[g_enteredCount++] = id;

			// The local player's shot arriving, when it first can be drawn, paired by tic (through
			// the helper that defines the position scale), before or after its shot's arm.
			if (g.everMissile)
			{
				clent_OwnFireInit();
				SnapOwnMissile m;
				m.servedTic = g_ownFireServed;
				m.ms = wallMS;
				m.x = PosToUnits(st.qx);
				m.y = PosToUnits(st.qy);
				m.id = id;
				SnapOwnFireOut o;
				ComputeOwnFireMissile(g_ownFire, m, o);
				clent_OwnFireCount(o);
			}
		}
		else
		{
			// Classification churn before the head advances, a detonation's
			// flip to 0 apart from a mid-flight one.
			{
				const WORD wasMisc = g.hist[g.head].state.misc;
				const WORD wasCls = (WORD)(wasMisc
					& (SNAP_MISC_BALLISTIC | SNAP_MISC_STEERING));
				const WORD nowCls = (WORD)(st.misc
					& (SNAP_MISC_BALLISTIC | SNAP_MISC_STEERING));
				// Three states, counted as three: a gravity projectile sets
				// both bits and would otherwise be tallied twice.
				if (IsGravBallistic(st.misc))
					++g_gravUpdates;
				else if (IsBallistic(st.misc))
					++g_ballisticUpdates;
				else if (IsSteering(st.misc))
					++g_steeringUpdates;
				if (wasCls != nowCls)
				{
					if (nowCls == 0)
						++g_classEnded;		// left missile state: expected
					else if (wasCls == 0)
						++g_classBegan;		// entered missile state: expected
					else
						++g_classChanged;	// ballistic <-> steering in flight
						// Expected of a periodic steerer, such as a tracer.
				}
			}

			// Would-be blind flight, on a record carrying position, against
			// the replaced state's posTic in game tics.
			if (CarriesPlace(mask))
			{
				const SnapGhostSample & was = g.hist[g.head];
				const int dt = gameTic - was.posTic;

				// Every entity, the bound rejecting only a wrapped tic.
				if ((dt > 0) && (dt < 4096))
				{
					const unsigned int pop = clent_Population(id);
					++g_intervalHist[pop][ComputeTicBucket(dt)];
					++g_intervalTotal[pop];
				}

				if (IsBallistic(was.state.misc) && (dt > 0) && (dt < 256))
				{
					const int bb = ComputeTicBucket(dt);
					if (IsBallistic(st.misc) == false)
					{
						// Turned or reclassified mid-gap, counted apart.
						++g_blind.turned[bb];
					}
					else
					{
						// The shared extrapolator with the acceleration, as the
						// sampler does it.
						double px, py, pz;
						ExtrapBallistic(was.state, (double)dt, px, py, pz,
							IsGravBallistic(was.state.misc) ? g.accelZ : 0.0);
						const double ex = px - (double)DequantPos(st.qx);
						const double ey = py - (double)DequantPos(st.qy);
						const double ez = pz - (double)DequantPos(st.qz);
						const double err = sqrt(ex * ex + ey * ey + ez * ez) / 65536.0;
						++g_blind.samples[bb];
						g_blind.errSum[bb] += err;
						if (err > 64.0)
							++g_blind.over64[bb];
					}
				}
			}

			// How fast the tracked shot moved by record ordinal, in units a
			// tic against posTic, before the head advances (9.4).
			if ((id == g_fireTrackId) && (g_fireTrackRecs < 4)
				&& ((mask & SNAPGRP_POS) != 0))
			{
				const SnapGhostSample& was = g.hist[g.head];
				const int dt = gameTic - was.posTic;
				if ((dt > 0) && (dt < 256))
				{
					const int jdx = PosToUnits(st.qx)
						- PosToUnits(was.state.qx);
					const int jdy = PosToUnits(st.qy)
						- PosToUnits(was.state.qy);
					const double moved = sqrt((double)jdx * (double)jdx
						+ (double)jdy * (double)jdy);
					const double rate = moved / (double)dt;

					g_fireJumpAcc[g_fireTrackRecs] += rate;
					++g_fireJumpN[g_fireTrackRecs];
					if (rate > g_fireJumpWorst[g_fireTrackRecs])
						g_fireJumpWorst[g_fireTrackRecs] = rate;
					if (++g_fireTrackRecs >= 4)
						g_fireTrackId = 0;
				}
			}

			const unsigned int prevHead = g.head;
			if (mask & SNAPGRP_APPEAR)
				clent_NoteToldAgain(g, id, g.hist[prevHead], st, gameTic);
			g.head = (g.head + 1) & CLENT_GHOST_HISTORY_MASK;
			if (MissileFlagged(st.misc))
				g.everMissile = true;
			g.hist[g.head].state = st;
			g.hist[g.head].wallMS = wallMS;
			g.hist[g.head].serverTic = serverTic;
			g.hist[g.head].gameTic = gameTic;
			g.hist[g.head].eventTic = g.hist[prevHead].eventTic;
			g.hist[g.head].angleTic = (mask & SNAPGRP_ANG)
				? gameTic : g.hist[prevHead].angleTic;
			// Carried forward unless this record brought position.
			g.hist[g.head].posMS = CarriesPlace(mask)
				? wallMS : g.hist[prevHead].posMS;
			g.hist[g.head].posTic = CarriesPlace(mask)
				? gameTic : g.hist[prevHead].posTic;
			g.hist[g.head].appearTic = (mask & SNAPGRP_APPEAR)
				? gameTic - (int)st.appearAge : g.hist[prevHead].appearTic;
			g.hist[g.head].appearToldTic = (mask & SNAPGRP_APPEAR)
				? gameTic : g.hist[prevHead].appearToldTic;
			// [Kaori-Chani] Its record's own state, not the event overlay a carried state keeps.
			g.hist[g.head].recordQState = (mask & SNAPGRP_APPEAR)
				? st.qstate : g.hist[prevHead].recordQState;
			// [Kaori-Chani] Its head as its APPEAR told it, dated as appearTic is (c44d15).
			g.hist[g.head].headQState = (mask & SNAPGRP_APPEAR)
				? ((st.headAge != 0) ? st.headQState : (WORD)SNAP_STATE_UNKNOWN)
				: g.hist[prevHead].headQState;
			g.hist[g.head].headTic = (mask & SNAPGRP_APPEAR)
				? gameTic - HeadAgeTics(st.headAge, g_streamVersion) : g.hist[prevHead].headTic;
			g.hist[g.head].wayTurns = (mask & SNAPGRP_APPEAR) ? st.wayTurns
				: g.hist[prevHead].wayTurns;
			if (CarriesPlace(mask) && RecordEnds(id <= MAXPLAYERS, st.misc))
			{
				clent_DateEnd(g.hist[g.head], g.hist[prevHead].posTic);
				// [MGOOOOOO] One that went elsewhere in its last tic was where it was told till then.
				if ((g.hist[g.head].wayTurns != 0) && clent_LeadToEnd(id, g, prevHead)
					&& (g.hist[g.head].wayTurns & SNAP_END_APART))
				{
					g.haveTeleport = true;
					g.teleportTic = g.hist[g.head].posTic;
				}
			}

			// A group not carried keeps the previous sample's, event overlay
			// and all.
			if (entering == false)
			{
				const SnapEntityState& was = g.hist[prevHead].state;
				SnapEntityState& now = g.hist[g.head].state;
				const bool bKeepXY = (mask & SNAPGRP_POS) == 0;
				const bool bKeepZ = (mask & (SNAPGRP_POS | SNAPGRP_POSZ)) == 0;
				const bool bKeepAppear = (mask & SNAPGRP_APPEAR) == 0;
				const bool bPosDiff = (bKeepXY && ((now.qx != was.qx) || (now.qy != was.qy)))
					|| (bKeepZ && (now.qz != was.qz));
				const bool bStateDiff = bKeepAppear
					&& ((now.qstate != was.qstate) || (now.qtics != was.qtics));
				if (bPosDiff || bStateDiff)
				{
					++g_evCarried;
					if (bPosDiff)
						++g_evCarriedPos;
					if (bStateDiff)
						++g_evCarriedState;
				}
				if (bKeepXY)
				{
					now.qx = was.qx;
					now.qy = was.qy;
				}
				if (bKeepZ)
					now.qz = was.qz;
				if (bKeepAppear)
				{
					now.qstate = was.qstate;
					now.qtics = was.qtics;
				}
			}

			// Z acceleration whenever velocity arrives, over game tics.
			if (mask & SNAPGRP_VELMISC)
			{
				const SnapEntityState& vs = g.hist[g.head].state;
				// The refusal counters count the gravity class only.
				const bool bGravPop = IsGravBallistic(vs.misc);
				// [Kaori-Chani] Of the tics that ran, a freezer's leaving the velocity as it was.
				const int span = gameTic - g.velZTic
					- clent_FrozenTics(id, vs.classId, g.velZTic - 1, gameTic - 1);
				if (g.haveVelZ && (span > 0))
				{
					const double dvz = (double)DequantVel(vs.qvz)
						- (double)DequantVel(g.velZSample);
					const double a = dvz / (double)span;
					const double mag = (a < 0.0) ? -a : a;

					// A reading past the bound spans two unrelated moments, so
					// it is refused, not clamped.
					if (mag > CLENT_MAX_GRAV_ACCEL)
					{
						// The pending reading goes too, so it cannot pair.
						g.haveAccel = false;
						if (bGravPop) ++g_gravRejected;
					}
					else if (g.haveAccel
						&& (((a - g.accelPending) < CLENT_GRAV_AGREE)
							&& ((g.accelPending - a) < CLENT_GRAV_AGREE)))
					{
						// Two consecutive readings agree: adopt it.
						g.accelZ = a;
						g.accelPending = a;
					}
					else
					{
						// A first or disagreeing reading waits as a candidate.
						g.accelPending = a;
						g.haveAccel = true;
						if (bGravPop) ++g_gravUnconfirmed;
					}
				}
				ComputeTurnTake(g.turns, vs.qvx, vs.qvy, gameTic);
				g.velZSample = vs.qvz;
				g.velZTic = gameTic;
				g.haveVelZ = true;
			}
			if (g.count < CLENT_GHOST_HISTORY)
				++g.count;
			// Saturates rather than wraps: a ghost that is never rendered
			// accumulates these, and 255 already means "a burst".
			if (g.recsSinceRender < 255)
				++g.recsSinceRender;
			if (pStats != NULL)
				pStats->dirty++;
		}

		// The checksum against the merged state, a mismatch with an unrepaired
		// loss behind it counted as unsettled.
		if (haveSum)
		{
			// Against the model: the drawn sample may carry an event overlay,
			// which the server's checksum never covers.
			const bool match = (StateChecksum(st) == wantSum);
			if (gapBehind)
			{
				++g_sumUnsettled;
				if (match == false)
					++g_sumUnsettledFailed;
			}
			else
			{
				++g_sumChecked;
				if (match == false)
				{
					++g_sumFailed;
					if (g_sumFirstBadId == 0)
						g_sumFirstBadId = id;
				}
			}
		}

		// Keep the two-point aliases on the two newest samples, for the debug
		// accessor.
		{
			const unsigned int newest = g.head;
			const unsigned int older = (g.head + CLENT_GHOST_HISTORY - 1) & CLENT_GHOST_HISTORY_MASK;
			// The model, not the drawn sample: an event overlay must not
			// become the base later records are merged onto.
			g.nextState = st;
			g.nextMS = g.hist[newest].wallMS;
			g.nextTic = g.hist[newest].serverTic;
			g.prevState = (g.count > 1) ? g.hist[older].state : g.hist[newest].state;
			g.prevMS = (g.count > 1) ? g.hist[older].wallMS : g.hist[newest].wallMS;
			g.prevTic = (g.count > 1) ? g.hist[older].serverTic : g.hist[newest].serverTic;
		}

		// [Kaori-Chani] A monster's target as its record carries it, taken as the shooter is.
		if (mask & SNAPGRP_TARGET)
		{
			g.stateTarget = st.target;
			g.stateTargetGen = st.targetGen;
			clent_TakeShooter(g);
		}
	}

	if (gameTic == g_newestGameTic)
		clent_NotePast(gameTic);

	// off == size exactly, or we'd have returned above.
	return errors;
}

//*****************************************************************************
//	SAMPLING

// How far in ms a ballistic missile is carried before it freezes (0: off),
// past the missile band's gap and under a detonation's latency.
CVAR(Int, fua_csnap_missile_extrap, CLENT_MISSILE_EXTRAP_MAX_MS,
	CVAR_ARCHIVE | CVAR_NOSETBYACS)

// Ages from the clock model's time for each record's game tic rather than its
// arrival, which takes the client's frame delay and the network's and
// server's jitter out of them. 0 ages from arrival.
CVAR(Bool, fua_csnap_age_servertime, true, CVAR_ARCHIVE | CVAR_NOSETBYACS)
// With fua_csnap_age_servertime, ages go back to arrival while the model's
// window jitter is past this many ms, where its dates drew worse than arrival
// in the replays. 0 never falls back.
CVAR(Int, fua_csnap_age_maxjitter, 50, CVAR_ARCHIVE | CVAR_NOSETBYACS)

EXTERN_CVAR(Bool, fua_csnap_pauselog)

// The extrapvel exit's horizon, about 3.5 tics, past the usual record gap.

// [Kaori-Chani] The default carries a missile as far as the least does, to which a lower archived
// value is raised on read.
typedef char clent_assert_missile_cap[
	(CLENT_MISSILE_EXTRAP_MAX_MS * TICRATE >= SNAP_BALLISTIC_CARRY_TICS * 1000) ? 1 : -1];

unsigned int zx::netsnapshot::MissileCapMS()
{
	return ComputeMissileCapMS(fua_csnap_missile_extrap);
}

// Keep the biggest few jumps of the window, largest first.
static void clent_NoteJump(unsigned int id, unsigned int classId, unsigned int units,
	int gapTics, unsigned int posGapMS, unsigned int recs, const char* branch)
{
	if (units <= g_jumpLog[CLENT_JUMPLOG - 1].units)
		return;
	int at = CLENT_JUMPLOG - 1;
	while ((at > 0) && (units > g_jumpLog[at - 1].units))
	{
		g_jumpLog[at] = g_jumpLog[at - 1];
		--at;
	}
	g_jumpLog[at].units = units;
	g_jumpLog[at].id = id;
	g_jumpLog[at].classId = classId;
	g_jumpLog[at].gapTics = gapTics;
	g_jumpLog[at].posGapMS = posGapMS;
	g_jumpLog[at].recs = recs;
	g_jumpLog[at].branch = branch;
}

static bool clent_DateAges(int recTic, int posTic, unsigned int renderMS,
	unsigned int& recAt, unsigned int& posAt, bool bTally);
static const SnapClockModel& clent_ClockModel();

// [Kaori-Chani] A quiet sample measures nothing, so every tally the sampler keeps goes
// through here; SampleGhostQuiet raises the flag around its call.
static bool g_sampleQuiet = false;
static void samp_Tally(unsigned int & c)
{
	if (g_sampleQuiet == false)
		++c;
}

// One sample through sample_compute, then the censuses its exit and
// outcome feed.
// [Kaori-Chani] With pExit, the exit it took.
// [Kaori-Chani] The fill's inputs of the frame pose's sample under way, for its law.
static const SnapPosedIn* g_posedIn = NULL;

// [Kaori-Chani] The law the fill took for a frame pose's sample, given back beside a tic.
static bool clent_PosedLaw(unsigned int classId, fixed_t x, fixed_t y, double& g, bool& bOldZ)
{
	g = g_posedIn->lawG;
	bOldZ = g_posedIn->bOldZ;
	return true;
}

// [Kaori-Chani] A homing ghost's turn a tic as its newest record leaves it, the tics a freezer held
// it on since its last turn left out.
static double clent_Turn(const SnapGhost& g, unsigned int id)
{
	const SnapGhostSample& s = g.hist[g.head];
	if (g.turns.count == 0)
		return 0.0;
	return ComputeTurnRate(g.turns, s.gameTic - clent_FrozenTics(id, s.state.classId,
		g.turns.tic[g.turns.head] - 1, s.gameTic - 1));
}

static bool clent_SampleInner(unsigned int id, unsigned int renderMS, SnapGhostPose& out,
	int* pExit = NULL, const SnapPosedIn* pPosed = NULL)
{
	const SnapGhost& g = g_ghosts[id];
	const SnapEntityState& newest = g.hist[g.head].state;

	SnapSampleGhost sg;
	sg.hist = g.hist;
	sg.head = g.head;
	sg.count = g.count;
	sg.enterMS = g.enterMS;
	sg.spawnTic = g.spawnTic;
	sg.eventSeq = g.eventSeq;
	sg.accelZ = g.accelZ;
	sg.velZTic = g.velZTic;
	sg.haveTeleport = g.haveTeleport;
	sg.teleportTic = g.teleportTic;
	sg.bFlightOver = clent_FlightOver(g);
	sg.bOther = (clent_Population(id) == CLENT_POP_OTHER);
	sg.bRidden = (pPosed == NULL) && (g_ridden != NULL) && g_ridden(id);
	sg.bHoming = IsSteering(newest.misc) && (g_homing != NULL) && g_homing(newest.classId);
	sg.turn = sg.bHoming ? clent_Turn(g, id) : 0.0;
	sg.newestAt = g.hist[g.head].wallMS;
	sg.posAt = g.hist[g.head].posMS;
	sg.bDated = clent_DateAges(g.hist[g.head].gameTic, g.hist[g.head].posTic, renderMS,
		sg.newestAt, sg.posAt, pPosed == NULL);
	// [Kaori-Chani] A freezer's tics are no part of an age, nor of the gravity law's velocity.
	{
		const SnapGhostSample& s = g.hist[g.head];
		sg.newestAt = clent_ThawedFrom(id, newest.classId, s.gameTic, sg.newestAt, renderMS);
		sg.posAt = clent_ThawedFrom(id, newest.classId, s.posTic, sg.posAt, renderMS);
		sg.velZTic += clent_FrozenTics(id, newest.classId, g.velZTic - 1, s.posTic - 1);
	}

	SnapSampleContext c;
	c.clock = &clent_ClockModel();
	c.bHaveServerTic = g_haveServerTic;
	c.newestServerTic = g_newestServerTic;
	c.newestGameTic = g_newestGameTic;
	c.missileCapMS = MissileCapMS();
	c.lawGravity = (pPosed == NULL) ? g_lawGravity : (pPosed->bLaw ? clent_PosedLaw : NULL);

	const SnapSampleOut o = ComputeSample(sg, c, renderMS, out);
	if (pExit != NULL)
		*pExit = o.exit;

	// The newest record's age, bucketed, dated or from arrival.
	{
		const double d = (double)out.ageMS;
		const int b = (d < 80.0) ? 0 : (d < 150.0) ? 1 : (d < 300.0) ? 2 : (d < 500.0) ? 3 : 4;
		samp_Tally(g_delayBucket[b]);
	}

	const unsigned int ageMS = out.ageMS;
	switch (o.exit)
	{
	case SNAP_SAMPLE_ABSENT:
		return false;

	case SNAP_SAMPLE_AHEAD:
	case SNAP_SAMPLE_EXTRAP:
		if ((g_sampleQuiet == false) && (ageMS > g_misMaxAgeMS))
			g_misMaxAgeMS = ageMS;
		if ((g_sampleQuiet == false) && (ageMS < g_misMinAgeBit))
			g_misMinAgeBit = ageMS;

		// Age distribution rather than a bare maximum: one outlier and a
		// population sitting just past the cap read the same on a max.
		{
			const int b = (ageMS < 100) ? 0 : (ageMS < 250) ? 1 : (ageMS < 500) ? 2 : (ageMS < 1000) ? 3 : 4;
			samp_Tally(g_misCensus.ageBucket[b]);
		}
		if (o.ahead == SNAP_AHEAD_INTERP)
			samp_Tally(g_misCensus.aheadInterp);
		else if (o.ahead == SNAP_AHEAD_JUMP)
			samp_Tally(g_misCensus.aheadJump);
		else if (o.ahead == SNAP_AHEAD_FIRST)
			samp_Tally(g_misCensus.aheadFirst);
		if (o.exit == SNAP_SAMPLE_AHEAD)
		{
			samp_Tally(g_sampExtrap); samp_Tally(g_sampExtrapBallistic); g_lastBranch = "ahead";
			return true;
		}

		if (o.bCapped)
		{
			samp_Tally(g_misExtrapCapped);	// frozen at the cap: this is a visible halt
			// [Kaori-Chani] What its age is made of: its place's tic against the newest heard, the
			// date it is counted from, and when its place really came.
			if (fua_csnap_pauselog && (g_sampleQuiet == false))
			{
				const SnapGhostSample& s = g.hist[g.head];
				Printf("pauselog: id %u held at its carry's end: place from tic %d, record %d,"
					" newest %d, age %d ms %s, place came %d ms ago, newest snapshot %d ms ago,"
					" cap %u ms\n",
					id, s.posTic, s.gameTic, g_newestGameTic, (int)(renderMS - sg.posAt),
					sg.bDated ? "by the clock" : "by arrival", (int)(renderMS - s.posMS),
					(int)(renderMS - g_newestMS), c.missileCapMS);
			}

			if (g_viewValid)
			{
				const double ddx = (double)PosToUnits(newest.qx) - (double)(g_viewX >> 16);
				const double ddy = (double)PosToUnits(newest.qy) - (double)(g_viewY >> 16);
				if ((ddx * ddx + ddy * ddy)
					<= (double)CLENT_MISSILE_NEAR_UNITS * (double)CLENT_MISSILE_NEAR_UNITS)
					samp_Tally(g_misCensus.cappedNear);
				else
					samp_Tally(g_misCensus.cappedFar);
			}
		}
		else
			samp_Tally(g_misExtrap);

		if (o.law != SNAP_LAW_NONE)
		{
			// The measured acceleration, as the sampler took it before the law.
			const double useAccel = g.accelZ;
			samp_Tally(g_gravExtrap);
			if (useAccel == 0.0)
				samp_Tally(g_gravZeroAccel);
			const double mag = (useAccel < 0.0) ? -useAccel : useAccel;
			if (g_sampleQuiet == false)
			{
				// With the count beside it quiet, a sum that is not would read the mean high.
				g_gravAccelSum += mag;
				if (mag > g_gravAccelWorst)
					g_gravAccelWorst = mag;
			}

			if (o.law == SNAP_LAW_USED)
			{
				samp_Tally(g_lawExtrap);
				if (g.haveAccel && (fabs(g.accelZ + o.lawG) > CLENT_GRAV_AGREE))
					samp_Tally(g_lawDisagree);
			}
			else
				samp_Tally(g_lawNoFn);
		}
		samp_Tally(g_sampExtrap); samp_Tally(g_sampExtrapBallistic); g_lastBranch = "extrap";
		return true;

	case SNAP_SAMPLE_EXTRAPVEL:
		if (o.bVelCapped)
			samp_Tally(g_sampExtrapVelCapped);
		if (o.bVelCell)
			samp_Tally(g_sampExtrapVelCell);
		if (o.bVelCellEdge)
			samp_Tally(g_sampExtrapVelCellEdge);
		if (IsSteering(newest.misc))
			samp_Tally(g_sampExtrapVelMissile);
		samp_Tally(g_sampExtrap); samp_Tally(g_sampExtrapVel); g_lastBranch = "extrapvel";
		return true;

	case SNAP_SAMPLE_HELDNEW:
		samp_Tally(g_sampHeldNew); g_lastBranch = "heldnew";
		return true;

	case SNAP_SAMPLE_CARRIED:
		if (o.bVelCapped)
			samp_Tally(g_sampExtrapVelCapped);
		samp_Tally(g_sampHeldMoving); g_lastBranch = "carried";
		return true;

	default:
		break;
	}

	// A flagged missile with a wire velocity held here never earned the
	// ballistic bit.
	if ((sg.bFlightOver == false) && MissileFlagged(newest.misc)
		&& ((newest.qvx | newest.qvy | newest.qvz) != 0))
	{
		samp_Tally(g_misHeldNoBit);
		if ((g_sampleQuiet == false) && (ageMS < g_misMinAgeNoBit))
			g_misMinAgeNoBit = ageMS;
	}

	if (o.exit == SNAP_SAMPLE_HELDMOVE)
	{
		samp_Tally(g_sampHeldMoving); g_lastBranch = "heldmove";
		if (g_sampleQuiet == false)
			clent_NoteHeldMove(g, id);
	}
	else
		{ samp_Tally(g_sampHeld); g_lastBranch = "held"; }
	return true;
}

// [Kaori-Chani] The sample without the measuring, for a caller that is not the pose the
// mirror lands on: the jump, the span and recsSinceRender describe that one alone.
bool zx::netsnapshot::SampleGhostQuiet(unsigned int id, unsigned int atMS, SnapGhostPose& out)
{
	// [Kaori-Chani] No ghosts stand where no snapshot ever came, as on a legacy server.
	if ((g_ghosts == NULL) || (id >= SNAP_MAXID))
		return false;
	// The branch is left as the measured sample found it, since SampleExit names that one.
	const char * pszWas = g_lastBranch;
	g_sampleQuiet = true;
	const bool ok = clent_SampleInner(id, atMS, out);
	g_sampleQuiet = false;
	g_lastBranch = pszWas;
	return ok;
}

// [Kaori-Chani] A left ghost's sample put at its newest record, where its exit would run past it.
static void clent_PoseAtNewest(unsigned int id, SnapGhostPose& out)
{
	const SnapGhost& g = g_ghosts[id];
	SnapGhostPose at;
	ComputePoseFromState(g.hist[g.head].state, at);
	out.x = at.x;
	out.y = at.y;
	out.z = at.z;
	out.extrapolated = false;
}

bool zx::netsnapshot::SampleGhostLeft(unsigned int id, unsigned int atMS, SnapGhostPose& out)
{
	if (id >= SNAP_MAXID)
		return false;
	const char * pszWas = g_lastBranch;
	int exit = SNAP_SAMPLE_ABSENT;
	g_sampleQuiet = true;
	const bool ok = clent_SampleInner(id, atMS, out, &exit);
	g_sampleQuiet = false;
	g_lastBranch = pszWas;
	if (ok && ComputeSampleRunsPast(exit))
		clent_PoseAtNewest(id, out);
	return ok;
}

void zx::netsnapshot::GhostPosedIn(unsigned int id, bool bLeft, SnapPosedIn& out)
{
	out.bLeft = bLeft;
	out.bLaw = false;
	out.bOldZ = false;
	out.lawG = 0.0;
	if ((g_ghosts == NULL) || (id >= SNAP_MAXID) || (g_ghosts[id].count == 0)
		|| (g_lawGravity == NULL))
		return;
	const SnapGhost& g = g_ghosts[id];
	const SnapEntityState& newest = g.hist[g.head].state;
	// [Kaori-Chani] A ballistic record alone asks the law, as the sampler does.
	if (IsGravBallistic(newest.misc))
		out.bLaw = g_lawGravity(newest.classId, DequantPos(newest.qx), DequantPos(newest.qy),
			out.lawG, out.bOldZ);
}

bool zx::netsnapshot::SampleGhostPosed(unsigned int id, unsigned int atMS, const SnapPosedIn& in,
	SnapGhostPose& out)
{
	if ((g_ghosts == NULL) || (id >= SNAP_MAXID))
		return false;
	const char * pszWas = g_lastBranch;
	int exit = SNAP_SAMPLE_ABSENT;
	g_sampleQuiet = true;
	g_posedIn = &in;
	const bool ok = clent_SampleInner(id, atMS, out, &exit, &in);
	g_posedIn = NULL;
	g_sampleQuiet = false;
	g_lastBranch = pszWas;
	if (ok && in.bLeft && ComputeSampleRunsPast(exit))
		clent_PoseAtNewest(id, out);
	return ok;
}

bool zx::netsnapshot::GhostNewestPos(unsigned int id, fixed_t& x, int& posTic)
{
	if ((g_ghosts == NULL) || (id >= SNAP_MAXID) || (g_ghosts[id].count == 0))
		return false;
	const SnapGhost& g = g_ghosts[id];
	x = DequantPos(g.hist[g.head].state.qx);
	posTic = g.hist[g.head].posTic;
	return true;
}

unsigned int zx::netsnapshot::GhostEnterMS(unsigned int id)
{
	return ((g_ghosts != NULL) && (id < SNAP_MAXID)) ? g_ghosts[id].enterMS : 0;
}

// Samples, then measures how far the rendered position moved since last frame.
bool zx::netsnapshot::SampleGhost(unsigned int id, unsigned int renderMS, SnapGhostPose& out,
	int* pExit)
{
	g_lastBranch = "?";
	const bool ok = clent_SampleInner(id, renderMS, out, pExit);
	if ((ok == false) || (id >= SNAP_MAXID))
		return ok;

	SnapGhost& g = g_ghosts[id];
	if (g.haveLastR)
	{
		const double dx = ((double)out.x - (double)g.lastRX) / 65536.0;
		const double dy = ((double)out.y - (double)g.lastRY) / 65536.0;
		const double dz = ((double)out.z - (double)g.lastRZ) / 65536.0;
		const double u = sqrt(dx * dx + dy * dy + dz * dz);
		if (u >= 1.0)
		{
			// Over the span since this ghost's previous render, 0 meaning the
			// sampler moved it.
			int gapTics = g.hist[g.head].posTic - g.lastRPosTic;
			unsigned int posGapMS = (g.hist[g.head].posMS > g.lastRPosMS)
				? g.hist[g.head].posMS - g.lastRPosMS : 0;
			if ((gapTics < 0) || (gapTics >= 4096))
				gapTics = 0;

			clent_NoteJump(id, g.hist[g.head].state.classId,
				(unsigned int)u, gapTics, posGapMS, g.recsSinceRender,
				g_lastBranch);

			// Only jumps big enough to be seen.
			if (u >= 64.0)
			{
				const int b = ComputeTicBucket(gapTics);
				const unsigned int pop = clent_Population(id);
				++g_jumpGapHist[pop][b];
				g_jumpGapUnits[pop][b] += (unsigned int)u;
				++g_jumpCounted[pop];
			}
		}
	}
	g.lastRX = out.x;
	g.lastRY = out.y;
	g.lastRZ = out.z;
	g.lastRPosTic = g.hist[g.head].posTic;
	g.lastRPosMS = g.hist[g.head].posMS;
	g.recsSinceRender = 0;
	g.haveLastR = true;
	return ok;
}

const char* zx::netsnapshot::SampleExit()
{
	return g_lastBranch;
}

// Drain the worst rendered jumps of the window, largest first.
void zx::netsnapshot::JumpGapStats(unsigned int counts[][CLENT_INTERVAL_BUCKETS],
	unsigned int units[][CLENT_INTERVAL_BUCKETS], unsigned int* total, bool reset)
{
	for (unsigned int p = 0; p < CLENT_POP_COUNT; ++p)
	{
		for (unsigned int i = 0; i < CLENT_INTERVAL_BUCKETS; ++i)
		{
			counts[p][i] = g_jumpGapHist[p][i];
			units[p][i] = g_jumpGapUnits[p][i];
		}
		total[p] = g_jumpCounted[p];
	}
	if (reset)
	{
		memset(g_jumpGapHist, 0, sizeof(g_jumpGapHist));
		memset(g_jumpGapUnits, 0, sizeof(g_jumpGapUnits));
		memset(g_jumpCounted, 0, sizeof(g_jumpCounted));
	}
}

void zx::netsnapshot::IntervalStats(unsigned int hist[][CLENT_INTERVAL_BUCKETS],
	unsigned int* posTotal, unsigned int* recTotal, bool reset)
{
	for (unsigned int p = 0; p < CLENT_POP_COUNT; ++p)
	{
		for (unsigned int i = 0; i < CLENT_INTERVAL_BUCKETS; ++i)
			hist[p][i] = g_intervalHist[p][i];
		posTotal[p] = g_intervalTotal[p];
		recTotal[p] = g_recTotal[p];
	}
	if (reset)
	{
		memset(g_intervalHist, 0, sizeof(g_intervalHist));
		memset(g_intervalTotal, 0, sizeof(g_intervalTotal));
		memset(g_recTotal, 0, sizeof(g_recTotal));
	}
}

unsigned int zx::netsnapshot::TakeJumpLog(SnapJumpInfo* pOut, unsigned int maxOut)
{
	unsigned int n = 0;
	for (unsigned int i = 0; (i < CLENT_JUMPLOG) && (n < maxOut); ++i)
	{
		if (g_jumpLog[i].units == 0)
			break;
		pOut[n].units = g_jumpLog[i].units;
		pOut[n].id = g_jumpLog[i].id;
		pOut[n].classId = g_jumpLog[i].classId;
		pOut[n].gapTics = g_jumpLog[i].gapTics;
		pOut[n].posGapMS = g_jumpLog[i].posGapMS;
		pOut[n].recs = g_jumpLog[i].recs;
		pOut[n].branch = g_jumpLog[i].branch;
		++n;
	}
	memset(g_jumpLog, 0, sizeof(g_jumpLog));
	return n;
}

//*****************************************************************************
//	CONSUMER ACCESSORS

// Ids that entered on the most recent applied delta.
const unsigned int* zx::netsnapshot::EnteredIds(unsigned int& count)
{
	count = g_enteredCount;
	return g_enteredIds;
}

// The sampler exit census, cleared on read when asked.
void zx::netsnapshot::SampleCensus(SnapSampleCensus& out, bool reset)
{
	out.held = g_sampHeld;
	out.heldNew = g_sampHeldNew;
	out.heldMoving = g_sampHeldMoving;
	out.extrapolated = g_sampExtrap;
	out.extrapVel = g_sampExtrapVel;
	out.extrapVelCapped = g_sampExtrapVelCapped;
	out.extrapVelMissile = g_sampExtrapVelMissile;
	out.extrapVelCell = g_sampExtrapVelCell;
	out.extrapVelCellEdge = g_sampExtrapVelCellEdge;
	out.jumped = g_sampJump;
	for (int b = 0; b < 5; ++b)
		out.delayBucket[b] = g_delayBucket[b];

	out.ballisticUpdates = g_ballisticUpdates;
	out.steeringUpdates = g_steeringUpdates;
	out.classEnded = g_classEnded;
	out.classBegan = g_classBegan;
	out.classChanged = g_classChanged;

	if (reset)
	{
		g_sampHeld = g_sampHeldNew = g_sampHeldMoving = 0;
		g_sampExtrap = g_sampJump = 0;
		g_sampExtrapBallistic = 0;
		g_sampExtrapVel = g_sampExtrapVelCapped = g_sampExtrapVelMissile = 0;
		g_sampExtrapVelCell = g_sampExtrapVelCellEdge = 0;
		memset(g_delayBucket, 0, sizeof(g_delayBucket));
		g_ballisticUpdates = g_steeringUpdates = 0;
		g_classEnded = g_classBegan = g_classChanged = 0;
	}
}

//*****************************************************************************
//	SERVER CLOCK MODEL (design doc section 8)
//
// A fit of server tic to arrival time that tracks the server's actual tic
// period (clock_compute), with report counters that outlive a reset.

static SnapClockModel	g_clock;

// The model, for the sampler's dated-ahead pair.
static const SnapClockModel& clent_ClockModel()
{
	return g_clock;
}

static double		g_clkWorstResid = 0.0;
static double		g_clkResidSum = 0.0;
static unsigned int	g_clkResidCount = 0;
static double		g_clkReadyMin = 0.0;
static double		g_clkReadyMax = 0.0;
// Ages dated per sample, as SnapClockStats describes them.
static unsigned int	g_ageByModel = 0, g_ageUntrusted = 0, g_ageJittery = 0;
static unsigned int	g_ageSwitches = 0, g_ageAhead = 0, g_ageOffsetPast50 = 0;
static double		g_ageOffsetSum = 0.0;
// The last sample's source once trusted, for the switch count; a reset clears it.
static int			g_ageLastSource = SNAP_AGE_UNTRUSTED;
static unsigned int	g_clkRejected = 0;
static unsigned int	g_clkResets = 0;

void zx::netsnapshot::ClockReset()
{
	ComputeClockReset(g_clock);
	g_ageLastSource = SNAP_AGE_UNTRUSTED;
}

void zx::netsnapshot::ClockSample(int serverTic, unsigned int wallMS)
{
	const SnapClockSampled s = ComputeClockSample(g_clock, serverTic, wallMS);
	if ((s.outcome == SNAP_CLOCK_RESET) || (s.outcome == SNAP_CLOCK_RESEEDED))
	{
		++g_clkResets;
		g_ageLastSource = SNAP_AGE_UNTRUSTED;
	}
	if ((s.outcome == SNAP_CLOCK_REJECTED) || (s.outcome == SNAP_CLOCK_RESEEDED))
		++g_clkRejected;
	if (s.bResidual)
	{
		if (s.residual > g_clkWorstResid)
			g_clkWorstResid = s.residual;
		g_clkResidSum += s.residual;
		++g_clkResidCount;
	}
	if ((s.outcome == SNAP_CLOCK_ACCEPTED) && ComputeClockReady(g_clock))
	{
		if ((g_clkReadyMin == 0.0) || (g_clock.slope < g_clkReadyMin))
			g_clkReadyMin = g_clock.slope;
		if (g_clock.slope > g_clkReadyMax)
			g_clkReadyMax = g_clock.slope;
	}
}

bool zx::netsnapshot::ClockReady()
{
	return ComputeClockReady(g_clock);
}

double zx::netsnapshot::ClockMsPerTic()
{
	return ComputeClockMsPerTic(g_clock);
}

// From every applied delta, a frame's first datagram only: its later chunks
// arrive after the frame did, and a reordered one's tic going back would reset
// the model.
static void clent_ClockFeed(int gameTic, unsigned int wallMS)
{
	if (ComputeClockFeeds(g_clock, gameTic))
		ClockSample(gameTic, wallMS);
}

static double clent_ClockDateTic(int tic)
{
	return ComputeClockDate(g_clock.baseMS, g_clock.intercept, g_clock.slope, g_clock.baseTic, tic);
}

bool zx::netsnapshot::ClockTicAt(unsigned int ms, double& tic)
{
	return ComputeClockTicAt(g_clock, ms, tic);
}

bool zx::netsnapshot::ClockFitTicAt(unsigned int ms, double& tic, double& spreadTics)
{
	return ComputeClockFitTicAt(g_clock, ms, tic, spreadTics);
}

// The origins of a sample's two ages, arrival times unless the model dates
// them, which it returns true for.
// [Kaori-Chani] A dated sample's source counted, and the switches between trusted ones.
static void clent_TallyAgeSource(int source)
{
	if (source != SNAP_AGE_UNTRUSTED)
	{
		if ((g_ageLastSource != SNAP_AGE_UNTRUSTED) && (source != g_ageLastSource))
			++g_ageSwitches;
		g_ageLastSource = source;
	}
	if (source == SNAP_AGE_UNTRUSTED)
		++g_ageUntrusted;
	if (source == SNAP_AGE_JITTERY)
		++g_ageJittery;
}

// [Kaori-Chani] A sample the model dated counted, with its date's offset from arrival.
static void clent_TallyAgeDated(double rec, unsigned int recAt, unsigned int renderMS)
{
	const double offset = fabs(rec - (double)recAt);
	++g_ageByModel;
	g_ageOffsetSum += offset;
	if (offset > 50.0)
		++g_ageOffsetPast50;
	if (rec > (double)renderMS)
		++g_ageAhead;
}

// [Kaori-Chani] With bTally false, a frame pose's sample, counting nothing.
static bool clent_DateAges(int recTic, int posTic, unsigned int renderMS,
	unsigned int& recAt, unsigned int& posAt, bool bTally)
{
	if (fua_csnap_age_servertime == false)
		return false;
	const bool bTrusted = ComputeClockTrusted(g_clock);
	const int source = ComputeAgeSource(bTrusted, g_clock.windowResid, fua_csnap_age_maxjitter);
	if (bTally)
		clent_TallyAgeSource(source);
	if (source != SNAP_AGE_MODEL)
		return false;

	const double rec = clent_ClockDateTic(recTic);
	const double pos = clent_ClockDateTic(posTic);
	if (bTally)
		clent_TallyAgeDated(rec, recAt, renderMS);
	recAt = (rec > 0.0) ? (unsigned int)rec : 0;
	posAt = (pos > 0.0) ? (unsigned int)pos : 0;
	return true;
}

void zx::netsnapshot::ClockStats(SnapClockStats& out, bool reset)
{
	out.ready = ClockReady();
	out.msPerTic = ClockMsPerTic();
	out.samples = g_clock.count;
	out.jitterMS = (g_clkResidCount > 0) ? (g_clkResidSum / g_clkResidCount) : 0.0;
	out.recentMS = g_clock.meanAbsResid;
	out.worstMS = g_clkWorstResid;
	out.rejected = g_clkRejected;
	out.resets = g_clkResets;
	out.readyMin = g_clkReadyMin;
	out.readyMax = g_clkReadyMax;
	out.windowMS = g_clock.windowResid;
	out.byModel = g_ageByModel;
	out.untrusted = g_ageUntrusted;
	out.jittery = g_ageJittery;
	out.switches = g_ageSwitches;
	out.ahead = g_ageAhead;
	out.offsetMS = (g_ageByModel > 0) ? (g_ageOffsetSum / g_ageByModel) : 0.0;
	out.offsetPast50 = g_ageOffsetPast50;
	if (reset)
	{
		g_ageByModel = g_ageUntrusted = g_ageJittery = 0;
		g_ageSwitches = g_ageAhead = g_ageOffsetPast50 = 0;
		g_ageOffsetSum = 0.0;
		g_clkReadyMin = g_clkReadyMax = 0.0;
		g_clkWorstResid = g_clkResidSum = 0.0;
		g_clkResidCount = 0;
		g_clkRejected = g_clkResets = 0;
	}
}

// A converging model's estimate is not printed: before 32 samples, a burst
// of frames after a map load can make it read 0.05 ms/tic.
void zx::netsnapshot::ClockDescribe(const SnapClockStats& ck, char* pszOut, size_t len)
{
	char now[40], range[48];
	if (ck.ready)
		mysnprintf(now, sizeof(now), "%.3f ms/tic", ck.msPerTic);
	else
		mysnprintf(now, sizeof(now), "converging");
	range[0] = '\0';
	if (ck.readyMax > 0.0)
		mysnprintf(range, sizeof(range), ", %.3f-%.3f this interval", ck.readyMin, ck.readyMax);
	char aged[192];
	aged[0] = '\0';
	if ((ck.byModel | ck.untrusted | ck.jittery) != 0)
	{
		const double n = (ck.byModel > 0) ? (double)ck.byModel : 1.0;
		mysnprintf(aged, sizeof(aged), " | aged %u by the model (%u ahead), %u untrusted,"
			" %u jittery (window %.1f ms now), %u switches | date offset %.1f ms mean,"
			" %.0f%% past 50", ck.byModel, ck.ahead, ck.untrusted, ck.jittery, ck.windowMS,
			ck.switches, ck.offsetMS, 100.0 * ck.offsetPast50 / n);
	}
	mysnprintf(pszOut, len, "%s (%u samples%s) | jitter %.1f ms mean, %.1f recent, %.1f worst"
		" | %u rejected, %u resets%s", now, ck.samples, range, ck.jitterMS, ck.recentMS,
		ck.worstMS, ck.rejected, ck.resets, aged);
}

//*****************************************************************************
//	SELF-TESTS: the client position codec, and the ghost table and sampler.

//*****************************************************************************
//	THE DECODE CHECK
//
// A payload fixed in the source, walked through ApplyDelta and hashed over the poses it
// leaves: whether this binary decodes as the other platforms' do (README).

#define SNAP_DECODE_ORIGIN_X	8000000
#define SNAP_DECODE_ORIGIN_Y	(-8000000)
#define SNAP_DECODE_ORIGIN_Z	40000

// The hash the platforms agree on: Linux's dedicated server, macOS on arm64, Windows and the
// browser build (docs/web-port-snapshot.md).
#define SNAP_DECODE_HASH	0xe56e24e793833a3eull

namespace {

// FNV-1a over the bytes of one value, as the sound table's own hash folds a name.
void dc_Fold(QWORD& h, const void* p, unsigned int bytes)
{
	const BYTE* b = (const BYTE*)p;
	for (unsigned int i = 0; i < bytes; ++i)
	{
		h ^= (QWORD)b[i];
		h *= 1099511628211ull;
	}
}

void dc_FoldRaw(QWORD& h, fixed_t v)
{
	const int64_t raw = v.Raw();
	dc_Fold(h, &raw, sizeof(raw));
}

} // namespace

// Every present ghost, in id order, by the fields a record decides: the arrival stamps are
// wall-clock and left out, as is spriteframe, which never crosses the wire.
static QWORD snap_DecodePoseHash( bool bDump )
{
	QWORD h = 14695981039346656037ull;
	unsigned int count = 0;
	const unsigned int* ids = PresentIds(count);
	dc_Fold(h, &count, sizeof(count));
	if (ids == NULL)
		return h;

	// PresentIds is a compact list in arrival order, so the walk sorts by id: a decode must
	// hash the same whatever order the records arrived in.
	for (unsigned int want = 0; want < SNAP_MAXID; ++want)
	{
		bool bHere = false;
		for (unsigned int k = 0; k < count; ++k)
			if (ids[k] == want)
				bHere = true;
		if (bHere == false)
			continue;

		SnapGhostDebug g;
		memset(&g, 0, sizeof(g));
		if (GhostDebug(want, g) == false)
			continue;
		dc_Fold(h, &want, sizeof(want));
		dc_Fold(h, &g.classId, sizeof(g.classId));
		dc_Fold(h, &g.qstate, sizeof(g.qstate));
		dc_Fold(h, &g.prevTic, sizeof(g.prevTic));
		dc_Fold(h, &g.nextTic, sizeof(g.nextTic));
		dc_Fold(h, &g.posTic, sizeof(g.posTic));
		dc_Fold(h, &g.effects, sizeof(g.effects));
		dc_Fold(h, &g.misc, sizeof(g.misc));
		dc_FoldRaw(h, g.x);
		dc_FoldRaw(h, g.y);
		dc_FoldRaw(h, g.z);
		dc_FoldRaw(h, g.posX);
		dc_FoldRaw(h, g.posY);
		dc_FoldRaw(h, g.posZ);
		dc_FoldRaw(h, g.velX);
		dc_FoldRaw(h, g.velY);
		dc_FoldRaw(h, g.velZ);
		// Each value as folded, the positions as their raw 64 bits, to set beside another build's.
		if ( bDump )
		{
			const fixed_t* pv[9] = { &g.x, &g.y, &g.z, &g.posX, &g.posY, &g.posZ,
				&g.velX, &g.velY, &g.velZ };
			FString raws;
			for ( int k = 0; k < 9; ++k )
				raws.AppendFormat( " %016llx", (unsigned long long)pv[k]->Raw( ));
			Printf( "fua_snap_selftest: decode ghost %u: class %u qstate %u prevTic %d"
				" nextTic %d posTic %d effects %u misc %u |"
				" x y z posX posY posZ velX velY velZ%s\n",
				want, g.classId, g.qstate, g.prevTic, g.nextTic, g.posTic, g.effects, g.misc,
				raws.GetChars( ));
		}
	}
	if ( bDump )
		Printf( "fua_snap_selftest: decode ghosts %u\n", count );
	return h;
}

// The game's hooks and view point, at their startup values for a whole run and restored after:
// GhostFrame sets them on its first fill, and the pins were taken without them.
// [Kaori-Chani] The occupant block's detour sink, which counts the detours reaching a mirror.
static unsigned int g_stDetours = 0;
static void clent_SelfTestDetour(unsigned int, WORD, int)
{
	++g_stDetours;
}

// [Kaori-Chani] A datagram of game tic `tic` for `id`, its events dated tic - 1 as the emitter's
// are: a props set, a teleport, a detour and a branch, then an update moving it to x 99.
static unsigned int clent_SelfTestDated(BYTE* payload, WORD id, int tic)
{
	SnapIdCursor one;
	IdCursorReset(one);
	SnapProps props;
	memset(&props, 0, sizeof(props));
	props.flags = SNAP_PROPS_ROLL;
	props.roll = 0x1000;
	unsigned int n = WriteRecordId(payload, id, one);
	n += WritePropsBody(payload + n, props);
	SnapEntityState st;
	memset(&st, 0, sizeof(st));
	n += WriteRecordId(payload + n, id, one);
	n += WriteEventBody(payload + n, g_mapFrame, SNAPEV_TELEPORT, st, (unsigned int)(tic - 1));
	// A detour's stamp is the tic after the one it ran on (ComputeDetourTic).
	n += WriteRecordId(payload + n, id, one);
	n += WriteEventBody(payload + n, g_mapFrame, SNAPEV_DETOUR, st, (unsigned int)tic);
	st.qstate = 77;
	st.qtics = 5;
	st.qx = 99;
	n += WriteRecordId(payload + n, id, one);
	n += WriteEventBody(payload + n, g_mapFrame, SNAPEV_BRANCH, st, (unsigned int)(tic - 1));
	n += WriteRecord(payload + n, g_mapFrame, id, one, (DWORD)SNAPGRP_POS, 0, st);
	return n;
}

struct SelfTestStartup
{
	const ClentAnimatesFn animates;
	const ClentLawGravityFn lawGravity;
	const ClentPSpriteFn psprSink;
	const ClentPropsFn propsSink;
	const ClentDetourFn detourSink;
	const unsigned int localPlayerId;
	const bool viewValid;
	const fixed_t viewX, viewY;

	SelfTestStartup( ) : animates( g_animates ), lawGravity( g_lawGravity ), psprSink( g_psprSink ),
		propsSink( g_propsSink ), detourSink( g_detourSink ), localPlayerId( g_localPlayerId ), viewValid( g_viewValid ),
		viewX( g_viewX ), viewY( g_viewY )
	{
		g_animates = NULL;
		g_lawGravity = NULL;
		g_psprSink = NULL;
		g_propsSink = NULL;
		g_detourSink = NULL;
		g_localPlayerId = 0;
		g_viewValid = false;
		g_viewX = g_viewY = 0;
	}

	~SelfTestStartup( )
	{
		g_animates = animates;
		g_lawGravity = lawGravity;
		g_psprSink = psprSink;
		g_propsSink = propsSink;
		g_detourSink = detourSink;
		g_localPlayerId = localPlayerId;
		g_viewValid = viewValid;
		g_viewX = viewX;
		g_viewY = viewY;
	}
};

unsigned int zx::netsnapshot::RunSelfTests( bool bDumpDecode )
{
	const SelfTestStartup startup;
	unsigned int failures = 0;
	clent_Init();

	SelfTestBlock("client position codec");
	// ---- position codec: 16-bit round trip, and the domain is TOTAL ----
	//
	// A unit a step spans the narrow frame, the top value clamped.
	{
		const fixed_t vals[] =
		{
			0, FRACUNIT, -FRACUNIT, 12345 * FRACUNIT, -32000 * FRACUNIT,
			// [Kaori-Chani] The old 32-bit domain's ends as raw values: FromSignedBits, as
			// Fixed(unsigned) is deleted, sign-extends the second as the old cast did.
			fixed_t::FromSignedBits(0x7FFFFFFFu), fixed_t::FromSignedBits(0x80000000u)
		};
		for (unsigned int i = 0; i < sizeof(vals) / sizeof(vals[0]); ++i)
		{
			BYTE b[2];
			const SnapFrame narrow = FrameNarrow();
			const SDWORD q = QuantPos(vals[i]);
			PutPosIn(b, narrow, 0, q);
			if (ReadPosIn(b, narrow, 0) != q)
			{
				Printf("fua_snap_selftest [client]: position round trip failed for %d\n", (int)q);
				++failures;
			}
			// At most half a unit off, but a full unit at 32767's clamp.
			const fixed_t rt = DequantPos(q);
			const fixed_t res = vals[i] - rt;
			const bool guarded = (vals[i] > (fixed_t)0x7FFF7FFF);
			if (guarded ? ((res < 0) || (res >= FRACUNIT))
				: ((res <= -(FRACUNIT / 2)) || (res > FRACUNIT / 2)))
			{
				Printf("fua_snap_selftest [client]: position residual out of range\n");
				++failures;
			}
		}
		// [Kaori-Chani] Raw ends again: FromSignedBits rather than a cast, as above.
		if ((QuantPos(fixed_t::FromSignedBits(0x7FFFFFFFu)) != 32767)
			|| (QuantPos(fixed_t::FromSignedBits(0x80000000u)) != -32768))
		{
			Printf("fua_snap_selftest [client]: position quantizer does not span fixed_t\n");
			++failures;
		}
	}

	// ---- sampler invariants on a synthetic ghost ----
	// Refused against a live table, which the fixtures' reset would destroy.
	const bool bLiveTable = (PresentCount() > 0);
	if (bLiveTable)
	{
		Printf("fua_snap_selftest: SKIPPED the ghost table block - the table is live "
			"(%u entities). It resets the table, which would blank this client "
			"permanently. Run it before connecting.\n", PresentCount());
	}
	else
	{
		// Named INSIDE the branch that runs it: a block skipped at runtime is
		// then absent from the summary without the summary knowing why.
		SelfTestBlock("decode check");
		// ---- the whole decode path, over a payload fixed in the source ----
		//
		// Wide on every axis at a nonzero origin, with positions past 32,767
		// units, velocities at both signs, a branch event and a leave (README).
		{
			ClientReset();
			SetStreamVersion(ZSNAP_VERSION);
			const SnapFrame savedFrame = ClientMapFrame();
			SnapFrame frame = FrameWidest();
			frame.origin[0] = SNAP_DECODE_ORIGIN_X;
			frame.origin[1] = SNAP_DECODE_ORIGIN_Y;
			frame.origin[2] = SNAP_DECODE_ORIGIN_Z;
			UseMapFrame(frame);

			BYTE payload[SNAP_MAX_RECORD_BYTES * 4];
			SnapEntityState st;
			SnapIdCursor one;
			unsigned int n = 0;

			// id 7 enters, a long way from the origin on every axis.
			memset(&st, 0, sizeof(st));
			st.qx = SNAP_DECODE_ORIGIN_X + 123456;
			st.qy = SNAP_DECODE_ORIGIN_Y - 98765;
			st.qz = SNAP_DECODE_ORIGIN_Z + 4321;
			st.qangle = 0x4000;
			st.qpitch = 0x0100;
			st.qstate = 1234;
			st.qtics = 7;
			st.qvx = 1000;
			st.qvy = -1000;
			st.qvz = 32;
			st.misc = 0x1234;
			st.effects = 3;
			st.renderstate = 0x0DEADBEE;
			IdCursorReset(one);
			n = WriteRecord(payload, frame, 7, one, (DWORD)(SNAPGRP_ALL | SNAPGRP_ENTER), 42, st);

			// id 9 enters at the opposite extremes, in the same payload.
			memset(&st, 0, sizeof(st));
			st.qx = SNAP_DECODE_ORIGIN_X - 8000000;
			st.qy = SNAP_DECODE_ORIGIN_Y + 8000000;
			st.qz = SNAP_DECODE_ORIGIN_Z - 40000;
			st.qstate = SNAP_STATE_UNKNOWN;
			st.qtics = 255;
			st.qvx = -32000;
			st.qvy = 32000;
			st.qvz = -8;
			n += WriteRecord(payload + n, frame, 9, one,
				(DWORD)(SNAPGRP_ALL | SNAPGRP_ENTER), 43, st);

			if (ApplyDelta(payload, n, 200, 200, 2000, NULL, 0, NULL) != 0)
				{ Printf("selftest: decode check: enters rejected\n"); ++failures; }

			// A second payload: id 7 moves, id 9 leaves, and a branch event lands
			// on id 7 so the event codec is in the hash too.
			memset(&st, 0, sizeof(st));
			st.qx = SNAP_DECODE_ORIGIN_X + 123400;
			st.qy = SNAP_DECODE_ORIGIN_Y - 98700;
			st.qz = SNAP_DECODE_ORIGIN_Z + 4300;
			st.qvx = -500;
			st.qvy = 500;
			st.qvz = 0;
			IdCursorReset(one);
			n = WriteRecord(payload, frame, 7, one,
				(BYTE)(SNAPGRP_POS | SNAPGRP_POSZ | SNAPGRP_VELMISC), 0, st);
			n += WriteRecord(payload + n, frame, 9, one, 0, 0, st);	// mask 0: a leave

			memset(&st, 0, sizeof(st));
			st.qstate = 2345;
			st.qtics = 3;
			st.qx = SNAP_DECODE_ORIGIN_X + 123411;
			st.qy = SNAP_DECODE_ORIGIN_Y - 98711;
			st.qz = SNAP_DECODE_ORIGIN_Z + 4311;
			n += WriteRecordId(payload + n, 7, one);
			n += WriteEventBody(payload + n, frame, SNAPEV_BRANCH, st, 201);

			if (ApplyDelta(payload, n, 201, 201, 2100, NULL, 0, NULL) != 0)
				{ Printf("selftest: decode check: the update payload was rejected\n"); ++failures; }

			const QWORD hash = snap_DecodePoseHash( bDumpDecode );
			// Printed on every run, pinned or not: this is the figure the four
			// platforms are compared on.
			Printf("fua_snap_selftest: decode hash %016llx\n", (unsigned long long)hash);
			if (SNAP_DECODE_HASH == 0ull)
				Printf("selftest: decode hash not pinned yet (four platforms must agree)\n");
			else if (hash != SNAP_DECODE_HASH)
			{
				Printf("selftest: decode hash %016llx, wanted %016llx: this build decodes"
					" differently from the pinned platforms\n", (unsigned long long)hash,
					(unsigned long long)SNAP_DECODE_HASH);
				++failures;
			}
			UseMapFrame(savedFrame);
		}

		SelfTestBlock("entity properties");
		// ---- a property event, read as a client reads one off the wire ----
		//
		// An enter for id 9, then its properties, framed as the emitter frames
		// them, so the decoder sees what a datagram carries.
		{
			ClientReset();
			SetStreamVersion(ZSNAP_VERSION);
			BYTE payload[SNAP_MAX_RECORD_BYTES + SNAP_MAX_EVENT_BYTES];
			SnapEntityState st;
			SnapIdCursor one;
			memset(&st, 0, sizeof(st));
			IdCursorReset(one);
			unsigned int n = WriteRecord(payload, g_mapFrame, 9, one,
				(DWORD)(SNAPGRP_ALL | SNAPGRP_ENTER), 1, st);

			SnapProps props;
			memset(&props, 0, sizeof(props));
			props.flags = SNAP_PROPS_SCALE | SNAP_PROPS_ROLL | SNAP_PROPS_MATERIAL
				| SNAP_PROPS_UNIFORMS;
			props.scaleX = 358;					// 1.398, as A_SetScale(1.4) lands
			props.scaleY = 256;
			props.roll = 0x4000;
			props.matLen = 4;
			memcpy(props.material, "glow", 4);
			props.uniSet = 0x05;				// slots 0 and 2
			props.uni[0][0] = 0.25f;
			props.uni[2][3] = -8.5f;
			n += WriteRecordId(payload + n, 9, one);
			n += WritePropsBody(payload + n, props);

			unsigned int applied = 0, bad = 0;
			PropsEventStats(applied, bad, true);
			if (ApplyDelta(payload, n, 101, 101, 1000, NULL, 0, NULL) != 0)
				{ Printf("selftest: property payload rejected\n"); ++failures; }
			PropsEventStats(applied, bad, true);
			if ((applied != 1) || (bad != 0))
			{
				Printf("selftest: property event: %u applied, %u refused, wanted 1 and 0\n",
					applied, bad);
				++failures;
			}

			// The same event with its length byte claiming rows it does not hold:
			// refused, and counted as refused, rather than read past its end.
			IdCursorReset(one);
			n = WriteRecordId(payload, 9, one);
			const unsigned int bodyAt = n;
			n += WritePropsBody(payload + n, props);
			payload[bodyAt + 1] = (BYTE)(payload[bodyAt + 1] - 16);
			n -= 16;
			if (ApplyDelta(payload, n, 102, 102, 1100, NULL, 0, NULL) != 0)
				{ Printf("selftest: short property payload rejected whole\n"); ++failures; }
			PropsEventStats(applied, bad, true);
			if ((applied != 0) || (bad != 1))
			{
				Printf("selftest: short property event: %u applied, %u refused,"
					" wanted 0 and 1\n", applied, bad);
				++failures;
			}

			// [MGOOOOOO] A set, then one of an older snapshot that comes after it: the older is passed over.
			IdCursorReset(one);
			n = WriteRecordId(payload, 9, one);
			n += WritePropsBody(payload + n, props);
			ApplyDelta(payload, n, 105, 105, 1200, NULL, 0, NULL);
			ApplyDelta(payload, n, 104, 104, 1210, NULL, 0, NULL);
			PropsEventStats(applied, bad, true);
			if ((applied != 1) || (bad != 0) || (PropsLate() != 1))
			{
				Printf("selftest: a property event overtaken by a newer one: %u applied, %u refused,"
					" %u passed over, wanted 1, 0 and 1\n", applied, bad, PropsLate());
				++failures;
			}

			// [MGOOOOOO] Three enters of one entity, the last leaving out a size that is its class's again, and the second landing after it: the last's size stands.
			ClientReset();
			SetStreamVersion(ZSNAP_VERSION);
			SWORD sizeAfterLast = 0;
			for (unsigned int k = 0; k < 3; ++k)
			{
				static const int s_at[3] = { 110, 112, 111 };
				memset(&st, 0, sizeof(st));
				st.sizeR = 8;
				st.sizeH = 8;
				IdCursorReset(one);
				n = WriteRecord(payload, g_mapFrame, 12, one, (DWORD)(SNAPGRP_ENTER
					| ((k == 1) ? (SNAPGRP_ALL & ~SNAPGRP_SIZE) : SNAPGRP_ALL)), 1, st);
				ApplyDelta(payload, n, s_at[k], s_at[k], 1300 + 30 * k, NULL, 0, NULL);
				if (k == 1)
					sizeAfterLast = (SWORD)g_ghosts[12].nextState.sizeR;
			}
			if ((sizeAfterLast == 8) || ((SWORD)g_ghosts[12].nextState.sizeR != sizeAfterLast))
			{
				Printf("selftest: an enter overtaken by a newer one brought its size back: %d after"
					" the newest, %d after it\n", (int)sizeAfterLast, (int)g_ghosts[12].nextState.sizeR);
				++failures;
			}
		}

		SelfTestBlock("occupant generations");
		// ---- an id's new occupant, and what an earlier one sent arriving late (B.11) ----
		//
		// Path 0 remakes: entered at 10, updated at 11, a new generation enters at 13, and the old
		// occupant's datagram of 12 lands. Path 1 leaves at 12, enters anew at 14, and 11 lands.
		{
			BYTE payload[SNAP_MAX_RECORD_BYTES * 4 + SNAP_MAX_EVENT_BYTES * 4];
			SnapEntityState st;
			SnapIdCursor one;
			unsigned int applied = 0, bad = 0;
			g_detourSink = clent_SelfTestDetour;
			for (unsigned int path = 0; path < 2; ++path)
			{
				const WORD id = (WORD)(21 + path);
				const bool bLeave = (path == 1);
				const int newAt = bLeave ? 14 : 13;
				const int lateAt = bLeave ? 11 : 12;
				const int stepAt = bLeave ? 12 : 11;
				ClientReset();
				SetStreamVersion(ZSNAP_VERSION);
				memset(&st, 0, sizeof(st));
				st.generation = 1;
				IdCursorReset(one);
				unsigned int n = WriteRecord(payload, g_mapFrame, id, one,
					(DWORD)(SNAPGRP_ALL | SNAPGRP_ENTER), 1, st);
				ApplyDelta(payload, n, 10, 10, 1000, NULL, 0, NULL);
				st.qx = 5;
				IdCursorReset(one);
				n = WriteRecord(payload, g_mapFrame, id, one, bLeave ? 0 : (DWORD)SNAPGRP_POS, 0,
					st);
				ApplyDelta(payload, n, stepAt, stepAt, 1100, NULL, 0, NULL);

				// The new occupant, with no TID, target or health of its own.
				memset(&st, 0, sizeof(st));
				st.generation = 2;
				IdCursorReset(one);
				n = WriteRecord(payload, g_mapFrame, id, one, (DWORD)(SNAPGRP_ALL | SNAPGRP_ENTER),
					1, st);
				const unsigned int remakes = g_remakes;
				ApplyDelta(payload, n, newAt, newAt, 1300, NULL, 0, NULL);
				const SnapGhost & g = g_ghosts[id];
				if ((g.present == false) || (g.generation != 2) || (g.occupantTic != newAt - 1)
					|| (g.occupancy != 2) || (g_remakes != remakes + (bLeave ? 0u : 1u)))
				{
					Printf("selftest: occupant path %u: the new enter left generation %u dated"
						" %d, occupancy %u\n", path, g.generation, g.occupantTic, g.occupancy);
					++failures;
				}

				// The earlier occupant's late datagram: no group taken and every event refused.
				const unsigned int refused = g_evBeforeOccupant;
				const unsigned int detours = g_stDetours;
				PropsEventStats(applied, bad, true);
				n = clent_SelfTestDated(payload, id, lateAt);
				ApplyDelta(payload, n, lateAt, lateAt, 1400, NULL, 0, NULL);
				PropsEventStats(applied, bad, true);
				if ((g_evBeforeOccupant != refused + 4) || (applied != 0)
					|| (g_stDetours != detours) || g.haveTeleport || g.haveEvent
					|| (g.nextState.qx != 0))
				{
					Printf("selftest: occupant path %u: %u of 4 late events refused, %u props"
						" applied, x %d\n", path, g_evBeforeOccupant - refused, applied,
						(int)g.nextState.qx);
					++failures;
				}

				// The new occupant's own, a tic on: every one taken.
				n = clent_SelfTestDated(payload, id, newAt + 1);
				ApplyDelta(payload, n, newAt + 1, newAt + 1, 1500, NULL, 0, NULL);
				PropsEventStats(applied, bad, true);
				if ((g_evBeforeOccupant != refused + 4) || (applied != 1)
					|| (g_stDetours != detours + 1) || (g.haveTeleport == false)
					|| (g.haveEvent == false) || (g.nextState.qx != 99))
				{
					Printf("selftest: occupant path %u: the new occupant's events refused\n",
						path);
					++failures;
				}

				// A re-sent enter keeps the occupancy and its date, so a tic before it is taken.
				memset(&st, 0, sizeof(st));
				st.generation = 2;
				IdCursorReset(one);
				n = WriteRecord(payload, g_mapFrame, id, one, (DWORD)(SNAPGRP_ALL | SNAPGRP_ENTER),
					1, st);
				ApplyDelta(payload, n, newAt + 3, newAt + 3, 1600, NULL, 0, NULL);
				IdCursorReset(one);
				n = WriteRecordId(payload, id, one);
				n += WriteEventBody(payload + n, g_mapFrame, SNAPEV_TELEPORT, st,
					(unsigned int)(newAt + 1));
				ApplyDelta(payload, n, newAt + 4, newAt + 4, 1700, NULL, 0, NULL);
				if ((g.occupancy != 2) || (g.occupantTic != newAt - 1)
					|| (g_evBeforeOccupant != refused + 4))
				{
					Printf("selftest: occupant path %u: a re-sent enter moved the occupancy\n",
						path);
					++failures;
				}

				// A remake's own datagram, its event after the enter as the emitter never puts
				// one, dated a tic before it: taken.
				st.generation = 3;
				IdCursorReset(one);
				n = WriteRecord(payload, g_mapFrame, id, one, (DWORD)(SNAPGRP_ALL | SNAPGRP_ENTER),
					1, st);
				n += WriteRecordId(payload + n, id, one);
				n += WriteEventBody(payload + n, g_mapFrame, SNAPEV_TELEPORT, st,
					(unsigned int)(newAt + 5));
				ApplyDelta(payload, n, newAt + 6, newAt + 6, 1800, NULL, 0, NULL);
				if ((g.occupancy != 3) || (g.haveTeleport == false)
					|| (g.teleportTic != newAt + 5) || (g_evBeforeOccupant != refused + 4))
				{
					Printf("selftest: occupant path %u: the remake's own event refused\n", path);
					++failures;
				}
			}
			g_detourSink = NULL;

			// A shooter at generation 5, and missiles naming it at 5, at 6, whose enter has
			// not landed, and at 4, which has gone.
			ClientReset();
			SetStreamVersion(ZSNAP_VERSION);
			memset(&st, 0, sizeof(st));
			st.generation = 5;
			IdCursorReset(one);
			unsigned int n = WriteRecord(payload, g_mapFrame, 30, one,
				(DWORD)(SNAPGRP_ALL | SNAPGRP_ENTER), 1, st);
			memset(&st, 0, sizeof(st));
			for (unsigned int k = 0; k < 3; ++k)
			{
				const BYTE refGen = (BYTE)((k == 0) ? 5 : ((k == 1) ? 6 : 4));
				n += WriteRecord(payload + n, g_mapFrame, (WORD)(31 + k), one,
					(DWORD)(SNAPGRP_ALL | SNAPGRP_ENTER), 1, st, NULL, 30, NULL, NULL, refGen);
			}
			ApplyDelta(payload, n, 20, 20, 2000, NULL, 0, NULL);
			bool bResolved = false, bChanged = false;
			if ((GhostTarget(31, bResolved, bChanged) != 30) || (GhostShooterSent(31) != 30)
				|| (GhostTarget(32, bResolved, bChanged) != 0) || (GhostShooterSent(32) != 30)
				|| (GhostTarget(33, bResolved, bChanged) != 0) || (GhostShooterSent(33) != 0))
			{
				Printf("selftest: a shooter's reference by generation resolved wrongly\n");
				++failures;
			}
		}

		SelfTestBlock("an event's move folded");
		// [Kaori-Chani] A branch event's move on a present ghost, its id among those the fold takes
		// (B.51).
		{
			BYTE payload[SNAP_MAX_RECORD_BYTES + SNAP_MAX_EVENT_BYTES];
			SnapEntityState st;
			SnapIdCursor one;
			ClientReset();
			SetStreamVersion(ZSNAP_VERSION);
			memset(&st, 0, sizeof(st));
			IdCursorReset(one);
			unsigned int n = WriteRecord(payload, g_mapFrame, 40, one,
				(DWORD)(SNAPGRP_ALL | SNAPGRP_ENTER), 1, st);
			ApplyDelta(payload, n, 10, 10, 1000, NULL, 0, NULL);
			st.qstate = 77;
			st.qtics = 5;
			st.qx = 40;
			IdCursorReset(one);
			n = WriteRecordId(payload, 40, one);
			n += WriteEventBody(payload + n, g_mapFrame, SNAPEV_BRANCH, st, 11);
			const unsigned int evApplied = g_evApplied;
			ApplyDelta(payload, n, 12, 12, 1100, NULL, 0, NULL);
			unsigned int count = 0;
			const unsigned int * const pIds = TouchedIds(count);
			bool bListed = false;
			for (unsigned int k = 0; k < count; ++k)
				bListed = bListed || (pIds[k] == 40);
			if (g_evApplied != evApplied + 1)
			{
				Printf("selftest: a branch event moving a present ghost was not applied\n");
				++failures;
			}
			else if (bListed == false)
			{
				Printf("selftest: a branch event's id is not among the ids the fold takes\n");
				++failures;
			}
			st.qx = 60;
			IdCursorReset(one);
			n = WriteRecordId(payload, 40, one);
			n += WriteEventBody(payload + n, g_mapFrame, SNAPEV_BRANCH, st, 12);
			n += WriteRecord(payload + n, g_mapFrame, 40, one, (DWORD)SNAPGRP_POS, 0, st);
			ApplyDelta(payload, n, 13, 13, 1200, NULL, 0, NULL);
			const unsigned int * const pTwice = TouchedIds(count);
			unsigned int listed = 0;
			for (unsigned int k = 0; k < count; ++k)
				listed += (pTwice[k] == 40) ? 1u : 0u;
			if (listed != 1)
			{
				Printf("selftest: an event and a record listed their id %u times, not once\n",
					listed);
				++failures;
			}
			// [Kaori-Chani] And one after an actor's last record leaves its state and turns.
			const WORD endId = MAXPLAYERS + 40;
			st.qstate = 5;
			st.misc = EndMisc(0, true);
			st.headAge = 1;
			st.headQState = 3;
			IdCursorReset(one);
			n = WriteRecord(payload, g_mapFrame, endId, one,
				(DWORD)(SNAPGRP_ALL | SNAPGRP_ENTER), 1, st);
			ApplyDelta(payload, n, 14, 14, 1300, NULL, 0, NULL);
			st.qstate = 78;
			IdCursorReset(one);
			n = WriteRecordId(payload, endId, one);
			n += WriteEventBody(payload + n, g_mapFrame, SNAPEV_BRANCH, st, 15);
			ApplyDelta(payload, n, 15, 15, 1400, NULL, 0, NULL);
			unsigned int turns = 0;
			if ((GhostEndTurns(endId, turns) == false) || (turns != 3)
				|| (g_ghosts[endId].hist[g_ghosts[endId].head].state.qstate != 5))
			{
				Printf("selftest: a branch event changed an actor's last record\n");
				++failures;
			}
		}

		SelfTestBlock("ghost table");
		ClientReset();
		SetStreamVersion(ZSNAP_VERSION);
		// Enter at (0,0,0) at 1000 ms, then x +16 at 1060 ms with vx 8 a tic,
		// written by WriteRecord, never by hand.
		BYTE payload[SNAP_MAX_RECORD_BYTES];
		unsigned int n = 0;
		SnapEntityState st;
		// Each fixture is its own payload, so the id base resets each time.
		SnapIdCursor one;

		// Enter id 7, class 1, every group with SNAPGRP_ENTER, fields zero.
		memset(&st, 0, sizeof(st));
		IdCursorReset(one);
		n = WriteRecord(payload, g_mapFrame, 7, one, (DWORD)(SNAPGRP_ALL | SNAPGRP_ENTER), 1, st);
		if (ApplyDelta(payload, n, 100, 100, 1000, NULL, 0, NULL) != 0)
			{ Printf("selftest: fixture enter rejected (id 7)\n"); ++failures; }

		// Dirty id 7 with POS and VEL: x 16 units, vx 8 a tic, a walker's
		// pace on whole units.
		memset(&st, 0, sizeof(st));
		const SWORD qx = 16;					// 16 map units, one unit per step
		st.qx = qx;
		st.qvx = 8 * 4;							// 8 units/tic at 1/4-unit precision
		IdCursorReset(one);
		n = WriteRecord(payload, g_mapFrame, 7, one, (BYTE)(SNAPGRP_POS | SNAPGRP_VELMISC), 0, st);
		if (ApplyDelta(payload, n, 102, 102, 1060, NULL, 0, NULL) != 0)
			{ Printf("selftest: fixture dirty rejected (id 7)\n"); ++failures; }

		SnapGhostPose pose;
		const fixed_t x1 = DequantPos(qx);

		// The sampler is newest state plus extrapolation, so these assert
		// presence, extrapolation of a moving entity, and the cap.

		// A sample at the newest state's own time is that state exactly.
		if (!SampleGhost(7, 1060, pose) || pose.x != x1)
			{ Printf("selftest: newest state\n"); ++failures; }

		// Before the entity existed: not drawn at all.
		if (SampleGhost(7, 500, pose))
			{ Printf("selftest: not-yet-due\n"); ++failures; }

		// Past the newest sample an entity with no wire velocity holds there.
		if (!SampleGhost(7, 2000, pose) || pose.x != x1)
			{ Printf("selftest: held-after\n"); ++failures; }

		// Ballistic extrapolation on the record's own velocity, out to the
		// cap, on a separate ghost.
		{
			// Pinned, since the sample times below are chosen against it.
			const int savedCap = fua_csnap_missile_extrap;
			fua_csnap_missile_extrap = CLENT_MISSILE_EXTRAP_MAX_MS;

			ClientReset();
			SetStreamVersion(ZSNAP_VERSION);
			memset(&st, 0, sizeof(st));
			st.qvx = 8 * 4;						// 8 units/tic
			st.misc = (BYTE)SNAP_MISC_BALLISTIC;	// extrapolate me
			IdCursorReset(one);
			n = WriteRecord(payload, g_mapFrame, 9, one, (DWORD)(SNAPGRP_ALL | SNAPGRP_ENTER),
				1, st);
			if (ApplyDelta(payload, n, 300, 300, 1000, NULL, 0, NULL) != 0)
				{ Printf("selftest: fixture enter rejected (id 9)\n"); ++failures; }

			// POS only, velocity and the bit carrying forward from the enter.
			memset(&st, 0, sizeof(st));
			IdCursorReset(one);
			n = WriteRecord(payload, g_mapFrame, 9, one, SNAPGRP_POS, 0, st);
			if (ApplyDelta(payload, n, 302, 302, 1060, NULL, 0, NULL) != 0)
				{ Printf("selftest: fixture dirty rejected (id 9)\n"); ++failures; }

			// 50 ms past the newest sample: 1.75 tics * 8 u/t = +14 units.
			if (!SampleGhost(9, 1110, pose)) { ++failures; }
			else
			{
				// [Kaori-Chani] fixed_t times double is deleted, so FRACUNIT is named as a
				// double; the sum and its final cast are unchanged (four more below).
				const fixed_t expect =
					(fixed_t)(8.0 * (double)FRACUNIT * 50.0 * TICRATE / 1000.0);
				if (abs(pose.x - expect) > FRACUNIT / 4)
					{ Printf("selftest: ballistic extrapolation\n"); ++failures; }
			}
			
			// At and well past the cap agree, both relative to the cap.
			SnapGhostPose capA, capB;
			SampleGhost(9, 1060 + CLENT_MISSILE_EXTRAP_MAX_MS, capA);
			SampleGhost(9, 1060 + CLENT_MISSILE_EXTRAP_MAX_MS + 400, capB);
			if (capA.x != capB.x) { Printf("selftest: extrapolation cap\n"); ++failures; }

			fua_csnap_missile_extrap = savedCap;
		}

		// The velocity exit carries a missile-bit ghost to CLENT_VELEXTRAP_MS,
		// and a body is held.
		{
			ClientReset();
			SetStreamVersion(ZSNAP_VERSION);
			const unsigned int bid = MAXPLAYERS + 10;
			memset(&st, 0, sizeof(st));
			st.qx = 16;
			st.qvx = 8 * 4;						// 8 units/tic, no missile bit
			IdCursorReset(one);
			n = WriteRecord(payload, g_mapFrame, bid, one, (DWORD)(SNAPGRP_ALL | SNAPGRP_ENTER),
				1, st);
			if (ApplyDelta(payload, n, 390, 390, 1000, NULL, 0, NULL) != 0)
				{ Printf("selftest: fixture enter rejected (body held)\n"); ++failures; }
			if (!SampleGhost(bid, 1050, pose) || (pose.x != x1) || pose.extrapolated)
				{ Printf("selftest: body with a wire velocity not held\n"); ++failures; }

			ClientReset();
			SetStreamVersion(ZSNAP_VERSION);
			const unsigned int vid = MAXPLAYERS + 6;
			memset(&st, 0, sizeof(st));
			st.qvx = 8 * 4;						// 8 units/tic
			st.misc = SNAP_MISC_STEERING;		// unproven, so extrapvel and not ballistic
			IdCursorReset(one);
			n = WriteRecord(payload, g_mapFrame, vid, one, (DWORD)(SNAPGRP_ALL | SNAPGRP_ENTER),
				1, st);
			if (ApplyDelta(payload, n, 400, 400, 1000, NULL, 0, NULL) != 0)
				{ Printf("selftest: fixture enter rejected (velocity exit)\n"); ++failures; }
			st.qx = qx;
			IdCursorReset(one);
			n = WriteRecord(payload, g_mapFrame, vid, one, (BYTE)(SNAPGRP_POS | SNAPGRP_VELMISC), 0, st);
			if (ApplyDelta(payload, n, 402, 402, 1060, NULL, 0, NULL) != 0)
				{ Printf("selftest: fixture dirty rejected (velocity exit)\n"); ++failures; }

			// 50 ms is 1.75 tics, +14 units; past the 100 ms cap, 3.5 tics, +28.
			if (!SampleGhost(vid, 1110, pose) || (abs(pose.x - (x1 + 14 * FRACUNIT)) > FRACUNIT / 4))
				{ Printf("selftest: velocity extrapolation\n"); ++failures; }
			if (!SampleGhost(vid, 2000, pose) || (abs(pose.x - (x1 + 28 * FRACUNIT)) > FRACUNIT / 4))
				{ Printf("selftest: velocity extrapolation cap\n"); ++failures; }
			// The wall clamp's path: from the record, over the exit's cap.
			if ((pose.ox != x1) || (pose.exCapMS != 100))
				{ Printf("selftest: velocity extrapolation path\n"); ++failures; }

			// Velocity alone: x runs 50 ms to its cell edge (+0.5) and z 30 ms
			// (-4.2 units), with accelZ 0.
			st.qvx = 4 * 4;
			st.qvz = -4 * 4;
			IdCursorReset(one);
			n = WriteRecord(payload, g_mapFrame, vid, one, SNAPGRP_VELMISC, 0, st);
			if (ApplyDelta(payload, n, 403, 403, 1080, NULL, 0, NULL) != 0)
				{ Printf("selftest: fixture velocity rejected (velocity exit)\n"); ++failures; }
			if (!SampleGhost(vid, 1110, pose) || (pose.x != x1 + FRACUNIT / 2)
				|| (abs(pose.z + (fixed_t)(4.2 * (double)FRACUNIT)) > FRACUNIT / 4))
				{ Printf("selftest: velocity extrapolation in the x/y cell\n"); ++failures; }
			if (pose.exCapMS != 0)
				{ Printf("selftest: no wall path in the x/y cell\n"); ++failures; }

			// Position alone: the velocity it omits is unchanged, so x/y move
			// again, 4 u/t over the 3.5-tic cap.
			st.qx = 2 * qx;
			IdCursorReset(one);
			n = WriteRecord(payload, g_mapFrame, vid, one, SNAPGRP_POS, 0, st);
			if (ApplyDelta(payload, n, 404, 404, 1120, NULL, 0, NULL) != 0)
				{ Printf("selftest: fixture position rejected (velocity exit)\n"); ++failures; }
			if (!SampleGhost(vid, 2000, pose)
				|| (abs(pose.x - (DequantPos(2 * qx) + 14 * FRACUNIT)) > FRACUNIT / 4))
				{ Printf("selftest: velocity kept by a position-only record\n"); ++failures; }

			// First record only: carried by its wire velocity, not held at
			// spawn. 50 ms at 25 u/t is +43.75 units.
			ClientReset();
			SetStreamVersion(ZSNAP_VERSION);
			const unsigned int fid = MAXPLAYERS + 9;
			memset(&st, 0, sizeof(st));
			st.qvx = 25 * 4;
			st.misc = SNAP_MISC_STEERING;			// unproven, as a new missile is
			IdCursorReset(one);
			n = WriteRecord(payload, g_mapFrame, fid, one, (DWORD)(SNAPGRP_ALL | SNAPGRP_ENTER),
				1, st);
			if (ApplyDelta(payload, n, 700, 700, 5000, NULL, 0, NULL) != 0)
				{ Printf("selftest: fixture enter rejected (first sample)\n"); ++failures; }
			if (!SampleGhost(fid, 5050, pose)
				|| (abs(pose.x - (fixed_t)(43.75 * (double)FRACUNIT)) > FRACUNIT / 4))
				{ Printf("selftest: first sample not carried by its velocity\n"); ++failures; }

			// Slow, 0.25 u/t: a velocity-only record must not draw x back to
			// the centre of the cell it is crossing.
			ClientReset();
			SetStreamVersion(ZSNAP_VERSION);
			const unsigned int sid = MAXPLAYERS + 8;
			memset(&st, 0, sizeof(st));
			st.qx = 10;
			st.qvx = 1;
			st.misc = SNAP_MISC_STEERING;		// a body would be held, never drawn in its cell
			IdCursorReset(one);
			n = WriteRecord(payload, g_mapFrame, sid, one, (DWORD)(SNAPGRP_ALL | SNAPGRP_ENTER),
				1, st);
			if (ApplyDelta(payload, n, 600, 600, 3000, NULL, 0, NULL) != 0)
				{ Printf("selftest: fixture enter rejected (slow cell)\n"); ++failures; }
			st.qx = 11;
			IdCursorReset(one);
			n = WriteRecord(payload, g_mapFrame, sid, one, (BYTE)(SNAPGRP_POS | SNAPGRP_VELMISC), 0, st);
			if (ApplyDelta(payload, n, 601, 601, 3030, NULL, 0, NULL) != 0)
				{ Printf("selftest: fixture dirty rejected (slow cell)\n"); ++failures; }
			SnapGhostPose before;
			const bool bBefore = SampleGhost(sid, 3055, before);
			IdCursorReset(one);
			n = WriteRecord(payload, g_mapFrame, sid, one, SNAPGRP_VELMISC, 0, st);
			if (ApplyDelta(payload, n, 602, 602, 3060, NULL, 0, NULL) != 0)
				{ Printf("selftest: fixture velocity rejected (slow cell)\n"); ++failures; }
			if (!bBefore || !SampleGhost(sid, 3062, pose) || (pose.x < before.x)
				|| (pose.x > DequantPos(11) + FRACUNIT / 2))
				{ Printf("selftest: slow velocity drawn back in its cell\n"); ++failures; }
		}

		// An event a tic old on a missile withheld 13 tics is drawn 1.35
		// tics past its position 10 ms later, not 14.
		{
			const int savedCap = fua_csnap_missile_extrap;
			fua_csnap_missile_extrap = CLENT_MISSILE_EXTRAP_MAX_MS;
			ClientReset();
			SetStreamVersion(ZSNAP_VERSION);
			const unsigned int mid = MAXPLAYERS + 7;
			memset(&st, 0, sizeof(st));
			st.qvx = 25 * 4;						// 25 units/tic
			st.misc = (WORD)SNAP_MISC_BALLISTIC;
			IdCursorReset(one);
			n = WriteRecord(payload, g_mapFrame, mid, one, (DWORD)(SNAPGRP_ALL | SNAPGRP_ENTER),
				1, st);
			if (ApplyDelta(payload, n, 500, 500, 1000, NULL, 0, NULL) != 0)
				{ Printf("selftest: fixture enter rejected (event position)\n"); ++failures; }

			// Appearance only, as a withheld missile's records are.
			st.qtics = 7;
			IdCursorReset(one);
			n = WriteRecord(payload, g_mapFrame, mid, one, SNAPGRP_APPEAR, 0, st);
			if (ApplyDelta(payload, n, 507, 507, 1200, NULL, 0, NULL) != 0)
				{ Printf("selftest: fixture appearance rejected (event position)\n"); ++failures; }

			st.qx = 13 * 25;
			st.qtics = 5;
			IdCursorReset(one);
			n = WriteRecordId(payload, (WORD)mid, one);
			n += WriteEventBody(payload + n, g_mapFrame, SNAPEV_BRANCH, st, 513);
			if (ApplyDelta(payload, n, 514, 514, 1400, NULL, 0, NULL) != 0)
				{ Printf("selftest: fixture event rejected (event position)\n"); ++failures; }

			const fixed_t expect = DequantPos(13 * 25)
				+ (fixed_t)(25.0 * (double)FRACUNIT * (1.0 + 10.0 * TICRATE / 1000.0));
			if (!SampleGhost(mid, 1410, pose) || (abs(pose.x - expect) > FRACUNIT))
				{ Printf("selftest: event position age\n"); ++failures; }

			// A newer appearance record, then the event's copy, dropped.
			// [Kaori-Chani] Its age dates it to the event's entry, as a server's does.
			const BYTE seqBefore = pose.eventSeq;
			st.qtics = 3;
			st.appearAge = 3;
			IdCursorReset(one);
			n = WriteRecord(payload, g_mapFrame, mid, one, SNAPGRP_APPEAR, 0, st);
			st.appearAge = 0;
			if (ApplyDelta(payload, n, 516, 516, 1450, NULL, 0, NULL) != 0)
				{ Printf("selftest: fixture appearance rejected (event copy)\n"); ++failures; }
			st.qtics = 5;
			IdCursorReset(one);
			n = WriteRecordId(payload, (WORD)mid, one);
			n += WriteEventBody(payload + n, g_mapFrame, SNAPEV_BRANCH, st, 513);
			if (ApplyDelta(payload, n, 517, 517, 1500, NULL, 0, NULL) != 0)
				{ Printf("selftest: fixture copy rejected (event copy)\n"); ++failures; }
			if (!SampleGhost(mid, 1510, pose) || (pose.eventSeq != seqBefore))
				{ Printf("selftest: duplicate event copy applied\n"); ++failures; }
			// [Kaori-Chani] The same state told as entered again on 518 is one more to take.
			IdCursorReset(one);
			n = WriteRecord(payload, g_mapFrame, mid, one, SNAPGRP_APPEAR, 0, st);
			if (ApplyDelta(payload, n, 518, 518, 1520, NULL, 0, NULL) != 0)
				{ Printf("selftest: fixture state rejected (told again)\n"); ++failures; }
			if (!SampleGhost(mid, 1530, pose) || (pose.eventSeq != (BYTE)(seqBefore + 1)))
				{ Printf("selftest: a state entered again not taken\n"); ++failures; }

			// [Kaori-Chani] A death's event holds it where that says, its stored state still the
			// server's, and a newer velocity flies it again.
			st.qx = 16 * 25;
			st.qstate = 9;
			IdCursorReset(one);
			n = WriteRecordId(payload, (WORD)mid, one);
			n += WriteEventBody(payload + n, g_mapFrame, SNAPEV_BRANCHDIED, st, 518);
			if (ApplyDelta(payload, n, 520, 520, 1600, NULL, 0, NULL) != 0)
				{ Printf("selftest: fixture death rejected\n"); ++failures; }
			if (!SampleGhost(mid, 1700, pose) || (pose.x != DequantPos(16 * 25))
				|| MissileFlagged(pose.misc) || pose.extrapolated || (GhostFlightOver(mid) == false)
				|| (MissileFlagged(g_ghosts[mid].nextState.misc) == false))
				{ Printf("selftest: a death's event didn't end its flight\n"); ++failures; }
			st.qvx = 20 * 4;
			IdCursorReset(one);
			n = WriteRecord(payload, g_mapFrame, mid, one,
				(DWORD)(SNAPGRP_POS | SNAPGRP_VELMISC), 0, st);
			if (ApplyDelta(payload, n, 522, 522, 1750, NULL, 0, NULL) != 0)
				{ Printf("selftest: fixture velocity rejected (after a death)\n"); ++failures; }
			if (!SampleGhost(mid, 1800, pose) || (pose.x <= DequantPos(16 * 25))
				|| (MissileFlagged(pose.misc) == false) || GhostFlightOver(mid))
				{ Printf("selftest: a newer velocity after a death didn't fly\n"); ++failures; }

			fua_csnap_missile_extrap = savedCap;
		}

		// A leave stamps an id not held: an older enter is refused and counted
		// apart, a newer one applies, and a cleared table takes any frame.
		{
			ClientReset();
			SetStreamVersion(ZSNAP_VERSION);
			LateEntersUnheld(true);
			memset(&st, 0, sizeof(st));
			const DWORD enterMask = (DWORD)(SNAPGRP_ALL | SNAPGRP_ENTER);

			// Id 21, never held: a leave at 500, then enters at 498 and 502.
			IdCursorReset(one);
			n = WriteRecord(payload, g_mapFrame, 21, one, 0, 0, st);
			ApplyDelta(payload, n, 500, 500, 2000, NULL, 0, NULL);
			IdCursorReset(one);
			n = WriteRecord(payload, g_mapFrame, 21, one, enterMask, 1, st);
			ApplyDelta(payload, n, 498, 498, 2010, NULL, 0, NULL);
			const bool bRefused = (GhostPresent(21) == false)
				&& (LateEntersUnheld(true) == 1);
			IdCursorReset(one);
			n = WriteRecord(payload, g_mapFrame, 21, one, enterMask, 1, st);
			ApplyDelta(payload, n, 502, 502, 2030, NULL, 0, NULL);
			if ((bRefused == false) || (GhostPresent(21) == false))
				{ Printf("selftest: leave for an id never held\n"); ++failures; }

			// Id 22: entered at 600 and left at 610, then a leave again at 620,
			// which stamps it, so an enter from 615 is refused.
			IdCursorReset(one);
			n = WriteRecord(payload, g_mapFrame, 22, one, enterMask, 1, st);
			ApplyDelta(payload, n, 600, 600, 3000, NULL, 0, NULL);
			IdCursorReset(one);
			n = WriteRecord(payload, g_mapFrame, 22, one, 0, 0, st);
			ApplyDelta(payload, n, 610, 610, 3010, NULL, 0, NULL);
			IdCursorReset(one);
			n = WriteRecord(payload, g_mapFrame, 22, one, 0, 0, st);
			ApplyDelta(payload, n, 620, 620, 3020, NULL, 0, NULL);
			IdCursorReset(one);
			n = WriteRecord(payload, g_mapFrame, 22, one, enterMask, 1, st);
			ApplyDelta(payload, n, 615, 615, 3030, NULL, 0, NULL);
			if (GhostPresent(22) || (LateEntersUnheld(true) != 1))
				{ Printf("selftest: leave for an id once held\n"); ++failures; }

			// Id 23 stamped at 50000, then cleared: an enter at 10 applies.
			IdCursorReset(one);
			n = WriteRecord(payload, g_mapFrame, 23, one, enterMask, 1, st);
			ApplyDelta(payload, n, 50000, 50000, 4000, NULL, 0, NULL);
			ForgetWorld();
			IdCursorReset(one);
			n = WriteRecord(payload, g_mapFrame, 23, one, enterMask, 1, st);
			ApplyDelta(payload, n, 10, 10, 4010, NULL, 0, NULL);
			if (GhostPresent(23) == false)
				{ Printf("selftest: stamps outliving a cleared table\n"); ++failures; }
		}
	}

	// Cleared only if this run built fixtures in it.
	if (bLiveTable == false)
		ClientReset();
	// The decoder blocks fed the clock through ApplyDelta, and its report
	// counters outlive a reset, so they are drained here.
	SnapClockStats drained;
	ClockStats(drained, true);
	return failures;
}
