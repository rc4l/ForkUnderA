// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/net-session/unlaggedreport.h"
#include "features/net-session/computation/unlaggedreport_compute.h"

#include "actor.h"
#include "c_dispatch.h"
#include "d_player.h"
#include "doomstat.h"
#include "dthinker.h"
#include "m_fixed.h"
#include "network.h"
#include "statnums.h"
#include "unlagged.h"
#include "features/net-session/netrole.h"

namespace zx { namespace netsession {

namespace {

ShotLog g_log;
// [Kaori-Chani] Whether a reset has armed the log, so shots list the actors near their line.
bool g_armed = false;

// [rc4l] Every other player in the game where the shot found them, and where they were at its tic once restored.
// [Kaori-Chani] And the angle and pitch it fired at, and the tic a server put each one on;
// `drawn`, a client's, gives each one's actor.
UnlaggedShot ShotBy(AActor *shooter, bool rewound, angle_t angle, int pitch,
	AActor *(*drawn)(int), bool (*shown)(int, fixed_t[3], fixed_t &) = NULL)
{
	UnlaggedShot s;
	s.angle = ANGLE2DBL(angle);
	s.pitch = ANGLE2DBL(pitch);
	s.shooter = (int)(shooter->player - players);
	s.tic = gametic;
	s.rewindTic = rewound ? UNLAGGED_Gametic(shooter->player) : gametic;
	const auto drawnOn = [&](int other)
	{
		const int tic = rewound ? UNLAGGED_DrawnTic(shooter->player, other) : -1;
		return (tic >= 0) ? tic / 16.0 : s.rewindTic;
	};
	s.drawnTic = drawnOn(-1);
	fixed_t own[3] = { shooter->x, shooter->y, shooter->z }, ownBack;
	s.own = (shown == NULL) || shown(s.shooter, own, ownBack);
	s.ownX = FIXED2DBL(own[0]);
	s.ownY = FIXED2DBL(own[1]);
	s.ownZ = FIXED2DBL(own[2]);
	s.bodyX = FIXED2DBL(rewound ? shooter->player->restorePos[0] : shooter->x);
	s.bodyY = FIXED2DBL(rewound ? shooter->player->restorePos[1] : shooter->y);
	s.bodyZ = FIXED2DBL(rewound ? shooter->player->restorePos[2] : shooter->z);
	for (int i = 0; i < MAXPLAYERS; i++)
	{
		if (!playeringame[i] || i == s.shooter || players[i].mo == NULL || players[i].bSpectating) continue;
		const AActor *mo = (drawn != NULL) ? drawn(i) : players[i].mo;
		if (mo == NULL) continue;
		ShotPlayer p;
		p.player = i;
		p.x = FIXED2DBL(mo->x);
		p.y = FIXED2DBL(mo->y);
		p.z = FIXED2DBL(mo->z);
		p.presentX = rewound ? FIXED2DBL(players[i].restorePos[0]) : p.x;
		p.presentY = rewound ? FIXED2DBL(players[i].restorePos[1]) : p.y;
		p.presentZ = rewound ? FIXED2DBL(players[i].restorePos[2]) : p.z;
		p.drawnTic = drawnOn(i);
		fixed_t at[3], back;
		p.shown = (shown != NULL) && shown(i, at, back);
		if (p.shown)
		{
			p.shownX = FIXED2DBL(at[0]);
			p.shownY = FIXED2DBL(at[1]);
			p.shownZ = FIXED2DBL(at[2]);
			s.shownBack = FIXED2DBL(back);
		}
		s.players.push_back(p);
	}
	return s;
}

// [Kaori-Chani] The NetID, a server's id for any actor.
unsigned int OwnNetID(const AActor *pActor)
{
	return pActor->NetID;
}

// [Kaori-Chani] Each shootable actor `idOf` gives an id within reach of the shot's line, where it
// is now; only once a reset has armed the log, as it walks every actor.
std::vector<ShotNear> NearShot(const AActor *shooter, angle_t angle, fixed_t range,
	unsigned int (*idOf)(const AActor *))
{
	std::vector<ShotNear> near;
	if (g_armed == false)
		return near;
	const double ox = FIXED2DBL(shooter->x), oy = FIXED2DBL(shooter->y);
	// [Kaori-Chani] The thinking lists, then STAT_INFO, where a client parks its mirrors, which the
	// walk of every list leaves out, as it starts at STAT_FIRST_THINKING (c44l).
	const int stats[2] = { MAX_STATNUM + 1, STAT_INFO };
	for (int s = 0; s < 2; ++s)
	{
		TThinkerIterator<AActor> it(stats[s]);
		for (AActor *a = it.Next(); a != NULL; a = it.Next())
		{
			if ((a == shooter) || ((a->flags & MF_SHOOTABLE) == 0) || (idOf(a) == 0))
				continue;
			ShotNear n;
			n.id = (int)idOf(a);
			n.mirror = ((a->NetworkFlags & NETFL_MIRROR) != 0);
			n.x = FIXED2DBL(a->x);
			n.y = FIXED2DBL(a->y);
			if (ComputeShotNear(ox, oy, ANGLE2DBL(angle), FIXED2DBL(range), n.x, n.y))
				near.push_back(n);
		}
	}
	return near;
}

}

void NoteServerShot(AActor *shooter, AActor *hit, angle_t angle, int pitch, fixed_t range)
{
	if (!zx::net::IsServer() || shooter == NULL || shooter->player == NULL) return;
	UnlaggedShot s = ShotBy(shooter, UNLAGGED_IsReconciled(), angle, pitch, NULL);
	s.near = NearShot(shooter, angle, range, OwnNetID);
	s.hitPlayer = (hit != NULL && hit->player != NULL) ? (int)(hit->player - players) : -1;
	s.traced = true;
	s.hitNetId = hit != NULL ? (int)hit->NetID : -1;
	ComputeLogShot(g_log, s);
}

void NoteClientTrace(AActor *shooter, int hitNetId, angle_t angle, fixed_t range,
	unsigned int (*idOf)(const AActor *))
{
	if (!zx::net::IsClient() || shooter == NULL || shooter->player == NULL || shooter->player != &players[consoleplayer]) return;
	const double from[3] = { FIXED2DBL(shooter->x), FIXED2DBL(shooter->y), FIXED2DBL(shooter->z) };
	ComputeNoteTrace(g_log, hitNetId, NearShot(shooter, angle, range, idOf), from);
}

void NoteClientShot(AActor *shooter, angle_t angle, int pitch, AActor *(*drawn)(int),
	bool (*shown)(int, fixed_t[3], fixed_t &))
{
	if (!zx::net::IsClient() || shooter == NULL || shooter->player == NULL || shooter->player != &players[consoleplayer]) return;
	ComputeLogShot(g_log, ShotBy(shooter, false, angle, pitch, drawn, shown));
}

void NoteSecondMove()
{
	++g_log.secondMoves;
}

}} // namespace zx::netsession

// [rc4l] The shots kept as JSON, the server's rewound and the client's own; `reset` empties them and starts the numbering over.
DEV_MODE_CCMD(fua_unlagged_report)
{
	if (argv.argc() > 1 && stricmp(argv[1], "reset") == 0)
	{
		zx::netsession::g_log = zx::netsession::ShotLog();
		// [Kaori-Chani] From now on, shots list the actors near their line.
		zx::netsession::g_armed = true;
		Printf("[unlagged] report reset\n");
		return;
	}
	const char *role = zx::net::IsServer() ? "server" : zx::net::IsClient() ? "client" : "single";
	Printf("%s\n", zx::netsession::ComputeShotLogJson(zx::netsession::g_log, role).c_str());
}
