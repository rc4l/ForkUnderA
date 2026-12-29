// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: missilerun.cpp
//
// Description: A player's missile run through the tics its shooter was behind
// (missilerun.h).
//
//-----------------------------------------------------------------------------

#include "actor.h"
#include "c_cvars.h"
#include "d_player.h"
#include "doomdef.h"
#include "doomstat.h"
#include "g_level.h"
#include "network.h"
#include "sv_main.h"
#include "tarray.h"
#include "unlagged.h"
#include "features/net-snapshot/capture.h"
#include "features/net-snapshot/computation/drawntic_compute.h"
#include "features/net-snapshot/computation/missilerun_compute.h"
#include "features/net-snapshot/missilelog.h"
#include "features/net-snapshot/missilerun.h"

// [Kaori-Chani] The most tics a player's missile is run through as it is fired, 0 for none, and
// by default all the server keeps places for.
CUSTOM_CVAR(Int, sv_unlaggedmissiles, UNLAGGEDTICS - 1, CVAR_SERVERINFO | CVAR_GAMEPLAYSETTING
	| CVAR_NOSETBYACS)
{
	if (self < 0)
		self = 0;
	else if (self > UNLAGGEDTICS - 1)
		self = UNLAGGEDTICS - 1;
}

namespace zx { namespace netsnapshot {

static bool g_shotNone = false;
static bool g_shotDeath = false;

ShotOptions::ShotOptions(bool bNoUnlagged, bool bUnlagDeath)
	: bWasNone(g_shotNone), bWasDeath(g_shotDeath)
{
	g_shotNone = bNoUnlagged;
	g_shotDeath = bUnlagDeath;
}

ShotOptions::~ShotOptions()
{
	g_shotNone = bWasNone;
	g_shotDeath = bWasDeath;
}

bool ShotRuns()
{
	return (sv_unlaggedmissiles > 0) && (g_shotNone == false);
}

bool ShotRunsOn()
{
	return g_shotDeath;
}

// [Kaori-Chani] A missile fired this tic and not yet ticked: its body, compared with its id, and
// where its shooter's command had each player and the planes.
struct SnapMissileRun
{
	const AActor*	pMissile;
	unsigned int	id;
	player_t*		pShooter;
	SnapRunPlan		plan;
	int				echo;
	int				drawn16[MAXPLAYERS];
	SnapAhead		ahead[MAXPLAYERS];
	fixed_t			muzzle[3];
	bool			bDeath;
};
static TArray<SnapMissileRun> g_runs;
static int g_runsTic = -1;

// [Kaori-Chani] The missile in an extra tic, and the tic that is.
static const AActor* g_pRunning = NULL;
static int g_runningTic = 0;

int ActorTic(const AActor* pActor)
{
	return ((g_pRunning != NULL) && (g_pRunning == pActor)) ? g_runningTic : gametic;
}

// [Kaori-Chani] Whether a missile's shooter fires it here: a level-3 client's player, by its own
// code and not by a missile's or a monster's, which stood where the server has them.
static bool run_Fires(AActor* pMissile)
{
	AActor* const pOwner = pMissile->target;
	if ((ShotRuns() == false) || (NETWORK_GetState() != NETSTATE_SERVER)
		|| (LegacyLevel() < SNAPLEGACY_EXISTENCE) || ((pMissile->flags & MF_MISSILE) == 0)
		|| (pMissile->NetID == 0) || (pOwner == NULL) || (pOwner->player == NULL)
		|| (pOwner->player->mo != pOwner) || ((level.flags2 & LEVEL2_FROZEN) != 0))
		return false;
	if ((g_pSnapTickSelf != NULL) && (g_pSnapTickSelf != pOwner))
		return false;
	const int shooter = (int)(pOwner->player - players);
	return SERVER_IsValidClient(shooter) && (SERVER_GetClient(shooter)->drawnTics.all != 0)
		&& SuppressesLegacy(pMissile, SNAPLEGACY_EXISTENCE)
		&& UNLAGGED_MayRun(pOwner->player);
}

// [Kaori-Chani] A shooter's command held to the ping, once however many missiles it fires.
static void run_NoteCut(int shooter)
{
	static ULONG lastCut[MAXPLAYERS];
	const ULONG command = SERVER_GetClient(shooter)->ulClientGameTic;
	if (lastCut[shooter] != command)
		NoteMissileCut();
	lastCut[shooter] = command;
}

// [Kaori-Chani] The run a missile is to have, queued, or NULL for none.
static const SnapMissileRun* run_Plan(AActor* pMissile)
{
	if (run_Fires(pMissile) == false)
		return NULL;
	player_t* const pShooter = pMissile->target->player;
	const int shooter = (int)(pShooter - players);
	const CLIENT_s* const pClient = SERVER_GetClient(shooter);
	const SnapRunPlan plan = ComputeRunPlan(gametic, UNLAGGED_DrawnTic(pShooter),
		(int)pShooter->ulPing, pClient->lCommandWaited, sv_unlaggedmissiles);
	if (plan.bCut)
		run_NoteCut(shooter);
	if (plan.tics == 0)
		return NULL;
	if (g_runsTic != gametic)
		g_runs.Clear();
	g_runsTic = gametic;
	SnapMissileRun& r = g_runs[g_runs.Reserve(1)];
	r.pMissile = pMissile;
	r.id = pMissile->NetID;
	r.pShooter = pShooter;
	r.plan = plan;
	r.echo = UNLAGGED_Gametic(pShooter);
	for (int p = 0; p < MAXPLAYERS; ++p)
	{
		r.drawn16[p] = UNLAGGED_DrawnTic(pShooter, p);
		r.ahead[p] = ComputeDrawnAheadOf(pClient->drawnTics, r.echo, p);
	}
	r.muzzle[0] = pMissile->x;
	r.muzzle[1] = pMissile->y;
	r.muzzle[2] = pMissile->z;
	r.bDeath = ShotRunsOn();
	return &r;
}

void PlanMissileRun(AActor* pMissile)
{
	run_Plan(pMissile);
}

// [Kaori-Chani] The world as extra tic `step` meets it, 0 being the muzzle's.
static void run_Step(const SnapMissileRun& r, int step)
{
	int tics[MAXPLAYERS];
	for (int p = 0; p < MAXPLAYERS; ++p)
		tics[p] = ComputeRunPlayerTic(r.plan, gametic, r.drawn16[p], step);
	UNLAGGED_RunStep(ComputeRunPlaneTic(r.plan, gametic, r.echo, step), tics, r.ahead);
}

MissileLaunch::MissileLaunch(AActor* pMissile)
	: bRewound(false)
{
	const SnapMissileRun* const pRun = run_Plan(pMissile);
	if (pRun == NULL)
		return;
	bRewound = true;
	UNLAGGED_RunBegin(pRun->pShooter);
	run_Step(*pRun, 0);
}

MissileLaunch::~MissileLaunch()
{
	if (bRewound)
		UNLAGGED_RunEnd();
}

// [Kaori-Chani] Puts the world and the clock back however a missile's extra tics end.
struct SnapRunScope
{
	explicit SnapRunScope(const SnapMissileRun& r)
	{
		g_pRunning = r.pMissile;
		UNLAGGED_RunBegin(r.pShooter);
	}
	~SnapRunScope()
	{
		UNLAGGED_RunEnd();
		g_pRunning = NULL;
	}
};

static void run_Fly(const SnapMissileRun& r, AActor* pMissile)
{
	const int tics = r.plan.tics;
	bool bFlying = (pMissile->flags & MF_MISSILE) != 0;
	// [Kaori-Chani] One that burst at its muzzle did so in the present, and is left to.
	if (((bFlying == false) && (r.bDeath == false)) || (UNLAGGED_MayRun(r.pShooter) == false))
		return;
	const SnapRunScope scope(r);
	NoteRunStarted(pMissile, r.muzzle, tics);
	for (int step = 1; step <= tics; ++step)
	{
		run_Step(r, step);
		g_runningTic = ComputeRunStepTic(gametic, tics, step);
		pMissile->Tick();
		if (pMissile->ObjectFlags & OF_EuthanizeMe)
			return;
		if (bFlying && ((pMissile->flags & MF_MISSILE) == 0))
		{
			bFlying = false;
			// [Kaori-Chani] Its death plays from the present, so all see all of it, unless told on.
			NoteRunEnded(pMissile, step, r.bDeath ? 0 : tics - step);
			if (r.bDeath == false)
				return;
		}
	}
}

void RunMissileTics(DThinker* pThinker)
{
	if ((g_runs.Size() == 0) || (g_runsTic != gametic))
		return;
	for (unsigned int k = 0; k < g_runs.Size(); ++k)
	{
		if (g_runs[k].pMissile != pThinker)
			continue;
		const SnapMissileRun run = g_runs[k];
		g_runs.Delete(k);
		AActor* const pMissile = static_cast<AActor*>(pThinker);
		if (pMissile->NetID == run.id)
			run_Fly(run, pMissile);
		return;
	}
}

}} // namespace zx::netsnapshot
