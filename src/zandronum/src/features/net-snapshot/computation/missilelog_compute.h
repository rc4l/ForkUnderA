// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: missilelog_compute.h
//
// Description: What fua_missile_report keeps of the players' missiles, for a lane to
// set a server's flight beside what the shooter's screen showed and what every
// client drew. Pure: missilelog.cpp reads the game.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_MISSILELOG_COMPUTE_H__
#define __SNAP_MISSILELOG_COMPUTE_H__

#include <map>
#include <string>
#include <vector>

namespace zx { namespace netsnapshot {

// [Kaori-Chani] The most missiles, tics and commands kept from a reset, and the places of each
// missile from its first, which cover a client's slide from the muzzle and a flight past a target.
static const unsigned int SNAP_MISSILES_KEPT = 256;
static const unsigned int SNAP_MISSILE_TICS = 1400;
static const unsigned int SNAP_MISSILE_PLACES = 24;

// [Kaori-Chani] A place in map units on a tic, a drawn one's with its fraction.
struct SnapMissileAt
{
	double tic = 0;
	double at[3] = { 0, 0, 0 };
};

// [Kaori-Chani] A server's missile: who fired it, by which of their commands and in which tic, its
// muzzle and velocity, the tic each other player was drawn on by its shooter, its places as the
// tics after began, and where it ended and at which player (-1 for none).
struct SnapMissileShot
{
	int shooter = -1;
	int id = 0;
	int command = 0;
	int tic = 0;
	std::string name;
	double radius = 0;
	double start[3] = { 0, 0, 0 };
	double vel[3] = { 0, 0, 0 };
	std::map<int, double> drawn;
	std::vector<SnapMissileAt> places;
	bool ended = false;
	int hit = -1;
	SnapMissileAt end;
};

// [Kaori-Chani] A mirror as a frame has it: its net id and class, and the actor itself by its
// serial, 0 till its first frame is copied, and by its body, compared and never read.
struct SnapMissileMirror
{
	int id = 0;
	std::string name;
	unsigned int serial = 0;
	const void* body = nullptr;
};

// [Kaori-Chani] A client's mirror of a missile: its first frame's tic and drawn place, each tic's
// end, the last alive and the first dead, and the drawn place furthest from the first.
struct SnapMissileDrawn
{
	SnapMissileMirror mirror;
	int first = 0;
	int last = 0;
	double from[3] = { 0, 0, 0 };
	std::vector<SnapMissileAt> places;
	bool alive = false;
	SnapMissileAt lastAlive;
	bool dead = false;
	SnapMissileAt firstDead;
	SnapMissileAt furthest;
};

// [Kaori-Chani] A client's command: its tic, how many tics before it the last frame was drawn, and
// where that frame showed each player.
struct SnapMissileCommand
{
	int tic = 0;
	double back = 0;
	std::map<int, std::vector<double> > shown;
};

struct SnapMissileLog
{
	std::vector<SnapMissileShot> shots;
	// [Kaori-Chani] The missiles whose command told of a tic further back than the server allows.
	int cutShort = 0;
	// [Kaori-Chani] Each tic's players as it began.
	std::vector<std::pair<int, std::map<int, std::vector<double> > > > tics;
	std::vector<SnapMissileDrawn> drawn;
	std::vector<SnapMissileCommand> commands;
};

// [Kaori-Chani] Adds a shot, and whether there was room.
bool ComputeMissileFired(SnapMissileLog& log, const SnapMissileShot& shot);

// [Kaori-Chani] A flying missile's place as a tic began, up to SNAP_MISSILE_PLACES of them.
void ComputeMissileFlew(SnapMissileShot& shot, const SnapMissileAt& place);

// [Kaori-Chani] The end of the newest shot of net id `id` still flying, at a player or none.
void ComputeMissileEnded(SnapMissileLog& log, int id, int hit, const SnapMissileAt& end);

// [Kaori-Chani] A mirror as a frame of client tic `tic` drew it, at `from`, on its way to the tic's
// end at `place`, a later frame's in place of an earlier's; another actor is another mirror.
void ComputeMissileDrawn(SnapMissileLog& log, const SnapMissileMirror& mirror, int tic,
	const double from[3], const SnapMissileAt& place, bool alive);

// [Kaori-Chani] The report's parts as JSON: a server's shots and its players' places, or only
// one's, a client's mirrors and commands.
std::string ComputeMissileShotsJson(const SnapMissileLog& log);
std::string ComputeMissileTicsJson(const SnapMissileLog& log, int only = -1);
std::string ComputeMissileDrawnJson(const SnapMissileLog& log);
std::string ComputeMissileCommandsJson(const SnapMissileLog& log);

}} // namespace zx::netsnapshot

#endif // __SNAP_MISSILELOG_COMPUTE_H__
