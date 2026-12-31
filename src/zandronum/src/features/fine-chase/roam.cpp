// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/fine-chase/roam.h"

#include <algorithm>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "actor.h"
#include "doomstat.h"
#include "info.h"
#include "m_random.h"
#include "p_local.h"
#include "features/chase-trim/chasetrim.h"
#include "features/fine-chase/computation/roam_compute.h"
#include "features/fine-chase/computation/steer_compute.h"
#include "features/fine-chase/pool.h"
#include "features/smart-chase/computation/byways_compute.h"
#include "features/smart-chase/follow.h"
#include "features/smooth-steps/smoothsteps.h"

static FRandom pr_roam("FuaRoam");

// [Doruk-Aksoy] Prints each detour and pause of the monsters that track imperfectly or flank.
CVAR(Bool, fua_dev_roam_trace, false, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)

namespace zx { namespace finechase {

namespace {

using namespace zx::smartchase;

// [Doruk-Aksoy] Cells of the shortest way a detour keeps off, those of a detour looked along for its farthest point in a straight line, and the most cells one is looked for among.
const int kWayCells = 40, kPathCells = 14;
const size_t kMostStops = 1500;
// [Doruk-Aksoy] Once those that looked for detours in a tic went over so many cells, the others wait for another.
const size_t kMostLooked = 3000;
// [Doruk-Aksoy] How many cells a wrong turn leaves the shortest way by, and one of a group: beside it in a wide hall, or by another way altogether.
const int kAstrayOff = 2, kFlankOff[4] = { 2, 5, 9, 9 };
// [Doruk-Aksoy] Nearer than this it goes for its target.
const int kLeastWay = 30;
// [Doruk-Aksoy] Wrong turns remembered, how near one is the same again, in cells, and how far its target moves, in map units, to make it a new chase.
const int kBeen = 6, kBeenCells = 6, kMovedOn = 512;

enum Detour { kNoDetour, kFlank, kAstray, kRough };
const char *const kNames[] = { "none", "flank", "astray", "rough" };

struct Roam
{
	AActor *owner = NULL;
	Detour detour = kNoDetour;
	std::vector<int> path;
	int at = 0, until = 0;
	// [Doruk-Aksoy] When it thinks of a detour again, and what limits its wrong turns.
	int next = 0, mark = INT_MAX, lastCost = 0, been[kBeen], beens = 0;
	fixed_t targetX = 0, targetY = 0;
	// [Doruk-Aksoy] The pause it is in, none with no tics, which way it looks first and what it faced.
	int pauseStart = 0, pauseTics = 0, side = 1;
	uint32_t faced = 0;
};
Pool<Roam, &Course::roam> g_roams;
int g_thought = -1;					// the last tic one of them looked for a detour
size_t g_looked = 0;				// and the cells looked at in it

int ErrorOf(const AActor *actor) { return OwnShare(actor, AMETA_FuaTrackingError, AMETA_FuaTrackingErrorMost); }

void Say(const AActor *actor, const char *what, int more)
{
	if (fua_dev_roam_trace)
		Printf("roam tic %d %s#%d %s %d at (%d, %d)\n", level.maptime, actor->GetClass()->TypeName.GetChars(), (int)actor->FuaCourse.roam, what, more, (int)(actor->x.Raw() >> 16), (int)(actor->y.Raw() >> 16));
}

void Pause(AActor *actor, Roam &roam, int error)
{
	roam.pauseStart = level.maptime;
	const FMetaTable &meta = actor->GetClass()->Meta;
	roam.pauseTics = ComputePauseTics(error, meta.GetMetaInt(AMETA_FuaLookAroundTics, -1), meta.GetMetaInt(AMETA_FuaLookAroundTicsMost, -1), (int)(pr_roam.GenRand32() >> 1));
	if (roam.pauseTics == 0)
		return;
	roam.side = (pr_roam() & 1) ? 1 : -1;
	roam.faced = actor->angle;
	Say(actor, "pauses", roam.pauseTics);
}

void Drop(AActor *actor, Roam &roam, const char *why)
{
	if (roam.detour == kNoDetour)
		return;
	Say(actor, why, roam.detour);
	roam.detour = kNoDetour;
	roam.path.clear();
	roam.next = level.maptime + 35 + pr_roam() / 2;
}

void SetOut(AActor *actor, Roam &roam, Detour detour, const std::vector<Stop> &stops, int stop)
{
	roam.detour = detour;
	roam.path = ComputePath(stops, stop);
	roam.at = 0;
	roam.until = level.maptime + ComputeTripTics((int)roam.path.size(), Sixteenths(actor->Speed) * chasetrim::StepScale(), std::max(smoothsteps::TicsAhead(actor), 1));
	Say(actor, kNames[detour], stops[(size_t)stop].cost);
}

bool Been(const Roam &roam, int cell)
{
	for (int k = 0; k < roam.beens && k < kBeen; k++)
	{
		const int dx = roam.been[k] % g_grid.w - cell % g_grid.w, dy = g_grid.RowOf(roam.been[k]) - g_grid.RowOf(cell);
		if (abs(dx) <= kBeenCells && abs(dy) <= kBeenCells)
			return true;
	}
	return false;
}

// [Doruk-Aksoy] Looks for a detour from where it stands, or pauses.
void Think(AActor *actor, const Look &look, Roam &roam)
{
	const int error = ErrorOf(actor), here = look.field.here, cell = look.cells.at[0], facing = (int)((actor->angle + ANG45 / 2) >> 29);
	const Links &links = look.group->links;
	if (here < kLeastWay || here >= kUnreached)
		return;
	if (abs(actor->target->x - roam.targetX) > kMovedOn * FRACUNIT || abs(actor->target->y - roam.targetY) > kMovedOn * FRACUNIT)
	{
		roam.mark = INT_MAX;
		roam.lastCost = roam.beens = 0;
		roam.targetX = actor->target->x;
		roam.targetY = actor->target->y;
	}
	const auto dist = [&look](int at) { return look.field.Dist(at); };
	const std::vector<int> ahead = ComputeAhead(g_grid, cell, kWayCells, facing, [&look](int at) { return look.field.Dirs(at, 0); });
	if (error > 0)
	{
		if (ComputeStrays(error, pr_roam(100), here, roam.mark, roam.lastCost))
		{
			const AstrayCost cost = ComputeAstrayCost(error);
			const std::vector<Stop> stops = ComputeByways(g_grid, links, cell, ahead, kAstrayOff, (facing + 4) & 7, cost.most, kMostStops);
			g_looked += stops.size();
			const int stop = ComputeAstray(stops, here, cost.least, cost.most, (uint32_t)pr_roam.GenRand32(), [&](int at) { return Been(roam, at) ? 0 : dist(at); });
			if (stop > 0)
			{
				roam.mark = here;
				roam.lastCost = stops[(size_t)stop].cost;
				roam.been[roam.beens++ % kBeen] = stops[(size_t)stop].cell;
				SetOut(actor, roam, kAstray, stops, stop);
				return;
			}
		}
		const int reach = ComputeRoughReach(error, here);
		if (reach >= 2 * kStraight && here <= 3 * reach)
		{
			const std::vector<Stop> stops = ComputeByways(g_grid, links, cell, {}, 0, 8, here + reach, kMostStops);
			g_looked += stops.size();
			const int stop = ComputeRough(stops, reach, (uint32_t)pr_roam.GenRand32(), dist);
			if (stop > 0)
			{
				SetOut(actor, roam, kRough, stops, stop);
				return;
			}
		}
		if (pr_roam(400) < error)
		{
			Pause(actor, roam, error);
			return;
		}
	}
	// [Doruk-Aksoy] Half the time a flanker keeps to the shortest way, or a group would all leave it.
	const int off = kFlankOff[pr_roam() & 3];
	if (!(actor->fua_flags & FUAF_FLANKS) || (int)ahead.size() <= 3 * off + 2 || (pr_roam() & 1))
		return;
	const int goal = dist(ahead.back()), more = ComputeFlankMore(here);
	const std::vector<Stop> stops = ComputeByways(g_grid, links, cell, ahead, off, 8, here - goal + more, kMostStops, dist, here + more);
	g_looked += stops.size();
	const int stop = ComputeRejoins(stops, here, goal, more, dist);
	if (stop > 0)
		SetOut(actor, roam, kFlank, stops, stop);
}

// [Doruk-Aksoy] Whether its detour goes on, and by where.
bool Follow(AActor *actor, const Look &look, Roam &roam, Led &led)
{
	if (level.maptime >= roam.until)
	{
		Drop(actor, roam, "gives up");
		return false;
	}
	const std::vector<int> &path = roam.path;
	const int found = ComputePathAt(path, roam.at, look.cells.at[0], kPathCells);
	if (found >= 0)
		roam.at = found;
	if (roam.at + 1 >= (int)path.size())
	{
		const bool pauses = roam.detour != kFlank;
		Drop(actor, roam, "is done with");
		if (pauses)
			Pause(actor, roam, ErrorOf(actor));
		return false;
	}
	led.ahead = &path[(size_t)roam.at + 1];
	led.count = (int)path.size() - roam.at - 1;
	const int next = path[(size_t)roam.at + 1], reach = ComputePathReach(g_grid, look.group->links, path, roam.at + 1, look.x, look.y, kPathCells);
	led.dir = 8;
	if (reach >= 0)
	{
		ComputeCellMiddle(g_grid, path[(size_t)reach], led.x, led.y);
		return true;
	}
	if (found >= 0)
		for (led.dir = 0; led.dir < 8; led.dir++)
			if (path[(size_t)found] + kDirY[led.dir] * g_grid.w + kDirX[led.dir] == next)
				return true;
	Drop(actor, roam, "strays from");
	return false;
}

} // namespace

int OwnShare(const AActor *actor, unsigned least, unsigned most)
{
	const FMetaTable &meta = actor->GetClass()->Meta;
	const int upTo = meta.GetMetaInt(most);
	return upTo <= 0 ? 0 : ComputeOwnShare(meta.GetMetaInt(least), upTo, SeedOf(actor) ^ least);
}

uint32_t SeedOf(const AActor *actor)
{
	return (uint32_t)(actor->SpawnPoint[0].Raw() ^ actor->SpawnPoint[1].Raw() * 31) + (uint32_t)actor->tid;
}

bool Lead(AActor *actor, const Look &look, Led &led)
{
	Roam *roam = g_roams.Of(actor);
	if (!(actor->fua_flags & FUAF_FLANKS) && ErrorOf(actor) <= 0)
	{
		if (roam != NULL)
			ForgetRoam(actor);
		return false;
	}
	if (roam == NULL && (roam = g_roams.For(actor)) == NULL)
		return false;
	if (P_CheckSight(actor, actor->target, SF_SEEPASTBLOCKEVERYTHING))
	{
		Drop(actor, *roam, "sees its target, off");
		return false;
	}
	if (roam->detour == kNoDetour)
	{
		if (g_thought != gametic)
			g_looked = 0;
		g_thought = gametic;
		if (level.maptime < roam->next || g_looked >= kMostLooked)
			return false;
		roam->next = level.maptime + 35 + pr_roam() / 2;
		Think(actor, look, *roam);
		if (roam->detour == kNoDetour)
			return false;
	}
	return Follow(actor, look, *roam, led);
}

bool Pauses(AActor *actor, uint32_t most)
{
	Roam *roam = g_roams.Of(actor);
	if (roam == NULL || roam->pauseTics == 0)
		return false;
	const int gone = level.maptime - roam->pauseStart;
	if (gone < 0 || gone >= roam->pauseTics || P_CheckSight(actor, actor->target, SF_SEEPASTBLOCKEVERYTHING))
	{
		roam->pauseTics = 0;
		actor->FuaCourse.calls = 0;
		return false;
	}
	actor->angle = ComputeTurned(actor->angle, roam->faced + (uint32_t)ComputeLookRound(gone, roam->pauseTics, roam->side), most);
	return true;
}

void EndDetour(AActor *actor)
{
	if (Roam *roam = g_roams.Of(actor))
		Drop(actor, *roam, "is turned aside from");
}

void ForgetRoam(AActor *actor) { g_roams.Forget(actor); }

void ForgetRoams()
{
	g_roams.Clear();
	g_thought = -1;
	g_looked = 0;
}

}} // namespace zx::finechase
