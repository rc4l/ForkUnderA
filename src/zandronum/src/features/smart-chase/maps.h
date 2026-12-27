// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The flow maps as this feature's own files share them: smartchase.cpp builds them, follow.cpp turns monsters by them and tools.cpp judges them.
#ifndef ZX_SMARTCHASE_MAPS_H
#define ZX_SMARTCHASE_MAPS_H

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "actor.h"
#include "c_cvars.h"
#include "r_defs.h"
#include "features/smart-chase/computation/areas_compute.h"
#include "features/smart-chase/computation/flood_compute.h"
#include "features/smart-chase/computation/follow_compute.h"
#include "features/smart-chase/computation/stories_compute.h"
#include "features/smart-chase/computation/walklinks_compute.h"

EXTERN_CVAR(Int, sv_fua_smartchase)
EXTERN_CVAR(Bool, fua_dev_smartchase)
EXTERN_CVAR(Bool, fua_dev_smartchase_times)

namespace zx { namespace smartchase {

// [Doruk-Aksoy] A near map's reach, some 4000 units, for rows of 256 cells.
const int kNearCells = 127;

// [Doruk-Aksoy] Where a map was spread from and over which links, so the same one is not built twice.
struct Spread : Distances
{
	std::vector<int> sources;
	int links = -1;		// g_linksRead then
	int age = 0;		// refreshes since
};

struct NearMap : Spread
{
	std::unique_ptr<const CellWindow> window;	// NULL while there is no map
	bool Knows(int cell) const
	{
		const int node = window ? window->NodeOf(cell) : -1;
		return node >= 0 && Final(node);
	}
};

// [Doruk-Aksoy] One player's maps: the ground around it spread at every refresh, and all of the window now and then for those further off.
struct PlayerMaps { NearMap close, wide; };

// [Doruk-Aksoy] What a line is to a walker, and the floors on its sides when it is a step.
struct LineState
{
	enum Kind { OPEN, WALL, STEP } kind;
	int32_t low, high;
	bool operator!=(const LineState &other) const { return kind != other.kind || low != other.low || high != other.high; }
};

struct Group
{
	std::vector<LineState> lines;	// by layer and line
	Links links;
	Pockets pockets;
	Areas areas;
	NodeUse use, useFar;			// by cell, of the monsters with a way to their target and of those no near map serves
	Spread far;						// empty while nobody needs it
	std::vector<PlayerMaps> nears;	// by player
	unsigned entered = 0;			// goes up when a player comes to another area
	// [Doruk-Aksoy] Another number whenever a monster that had no way may have one.
	unsigned Openings() const { return entered + areas.Joined(); }
};

// [Doruk-Aksoy] What the last look said of the chase call under way.
enum ChaseKind { kChaseOther, kChaseNoRoute, kChaseStraight, kChaseRoute, kChaseHeld, kChaseKinds };

struct Stats
{
	int64_t tics, settled, refreshes, refreshTics, tasks, skipped, mostTics;
	// [Doruk-Aksoy] Maps still good as they were, and how many of each kind were spread over how many cells: the level's, wide and close ones.
	int64_t kept, built[3], cells[3];
	int64_t tickNs, tickMostNs, rereadNs, rereadMostNs, rereads, areaNs, areaMostNs, startNs, startMostNs, seedNs, seedMostNs;
	int64_t choices, tooBig, noCell, noRoute, apart, spared, routes, nearRoutes, detours, turned45, turned90;
	int64_t walks, walkOk, walkTight, walkMissed;
	int64_t asks, askNs, turns, leftAlone, straight, followed, refused, dropped, legs, legTurns, legRefused, aims, aimSteps;
	// [Doruk-Aksoy] The crowd: chase calls spent waiting or giving way, monsters asked to give way, and the steps they gave.
	int64_t held, asked, yields, yieldRefused;
	// [Doruk-Aksoy] By kind of chase call: how many, how many of them could fire, and the time their movement took.
	int64_t calls[kChaseKinds], ready[kChaseKinds], callNs[kChaseKinds];
};

extern Grid g_grid;
extern Group g_groups[kGroups];
extern bool g_built, g_refused;
extern bool g_wanted;		// a follower asked before there were maps
extern Stats g_stats;
extern ChaseKind g_chase;
extern int g_mapsDone;		// refreshes finished, so a waiting monster looks again only at a new map
extern int g_linksRead;		// goes up with every change of what the maps are spread over

#ifdef FUA_DIAGNOSTICS
inline int64_t NowNs()
{
	return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
#else
inline int64_t NowNs() { return 0; }
#endif
// [Doruk-Aksoy] The same for what runs once a monster, 0 unless asked for, since reading the clock costs as much as a look.
inline int64_t CallNs() { return fua_dev_smartchase_times ? NowNs() : 0; }

// [Doruk-Aksoy] A chase call's movement begins, timed until its NoteWalk.
#ifdef FUA_DIAGNOSTICS
void NoteCall(const AActor *actor);
#else
inline void NoteCall(const AActor *) {}
#endif

// [Doruk-Aksoy] Raw 16.16 to sixteenths of a unit.
inline int64_t Sixteenths(fixed_t v) { return (int64_t)v.Raw() >> 12; }
inline fixed_t FromSixteenths(int64_t v) { return fixed_t::FromRaw(v << 12); }

inline int GroupOf(const AActor *actor) { return ComputeSizeGroup(actor->radius.Raw(), actor->height.Raw()); }
inline int NodeAt(const Group &group, int cell) { return ComputePocketNode(g_grid, group.pockets, cell); }
// [Doruk-Aksoy] The cells an actor stands for among a size's links, one on each layer that shows where it is.
struct Cells
{
	int count = 0;
	int at[kMaxLayers];
};
Cells CellsOf(const Group &group, const AActor *actor);
// [Doruk-Aksoy] Where a player stands for one size, with the area of each cell, worked out once a tic for everyone after it.
struct Target
{
	const AActor *actor = NULL;
	fixed_t x = 0, y = 0, z = 0;
	int tic = -1;
	Cells cells;
	int32_t areas[kMaxLayers];
};
const Target &TargetOf(const Group &group, const AActor *actor);
// [Doruk-Aksoy] The first of them, or -1.
inline int CellOf(const Group &group, const AActor *actor)
{
	const Cells cells = CellsOf(group, actor);
	return cells.count > 0 ? cells.at[0] : -1;
}

// [Doruk-Aksoy] The distances that serve one cell: its target's near map where that reaches it, else the level's, else none.
struct Field
{
	const Group *group;
	const NearMap *near;
	int here;		// the cell's own distance, kUnreached without a route
	int Dist(int cell) const;
	unsigned Dirs(int cell, int slack) const;
	// [Doruk-Aksoy] Of two cells' fields the one to go by: the fresher kind of map, and within one the nearer cell.
	bool Before(const Field &other) const;
	int kind;		// 2 close, 1 wide, 0 the level's
};
Field FieldAt(const Group &group, int cell, int player);

// [Doruk-Aksoy] crowd.cpp's memory of who waits goes with the level.
void ForgetCrowd();

// [Doruk-Aksoy] world.cpp, the level as a walker finds it: doors, 3D floors by layer, and lifts.
void ReadWorld();
void ForgetWorld();
LineState StateOf(const line_t &line, const SizeGroup &size, int layer);
// [Doruk-Aksoy] A sector's ceiling, or where it goes when it is a door monsters open.
fixed_t CeilingAt(const sector_t *sector, fixed_t x, fixed_t y);
// [Doruk-Aksoy] The floor a layer shows of the sector there.
fixed_t FloorAt(int layer, fixed_t x, fixed_t y);
// [Doruk-Aksoy] The layers that show where an actor is, a bit each.
unsigned LayersOf(const AActor *actor);
// [Doruk-Aksoy] Whether a lift began or stopped running in the sector since it was last asked, its cells marked to match.
bool LiftChanged(int sector);
// [Doruk-Aksoy] Every polyobject's lines with two sides, which are read by where they are.
const std::vector<int> &PolyLines();
// [Doruk-Aksoy] The sectors whose lifts ran when last asked.
const std::vector<int> &RunningLifts();
// [Doruk-Aksoy] Reads again what moved since the last call.
void RereadWorld();
// [Doruk-Aksoy] One size's links and pockets read in full from the level as it stands.
void ReadWhole(int g, Links &links, Pockets &pockets);

}} // namespace zx::smartchase

#endif // ZX_SMARTCHASE_MAPS_H
