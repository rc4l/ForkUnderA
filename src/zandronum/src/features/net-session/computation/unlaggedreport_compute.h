// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] fua_unlagged_report's shots: on a server, where unlagged put every other player for a hitscan and where they really were; on a client, where its own shot found them, so a shot's two halves can be set side by side.

#ifndef ZX_UNLAGGEDREPORT_COMPUTE_H
#define ZX_UNLAGGEDREPORT_COMPUTE_H

#include <deque>
#include <string>
#include <vector>

namespace zx { namespace netsession {

// [rc4l] One other player at the shot: where the trace met them (rewound on a server) and where they were at the tic it ran in.
struct ShotPlayer
{
	int player = -1;
	double x = 0, y = 0, z = 0;
	double presentX = 0, presentY = 0, presentZ = 0;
	// [Kaori-Chani] The tic a server's shot put them on, a level-3 shooter's drawn one's fraction
	// with it.
	double drawnTic = 0;
	// [Kaori-Chani] On a client, whether the last frame before the shot's command showed them, and
	// where, which is what the shooter aimed at.
	bool shown = false;
	double shownX = 0, shownY = 0, shownZ = 0;
};

// [Kaori-Chani] A shootable actor with a net id near a shot's line: its id, whether it is a mirror,
// and where it stood as this side traced the shot.
struct ShotNear
{
	int id = 0;
	bool mirror = false;
	double x = 0, y = 0;
};

// [rc4l] One hitscan by a player: its number since the last reset, the shooter, the tic it ran in, the tic unlagged rewound to (the tic itself on a client), the player it hit or -1, whether this side traced it (a client only with cl_clientsidepuffs) and the network id of the actor its trace hit or -1.
struct UnlaggedShot
{
	int number = 0;
	int shooter = -1;
	int tic = 0;
	int rewindTic = 0;
	// [Kaori-Chani] The tic a server's shot put each player on whom the shooter's command didn't
	// tell apart (ShotPlayer has each one's).
	double drawnTic = 0;
	// [Kaori-Chani] How many tics before the shot's command that frame was drawn, -1 on a server,
	// and where the shot left from: the shooter's place in the server's trace, or in that frame.
	double shownBack = -1;
	bool own = false;
	double ownX = 0, ownY = 0, ownZ = 0;
	// [Kaori-Chani] Where the shooter's body stood as they fired, and where a client's own trace,
	// once it ran, left from.
	double bodyX = 0, bodyY = 0, bodyZ = 0;
	bool from = false;
	double fromX = 0, fromY = 0, fromZ = 0;
	int hitPlayer = -1;
	bool traced = false;
	int hitNetId = -1;
	std::vector<ShotPlayer> players;
	// [Kaori-Chani] The trace's angle and pitch in degrees, and the actors near its line (c44j).
	double angle = 0, pitch = 0;
	std::vector<ShotNear> near;
};

// [rc4l] The shots kept, the most recent kShotsKept, and the number the next one takes.
struct ShotLog
{
	std::deque<UnlaggedShot> shots;
	int next = 1;
	// [Kaori-Chani] The move commands that ran second in their tic on a server.
	int secondMoves = 0;
};

enum { kShotsKept = 128 };

// [Kaori-Chani] How far across a shot's line an actor is listed as near it, in map units.
enum { kShotNearReach = 64 };

// [rc4l] Numbers shot and adds it to the log, the oldest going once kShotsKept are kept.
void ComputeLogShot(ShotLog &log, UnlaggedShot shot);

// [rc4l] The latest shot as this side traced it, hitting the actor of network id hitNetId (-1 for none); nothing with no shot logged.
// [Kaori-Chani] The actors near its line go with it, as this side held them at the trace, and
// where it left from.
void ComputeNoteTrace(ShotLog &log, int hitNetId, const std::vector<ShotNear> &near,
	const double from[3]);

// [Kaori-Chani] Whether (x, y) is ahead of a shot from (ox, oy) at angleDeg, within `range` along
// its line and kShotNearReach across it, on the map's plane.
bool ComputeShotNear(double ox, double oy, double angleDeg, double range, double x, double y);

std::string ComputeShotJson(const UnlaggedShot &shot);

// [rc4l] The report fua_unlagged_report prints: the role and every shot kept.
std::string ComputeShotLogJson(const ShotLog &log, const char *role);

}} // namespace zx::netsession

#endif // ZX_UNLAGGEDREPORT_COMPUTE_H
