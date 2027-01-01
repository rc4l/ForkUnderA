// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_PLAYAREA_COMPUTE_H
#define ZX_PLAYAREA_COMPUTE_H

#include <vector>

namespace zx { namespace levelgeometry {

// [Doruk-Aksoy] How a sector relates to where players start, SI_INPLAY's FUA_PLAY_ in ACS.
enum PlayState
{
	kPlayNone,		// no chain of sectors or teleporters from a start leads there
	kPlayJoined,	// one does, but only past a blocking line or a gap too low for a player
	kPlayReached,	// a player gets there, climbing no more than SI_CLIMB at once
};

// [Doruk-Aksoy] The room a player needs to pass a line, and the step fua_SectorInPlay allows when left out: a jump's 36 and a stair's 24.
const double kPlayerHeight = 56;
const double kPlayerClimb = 60;

// [Doruk-Aksoy] Both sectors' floors and ceilings at one point of the line between them.
struct Heights
{
	double fromFloor, fromCeiling, toFloor, toCeiling;
};

// [Doruk-Aksoy] A two-sided line as the map starts; a line that can open or a sector that can move is taken to let players by sooner or later.
struct CrossingFacts
{
	bool blocks;
	bool canUnblock;
	bool moves;
	std::vector<Heights> at;
};

struct Step
{
	bool passable;
	double climb;
};
Step ComputeStep(const CrossingFacts &facts);

// [Doruk-Aksoy] One way from a sector to the next.
struct PlayEdge
{
	int from, to;
	Step step;
};

struct PlayArea
{
	int state;
	double climb;
};

// [Doruk-Aksoy] Every sector's state from the starts' sectors, its climb the tallest step of the way there whose tallest step is lowest.
std::vector<PlayArea> ComputePlayArea(int sectors, const std::vector<PlayEdge> &edges, const std::vector<int> &starts);

// [Doruk-Aksoy] Whether a sector counts as playable for something that climbs at most `climb` at once.
bool ComputeInPlay(const PlayArea &area, double climb);

// [Doruk-Aksoy] The line specials that move a player elsewhere, at their numbers.
enum TeleportSpecial
{
	kTeleport = 70,
	kTeleportNoFog = 71,
	kTeleportNoStop = 154,
	kTeleportLine = 215,
};

// [Doruk-Aksoy] Where a line special takes a player: a teleport destination's tid, its sector's tag or another line's id, 0 for each not named.
struct Teleport
{
	bool teleports;
	int tid, tag, lineId;
};
Teleport ComputeTeleport(int special, const int *args);

// [Doruk-Aksoy] Whether a line special moves a floor or ceiling, its first argument the sectors' tag.
bool ComputeIsMover(int special);

// [Doruk-Aksoy] Whether a line's special may move the sector behind it: one a player sets off with no tag, which names that sector.
bool ComputeMovesBack(int special, int arg0, bool byPlayer);

}} // namespace zx::levelgeometry

#endif
