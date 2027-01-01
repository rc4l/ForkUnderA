// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Ways learnt from the players: where one walked over something the maps do not show, or through a teleport line, a walker of each size is tried along it, and what it got along joins the maps; and ways through the pairs of mouths there are (passages.h).
#include "features/smart-chase/smartchase.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <utility>
#include <vector>

#include "actor.h"
#include "d_player.h"
#include "doomstat.h"
#include "p_local.h"
#include "p_spec.h"
#include "r_state.h"
#include "features/slope-walk/slopewalk.h"
#include "features/smart-chase/maps.h"

// [Doruk-Aksoy] Whether monsters learn ways from where players walked, to compare with the maps alone.
CVAR(Bool, fua_dev_smartchase_ways, true, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)

namespace zx { namespace smartchase {

namespace {

const fixed_t kStep = 24 * FRACUNIT;
// [Doruk-Aksoy] How far one try goes on, how far it may shift to a side for a wall, and how near it must come to the player's places.
const int64_t kTry = 8 * kUnit, kAside = 24 * kUnit, kAlong = 24 * kUnit;
// [Doruk-Aksoy] Tries a tic for each size, and for one way in all.
const int kTriesATic = 48, kTriesMost = 1500;
// [Doruk-Aksoy] Tics a way nobody got along is not tried again.
const int kRefusedTics = 30 * TICRATE;
// [Doruk-Aksoy] How far behind a teleport line a walker heads.
const int64_t kBehind = 8 * kUnit;
// [Doruk-Aksoy] How far before a mouth's edge its ways begin, and tics from one look at the mouths to the next: the least, and the most while they stand still, as something else there may have moved.
const int64_t kBeforeMouth = 24 * kUnit;
const int kMouthTics = 8, kMouthAge = 5 * TICRATE;

// [Doruk-Aksoy] The walkers the smallest size's ways are tried for, the largest first, since pads are often as wide as one monster.
struct Body { int wide, tall; };
const Body kBodies[] = { { 31, 64 }, { 31, 56 }, { 24, 64 }, { 20, 56 } };
const int kBodyCount = (int)(sizeof(kBodies) / sizeof(kBodies[0]));
Body BodyOf(int g, int nth) { return g == 0 ? kBodies[nth] : Body{ kSizeGroups[g].radius, kSizeGroups[g].height }; }
// [Doruk-Aksoy] Only walkers whose maps are read learn ways.
bool Learns(int g) { return g_groups[g].reading == kRead && !kSizeGroups[g].flies; }

// [Doruk-Aksoy] A walk a player took, tried by tried part.
struct Found
{
	int from, to, line;
	std::vector<WayPoint> walk;
	WayPoint land = {};			// where the line sent the player
	std::vector<WayPoint> proven;
	size_t next = 0;
	int tries = 0;
	int body = 0;				// which walker of its size is tried
	int wide = 0, tall = 0;		// its radius and height
	bool news = false;			// whether some of it is not on the maps
};
struct Refused { int from, to, line, tic; };

struct Learner
{
	std::vector<Found> found;	// the first is being tried
	std::vector<Refused> refused;
	int tried = -1;				// the tic of the last tries
	int mouthTic = -1;			// and of the last look at the mouths, -1 for none yet
	std::vector<Mouths> mouths;	// as they were then
};
std::vector<Mouths> g_mouths;
Learner g_learners[kGroups];
Trail g_trails[MAXPLAYERS];

bool Grounded(const AActor *actor)
{
	return actor->z <= actor->floorz || (actor->flags2 & MF2_ONMOBJ) || zx::slopewalk::OnSlope(actor);
}

WayPoint PlaceOf(const AActor *actor) { return WayPoint{ Sixteenths(actor->x), Sixteenths(actor->y), Sixteenths(actor->z) }; }

int32_t AreaOf(const Group &group, int cell) { return group.areas.Of(NodeAt(group, cell)); }

// [Doruk-Aksoy] The first of the cells at a height that is linked to anything, or -1.
int KnownCell(const Group &group, const Cells &cells, fixed_t x, fixed_t y, fixed_t z)
{
	for (int k = 0; k < cells.count; k++)
		if (abs(FloorAt(g_grid.LayerOf(cells.at[k]), x, y) - z) <= kStep && AreaOf(group, cells.at[k]) != 0)
			return cells.at[k];
	return -1;
}

// [Doruk-Aksoy] The known cell where a walker of a size stands, or -1.
int KnownAt(int g, const WayPoint &at)
{
	Cells cells;
	const fixed_t x = FromSixteenths(at.x), y = FromSixteenths(at.y), z = FromSixteenths(at.z);
	for (int layer = 0; layer < g_grid.layers; layer++)
	{
		const int cell = ComputeStandingCell(g_grid, g_groups[g].links, at.x, at.y, 2 * kSizeGroups[g].radius * kUnit, layer);
		if (cell >= 0)
			cells.at[cells.count++] = cell;
	}
	return KnownCell(g_groups[g], cells, x, y, z);
}

// [Doruk-Aksoy] Another line of the same teleporter tells nothing new.
template <class W> bool SameWay(const W &way, const Found &found)
{
	return (way.line < 0) == (found.line < 0) && ComputeSameEnds(g_grid, way.from, way.to, found.from, found.to);
}

void Learn(int g, Found found)
{
	Group &group = g_groups[g];
	Learner &learner = g_learners[g];
	for (const Way &way : group.ways)
		if (SameWay(way, found))
			return;
	for (const Found &other : learner.found)
		if (SameWay(other, found))
			return;
	std::vector<Refused> &refused = learner.refused;
	refused.erase(std::remove_if(refused.begin(), refused.end(), [](const Refused &was) { return gametic - was.tic > kRefusedTics; }), refused.end());
	for (const Refused &was : refused)
		if (SameWay(was, found))
			return;
	learner.found.push_back(std::move(found));
	g_stats.found++;
}

void WaysChanged(Group &group)
{
	ComputeJumps(g_grid, group.pockets, group.ways, group.links.jumps);
	g_linksRead++;
	group.entered++;
}

// [Doruk-Aksoy] Every solid actor in the way is passed, since it may walk off, and nothing notices the walker.
struct Trying
{
	AActor *mo;
	const fixed_t radius, height, z;
	const ActorFlags flags;
	const ActorFlags2 flags2;
	AActor *const blockingMobj;
	line_t *const blockingLine;
	Trying(AActor *actor, int wide) : mo(actor), radius(actor->radius), height(actor->height), z(actor->z), flags(actor->flags), flags2(actor->flags2), blockingMobj(actor->BlockingMobj), blockingLine(actor->BlockingLine)
	{
		mo->radius = wide * FRACUNIT;
		mo->height = 0;
		mo->flags &= ~(MF_SOLID | MF_SHOOTABLE | MF_PICKUP);
		mo->flags2 &= ~(MF2_PUSHWALL | MF2_MCROSS | MF2_BLASTED);
	}
	~Trying()
	{
		mo->radius = radius;
		mo->height = height;
		mo->z = z;
		mo->flags = flags;
		mo->flags2 = flags2;
		mo->BlockingMobj = blockingMobj;
		mo->BlockingLine = blockingLine;
	}
};

int64_t Apart(const WayPoint &a, const WayPoint &b) { return std::max(std::abs(a.x - b.x), std::abs(a.y - b.y)); }

bool StandsThere(AActor *walker, int height, WayPoint &at, bool first)
{
	FCheckPosition tm;
	fixed_t floor = FromSixteenths(at.z);
	if (!StandsAt(walker, at.x, at.y, height * FRACUNIT, floor, first, tm))
		return false;
	at.z = Sixteenths(floor);
	return true;
}

enum Tried { kGoesOn, kArrived, kStuck };

// [Doruk-Aksoy] One try further towards the player's next place, straight or shifted to a side.
Tried TryOn(AActor *walker, Found &found)
{
	std::vector<WayPoint> &proven = found.proven;
	if (proven.empty())
	{
		// [Doruk-Aksoy] It starts where the player stood, or as near as a wider walker fits.
		for (int64_t off = 0; off <= kAside; off += kTry)
			for (int d = 0; d < (off == 0 ? 1 : 8); d++)
			{
				WayPoint at = found.walk[0];
				at.x += kDirX[d] * off;
				at.y += kDirY[d] * off;
				if (!StandsThere(walker, found.tall, at, true))
					continue;
				proven.push_back(at);
				found.next = 1;
				return kGoesOn;
			}
		return kStuck;
	}
	const WayPoint here = proven.back();
	const bool last = found.next + 1 == found.walk.size();
	const WayPoint &goal = found.walk[found.next];
	const int64_t dx = goal.x - here.x, dy = goal.y - here.y, away = Apart(goal, here);
	// [Doruk-Aksoy] Past a line it must come exactly, else only near.
	if (away <= (last && found.line >= 0 ? 0 : kTry))
	{
		found.next++;
		return last ? kArrived : kGoesOn;
	}
	WayPoint on = here;
	const int64_t length = std::min(away, kTry);
	on.x += dx * length / away;
	on.y += dy * length / away;
	WayPoint at = on;
	if (StandsThere(walker, found.tall, at, false))
	{
		proven.push_back(at);
		return kGoesOn;
	}
	for (int64_t off = kTry; off <= kAside; off += kTry)
		for (int side = -1; side <= 1; side += 2)
		{
			const int64_t ax = -dy * off * side / away, ay = dx * off * side / away;
			WayPoint aside = here;
			bool free = true;
			for (int64_t part = kTry; part <= off && free; part += kTry)
			{
				aside.x = here.x + ax * part / off;
				aside.y = here.y + ay * part / off;
				free = StandsThere(walker, found.tall, aside, false);
			}
			at = aside;
			at.x += on.x - here.x;
			at.y += on.y - here.y;
			if (!free || !StandsThere(walker, found.tall, at, false))
				continue;
			proven.push_back(aside);
			proven.push_back(at);
			return kGoesOn;
		}
	// [Doruk-Aksoy] A place the player squeezed into is passed by when the next is near enough too.
	if (!last && away <= kAlong)
	{
		found.next++;
		return kGoesOn;
	}
	return last && found.line < 0 && away <= kAlong ? kArrived : kStuck;
}

// [Doruk-Aksoy] What was got along joins the maps when it tells them anything: the way back too, but not through a line.
bool Prove(AActor *walker, int g, Found &found)
{
	Group &group = g_groups[g];
	std::vector<WayPoint> &path = found.proven;
	if (path.size() < 2)
		return false;
	const int from = KnownAt(g, path.front());
	int to = found.to;
	if (found.line >= 0)
	{
		WayPoint land = found.land;
		if (!StandsThere(walker, found.tall, land, true))
			return false;
	}
	else
		to = KnownAt(g, path.back());
	if (from < 0 || to < 0 || from == to || (found.line < 0 && !found.news && AreaOf(group, from) == AreaOf(group, to)))
		return false;
	// [Doruk-Aksoy] The oldest learnt one makes room.
	auto learnt = [](const Way &way) { return way.through.id == 0; };
	while (std::count_if(group.ways.begin(), group.ways.end(), learnt) + 2 > kMostWays)
		group.ways.erase(std::find_if(group.ways.begin(), group.ways.end(), learnt));
	group.ways.push_back(Way{ from, to, found.line, path, found.land, found.wide, found.tall, 0, Hold(), Through() });
	if (found.line < 0)
	{
		std::reverse(path.begin(), path.end());
		group.ways.push_back(Way{ to, from, -1, path, found.land, found.wide, found.tall, 0, Hold(), Through() });
	}
	WaysChanged(group);
	return true;
}

// [Doruk-Aksoy] The way into one side of a mouth for a walker of this body, when it can walk in there and stand where it comes out.
bool FindMouthWay(AActor *walker, int g, const Body &body, const Mouths &pair, int mouth, int side, Way &way)
{
	WayPoint at;
	std::vector<WayPoint> path;
	for (const WayPoint &next : ComputeMouthApproach(pair, mouth, side, kBeforeMouth, kTry))
	{
		at = path.empty() ? next : WayPoint{ next.x, next.y, at.z };
		if (!StandsThere(walker, body.tall, at, path.empty()))
			return false;
		path.push_back(at);
	}
	WayPoint land = ComputeMouthSide(pair, 1 - mouth, (side + kSides / 2) % kSides, pair.radius + kTry);
	if (!ComputeInMouth(pair, mouth, at, body.tall * kUnit) || !StandsThere(walker, body.tall, land, true) ||
		std::abs(land.z + body.tall * kUnit / 2 - pair.at[1 - mouth].z) >= pair.radius)
		return false;
	const int from = KnownAt(g, path.front()), to = KnownAt(g, land);
	if (from < 0 || to < 0 || from == to)
		return false;
	path.push_back(WayPoint{ pair.at[mouth].x, pair.at[mouth].y, at.z });
	way = Way{ from, to, -1, path, land, body.wide, body.tall, 0, Hold(), Through{ pair.id, mouth, side } };
	return true;
}

// [Doruk-Aksoy] Looks at every side of every mouth when they changed or that was long ago, the widest body of the size first.
void TryMouths(AActor *walker, int g)
{
	Learner &learner = g_learners[g];
	const int since = gametic - learner.mouthTic;
	if (g_mouths.empty() || !Learns(g))
		return;
	if (learner.mouthTic >= 0 && (since < kMouthTics || (since < kMouthAge && ComputeMouthNews(learner.mouths, g_mouths) == kSameMouths)))
		return;
	learner.mouthTic = gametic;
	learner.mouths = g_mouths;
	const int64_t start = NowNs();
	std::vector<Way> found;
	for (const Mouths &pair : g_mouths)
		for (int k = 0; k < 2 * kSides; k++)
			for (int nth = 0; nth < (g == 0 ? kBodyCount : 1); nth++)
			{
				const Body body = BodyOf(g, nth);
				const Trying trying(walker, body.wide);
				Way way;
				if (!FindMouthWay(walker, g, body, pair, k / kSides, k % kSides, way))
					continue;
				found.push_back(std::move(way));
				break;
			}
	if (ComputeWaysTaken(g_groups[g].ways, std::move(found)))
		WaysChanged(g_groups[g]);
	const int64_t took = NowNs() - start;
	g_stats.passageTests++;
	g_stats.passageNs += took;
	g_stats.passageMostNs = std::max(g_stats.passageMostNs, took);
}

} // namespace

const Mouths *MouthsOf(const Way &way) { return way.through.id != 0 ? ComputeMouthsOf(g_mouths, way.through.id) : NULL; }

void SetPassages(const std::vector<Passage> &passages)
{
	if (passages.empty() && g_mouths.empty())
		return;
	std::vector<Mouths> now = ComputeMouths(passages);
	const bool others = ComputeMouthNews(g_mouths, now) == kOtherMouths;
	for (Group &group : g_groups)
	{
		if (ComputeWaysMoved(g_mouths, now, group.ways))
			WaysChanged(group);
		// [Doruk-Aksoy] Monsters no way led from ask again, and the first of them looks at the new mouths.
		group.entered += others;
	}
	g_mouths.swap(now);
}

std::pair<WayPoint, WayPoint> CrossingFrom(int g, int line, const WayPoint &from)
{
	return ComputeLineCrossing(WallOf(lines[line]), from.x, from.y, from.z, (kSizeGroups[g].radius + 8) * kUnit, kBehind);
}

void WatchTrails()
{
	if (!fua_dev_smartchase_ways)
		return;
	for (int p = 0; p < MAXPLAYERS; p++)
	{
		Trail &trail = g_trails[p];
		const AActor *mo = playeringame[p] ? players[p].mo : NULL;
		if (mo == NULL || players[p].health <= 0 || players[p].bSpectating || (mo->flags & (MF_NOCLIP | MF_NOGRAVITY)))
		{
			if (!trail.Empty())
				trail.Break();
			continue;
		}
		if (!Grounded(mo) || !trail.Note(PlaceOf(mo)))
			continue;
		for (int g = 0; g < kGroups; g++)
		{
			if (!Learns(g))
				continue;
			const Group &group = g_groups[g];
			Trail::Since &since = trail.since[g];
			const Cells cells = CellsOf(group, mo);
			// [Doruk-Aksoy] Too close to a wall for this size is no other place.
			if (cells.count == 0)
				continue;
			const int cell = KnownCell(group, cells, mo->x, mo->y, mo->z), was = since.cell;
			if (cell < 0)
			{
				since.off = true;
				continue;
			}
			Found found;
			if (trail.Arrive(g, cell, was >= 0 && AreaOf(group, was) == AreaOf(group, cell), found.walk))
			{
				found.from = was;
				found.to = cell;
				found.line = -1;
				Learn(g, std::move(found));
			}
		}
	}
}

void PlayerCrossed(const line_t *line, const AActor *actor)
{
	if (!g_built || g_refused || actor == NULL || actor->player == NULL || actor->player->mo != actor || !SendsMonsters(*line) || !fua_dev_smartchase_ways)
		return;
	Trail &trail = g_trails[actor->player - players];
	if (!trail.Empty())
	{
		const WayPoint last = trail.Last();
		for (int g = 0; g < kGroups; g++)
		{
			if (!Learns(g))
				continue;
			const std::pair<WayPoint, WayPoint> sides = CrossingFrom(g, (int)(line - lines), last);
			Found found;
			found.from = KnownAt(g, sides.first);
			found.to = KnownAt(g, PlaceOf(actor));
			found.line = (int)(line - lines);
			found.land = PlaceOf(actor);
			found.walk = { sides.first, sides.second };
			if (found.from >= 0 && found.to >= 0)
				Learn(g, std::move(found));
		}
	}
	trail.Break();
}

void TryWays(AActor *walker, int g)
{
	TryMouths(walker, g);
	Learner &learner = g_learners[g];
	if (learner.found.empty() || learner.tried == gametic)
		return;
	learner.tried = gametic;
	Found &found = learner.found.front();
	Tried tried = kGoesOn;
	bool proven = false;
	{
		const Body body = BodyOf(g, found.body);
		found.wide = body.wide;
		found.tall = body.tall;
		const Trying trying(walker, body.wide);
		for (int k = 0; k < kTriesATic && tried == kGoesOn; k++)
		{
			tried = TryOn(walker, found);
			const WayPoint &at = found.proven.empty() ? found.walk[0] : found.proven.back();
			found.news |= !found.news && KnownAt(g, at) < 0;
			if (++found.tries > kTriesMost)
				tried = kStuck;
		}
		if (tried == kGoesOn)
			return;
		proven = tried == kArrived && Prove(walker, g, found);
	}
	// [Doruk-Aksoy] Too narrow or too low for the size's largest, it is tried for the others.
	if (!proven && g == 0 && found.body + 1 < kBodyCount)
	{
		found.proven.clear();
		found.next = 0;
		found.tries = 0;
		found.news = false;
		found.body++;
		return;
	}
	if (fua_dev_smartchase)
	{
		const WayPoint &at = found.proven.empty() ? found.walk[0] : found.proven.back();
		Printf("smartchase: way radius %d (%d wide, %d tall) line %d %s after %d tries, at (%d, %d, %d)\n", kSizeGroups[g].radius, found.wide, found.tall, found.line, proven ? "learnt" : tried == kArrived ? "tells nothing" : "refused", found.tries, (int)(at.x / kUnit), (int)(at.y / kUnit), (int)(at.z / kUnit));
	}
	if (proven)
		g_stats.learnt++;
	else
		learner.refused.push_back(Refused{ found.from, found.to, found.line, gametic });
	learner.found.erase(learner.found.begin());
}

#ifdef FUA_DIAGNOSTICS
void TryLines(AActor *walker)
{
	int lineCount = 0, unknown[kGroups] = {}, fits[kGroups] = {}, low = 0, shown = 0;
	for (int i = 0; i < numlines; i++)
	{
		if (!SendsMonsters(lines[i]) || !(lines[i].activation & (SPAC_Cross | SPAC_AnyCross)))
			continue;
		lineCount++;
		for (int g = 0; g < kGroups; g++)
		{
			if (!Learns(g))
				continue;
			const WayPoint middle = { Sixteenths(lines[i].v1->x + lines[i].dx / 2), Sixteenths(lines[i].v1->y + lines[i].dy / 2), 0 };
			std::pair<WayPoint, WayPoint> sides = CrossingFrom(g, i, middle);
			sides.first.z = Sixteenths(P_PointInSector(FromSixteenths(sides.first.x), FromSixteenths(sides.first.y))->floorplane.ZatPoint(FromSixteenths(sides.first.x), FromSixteenths(sides.first.y)));
			if (KnownAt(g, sides.first) < 0)
			{
				unknown[g]++;
				continue;
			}
			const int last = g == 0 ? kBodyCount - 1 : 0;
			for (int nth = 0; nth <= last; nth++)
			{
				const Body body = BodyOf(g, nth);
				const Trying trying(walker, body.wide);
				Found found = {};
				found.line = i;
				found.tall = body.tall;
				found.walk = { sides.first, sides.second };
				Tried tried = kGoesOn;
				while (tried == kGoesOn && found.tries++ < kTriesMost)
					tried = TryOn(walker, found);
				if (tried == kArrived)
				{
					fits[g]++;
					low += nth > 0;
					break;
				}
				if (g == 0 && nth == last && shown++ < 6)
				{
					const WayPoint &at = found.proven.empty() ? found.walk[0] : found.proven.back();
					Printf("  line %d stops a walker of 20 at (%d, %d, %d), blocked by line %d\n", i, (int)(at.x / kUnit), (int)(at.y / kUnit), (int)(at.z / kUnit), walker->BlockingLine != NULL ? (int)(walker->BlockingLine - lines) : -1);
				}
			}
		}
	}
	Printf("lines players and monsters teleport by: %d, %d fitting the smallest size only narrower or lower\n", lineCount, low);
	for (int g = 0; g < kGroups; g++)
		if (Learns(g))
			Printf("  radius %d height %d: before no known place %d, tried and fitting %d\n", kSizeGroups[g].radius, kSizeGroups[g].height, unknown[g], fits[g]);
}
#endif

void DropWay(int g, const Way *way)
{
	Group &group = g_groups[g];
	group.ways.erase(group.ways.begin() + (way - group.ways.data()));
	g_stats.lost++;
	WaysChanged(group);
}

void KeepLastKnown(int g, const AActor *player, Cells &cells)
{
	const Trail::Since &since = g_trails[player->player - players].since[g];
	if (!since.off || since.cell < 0)
		return;
	cells.count = 1;
	cells.at[0] = since.cell;
}

bool OnMap(const Group &group, const Cells &cells, const AActor *actor)
{
	return KnownCell(group, cells, actor->x, actor->y, actor->z) >= 0;
}

void AddFeeding(const Group &group, std::vector<int32_t> &areas)
{
	if (group.ways.empty())
		return;
	static std::vector<std::pair<int32_t, int32_t> > leads;
	leads.clear();
	for (const Way &way : group.ways)
		leads.push_back({ AreaOf(group, way.from), AreaOf(group, way.to) });
	ComputeFeeding(leads, areas);
}

void ForgetWays()
{
	for (Learner &learner : g_learners)
		learner = Learner();
	for (Trail &trail : g_trails)
		trail = Trail();
	g_mouths.clear();
}

void ForgetWays(int g)
{
	g_learners[g] = Learner();
	for (Trail &trail : g_trails)
		trail.since[g] = Trail::Since();
}

}} // namespace zx::smartchase
