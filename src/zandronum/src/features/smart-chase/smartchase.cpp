// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/smart-chase/smartchase.h"

#include <algorithm>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "actor.h"
#include "c_cvars.h"
#include "d_player.h"
#include "doomdata.h"
#include "doomstat.h"
#include "g_level.h"
#include "gi.h"
#include "info.h"
#include "m_bbox.h"
#include "p_local.h"
#include "r_defs.h"
#include "r_state.h"
#include "features/monster-stairs/monsterstairs.h"
#include "features/net-session/netrole.h"
#include "features/smart-chase/maps.h"
#include "features/telemetry/telemetry.h"

// [Doruk-Aksoy] Who follows the flow maps where neither the map nor the mod says: 0 nobody, 1 monsters with +FUA_SMARTCHASE, 2 every monster but those with +FUA_NOSMARTCHASE.
CVAR(Int, sv_fua_smartchase, 1, CVAR_ARCHIVE | CVAR_SERVERINFO | CVAR_GAMEPLAYSETTING)

// [Doruk-Aksoy] Builds the flow maps for every monster and counts what they would tell it, turning only those that follow them.
CVAR(Bool, fua_dev_smartchase, false, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
// [Doruk-Aksoy] Cells a tic may settle over all maps.
CVAR(Int, fua_dev_smartchase_budget, 10000, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
// [Doruk-Aksoy] Players to build for, the missing ones standing where monsters chase, to measure a crowded server.
CVAR(Int, fua_dev_smartchase_players, 0, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
// [Doruk-Aksoy] Tics from one refresh's start to the next's at the least.
CVAR(Int, fua_dev_smartchase_refresh, 8, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
// [Doruk-Aksoy] Whether a map ends once it has reached every monster using it.
CVAR(Bool, fua_dev_smartchase_early, true, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)

namespace zx { namespace smartchase {

Grid g_grid;
Group g_groups[kGroups];
bool g_built = false, g_refused = false, g_wanted = false;
Stats g_stats;
ChaseKind g_chase = kChaseOther;
int g_mapsDone = 0, g_linksRead = 0;

int Setting()
{
	return ComputeSetting(level.info != NULL ? level.info->fua_smartChase : Who::Unset, gameinfo.fua_smartChase, sv_fua_smartchase);
}

namespace {

size_t LineOn(int layer, int line) { return (size_t)layer * numlines + line; }

// [Doruk-Aksoy] Four million cells cover 65536 by 65536 units.
const int64_t kMaxCells = 1 << 22;
// [Doruk-Aksoy] How far a close map is spread, some 1300 units' walk.
const unsigned kClose = 40 * kStraight;
// [Doruk-Aksoy] Refreshes a wider map serves, or when it does not know a cell somebody uses.
const int kWideAge = 4, kWideLeast = 2;
// [Doruk-Aksoy] Tics a monster's cell counts as used after a choice, more than its longest walk between two.
const int kUseTics = 105;
// [Doruk-Aksoy] Lines and cells a tic reads of a size a monster asked for while the level runs, and the least rows at once.
const int kReadLines = 6000, kReadCells = 24000, kReadRows = 16;
// [Doruk-Aksoy] Tics after the last monster needed a size until it is let go, unless one of that size lives.
const int kKeepTics = 60 * TICRATE;
// [Doruk-Aksoy] How many cells round a boss are read to see whether it is penned in, how many it needs to walk about in not to be, and the pens remembered.
const int kPenReach = 16, kPenCells = 150;
const size_t kMostPens = 64;
enum MapKind { kLevelMap, kWideMap, kCloseMap };
struct Task { int group, player; MapKind kind; };

std::vector<uint8_t> g_dirty;		// by sector
std::vector<int> g_dirtyList;
bool g_allLines = false;
bool g_stairs = false;				// features/monster-stairs as the links were last read, since it says what walkers climb
int g_restsAt = 0;					// when a level that was made otherwise counts as at rest
bool g_checked = false;				// whether this level was asked for followers
std::vector<Task> g_tasks;
size_t g_task = 0;
bool g_started = false;				// whether g_tasks[g_task]'s flood has its sources
int g_refreshStart = 0;
// [Doruk-Aksoy] One for the level's maps and one for a player's, whose sizes differ.
Flood g_floods[2];
Flood &FloodOf(const Task &task) { return g_floods[task.kind == kLevelMap ? 0 : 1]; }

// [Doruk-Aksoy] Time spent finding stand-in players, which no real game pays.
int64_t g_standInNs = 0;

struct Timed
{
	int64_t &sum, &most, start;
	Timed(int64_t &s, int64_t &m) : sum(s), most(m), start(NowNs() - g_standInNs) {}
	~Timed()
	{
		const int64_t took = NowNs() - g_standInNs - start;
		sum += took;
		most = std::max(most, took);
	}
};

// [Doruk-Aksoy] The walls and steps some lines are, and the rect of links they decide read again.
struct LineList
{
	std::vector<Wall> walls;
	std::vector<StepLine> steps;
	void Add(const line_t &line, const LineState &state)
	{
		if (state.kind == LineState::WALL)
			walls.push_back(WallOf(line));
		else if (state.kind == LineState::STEP)
			steps.push_back(StepLine{ WallOf(line), state.low, state.high });
	}
	void ReadLinks(const Grid &grid, int g, int layer, const Rect &rect, Links &links) const
	{
		std::vector<StepPair> pairs;
		ComputeStepPairs(steps, kSizeGroups[g].radius * kUnit, ComputeStepSpan(kSizeGroups[g]), pairs);
		ComputeLinks(grid, walls, pairs, kSizeGroups[g].radius * kUnit, rect, links, layer);
	}
	// [Doruk-Aksoy] Whether any pocket's links changed.
	bool Read(int g, int layer, const Rect &rect, Links &links, Pockets &pockets) const
	{
		ReadLinks(g_grid, g, layer, rect, links);
		return ComputePockets(g_grid, links, rect, pockets, layer);
	}
};

Area AreaOf(const FBoundingBox &box) { return Area{ Sixteenths(box.Left()), Sixteenths(box.Bottom()), Sixteenths(box.Right()), Sixteenths(box.Top()) }; }
Area AreaOf(const line_t &line) { return AreaOf(FBoundingBox(line.bbox[BOXLEFT], line.bbox[BOXBOTTOM], line.bbox[BOXRIGHT], line.bbox[BOXTOP])); }
FBoundingBox RawOf(const Area &area) { return FBoundingBox(FromSixteenths(area.minX), FromSixteenths(area.minY), FromSixteenths(area.maxX), FromSixteenths(area.maxY)); }
// [Doruk-Aksoy] The box of a grid's rect of cells.
Area BoxOf(const Grid &grid, const Rect &rect)
{
	Area box;
	box.minX = grid.x0 + (int64_t)rect.i0 * kCell;
	box.minY = grid.y0 + (int64_t)rect.j0 * kCell;
	box.maxX = grid.x0 + (int64_t)(rect.i1 + 1) * kCell;
	box.maxY = grid.y0 + (int64_t)(rect.j1 + 1) * kCell;
	return box;
}

// [Doruk-Aksoy] Where bosses of a size cannot get out of, until something near moves.
struct Pen { int g; unsigned layers; Area box; };
std::vector<Pen> g_pens;

unsigned LayersAt(const AActor *actor) { return g_grid.layers == 1 ? 1 : LayersOf(actor); }

// [Doruk-Aksoy] Whether a boss has nowhere to go: its size fits nowhere near it, or only on so few cells that the plain chase does as well, as on a pedestal or behind lines that block monsters.
bool Penned(const AActor *actor, int g)
{
	const int64_t x = Sixteenths(actor->x), y = Sixteenths(actor->y), radius = kSizeGroups[g].radius * kUnit;
	const unsigned layers = LayersAt(actor);
	Area here;
	here.minX = here.maxX = x;
	here.minY = here.maxY = y;
	for (const Pen &pen : g_pens)
		if (pen.g == g && pen.layers == layers && pen.box.Meets(here))
			return true;
	int layer = 0;
	while (layer < g_grid.layers - 1 && !(layers >> layer & 1))
		layer++;
	const Area window = here.Wider(kPenReach * kCell);
	const Grid grid = ComputeGrid(window.minX, window.minY, window.maxX, window.maxY, kMaxCells);
	LineList list;
	FBlockLinesIterator it(RawOf(window.Wider(radius + 3 * kCell)));
	while (const line_t *line = it.Next())
		list.Add(*line, StateOf(*line, kSizeGroups[g], layer));
	Links links;
	list.ReadLinks(grid, g, 0, Rect{ 0, 0, grid.w - 1, grid.h - 1 }, links);
	const int cell = ComputeStandingCell(grid, links, x, y, 2 * radius);
	Pen pen = { g, layers, here };
	if (cell >= 0)
	{
		Rect rect;
		if (!ComputePenned(grid, links, cell, kPenCells, rect))
			return false;
		const Area cells = BoxOf(grid, rect);
		pen.box.minX = std::min(x, cells.minX);
		pen.box.minY = std::min(y, cells.minY);
		pen.box.maxX = std::max(x, cells.maxX);
		pen.box.maxY = std::max(y, cells.maxY);
	}
	if (g_pens.size() == kMostPens)
		g_pens.erase(g_pens.begin());
	g_pens.push_back(pen);
	return true;
}

// [Doruk-Aksoy] Something moved in a box, or with NULL anywhere: a boss in a pen that may have opened asks again.
void OpenPens(const Area *moved)
{
	for (size_t k = 0; k < g_pens.size();)
	{
		const Pen &pen = g_pens[k];
		if (moved != NULL && !moved->Meets(pen.box.Wider(kSizeGroups[pen.g].radius * kUnit + 2 * kCell)))
		{
			k++;
			continue;
		}
		g_groups[pen.g].entered++;
		g_pens.erase(g_pens.begin() + (ptrdiff_t)k);
	}
}

// [Doruk-Aksoy] Whether a living monster would follow the maps once awake.
bool MayFollow(const AActor *actor)
{
	return (actor->flags3 & MF3_ISMONSTER) && actor->health > 0 && actor->Speed != 0 && (Follows(actor) || fua_dev_smartchase);
}

void ReadLines(int g, int from, int to)
{
	for (int layer = 0; layer < g_grid.layers; layer++)
		for (int i = from; i < to; i++)
			g_groups[g].lines[LineOn(layer, i)] = StateOf(lines[i], kSizeGroups[g], layer);
}

// [Doruk-Aksoy] The last step of a reading, after which monsters that asked before ask again.
void ReadDone(int g, double ms)
{
	Group &group = g_groups[g];
	group.areas.Build(PocketGraph(g_grid, group.pockets));
	group.use.Reset((int)g_grid.Cells());
	group.reading = kRead;
	group.readMs = ms;
	group.asked = gametic;
	group.entered++;
	g_linksRead++;
}

// [Doruk-Aksoy] A size read in full at once, as the level starts.
void ReadSize(int g)
{
	const int64_t start = NowNs();
	Group &group = g_groups[g];
	group.lines.resize((size_t)numlines * g_grid.layers);
	ReadLines(g, 0, numlines);
	for (int layer = 0; layer < g_grid.layers; layer++)
	{
		LineList list;
		for (int i = 0; i < numlines; i++)
			list.Add(lines[i], group.lines[LineOn(layer, i)]);
		list.Read(g, layer, Rect{ 0, 0, g_grid.w - 1, g_grid.h - 1 }, group.links, group.pockets);
	}
	ReadDone(g, (NowNs() - start) / 1e6);
}

// [Doruk-Aksoy] The sizes of the monsters the level has, but none for bosses that are all penned in; the smallest always, as it learns the players' ways from the start.
void ReadSizes()
{
	bool needed[kGroups] = { true };
	TThinkerIterator<AActor> it;
	while (const AActor *actor = it.Next())
	{
		const int g = MayFollow(actor) ? GroupOf(actor) : -1;
		if (g >= 0 && !needed[g])
			needed[g] = !kSizeGroups[g].boss || !Penned(actor, g);
	}
	for (int g = 0; g < kGroups; g++)
		if (needed[g])
			ReadSize(g);
}

// [Doruk-Aksoy] Lets a size go that nobody needed for long, so nothing that moves is read for it any more.
void LetSizesGo()
{
	auto idle = [](int g) { return g_groups[g].reading == kRead && gametic - g_groups[g].asked > kKeepTics; };
	bool any = false;
	for (int g = 1; g < kGroups; g++)
		any |= idle(g);
	if (!any)
		return;
	TThinkerIterator<AActor> it;
	while (const AActor *actor = it.Next())
	{
		const int g = MayFollow(actor) ? GroupOf(actor) : -1;
		if (g >= 0)
			g_groups[g].asked = gametic;
	}
	for (int g = 1; g < kGroups; g++)
	{
		if (!idle(g))
			continue;
		g_groups[g] = Group();
		ForgetWays(g);
	}
}

void BuildLevel()
{
	g_built = true;
	int64_t minX = INT64_MAX, minY = INT64_MAX, maxX = INT64_MIN, maxY = INT64_MIN;
	for (int i = 0; i < numlines; i++)
	{
		minX = std::min(minX, Sixteenths(lines[i].bbox[BOXLEFT]));
		minY = std::min(minY, Sixteenths(lines[i].bbox[BOXBOTTOM]));
		maxX = std::max(maxX, Sixteenths(lines[i].bbox[BOXRIGHT]));
		maxY = std::max(maxY, Sixteenths(lines[i].bbox[BOXTOP]));
	}
	g_grid = ComputeGrid(minX, minY, maxX, maxY, kMaxCells);
	if (g_grid.Cells() == 0)
	{
		g_refused = true;
		return;
	}
	g_dirty.assign((size_t)numsectors, 0);
	g_stairs = zx::monsterstairs::Active();
	ReadWorld();
	g_refreshStart = gametic - fua_dev_smartchase_refresh;
	ReadSizes();
}

std::vector<Area> g_moved;		// where polyobjects and walls that moved were and are
std::vector<int> g_movedLines;	// those walls

// [Doruk-Aksoy] A rect of cells read on one layer, from the lines round it in the states they were last found in; whether any pocket's links changed.
bool ReadRect(int g, int layer, const Rect &rect)
{
	Group &group = g_groups[g];
	LineList list;
	FBlockLinesIterator it(RawOf(BoxOf(g_grid, rect).Wider(kSizeGroups[g].radius * kUnit + 3 * kCell)));
	while (const line_t *line = it.Next())
		list.Add(*line, group.lines[LineOn(layer, (int)(line - lines))]);
	return list.Read(g, layer, rect, group.links, group.pockets);
}

int64_t g_spentNs = 0;		// on the size being read

// [Doruk-Aksoy] Goes on reading the sizes monsters asked for, one after another, so that no tic pays for a whole one.
void ReadOn()
{
	int g = 0;
	while (g < kGroups && (g_groups[g].reading == kUnread || g_groups[g].reading == kRead))
		g++;
	if (g == kGroups)
		return;
	Timed timed(g_stats.sizeNs, g_stats.sizeMostNs);
	Group &group = g_groups[g];
	const int64_t start = NowNs();
	if (group.readTics++ == 0)
		g_spentNs = 0;
	if (group.reading == kReadingLines)
	{
		const int to = std::min(numlines, group.readTo + std::max(1, kReadLines / g_grid.layers));
		ReadLines(g, group.readTo, to);
		group.readTo = to;
		if (to == numlines)
		{
			group.reading = kReadingCells;
			group.readTo = 0;
		}
	}
	else
	{
		const int layer = group.readTo / g_grid.h, row = group.readTo % g_grid.h, rows = std::min(g_grid.h - row, std::max(kReadRows, kReadCells / g_grid.w));
		ReadRect(g, layer, Rect{ 0, row, g_grid.w - 1, row + rows - 1 });
		group.readTo += rows;
	}
	g_spentNs += NowNs() - start;
	if (group.reading == kReadingCells && group.readTo == g_grid.Rows())
		ReadDone(g, g_spentNs / 1e6);
}

// [Doruk-Aksoy] The links near a box read again on one layer, from the lines as they are and the states they were last found in.
void RereadBox(const Area &box, int g, int layer)
{
	Group &group = g_groups[g];
	// [Doruk-Aksoy] A pair of steps reaches at most half a cell past the radius.
	const int64_t reach = kSizeGroups[g].radius * kUnit + kCell;
	Rect rect;
	if (group.reading < kReadingCells || !ComputeCellRect(g_grid, box.minX - reach, box.minY - reach, box.maxX + reach, box.maxY + reach, rect))
		return;
	bool read = layer == 0;
	for (int j = rect.j0; j <= rect.j1 && !read; j++)
		for (int i = rect.i0; i <= rect.i1 && !read; i++)
			read = g_grid.active[(size_t)(layer * g_grid.PerLayer() + j * g_grid.w + i)] != 0;
	if (!read)
		return;
	if (ReadRect(g, layer, rect) && group.reading == kRead)
		group.areas.Reread(PocketGraph(g_grid, group.pockets), rect, layer);
	g_linksRead++;
	g_stats.rereads++;
}

// [Doruk-Aksoy] Lines that became walls or stopped being ones, read again with everything near them.
void RereadLines(const std::vector<int> &changed, int g)
{
	Group &group = g_groups[g];
	if (group.reading == kUnread)
		return;
	for (int layer = 0; layer < g_grid.layers; layer++)
	{
		Area box;
		for (int i : changed)
		{
			const LineState now = StateOf(lines[i], kSizeGroups[g], layer);
			LineState &was = group.lines[LineOn(layer, i)];
			if (!(now != was))
				continue;
			was = now;
			box.Grow(AreaOf(lines[i]));
		}
		if (box.minX <= box.maxX)
			RereadBox(box, g, layer);
	}
}

} // namespace

void RereadWorld()
{
	if (!g_allLines && g_dirtyList.empty() && g_moved.empty())
		return;
	Timed timed(g_stats.rereadNs, g_stats.rereadMostNs);
	std::vector<int> list;
	if (g_allLines)
	{
		OpenPens(NULL);
		for (int i = 0; i < numlines; i++)
			list.push_back(i);
		for (int g = 0; g < kGroups; g++)
			RereadLines(list, g);
	}
	std::sort(g_movedLines.begin(), g_movedLines.end());
	g_movedLines.erase(std::unique(g_movedLines.begin(), g_movedLines.end()), g_movedLines.end());
	if (!g_moved.empty())
		g_movedLines.insert(g_movedLines.end(), PolyLines().begin(), PolyLines().end());
	for (int g = 0; g < kGroups; g++)
		for (int layer = 0; layer < g_grid.layers && g_groups[g].reading != kUnread; layer++)
			for (int i : g_movedLines)
				g_groups[g].lines[LineOn(layer, i)] = StateOf(lines[i], kSizeGroups[g], layer);
	for (const Area &box : g_moved)
	{
		OpenPens(&box);
		for (int g = 0; g < kGroups; g++)
			for (int layer = 0; layer < g_grid.layers; layer++)
				RereadBox(box, g, layer);
	}
	g_moved.clear();
	g_movedLines.clear();
	// [Doruk-Aksoy] Sector by sector, so two far apart do not read everything between them again.
	for (int s : g_dirtyList)
	{
		g_dirty[(size_t)s] = 0;
		g_linksRead += LiftChanged(s);
		if (g_allLines)
			continue;
		list.clear();
		Area box;
		for (int i = 0; i < sectors[s].linecount; i++)
		{
			list.push_back((int)(sectors[s].lines[i] - lines));
			box.Grow(AreaOf(*sectors[s].lines[i]));
		}
		OpenPens(&box);
		for (int g = 0; g < kGroups; g++)
			RereadLines(list, g);
	}
	g_dirtyList.clear();
	g_allLines = false;
}

void ReadWhole(int g, Links &links, Pockets &pockets)
{
	for (int layer = 0; layer < g_grid.layers; layer++)
	{
		LineList list;
		for (int i = 0; i < numlines; i++)
			list.Add(lines[i], StateOf(lines[i], kSizeGroups[g], layer));
		list.Read(g, layer, Rect{ 0, 0, g_grid.w - 1, g_grid.h - 1 }, links, pockets);
	}
}

Served Serve(const AActor *actor, int g)
{
	Group &group = g_groups[g];
	group.asked = gametic;
	if (group.reading == kRead)
		return kServed;
	if (group.reading == kUnread)
	{
		if (kSizeGroups[g].boss && Penned(actor, g))
			return kPenned;
		group.reading = kReadingLines;
		group.readTo = group.readTics = 0;
		group.lines.assign((size_t)numlines * g_grid.layers, LineState());
	}
	return kSoon;
}

Cells CellsOf(const Group &group, const AActor *actor)
{
	const int64_t x = Sixteenths(actor->x), y = Sixteenths(actor->y), reach = Sixteenths(actor->radius) + kSizeGroups[&group - g_groups].radius * kUnit;
	Cells cells;
	const unsigned layers = LayersAt(actor);
	for (int layer = 0; layer < g_grid.layers; layer++)
	{
		const int cell = layers >> layer & 1 ? ComputeStandingCell(g_grid, group.links, x, y, reach, layer) : -1;
		if (cell >= 0)
			cells.at[cells.count++] = cell;
	}
	return cells;
}

const Target &TargetOf(const Group &group, const AActor *actor)
{
	static Target targets[kGroups][MAXPLAYERS];
	Target &target = targets[&group - g_groups][actor->player - players];
	if (target.tic == gametic && target.actor == actor && target.x == actor->x && target.y == actor->y && target.z == actor->z)
		return target;
	target.actor = actor;
	target.x = actor->x;
	target.y = actor->y;
	target.z = actor->z;
	target.tic = gametic;
	target.cells = CellsOf(group, actor);
	KeepLastKnown((int)(&group - g_groups), actor, target.cells);
	target.served.clear();
	for (int k = 0; k < target.cells.count; k++)
	{
		target.areas[k] = group.areas.Of(NodeAt(group, target.cells.at[k]));
		if (target.areas[k] != 0)
			target.served.push_back(target.areas[k]);
	}
	AddFeeding(group, target.served);
	return target;
}

int Field::Dist(int cell) const
{
	if (near == NULL)
		return group->far.dist.empty() ? kUnreached : group->far.dist[(size_t)NodeAt(*group, cell)];
	const int node = near->window->NodeOf(cell);
	return node < 0 ? kUnreached : near->dist[(size_t)node];
}

unsigned Field::Dirs(int cell, int slack) const
{
	if (near != NULL)
		return ComputeNearDirs(*near->window, near->dist, cell, slack);
	// [Doruk-Aksoy] A pocket's steps count twice.
	return group->far.dist.empty() ? 0 : ComputeFarDirs(g_grid, group->links, group->pockets, group->far.dist, cell, 2 * slack);
}

bool Field::Before(const Field &other) const
{
	return kind != other.kind ? kind > other.kind : here < other.here;
}

Field FieldAt(const Group &group, int cell, int player)
{
	Field field = { &group, NULL, kUnreached, kLevelMap };
	if (player >= 0 && !group.nears.empty())
	{
		const PlayerMaps &maps = group.nears[(size_t)player];
		for (field.kind = kCloseMap; field.kind >= kWideMap; field.kind--)
		{
			field.near = field.kind == kCloseMap ? &maps.close : &maps.wide;
			field.here = field.near->window ? field.Dist(cell) : kUnreached;
			if (field.here != kUnreached)
				return field;
		}
		field.near = NULL;
	}
	field.here = field.Dist(cell);
	return field;
}

namespace {

bool IsChased(int player)
{
	return playeringame[player] && players[player].mo != NULL && players[player].health > 0 && !players[player].bSpectating;
}

// [Doruk-Aksoy] Where each player stands for one size of walker, with stand-ins on the monsters' own cells when asked for more.
void SourceCells(const Group &group, std::vector<Cells> &cells)
{
	cells.assign(MAXPLAYERS, Cells());
	int count = 0;
	for (int p = 0; p < MAXPLAYERS; p++)
	{
		if (!IsChased(p))
			continue;
		cells[(size_t)p] = CellsOf(group, players[p].mo);
		KeepLastKnown((int)(&group - g_groups), players[p].mo, cells[(size_t)p]);
		count++;
	}
	const int want = std::min<int>(fua_dev_smartchase_players, MAXPLAYERS) - count;
	if (want <= 0)
		return;
	const int64_t began = NowNs();
	std::vector<Cells> spots;
	TThinkerIterator<AActor> it;
	while (AActor *actor = it.Next())
		if ((actor->flags3 & MF3_ISMONSTER) && actor->health > 0 && GroupOf(actor) == (int)(&group - g_groups))
			spots.push_back(CellsOf(group, actor));
	g_standInNs += NowNs() - began;
	for (int k = 0, p = 0; k < want && !spots.empty(); p++)
	{
		if (p == MAXPLAYERS)
			break;
		if (cells[(size_t)p].count > 0 || IsChased(p))
			continue;
		cells[(size_t)p] = spots[(size_t)((int64_t)spots.size() * k / want)];
		k++;
	}
}

std::vector<Cells> g_sources[kGroups];
// [Doruk-Aksoy] Each cell in use with its pocket and area, found once a refresh for all of a size's maps.
struct Used { int cell, node; int32_t area; };
std::vector<Used> g_used[kGroups], g_usedFar[kGroups];
int g_numbering[kGroups];		// of the areas in them
std::vector<int> g_from;		// the nodes the flood under way began at
int g_links = 0;				// and g_linksRead then

// [Doruk-Aksoy] Whether a map tells all of these nodes what a new one from the same place would.
bool StillGood(const Spread &map, const std::vector<int> &sources, const std::vector<int> &wanted)
{
	return map.links == g_linksRead && map.sources == sources && std::all_of(wanted.begin(), wanted.end(), [&map](int node) { return map.Final(node); });
}

// [Doruk-Aksoy] Whether a player came to another area, where monsters that had no way may have one.
void WatchPlayers()
{
	static SeenAreas seen[kGroups][MAXPLAYERS];
	for (int p = 0; p < MAXPLAYERS; p++)
	{
		if (!IsChased(p))
			continue;
		for (int g = 0; g < kGroups; g++)
		{
			if (g_groups[g].reading != kRead)
				continue;
			const Target &target = TargetOf(g_groups[g], players[p].mo);
			// [Doruk-Aksoy] Too close to a wall for a size is no other area.
			if (target.cells.count > 0 && seen[g][p].Enter(target.areas[0], gametic, kUseTics))
				g_groups[g].entered++;
		}
	}
}

void ListUsed(const Group &group, NodeUse &use, std::vector<Used> &out)
{
	static std::vector<int> cells;
	cells.clear();
	out.clear();
	use.Collect(gametic, kUseTics, cells);
	for (int cell : cells)
	{
		const int node = NodeAt(group, cell);
		out.push_back(Used{ cell, node, group.areas.Of(node) });
	}
}

void StartRefresh()
{
	Timed timed(g_stats.startNs, g_stats.startMostNs);
	// [Doruk-Aksoy] A lift that ended moves nothing any more, so it is asked after.
	for (int s : RunningLifts())
		SectorMoved(&sectors[s]);
	RereadWorld();
	LetSizesGo();
	g_tasks.clear();
	g_task = 0;
	g_started = false;
	g_refreshStart = gametic;
	for (int g = 0; g < kGroups; g++)
	{
		if (g_groups[g].use.Count() == 0)
			continue;
		SourceCells(g_groups[g], g_sources[g]);
		ListUsed(g_groups[g], g_groups[g].use, g_used[g]);
		// [Doruk-Aksoy] The level's map serves those the near ones do not reach, and every one while the maps are being judged.
		if (fua_dev_smartchase)
			g_usedFar[g] = g_used[g];
		else
			ListUsed(g_groups[g], g_groups[g].useFar, g_usedFar[g]);
		g_numbering[g] = g_groups[g].areas.Numbering();
		for (int p = 0; p < MAXPLAYERS; p++)
		{
			if (g_sources[g][(size_t)p].count == 0)
				continue;
			g_tasks.push_back(Task{ g, p, kCloseMap });
			g_tasks.push_back(Task{ g, p, kWideMap });
		}
		g_tasks.push_back(Task{ g, -1, kLevelMap });
	}
}

// [Doruk-Aksoy] Whether a wider map is spread again now: old, over other links, or used where it knows nothing though a new one might.
template <class K> bool Due(Spread &map, bool any, const std::vector<int> &wanted, K knows)
{
	map.age++;
	if (!any || map.links != g_linksRead || map.age >= kWideAge)
		return true;
	return map.age >= kWideLeast && !std::all_of(wanted.begin(), wanted.end(), knows);
}

// [Doruk-Aksoy] Gives the flood a task's sources and the used nodes it can reach; false when nobody it could serve is there.
bool StartTask(const Task &task)
{
	Timed timed(g_stats.seedNs, g_stats.seedMostNs);
	Group &group = g_groups[task.group];
	// [Doruk-Aksoy] A wide map this new is kept without asking who uses it.
	if (task.kind == kWideMap && !group.nears.empty())
	{
		NearMap &wide = group.nears[(size_t)task.player].wide;
		if (wide.window && wide.links == g_linksRead && wide.age + 1 < kWideLeast)
		{
			wide.age++;
			g_stats.kept++;
			return false;
		}
	}
	if (g_numbering[task.group] != group.areas.Numbering())
	{
		for (std::vector<Used> *list : { &g_used[task.group], &g_usedFar[task.group] })
			for (Used &at : *list)
				at.area = group.areas.Of(at.node);
		g_numbering[task.group] = group.areas.Numbering();
	}
	const std::vector<Used> &used = (task.kind == kLevelMap ? g_usedFar : g_used)[task.group];
	std::vector<int> sources, wanted;
	const std::vector<Cells> &cells = g_sources[task.group];
	// [Doruk-Aksoy] The few areas the sources stand in, found once, since thousands of cells are asked after.
	std::vector<int32_t> areas;
	auto addArea = [&](int node) {
		const int32_t area = group.areas.Of(node);
		if (area != 0 && std::find(areas.begin(), areas.end(), area) == areas.end())
			areas.push_back(area);
	};
	auto reached = [&](const Used &at) { return std::find(areas.begin(), areas.end(), at.area) != areas.end(); };
	if (task.kind == kLevelMap)
	{
		for (const Cells &from : cells)
			for (int k = 0; k < from.count; k++)
			{
				sources.push_back(NodeAt(group, from.at[k]));
				addArea(sources.back());
			}
		AddFeeding(group, areas);
		for (const Used &at : used)
			if (reached(at))
				wanted.push_back(at.node);
		if (wanted.empty())
		{
			group.far = Spread();
			return false;
		}
		if (StillGood(group.far, sources, wanted) || !Due(group.far, !group.far.dist.empty(), wanted, [&group](int node) { return group.far.Final(node); }))
		{
			g_stats.kept++;
			return false;
		}
		if (!fua_dev_smartchase_early)
			wanted.clear();
		FloodOf(task).Start((int)group.pockets.links.size(), sources, wanted);
		g_from.swap(sources);
		g_links = g_linksRead;
		return true;
	}
	const Cells &from = cells[(size_t)task.player];
	const CellWindow window(g_grid, group.links, from.at[0], kNearCells);
	for (int k = 0; k < from.count; k++)
	{
		addArea(NodeAt(group, from.at[k]));
		const int inside = window.NodeOf(from.at[k]);
		if (inside >= 0)
			sources.push_back(inside);
	}
	AddFeeding(group, areas);
	if (group.nears.empty())
		group.nears.resize(MAXPLAYERS);
	PlayerMaps &maps = group.nears[(size_t)task.player];
	NearMap &near = task.kind == kCloseMap ? maps.close : maps.wide;
	std::vector<int> asked;		// the cells of wanted
	for (const Used &at : used)
	{
		const int cell = at.cell, inside = window.NodeOf(cell);
		// [Doruk-Aksoy] The wide map is for those the close one, spread just before, does not reach.
		if (inside < 0 || (task.kind == kWideMap && maps.close.Knows(cell)) || !reached(at))
			continue;
		wanted.push_back(inside);
		asked.push_back(cell);
	}
	if (wanted.empty())
	{
		near.window.reset();
		return false;
	}
	const bool same = near.window && near.window->middle == from.at[0] && StillGood(near, sources, wanted);
	if (same || (task.kind == kWideMap && !Due(near, near.window != nullptr, asked, [&near](int cell) { return near.Knows(cell); })))
	{
		g_stats.kept++;
		return false;
	}
	if (!fua_dev_smartchase_early)
		wanted.clear();
	FloodOf(task).Start(window.Size(), sources, wanted, task.kind == kCloseMap ? kClose : kUnreached);
	g_from.swap(sources);
	g_links = g_linksRead;
	return true;
}

void FinishTask(const Task &task)
{
	Group &group = g_groups[task.group];
	g_stats.tasks++;
	Flood &flood = FloodOf(task);
	g_stats.built[task.kind]++;
	g_stats.cells[task.kind] += flood.Settled();
	NearMap *const near = task.kind == kLevelMap ? NULL : task.kind == kCloseMap ? &group.nears[(size_t)task.player].close : &group.nears[(size_t)task.player].wide;
	Spread &map = near != NULL ? *near : group.far;
	map.sources.swap(g_from);
	map.links = g_links;
	map.age = 0;
	map.Swap(flood);
	if (near != NULL)
		near->window.reset(new CellWindow(g_grid, group.links, g_sources[task.group][(size_t)task.player].at[0], kNearCells));
}

void RunTasks(int budget)
{
	const int before = budget;
	while (budget > 0 && g_task < g_tasks.size())
	{
		const Task task = g_tasks[g_task];
		Group &group = g_groups[task.group];
		if (!g_started)
		{
			if (!StartTask(task))
			{
				g_stats.skipped++;
				g_task++;
				continue;
			}
			g_started = true;
		}
		if (task.kind == kLevelMap)
			FloodOf(task).Run(PocketGraph(g_grid, group.pockets, &group.links.jumps), budget);
		else
			FloodOf(task).Run(CellWindow(g_grid, group.links, g_sources[task.group][(size_t)task.player].at[0], kNearCells), budget);
		if (!FloodOf(task).Done())
			break;
		FinishTask(task);
		g_started = false;
		g_task++;
	}
	g_stats.settled += before - budget;
	if (g_task == g_tasks.size() && !g_tasks.empty())
	{
		const int64_t took = gametic - g_refreshStart + 1;
		g_stats.refreshes++;
		g_mapsDone++;
		g_stats.refreshTics += took;
		g_stats.mostTics = std::max(g_stats.mostTics, took);
		g_tasks.clear();
		g_task = 0;
	}
}

// [Doruk-Aksoy] Areas are numbered again in what the maps leave of the budget, or half of it while they need it all.
void RunAreas(int &budget)
{
	Timed timed(g_stats.areaNs, g_stats.areaMostNs);
	const int most = g_tasks.empty() ? budget : budget / 2;
	int left = most;
	for (Group &group : g_groups)
		if (group.use.Count() > 0)
			group.areas.Run(PocketGraph(g_grid, group.pockets), left);
	budget -= most - left;
}

// [Doruk-Aksoy] Whether some kind of monster loaded follows maps, so they are read with the level and not when the first one wakes.
bool AnyKindFollows()
{
	if (Setting() != 1)
		return Setting() > 1;
	for (unsigned i = 0; i < PClass::m_Types.Size(); i++)
	{
		const PClass *type = PClass::m_Types[i];
		if (type->ActorInfo != NULL && (GetDefaultByType(type)->fua_flags & FUAF_SMARTCHASE))
			return true;
	}
	return false;
}

} // namespace

void Tick()
{
	g_stats.tics++;
	if ((Setting() <= 0 && !fua_dev_smartchase) || zx::net::InClientMode())
	{
		if (g_built || g_checked)
			ForgetLevel();
		return;
	}
	if (!g_checked)
	{
		g_checked = true;
		g_wanted |= AnyKindFollows();
	}
	if (!g_built)
	{
		if ((!g_wanted && !fua_dev_smartchase) || gametic < g_restsAt)
			return;
		BuildLevel();
	}
	if (g_refused)
		return;
	ZX_ZONE("sim/smartchase");
	Timed timed(g_stats.tickNs, g_stats.tickMostNs);
	const bool starts = g_tasks.empty() && gametic - g_refreshStart >= fua_dev_smartchase_refresh;
	if (starts)
	{
		if (zx::monsterstairs::Active() != g_stairs)
		{
			g_stairs = !g_stairs;
			g_allLines = true;
		}
		StartRefresh();
	}
	ReadOn();
	int budget = std::max<int>(2, fua_dev_smartchase_budget);
	RunAreas(budget);
	WatchTrails();
	// [Doruk-Aksoy] Once no numbering can change under what it keeps for this tic.
	if (starts)
		WatchPlayers();
	RunTasks(budget);
}

void ForgetLevel()
{
	g_grid = Grid();
	for (Group &group : g_groups)
		group = Group();
	ForgetWorld();
	ForgetCrowd();
	ForgetWays();
	g_moved.clear();
	g_movedLines.clear();
	g_pens.clear();
	g_dirty.clear();
	g_dirtyList.clear();
	g_tasks.clear();
	g_task = 0;
	g_refreshStart = g_restsAt = 0;
	g_allLines = g_built = g_refused = g_started = g_checked = g_wanted = false;
	g_stats = Stats();
}

void SectorMoved(const sector_t *sector)
{
	if (!g_built || g_refused)
		return;
	const size_t s = (size_t)(sector - sectors);
	if (g_dirty[s])
		return;
	g_dirty[s] = 1;
	g_dirtyList.push_back((int)s);
	// [Doruk-Aksoy] Its floor and ceiling are 3D floors' undersides and tops in other sectors.
	for (unsigned i = 0; i < sector->e->XFloor.attached.Size(); i++)
	{
		const size_t to = (size_t)(sector->e->XFloor.attached[i] - sectors);
		if (g_dirty[to])
			continue;
		g_dirty[to] = 1;
		g_dirtyList.push_back((int)to);
	}
}

void PolyMoved(const FBoundingBox &area)
{
	if (!g_built || g_refused)
		return;
	ComputeAreaAdded(g_moved, AreaOf(area));
}

void WallsMoved(const std::vector<int> &moved, const FBoundingBox &area)
{
	if (!g_built || g_refused)
		return;
	if (!ComputeOnGrid(g_grid, AreaOf(area)))
	{
		LevelRemade();
		return;
	}
	g_movedLines.insert(g_movedLines.end(), moved.begin(), moved.end());
	ComputeAreaAdded(g_moved, AreaOf(area));
}

void LevelRemade()
{
	const bool wanted = g_wanted;
	ForgetLevel();
	g_wanted = wanted;
	g_restsAt = gametic + TICRATE;
}

void LinesChanged()
{
	g_allLines = g_built;
}

}} // namespace zx::smartchase
