// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/smart-chase/smartchase.h"

#ifdef FUA_DIAGNOSTICS

#include <algorithm>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <vector>

#include "actor.h"
#include "c_dispatch.h"
#include "d_player.h"
#include "doomstat.h"
#include "info.h"
#include "p_local.h"
#include "r_state.h"
#include "features/smart-chase/maps.h"

namespace zx { namespace smartchase {

namespace {
int64_t g_callStart = 0;
bool g_callReady = false;
}

void NoteCall(const AActor *actor)
{
	g_callStart = CallNs();
	g_callReady = actor->movecount == 0;
	g_chase = kChaseOther;
}

void NoteWalk(AActor *actor, fixed_t oldx, fixed_t oldy)
{
	if (g_callStart != 0)
	{
		g_stats.calls[g_chase]++;
		g_stats.ready[g_chase] += g_callReady;
		g_stats.callNs[g_chase] += NowNs() - g_callStart;
		g_callStart = 0;
	}
	if (!fua_dev_smartchase_times || !g_built || g_refused || (oldx == actor->x && oldy == actor->y))
		return;
	const int g = GroupOf(actor);
	if (g < 0 || g_groups[g].reading != kRead)
		return;
	const Links &links = g_groups[g].links;
	int from = ComputeCellAt(g_grid, Sixteenths(oldx), Sixteenths(oldy)), to = ComputeCellAt(g_grid, Sixteenths(actor->x), Sixteenths(actor->y));
	// [Doruk-Aksoy] A step longer than a cell is a teleport.
	if (from < 0 || to < 0 || from == to || abs(actor->x - oldx) > 32 * FRACUNIT || abs(actor->y - oldy) > 32 * FRACUNIT)
		return;
	g_stats.walks++;
	bool tight = false, linked = false;
	for (int layer = 0; layer < g_grid.layers; layer++, from += g_grid.PerLayer(), to += g_grid.PerLayer())
	{
		tight |= layer == 0 && (links.dirs[(size_t)from] == 0 || links.dirs[(size_t)to] == 0);
		linked |= ComputeStepLinked(g_grid, links, from, to);
	}
	(linked ? g_stats.walkOk : tight ? g_stats.walkTight : g_stats.walkMissed)++;
}

namespace {

// [Doruk-Aksoy] A stand-in of each size walked along the maps' routes with the engine's own position check, meeting walls and heights but no actors.
struct Walker
{
	AActor *mo;
	fixed_t height;		// the actor itself has none, since the check refuses a door before the headroom it opens to is known
	char why[200];		// what refused the last place

	bool Stands(int64_t x, int64_t y, fixed_t &floor, bool first)
	{
		FCheckPosition tm;
		const fixed_t was = floor;
		if (StandsAt(mo, x, y, height, floor, first, tm))
			return true;
		if (!P_CheckPosition(mo, FromSixteenths(x), FromSixteenths(y), tm))
		{
			const line_t *line = mo->BlockingLine;
			int n = snprintf(why, sizeof why, "at (%d, %d) blocked by %s ", (int)(x / kUnit), (int)(y / kUnit), mo->BlockingMobj != NULL ? mo->BlockingMobj->GetClass()->TypeName.GetChars() : "no thing");
			if (line != NULL)
				snprintf(why + n, sizeof why - n, "line %d (%d, %d) to (%d, %d) flags %x %s", (int)(line - lines), (int)(line->v1->x.Raw() >> 16), (int)(line->v1->y.Raw() >> 16), (int)(line->v2->x.Raw() >> 16), (int)(line->v2->y.Raw() >> 16),
					line->flags, line->backsector != NULL ? "two-sided" : "one-sided");
			return false;
		}
		snprintf(why, sizeof why, "floor %d (from %d) drop %d ceiling %d at (%d, %d)", (int)(tm.floorz.Raw() >> 16), (int)(was.Raw() >> 16), (int)(tm.dropoffz.Raw() >> 16), (int)(tm.ceilingz.Raw() >> 16), (int)(x / kUnit), (int)(y / kUnit));
		return false;
	}
	bool Line(int64_t &x, int64_t &y, int64_t tox, int64_t toy, fixed_t &floor)
	{
		const int64_t dx = tox - x, dy = toy - y;
		const int steps = (int)(std::max(std::abs(dx), std::abs(dy)) / (8 * kUnit)) + 1;
		fixed_t at = floor;
		for (int k = 1; k <= steps; k++)
			if (!Stands(x + dx * k / steps, y + dy * k / steps, at, false))
				return false;
		x = tox;
		y = toy;
		floor = at;
		return true;
	}
	// [Doruk-Aksoy] Straight there, or first along one axis, as a monster lining up would.
	bool Go(int64_t &x, int64_t &y, int64_t tox, int64_t toy, fixed_t &floor)
	{
		if (Line(x, y, tox, toy, floor))
			return true;
		for (int way = 0; way < 2; way++)
		{
			int64_t ax = x, ay = y;
			fixed_t at = floor;
			if (Line(ax, ay, way ? tox : x, way ? y : toy, at) && Line(ax, ay, tox, toy, at))
			{
				x = ax;
				y = ay;
				floor = at;
				return true;
			}
		}
		return false;
	}
};

} // namespace

// [Doruk-Aksoy] Walks monsters along their routes to the players, or with spots to that many monsters' own places whoever is awake, and says how many steps the engine would refuse.
static void WalkRoutes(int most, int spots)
{
	static const char *const kinds[kGroups] = { "Demon", "Fatso", "Arachnotron", "Cyberdemon", "SpiderMastermind", "Cacodemon" };
	RereadWorld();
	uint32_t seed = 777;
	for (int g = 0; g < kGroups; g++)
	{
		Group &group = g_groups[g];
		const PClass *kind = PClass::FindClass(kinds[g]);
		if (group.reading != kRead || (group.far.dist.empty() && spots == 0) || kind == NULL)
			continue;
		std::vector<AActor *> monsters;
		TThinkerIterator<AActor> it;
		while (AActor *actor = it.Next())
			if ((actor->flags3 & MF3_ISMONSTER) && actor->health > 0 && (spots > 0 || (actor->target != NULL && actor->target->player != NULL)) && GroupOf(actor) == g)
				monsters.push_back(actor);
		if (monsters.empty())
			continue;
		Walker walker;
		walker.mo = Spawn(kind, monsters[0]->x, monsters[0]->y, monsters[0]->z, NO_REPLACE);
		walker.mo->ClearCounters();
		walker.mo->flags &= ~(MF_SOLID | MF_SHOOTABLE);
		walker.mo->flags2 = (walker.mo->flags2 | MF2_THRUACTORS) & ~(MF2_PUSHWALL | MF2_MCROSS);
		walker.mo->radius = kSizeGroups[g].radius * FRACUNIT;
		walker.height = kSizeGroups[g].height * FRACUNIT;
		walker.mo->height = 0;
		int routes = 0, asked = 0, linked = 0, arrived = 0, noStart = 0, steps = 0, refused = 0, shown = 0;
		const size_t stride = std::max<size_t>(1, monsters.size() / (size_t)std::max(1, most));
		for (int spot = 0; spot < std::max(1, spots); spot++)
		{
			if (spots > 0)
			{
				seed = seed * 1664525u + 1013904223u;
				const int goal = CellOf(group, monsters[(seed >> 8) % monsters.size()]);
				if (goal < 0)
					continue;
				Flood flood;
				int all = INT_MAX;
				flood.Start((int)group.pockets.links.size(), std::vector<int>{ NodeAt(group, goal) }, std::vector<int>());
				flood.Run(PocketGraph(g_grid, group.pockets), all);
				group.far.Swap(flood);
			}
			for (size_t m = 0; m < monsters.size(); m += stride)
			{
				AActor *actor = monsters[m];
				int cell = CellOf(group, actor);
				const int player = spots > 0 ? -1 : (int)(actor->target->player - players);
				asked++;
				linked += cell >= 0 && group.links.dirs[(size_t)cell] != 0;
				if (cell < 0 || FieldAt(group, cell, player).here == kUnreached)
					continue;
				routes++;
				int64_t x = 0, y = 0;
				fixed_t floor = 0;
				bool placed = false, clean = true;
				int left = 4000;
				for (; left > 0; left--)
				{
					unsigned dirs = FieldAt(group, cell, player).Dirs(cell, 0);
					// [Doruk-Aksoy] On by another layer that shows the same place.
					for (int twin = g_grid.twins.empty() ? cell : g_grid.twins[(size_t)cell]; dirs == 0 && twin != cell; twin = g_grid.twins[(size_t)twin])
					{
						dirs = FieldAt(group, twin, player).Dirs(twin, 0);
						if (dirs != 0)
						{
							cell = twin;
							break;
						}
					}
					if (dirs == 0)
						break;
					int d = 0;
					while (!(dirs >> d & 1))
						d++;
					int64_t tox, toy;
					ComputeExitPoint(g_grid, group.links, cell, d, x, y, tox, toy);
					if (!placed)
					{
						// [Doruk-Aksoy] The first crossing is where it starts, since the monster itself may stand closer to a wall than its group fits.
						floor = FloorAt(g_grid.LayerOf(cell), FromSixteenths(tox), FromSixteenths(toy));
						if (!walker.Stands(tox, toy, floor, true))
						{
							noStart++;
							break;
						}
						x = tox;
						y = toy;
						placed = true;
					}
					else
					{
						steps++;
						if (!walker.Go(x, y, tox, toy, floor))
						{
							refused++;
							clean = false;
							if (shown++ < 6)
								Printf("  refused radius %d from (%d, %d) z %d to (%d, %d): %s\n", kSizeGroups[g].radius, (int)(x / kUnit), (int)(y / kUnit), (int)(floor.Raw() >> 16), (int)(tox / kUnit), (int)(toy / kUnit), walker.why);
							x = tox;
							y = toy;
							floor = FloorAt(g_grid.LayerOf(cell), FromSixteenths(tox), FromSixteenths(toy));
						}
					}
					cell += kDirY[d] * g_grid.w + kDirX[d];
				}
				arrived += placed && clean && left > 0;
			}
		}
		walker.mo->Destroy();
		Printf("routes radius %d height %d%s: %d monsters, %d asked, %d on a linked cell, %d with a route, %d arrive clean, %d start refused, steps %d refused %d (%.3f%%)\n", kSizeGroups[g].radius, kSizeGroups[g].height, kSizeGroups[g].flies ? " flying" : "",
			(int)monsters.size(), asked, linked, routes, arrived, noStart, steps, refused, steps > 0 ? 100.0 * refused / steps : 0.0);
	}
}

// [Doruk-Aksoy] Moves random floors and compares the links read again piece by piece with a whole reading of the level.
static void CheckRereads(int count)
{
	uint32_t seed = 12345;
	auto roll = [&seed](uint32_t below) { seed = seed * 1664525u + 1013904223u; return (seed >> 8) % below; };
	int wrong = 0, wrongAreas = 0;
	int64_t took = 0, most = 0, areas = 0;
	for (int k = 0; k < count; k++)
	{
		sector_t &sector = sectors[roll((uint32_t)numsectors)];
		// [Doruk-Aksoy] A 3D floor's model sector moves its slab, by both planes now and then.
		sector.floorplane.ChangeHeight(((int)roll(9) * 16 - 64) * FRACUNIT);
		if (sector.e->XFloor.attached.Size() > 0 && roll(2))
			sector.ceilingplane.ChangeHeight(((int)roll(9) * 16 - 64) * FRACUNIT);
		SectorMoved(&sector);
		const int64_t reread = g_stats.rereadNs;
		RereadWorld();
		took += g_stats.rereadNs - reread;
		most = std::max(most, g_stats.rereadNs - reread);
		if (k % 50 != 49 && k != count - 1)
			continue;
		for (int g = 0; g < kGroups; g++)
		{
			if (g_groups[g].reading != kRead)
				continue;
			Links links;
			Pockets pockets;
			ReadWhole(g, links, pockets);
			Group &group = g_groups[g];
			wrong += links.dirs != group.links.dirs || links.east != group.links.east || links.north != group.links.north || pockets.of != group.pockets.of || pockets.links != group.pockets.links;
			// [Doruk-Aksoy] Whatever is linked is of one area at once, and only that once a new numbering is through.
			const PocketGraph graph(g_grid, group.pockets);
			Areas whole;
			whole.Build(graph);
			wrongAreas += !whole.Within(group.areas);
			const int64_t start = NowNs();
			for (int all = INT_MAX; !group.areas.Settled();)
				group.areas.Run(graph, all);
			areas += NowNs() - start;
			wrongAreas += !whole.Within(group.areas) || !group.areas.Within(whole);
		}
	}
	Printf("rereads: %d floors moved, %d readings differ from a whole one, %d numberings of areas; %.3f ms each, most %.2f; areas %.3f ms in all\n", count, wrong, wrongAreas, took / 1e6 / count, most / 1e6, areas / 1e6);
}

static void PrintStats()
{
	const Stats &s = g_stats;
	const double tics = (double)std::max<int64_t>(1, s.tics), asks = (double)std::max<int64_t>(1, s.asks), routes = (double)std::max<int64_t>(1, s.routes);
	Printf("smartchase tics %d: %.3f ms a tic, most %.2f; cells %.0f a tic; refresh %.1f tics, most %d; maps %d, unneeded %d\n", (int)s.tics, s.tickNs / 1e6 / tics,
		s.tickMostNs / 1e6, s.settled / tics, (double)s.refreshTics / std::max<int64_t>(1, s.refreshes), (int)s.mostTics, (int)s.tasks, (int)s.skipped);
	Printf("  of it: starting %.3f ms a tic, most %.2f; rereading %.3f, most %.2f, %d rects; areas %.3f, most %.2f; seeding %.3f, most %.2f\n", s.startNs / 1e6 / tics, s.startMostNs / 1e6,
		s.rereadNs / 1e6 / tics, s.rereadMostNs / 1e6, (int)s.rereads, s.areaNs / 1e6 / tics, s.areaMostNs / 1e6, s.seedNs / 1e6 / tics, s.seedMostNs / 1e6);
	Printf("  sizes read while the level runs: %.3f ms a tic, most %.2f; looks by monsters penned in %d, by others before their size was read %d\n", s.sizeNs / 1e6 / tics, s.sizeMostNs / 1e6, (int)s.penned, (int)s.unread);
	for (int g = 0; g < kGroups; g++)
		if (g_groups[g].reading == kRead)
			Printf("  size radius %d height %d%s: %d by %d cells, %d layers, read in %.1f ms over %d tics\n", kSizeGroups[g].radius, kSizeGroups[g].height, kSizeGroups[g].flies ? " flying" : "", g_grid.w, g_grid.h, g_grid.layers, g_groups[g].readMs, g_groups[g].readTics);
	auto cells = [&s](int kind) { return (double)s.cells[kind] / std::max<int64_t>(1, s.built[kind]); };
	Printf("  maps kept %d; close %d of %.0f cells, wide %d of %.0f, the level's %d of %.0f\n", (int)s.kept, (int)s.built[2], cells(2), (int)s.built[1], cells(1), (int)s.built[0], cells(0));
	Printf("  re-plans without a look, for want of any way, %.1f a tic\n", s.spared / tics);
	Printf("  choices %.1f a tic; of the looks: too big %.1f%%, no cell %.1f%%, no route %.1f%% (areas apart %.1f%%), route %.1f%% (near %.1f%%)\n", s.choices / tics, 100 * s.tooBig / asks, 100 * s.noCell / asks,
		100 * s.noRoute / asks, 100 * s.apart / asks, 100 * s.routes / asks, 100 * s.nearRoutes / asks);
	Printf("  of the routes: over 1.2x straight %.1f%%, one turn off %.1f%%, two or more %.1f%%\n", 100 * s.detours / routes, 100 * s.turned45 / routes, 100 * s.turned90 / routes);
	Printf("  looks %.1f a tic, %.0f ns each; re-plans %.1f a tic: left to chance %.1f%%, straight %.1f%%, followed %.1f%%, refused %.1f%%\n", s.asks / tics, s.askNs / asks, s.turns / tics,
		100.0 * s.leftAlone / std::max<int64_t>(1, s.turns), 100.0 * s.straight / std::max<int64_t>(1, s.turns), 100.0 * s.followed / std::max<int64_t>(1, s.turns), 100.0 * s.refused / std::max<int64_t>(1, s.turns));
	Printf("  legs ended %.1f a tic: turned %.1f%%, refused %.1f%%; steps lining up %d, refused %d; routes dropped %d\n", s.legs / tics, 100.0 * s.legTurns / std::max<int64_t>(1, s.legs),
		100.0 * s.legRefused / std::max<int64_t>(1, s.legs), (int)s.aimSteps, (int)(s.aims - s.aimSteps), (int)s.dropped);
	Printf("  crowd: calls held %.1f a tic; asked to give way %d, steps given %d, no room %d\n", s.held / tics, (int)s.asked, (int)s.yields, (int)s.yieldRefused);
	int ways = 0;
	for (const Group &group : g_groups)
		ways += (int)group.ways.size();
	Printf("  ways: %d known; walks that were news %d, learnt %d, dropped %d; steps along them %d, waits %d, refused %d\n", ways, (int)s.found, (int)s.learnt, (int)s.lost, (int)s.waySteps, (int)s.wayWaits, (int)s.wayRefused);
	Printf("  mouths: %d walkers went through; looked at %d times, %.0f us each and %.0f at the most\n", (int)s.passed, (int)s.passageTests, s.passageTests > 0 ? s.passageNs / 1e3 / s.passageTests : 0.0, s.passageMostNs / 1e3);
	static const char *const kinds[kChaseKinds] = { "walking", "no route", "straight", "route", "held" };
	for (int k = 0; k < kChaseKinds; k++)
		Printf("  calls %-8s %7.1f a tic, %6.0f ns each, %.3f ms a tic, %.1f%% ready to fire\n", kinds[k], s.calls[k] / tics, (double)s.callNs[k] / std::max<int64_t>(1, s.calls[k]), s.callNs[k] / 1e6 / tics,
			100.0 * s.ready[k] / std::max<int64_t>(1, s.calls[k]));
	Printf("  walks between cells %d: known %.2f%%, tighter than the group %.2f%%, missed %.2f%%\n", (int)s.walks, 100.0 * s.walkOk / std::max<int64_t>(1, s.walks),
		100.0 * s.walkTight / std::max<int64_t>(1, s.walks), 100.0 * s.walkMissed / std::max<int64_t>(1, s.walks));
}

static void Dump(const char *path, int g)
{
	const Group &group = g_groups[g];
	if (group.reading != kRead)
	{
		Printf("smartchase: that size is not read\n");
		return;
	}
	FILE *f = fopen(path, "wb");
	if (f == NULL)
	{
		Printf("smartchase: cannot write %s\n", path);
		return;
	}
	const int32_t head[4] = { g_grid.w, g_grid.h, g_grid.x0 / kUnit, g_grid.y0 / kUnit };
	fwrite(head, sizeof head, 1, f);
	for (int c = 0; c < g_grid.PerLayer(); c++)
	{
		const uint16_t dist = group.links.dirs[(size_t)c] == 0 || group.far.dist.empty() ? kUnreached : group.far.dist[(size_t)NodeAt(group, c)];
		const int32_t cell[3] = { dist, group.links.dirs[(size_t)c], group.areas.Of(NodeAt(group, c)) };
		fwrite(cell, sizeof cell, 1, f);
	}
	// [Doruk-Aksoy] Then each live monster of the size and each player: x, y, whether it is a player, whether it chases one, its area.
	TThinkerIterator<AActor> it;
	while (AActor *actor = it.Next())
	{
		const bool player = actor->player != NULL && actor->player->mo == actor;
		if (actor->health <= 0 || (!player && (!(actor->flags3 & MF3_ISMONSTER) || GroupOf(actor) != g)))
			continue;
		const int cell = CellOf(group, actor);
		const int32_t spot[5] = { (int)(actor->x.Raw() >> 16), (int)(actor->y.Raw() >> 16), player, actor->target != NULL && actor->target->player != NULL, cell < 0 ? 0 : group.areas.Of(NodeAt(group, cell)) };
		fwrite(spot, sizeof spot, 1, f);
	}
	fclose(f);
	Printf("smartchase: wrote %s\n", path);
}

namespace {
Passage g_toolPassage;		// id 0 for none
double g_toolSwing = 0;		// how far its first mouth goes to and fro
}

void TickToolPassage()
{
	if (g_toolPassage.id == 0)
		return;
	Passage now = g_toolPassage;
	now.y[0] += g_toolSwing * sin(gametic * M_PI / (8 * TICRATE));
	SetPassages({ now });
}

// [Doruk-Aksoy] <x1> <y1> <x2> <y2> [radius] [swing] joins two mouths on the floor there for walkers alone, the first going to and fro, and off takes them away.
DIAG_ONLY_CCMD(fua_dev_smartchase_passage)
{
	if (gamestate != GS_LEVEL || argv.argc() < 2)
		return;
	Passage pair = {};
	if (argv.argc() > 4)
	{
		pair.id = 1;
		pair.radius = argv.argc() > 5 ? atof(argv[5]) : 56;
		for (int k = 0; k < 2; k++)
		{
			const fixed_t x = FLOAT2FIXED(atof(argv[1 + 2 * k])), y = FLOAT2FIXED(atof(argv[2 + 2 * k]));
			pair.x[k] = FIXED2DBL(x);
			pair.y[k] = FIXED2DBL(y);
			pair.z[k] = FIXED2DBL(P_PointInSector(x, y)->floorplane.ZatPoint(x, y)) + pair.radius + 2;
		}
	}
	g_toolSwing = argv.argc() > 6 ? atof(argv[6]) : 0;
	g_toolPassage = pair;
	if (pair.id == 0)
		SetPassages({});
}

// [Doruk-Aksoy] stats, reset, walk [count] [spots], check [floors], lines and dump <file> [group], for judging the maps before anything follows them.
DIAG_ONLY_CCMD(fua_dev_smartchase_do)
{
	const bool stats = argv.argc() < 2 || stricmp(argv[1], "stats") == 0;
	if (argv.argc() > 1 && stricmp(argv[1], "reset") == 0)
	{
		g_stats = Stats();
		return;
	}
	if ((!g_built || g_refused) && !(stats && fua_dev_smartchase_times))
	{
		Printf("smartchase: %s\n", g_refused ? "this level is too large" : "no maps, fua_dev_smartchase is off");
		return;
	}
	if (stats)
	{
		PrintStats();
		return;
	}
	const char *what = argv[1];
	if (stricmp(what, "walk") == 0)
		WalkRoutes(argv.argc() > 2 ? atoi(argv[2]) : 200, argv.argc() > 3 ? atoi(argv[3]) : 0);
	else if (stricmp(what, "check") == 0)
		CheckRereads(argv.argc() > 2 ? std::max(1, atoi(argv[2])) : 300);
	else if (stricmp(what, "lines") == 0)
	{
		TThinkerIterator<AActor> it;
		while (AActor *actor = it.Next())
			if ((actor->flags3 & MF3_ISMONSTER) && actor->health > 0 && !(actor->flags & MF_FLOAT))
				return TryLines(actor);
	}
	else if (stricmp(what, "dump") == 0 && argv.argc() > 2)
		Dump(argv[2], argv.argc() > 3 ? std::max(0, std::min(kGroups - 1, atoi(argv[3]))) : 0);
	else
		PrintStats();
}

}} // namespace zx::smartchase

#endif // FUA_DIAGNOSTICS
