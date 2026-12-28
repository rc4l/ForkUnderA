// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: missilelog.cpp
//
// Description: fua_missile_report's hooks and command (missilelog.h).
//
//-----------------------------------------------------------------------------

#include "actor.h"
#include "c_dispatch.h"
#include "d_player.h"
#include "doomstat.h"
#include "network.h"
#include "sv_main.h"
#include "unlagged.h"
#include "features/net-snapshot/computation/missilelog_compute.h"
#include "features/net-snapshot/ghostactor.h"	// ShownAtCommand
#include "features/net-snapshot/missilelog.h"

namespace zx { namespace netsnapshot {

static SnapMissileLog g_log;
static bool g_bOn = false;
// [Kaori-Chani] Each kept shot's body, compared and never read, as its id may be another's by now.
static std::vector<const AActor*> g_bodies;

bool MissileLogOn()
{
	return g_bOn;
}

static SnapMissileAt log_Place(const AActor* pActor, double tic)
{
	SnapMissileAt p;
	p.tic = tic;
	p.at[0] = FIXED2DBL(pActor->x);
	p.at[1] = FIXED2DBL(pActor->y);
	p.at[2] = FIXED2DBL(pActor->z);
	return p;
}

// [Kaori-Chani] Whether player `p` stands in the game, not watching it.
static bool log_Plays(int p)
{
	return playeringame[p] && (players[p].mo != NULL) && (players[p].bSpectating == false);
}

void NoteMissileFired(AActor* pMissile)
{
	const AActor* const pOwner = pMissile->target;
	if ((g_bOn == false) || (NETWORK_GetState() != NETSTATE_SERVER) || (pOwner == NULL)
		|| (pOwner->player == NULL))
		return;
	SnapMissileShot s;
	s.shooter = (int)(pOwner->player - players);
	s.id = pMissile->NetID;
	s.command = (int)SERVER_GetClient(s.shooter)->ulClientGameTic;
	s.tic = gametic;
	s.name = pMissile->GetClass()->TypeName.GetChars();
	s.radius = FIXED2DBL(pMissile->radius);
	const SnapMissileAt at = log_Place(pMissile, gametic);
	for (int a = 0; a < 3; ++a)
		s.start[a] = at.at[a];
	s.vel[0] = FIXED2DBL(pMissile->velx);
	s.vel[1] = FIXED2DBL(pMissile->vely);
	s.vel[2] = FIXED2DBL(pMissile->velz);
	for (int p = 0; p < MAXPLAYERS; ++p)
	{
		if ((p == s.shooter) || (log_Plays(p) == false))
			continue;
		const int tic = UNLAGGED_DrawnTic(pOwner->player, p);
		s.drawn[p] = (tic >= 0) ? tic / 16.0 : UNLAGGED_Gametic(pOwner->player);
	}
	if (ComputeMissileFired(g_log, s))
		g_bodies.push_back(pMissile);
}

void NoteMissileCut()
{
	if (g_bOn)
		++g_log.cutShort;
}

void NoteMissileEnded(AActor* pMissile, const AActor* pHit)
{
	if ((g_bOn == false) || (NETWORK_GetState() != NETSTATE_SERVER))
		return;
	const int hit = ((pHit != NULL) && (pHit->player != NULL))
		? (int)(pHit->player - players) : -1;
	ComputeMissileEnded(g_log, pMissile->NetID, hit, log_Place(pMissile, gametic));
}

void NoteMissileTic()
{
	if (g_bOn == false)
		return;
	// [Kaori-Chani] A list of tics already full still leaves the missiles' own places to keep.
	const bool bKeeps = g_log.tics.size() < SNAP_MISSILE_TICS;
	std::map<int, std::vector<double> > at;
	for (int p = 0; bKeeps && (p < MAXPLAYERS); ++p)
	{
		if (log_Plays(p) == false)
			continue;
		const SnapMissileAt place = log_Place(players[p].mo, gametic);
		at[p] = std::vector<double>(place.at, place.at + 3);
	}
	if (bKeeps)
		g_log.tics.push_back(std::make_pair(gametic, at));
	for (size_t k = 0; k < g_log.shots.size(); ++k)
	{
		SnapMissileShot& s = g_log.shots[k];
		if (s.ended || (s.places.size() >= SNAP_MISSILE_PLACES))
			continue;
		const AActor* const pBody = g_ActorNetIDList.findPointerByID((unsigned short)s.id);
		if ((pBody != NULL) && (pBody == g_bodies[k]) && ((pBody->flags & MF_MISSILE) != 0))
			ComputeMissileFlew(s, log_Place(pBody, gametic));
	}
}

void NoteMissileCommand()
{
	if ((g_bOn == false) || (g_log.commands.size() >= SNAP_MISSILE_TICS))
		return;
	SnapMissileCommand c;
	c.tic = gametic;
	for (int p = 0; p < MAXPLAYERS; ++p)
	{
		fixed_t at[3], back;
		if (ShownAtCommand(p, at, back) == false)
			continue;
		std::vector<double>& to = c.shown[p];
		for (int a = 0; a < 3; ++a)
			to.push_back(FIXED2DBL(at[a]));
		c.back = FIXED2DBL(back);
	}
	g_log.commands.push_back(c);
}

void NoteMissileDrawn(unsigned int id, const AActor* pMirror, double tic, double frac)
{
	if ((pMirror->GetDefault()->flags & MF_MISSILE) == 0)
		return;
	const SnapMissileAt end = log_Place(pMirror, tic);
	double from[3] = { FIXED2DBL(pMirror->PrevX), FIXED2DBL(pMirror->PrevY),
		FIXED2DBL(pMirror->PrevZ) };
	for (int a = 0; a < 3; ++a)
		from[a] += (end.at[a] - from[a]) * frac;
	SnapMissileMirror mirror;
	mirror.id = (int)id;
	mirror.name = pMirror->GetClass()->TypeName.GetChars();
	mirror.serial = pMirror->rcSerial;
	mirror.body = pMirror;
	ComputeMissileDrawn(g_log, mirror, gametic, from, end, (pMirror->flags & MF_MISSILE) != 0);
}

// [Kaori-Chani] The log started over.
static void log_Reset()
{
	g_log = SnapMissileLog();
	g_bodies.clear();
	g_bOn = true;
}

}} // namespace zx::netsnapshot

// [Kaori-Chani] A part of the log as JSON, the tics' of one player if given, or `reset`, which
// starts it over.
DEV_MODE_CCMD(fua_missile_report)
{
	using namespace zx::netsnapshot;
	const char* const what = (argv.argc() > 1) ? argv[1] : "shots";
	if (stricmp(what, "reset") == 0)
	{
		log_Reset();
		Printf("[missiles] report reset\n");
	}
	else if (stricmp(what, "tics") == 0)
	{
		const int only = (argv.argc() > 2) ? atoi(argv[2]) : -1;
		Printf("%s\n", ComputeMissileTicsJson(g_log, only).c_str());
	}
	else if (stricmp(what, "drawn") == 0)
		Printf("%s\n", ComputeMissileDrawnJson(g_log).c_str());
	else if (stricmp(what, "commands") == 0)
		Printf("%s\n", ComputeMissileCommandsJson(g_log).c_str());
	else
		Printf("%s\n", ComputeMissileShotsJson(g_log).c_str());
}
