// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/smart-chase/smartchase.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <utility>

#include "actor.h"
#include "d_player.h"
#include "doomstat.h"
#include "m_bbox.h"
#include "m_random.h"
#include "p_enemy.h"
#include "p_local.h"
#include "r_state.h"
#include "features/chase-trim/chasetrim.h"
#include "features/net-replication/actorstate.h"
#include "features/net-session/netrole.h"
#include "features/net-snapshot/capture.h"
#include "features/slope-walk/slopewalk.h"
#include "features/smart-chase/follow.h"
#include "features/smart-chase/maps.h"

static FRandom pr_smartchase("FuaSmartChase");

// [Doruk-Aksoy] Prints each choice of the monsters with this TID, 0 for none.
CVAR(Int, fua_dev_smartchase_trace, 0, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)
// [Doruk-Aksoy] Times each chase call and look and checks each walk, which costs more than what it measures.
CVAR(Bool, fua_dev_smartchase_times, false, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)

namespace zx { namespace smartchase {

const AActor *g_aimed = NULL;

namespace {

// [Doruk-Aksoy] Cells today's walk is checked over for being open all the way, some 1500 units.
const int kStraightCells = 48;
// [Doruk-Aksoy] Cells ahead a leg is planned.
const int kRunCells = 16;
// [Doruk-Aksoy] Re-plans a monster leaves the map alone after something but a monster refused every way it gave.
const int kDropReplans = 4;
// [Doruk-Aksoy] Most chase calls a monster on its own way, by chance or past others in its way, goes before it looks again.
const int kStrayCalls = 8;

int64_t g_aimX, g_aimY;		// raw offsets the aimed walker wants to cover

// [Doruk-Aksoy] Whether today's walk to the target is open on some layer.
bool StraightClear(const Look &look, const Cells &target)
{
	for (int k = 0; k < look.cells.count; k++)
		for (int t = 0; t < target.count; t++)
			if (g_grid.LayerOf(look.cells.at[k]) == g_grid.LayerOf(target.at[t]) && ComputeStraightClear(g_grid, look.group->links, look.cells.at[k], target.at[t], kStraightCells))
				return true;
	return false;
}

// [Doruk-Aksoy] Whether the line to the target itself is open on some layer.
bool LineClear(const Look &look, const Cells &target, const AActor &to)
{
	for (int k = 0; k < look.cells.count; k++)
		for (int t = 0; t < target.count; t++)
			if (g_grid.LayerOf(look.cells.at[k]) == g_grid.LayerOf(target.at[t]) &&
				ComputeLineOpen(g_grid, look.group->links, g_grid.LayerOf(target.at[t]), look.x, look.y, Sixteenths(to.x), Sixteenths(to.y), 2 * kStraightCells))
				return true;
	return false;
}

// [Doruk-Aksoy] Keeps the cells the target is nearest from, and their distance.
void KeepNearest(const Group &group, int player, Look &look)
{
	const Cells all = look.cells;
	look.cells.count = 0;
	look.field = Field{ &group, NULL, kUnreached, 0 };
	for (int k = 0; k < all.count; k++)
	{
		const Field field = FieldAt(group, all.at[k], player);
		const bool nearer = field.here != kUnreached && (look.cells.count == 0 || field.Before(look.field));
		if (nearer)
			look.cells.count = 0;
		else if (look.cells.count == 0 || field.near != look.field.near || field.here != look.field.here)
			continue;
		look.field = field;
		look.cells.at[look.cells.count++] = all.at[k];
	}
}

// [Doruk-Aksoy] How near a way's places a monster takes it, and what two kinds of map may differ by.
const int64_t kWayReach = 48 * kUnit;
const int kKindSlack = 20;

// [Doruk-Aksoy] Whether a monster is behind a teleport line, and how far from it.
bool BehindLine(const AActor *actor, int line) { return P_PointOnLineSidePrecise(actor->x, actor->y, &lines[line]) != 0; }
int64_t FromLine(const AActor *actor, int line)
{
	const int32_t x = (int32_t)Sixteenths(actor->x), y = (int32_t)Sixteenths(actor->y);
	return ComputeBoxDistance(WallOf(lines[line]), Wall{ x, y, x, y });
}

// [Doruk-Aksoy] The place on a teleport way: before its line wherever that is, and behind it in a dead end, as where it leads was taken when it crossed.
int PlaceAtLine(const AActor *actor, int g, const Way &way, const Look &look)
{
	const WayPoint here = { look.x, look.y, Sixteenths(actor->z) };
	if (BehindLine(actor, way.line))
		return look.field.here == kUnreached && std::abs(here.z - way.path[0].z) <= 24 * kUnit && FromLine(actor, way.line) <= kWayReach ? 0 : -1;
	return ComputeWayPlace({ CrossingFrom(g, way.line, WayPoint{ here.x, here.y, way.path[0].z }).first }, here.x, here.y, here.z, kWayReach, 24 * kUnit);
}

// [Doruk-Aksoy] Finds the way the monster is at that leads to the target sooner than the map does, noting where the ways near it end so the maps reach there.
void FindWay(AActor *actor, Group &group, int player, Look &look)
{
	int least = kUnreached;
	for (Way &way : group.ways)
	{
		if (actor->radius > way.wide * FRACUNIT || actor->height > way.tall * FRACUNIT || gametic < way.hold.until)
			continue;
		const int at = way.line < 0 ? ComputeWayPlace(way.path, look.x, look.y, Sixteenths(actor->z), kWayReach, 24 * kUnit) : PlaceAtLine(actor, (int)(&group - g_groups), way, look);
		// [Doruk-Aksoy] At a walk's end the map goes on, but in the middle of a mouth the way does.
		if (at < 0 || (way.line < 0 && way.through.id == 0 && at == (int)way.path.size() - 1))
			continue;
		group.use.Note(way.to, gametic);
		const Field field = FieldAt(group, way.to, player);
		if (field.near == NULL && group.useFar.Sized())
			group.useFar.Note(way.to, gametic);
		if (field.here == kUnreached)
			continue;
		const int total = field.here + ComputeWayCost(way.path, (size_t)at);
		if (total >= least || (look.field.here != kUnreached && total > look.field.here + (field.kind == look.field.kind ? 0 : kKindSlack)))
			continue;
		least = total;
		look.way = &way;
		look.wayAt = at;
	}
}

} // namespace

bool Follows(const AActor *actor)
{
	// [Doruk-Aksoy] Choosing A_fua_Chase stands for the flag (features/fine-chase), so its jams are settled by the same rules.
	return ComputeFollows(Setting(), (actor->fua_flags & FUAF_SMARTCHASE) != 0 || actor->FuaCourse.awake, (actor->fua_flags & FUAF_NOSMARTCHASE) != 0);
}

bool MapsServe(AActor *actor)
{
	AActor *target = actor->target;
	if (!(actor->flags3 & MF3_ISMONSTER) || target == NULL || target->player == NULL || target->player->mo != target || target->health <= 0 ||
		(actor->flags & MF_SKULLFLY) || (actor->flags2 & MF2_CANTLEAVEFLOORPIC) || actor->Speed == 0)
		return false;
	if (actor->flags & (MF_FLOAT | MF_NOGRAVITY))
		return Flies(actor);
	return actor->MaxStepHeight >= 24 * FRACUNIT && actor->MaxDropOffHeight >= 24 * FRACUNIT &&
		(actor->z <= actor->floorz || (actor->flags2 & MF2_ONMOBJ) || zx::slopewalk::OnSlope(actor));
}

// [Doruk-Aksoy] Looks the monster up, noting it as a user of its size's maps; false without a way to its target.
bool LookUp(AActor *actor, Look &look, bool anyAngle)
{
	const int64_t start = CallNs();
	g_stats.asks++;
	const int g = GroupOf(actor);
	if (g < 0)
	{
		g_stats.tooBig++;
		return false;
	}
	Group &group = g_groups[g];
	look.group = &group;
	const Served served = Serve(actor, g);
	look.apart = served == kPenned;
	if (served != kServed)
	{
		(look.apart ? g_stats.penned : g_stats.unread)++;
		return false;
	}
	const Target &aim = TargetOf(group, actor->target);
	const Cells &target = aim.cells;
	// [Doruk-Aksoy] A player stands nowhere the maps know for a moment at most, so nobody takes it for being apart.
	if (target.count == 0)
	{
		g_stats.noRoute++;
		return false;
	}
	look.x = Sixteenths(actor->x);
	look.y = Sixteenths(actor->y);
	look.cells = CellsOf(group, actor);
	const int player = (int)(actor->target->player - players);
	// [Doruk-Aksoy] On a way over what the maps do not show, only the way tells it anything.
	if (!group.ways.empty() && !OnMap(group, look.cells, actor))
	{
		look.cells.count = 0;
		look.straight = false;
		look.field = Field{ &group, NULL, kUnreached, 0 };
		FindWay(actor, group, player, look);
		g_stats.noCell += look.way == NULL;
		g_stats.routes += look.way != NULL;
		return look.way != NULL;
	}
	if (look.cells.count == 0)
	{
		g_stats.noCell++;
		return false;
	}
	bool together = false;
	for (int k = 0; k < look.cells.count; k++)
	{
		const int32_t area = group.areas.Of(NodeAt(group, look.cells.at[k]));
		together |= std::find(aim.served.begin(), aim.served.end(), area) != aim.served.end();
	}
	look.apart = !together;
	if (!together)
	{
		if (!group.ways.empty())
		{
			look.straight = false;
			look.field = Field{ &group, NULL, kUnreached, 0 };
			FindWay(actor, group, player, look);
			if (look.way != NULL)
			{
				g_stats.routes++;
				return true;
			}
		}
		g_stats.noRoute++;
		g_stats.apart++;
		g_stats.askNs += CallNs() - start;
		return false;
	}
	look.straight = anyAngle ? LineClear(look, target, *actor->target) : StraightClear(look, target);
	if (look.straight && !fua_dev_smartchase)
	{
		g_stats.routes++;
		g_stats.askNs += CallNs() - start;
		return true;
	}
	// [Doruk-Aksoy] Only who has a way that bends is noted, since the maps have nothing to say to the others.
	const Cells all = look.cells;
	for (int k = 0; k < all.count; k++)
		group.use.Note(all.at[k], gametic);
	KeepNearest(group, player, look);
	if (look.field.near == NULL && !group.useFar.Sized())
		group.useFar.Reset((int)g_grid.Cells());
	for (int k = 0; k < all.count && look.field.near == NULL; k++)
		group.useFar.Note(all.at[k], gametic);
	if (!group.ways.empty())
		FindWay(actor, group, player, look);
	g_stats.askNs += CallNs() - start;
	if (look.field.here == kUnreached && look.way == NULL)
	{
		g_stats.noRoute++;
		return false;
	}
	g_stats.routes++;
	g_stats.nearRoutes += look.field.near != NULL;
	if (fua_dev_smartchase && look.cells.count > 0)
	{
		const unsigned dirs = look.Dirs(0);
		const int turn = ComputeTurnBetween(dirs, ComputeDirToward((actor->target->x - actor->x).Raw(), (actor->target->y - actor->y).Raw()));
		g_stats.detours += look.field.here * 5 > ComputeStraightCost(g_grid, look.cells.at[0], target.at[0]) * 6;
		g_stats.turned45 += turn == 1;
		g_stats.turned90 += turn >= 2 && turn < 8;
	}
	return true;
}

namespace {

DirOrder OrderFor(AActor *actor, const Look &look)
{
	const int64_t start = CallNs();
	const DirOrder order = ComputeDirOrder(look.Dirs(0), look.Dirs(kSlack), (actor->target->x - actor->x).Raw(), (actor->target->y - actor->y).Raw(),
		actor->movedir, ((uint32_t)pr_smartchase() << 16) | ((uint32_t)pr_smartchase() << 8) | (uint32_t)pr_smartchase());
	g_stats.askNs += CallNs() - start;
	return order;
}

void Trace(AActor *actor, const char *what, const Look &look, const DirOrder &order)
{
	if (fua_dev_smartchase_trace == 0 || actor->tid != fua_dev_smartchase_trace)
		return;
	FString dirs;
	for (int k = 0; k < order.count; k++)
		dirs.AppendFormat("%d", order.dirs[k]);
	Printf("smartchase tic %d %s: at (%d, %d) dist %d ways %s, going %d for %d, count %d, blocked by %s\n", gametic, what, (int)(actor->x.Raw() >> 16), (int)(actor->y.Raw() >> 16), look.field.here, dirs.GetChars(),
		actor->movedir, actor->FuaRoute, actor->movecount, actor->BlockingMobj != NULL ? actor->BlockingMobj->GetClass()->TypeName.GetChars() : "none");
}

uint8_t StrayCalls() { return (uint8_t)(2 + pr_smartchase() % (kStrayCalls - 1)); }

} // namespace

// [Doruk-Aksoy] One ordinary chase step in a direction.
static Outcome Walk(AActor *actor, int dir)
{
	actor->movedir = (SBYTE)dir;
	if (P_SmartMove(actor))
		return kMoved;
	// [Doruk-Aksoy] P_Move clears the direction where a special line was in the way, such as a door still opening.
	return actor->movedir == DI_NODIR || actor->BlockingMobj != NULL ? kByActor : kByWall;
}

Outcome WalkTo(AActor *actor, int64_t dx, int64_t dy)
{
	g_aimed = actor;
	g_aimX = FromSixteenths(dx).Raw();
	g_aimY = FromSixteenths(dy).Raw();
	const Outcome outcome = Walk(actor, ComputeDirToward(dx, dy));
	g_aimed = NULL;
	return outcome;
}

// [Doruk-Aksoy] One step out of the cell in a direction the map gave, lining up first where the way is narrow, and how long to keep it.
static Outcome TryDir(AActor *actor, const Look &look, int dir)
{
	const Links &links = look.group->links;
	const int cell = look.CellFor(dir);
	// [Doruk-Aksoy] A lift that is not there yet is waited for like a monster in the way.
	const Outcome refused = !g_grid.waits.empty() && (g_grid.waits[(size_t)cell] || g_grid.waits[(size_t)(cell + kDirY[dir] * g_grid.w + kDirX[dir])]) ? kByActor : kByWall;
	int64_t ex, ey;
	ComputeExitPoint(g_grid, links, cell, dir, look.x, look.y, ex, ey);
	const bool there = std::abs(ex - look.x) <= kLinedUp && std::abs(ey - look.y) <= kLinedUp;
	const bool inside = ComputeCellAt(g_grid, look.x, look.y) == cell - g_grid.LayerOf(cell) * g_grid.PerLayer();
	if (there || (inside && ComputeRunsOn(g_grid, links, cell, dir, look.x, look.y)))
	{
		int calls = 1;
		if (inside)
		{
			const int run = ComputeRun(g_grid, links, cell, dir, look.x, look.y, kRunCells, [&look](int on) { return look.field.Dist(on); });
			calls = ComputeLegCalls(g_grid, cell, dir, run, look.x, look.y, Sixteenths(actor->Speed) * zx::chasetrim::StepScale());
		}
		const Outcome outcome = Walk(actor, dir);
		if (outcome == kMoved && actor->movedir != DI_NODIR)
			actor->FuaRoute = (BYTE)calls;
		return outcome == kByWall ? refused : outcome;
	}
	// [Doruk-Aksoy] Straight to the crossing point, else along one axis and then the other.
	const int64_t dx = FromSixteenths(ex).Raw() - actor->x.Raw(), dy = FromSixteenths(ey).Raw() - actor->y.Raw();
	const int64_t ways[3][2] = { { dx, dy }, { kDirX[dir] != 0 ? 0 : dx, kDirX[dir] != 0 ? dy : 0 }, { kDirX[dir] != 0 ? dx : 0, kDirX[dir] != 0 ? 0 : dy } };
	for (const int64_t *way : ways)
	{
		if (std::max(std::abs(way[0]), std::abs(way[1])) < FRACUNIT / 16)
			continue;
		g_aimed = actor;
		g_aimX = way[0];
		g_aimY = way[1];
		const Outcome outcome = Walk(actor, ComputeDirToward(way[0], way[1]));
		g_aimed = NULL;
		g_stats.aims++;
		g_stats.aimSteps += outcome == kMoved;
		if (outcome == kMoved && actor->movedir != DI_NODIR)
			actor->FuaRoute = 1;
		if (outcome != kByWall)
			return outcome;
	}
	return refused;
}

namespace {

// [Doruk-Aksoy] What came of a look at the map: a step, a wait for a monster asked to give way, or neither, which leaves it to the plain chase.
enum Taken { kTaken, kWaits, kRefused };

// [Doruk-Aksoy] Takes the first way of the order that is free, else settles it with those in its way; a monster every way refused though no monster stood there leaves the map alone for a while.
Taken TakeOne(AActor *actor, const Look &look, const DirOrder &order)
{
	bool walls = order.count > 0;
	AActor *by[8] = {};
	for (int k = 0; k < order.count; k++)
	{
		const Outcome outcome = TryDir(actor, look, order.dirs[k]);
		if (outcome == kMoved)
		{
			zx::netreplication::SendWalkerTurned(actor);
			return kTaken;
		}
		walls &= outcome == kByWall;
		by[k] = actor->BlockingMobj;
	}
	// [Doruk-Aksoy] In a jam a refusal may name nobody though a monster is why.
	if (walls && actor->FuaJam == 0)
	{
		actor->FuaRoute = ComputeRouteDropped(kDropReplans);
		g_stats.dropped++;
		Trace(actor, "finds only walls", look, order);
		return kRefused;
	}
	return MeetCrowd(actor, look, order, by) ? kWaits : kRefused;
}

// [Doruk-Aksoy] Refusals by walls in a row after which a way is gone.
const int kWayRefusals = 12;

// [Doruk-Aksoy] Whether somebody stands where a line would send a walker, which then leaves it behind the line.
bool LandingTaken(const AActor *actor, const WayPoint &land)
{
	const fixed_t x = FromSixteenths(land.x), y = FromSixteenths(land.y), z = FromSixteenths(land.z);
	FBlockThingsIterator it(FBoundingBox(x, y, actor->radius));
	while (const AActor *other = it.Next())
	{
		const fixed_t reach = actor->radius + other->radius;
		if (other != actor && (other->flags & MF_SOLID) && abs(other->x - x) < reach && abs(other->y - y) < reach && other->z < z + actor->height && other->z + other->height > z)
			return true;
	}
	return false;
}

// [Doruk-Aksoy] What came of a walker on its way through a mouth: not in it yet, waiting for who stands where it comes out, left to the plain chase after long, or through.
enum Passing { kOutside, kHeldIn, kGivesUp, kThrough };
Passing GoThrough(AActor *actor, Way &way)
{
	const Mouths *const pair = MouthsOf(way);
	const WayPoint here = { Sixteenths(actor->x), Sixteenths(actor->y), Sixteenths(actor->z) };
	if (pair == NULL || !ComputeInMouth(*pair, way.through.mouth, here, Sixteenths(actor->height)))
		return kOutside;
	// [Doruk-Aksoy] Just where it would come out, else where one from its side was found to stand.
	const WayPoint exits[2] = { ComputeMouthExit(*pair, way.through.mouth, way.through.side, here.x, here.y), way.land };
	bool taken = false;
	for (const WayPoint &exit : exits)
	{
		const WayPoint to = { exit.x, exit.y, way.land.z };
		if (LandingTaken(actor, to))
		{
			taken = true;
			continue;
		}
		const fixed_t was = actor->z;
		fixed_t floor = FromSixteenths(to.z);
		FCheckPosition tm;
		const bool stands = StandsAt(actor, to.x, to.y, actor->height, floor, true, tm);
		actor->z = was;
		if (!stands || !P_TeleportMove(actor, FromSixteenths(to.x), FromSixteenths(to.y), floor, false))
			continue;
		ComputeWaitsForLanding(way.hold, false, gametic);
		if (zx::net::IsServer())
			zx::netsnapshot::NoteTeleport(actor, false);
		g_stats.passed++;
		return kThrough;
	}
	if (taken && ComputeWaitsForLanding(way.hold, true, gametic))
		return kHeldIn;
	return kGivesUp;
}

// [Doruk-Aksoy] A step along the learnt way it is at, waiting behind others there, since beside it there may be nothing to stand on.
Taken TakeWay(AActor *actor, const Look &look)
{
	Way &way = *look.way;
	const int g = (int)(look.group - g_groups);
	// [Doruk-Aksoy] A line that sends monsters nowhere any more is no way.
	if (way.line >= 0 && !SendsMonsters(lines[way.line]))
	{
		DropWay(g, &way);
		return kRefused;
	}
	const WayPoint here = { look.x, look.y, Sixteenths(actor->z) };
	WayPoint to, nearer;
	bool held = false;
	const int64_t stride = Sixteenths(actor->Speed) * zx::chasetrim::StepScale();
	if (way.through.id != 0)
	{
		const Passing passing = GoThrough(actor, way);
		if (passing == kThrough || passing == kGivesUp)
			return passing == kThrough ? kTaken : kRefused;
		held = passing == kHeldIn;
		to = way.path.back();
		nearer = way.path[(size_t)look.wayAt];
	}
	else if (way.line >= 0)
	{
		const std::pair<WayPoint, WayPoint> sides = CrossingFrom(g, way.line, here);
		to = sides.second;
		nearer = sides.first;
		const bool behind = BehindLine(actor, way.line);
		if (behind || FromLine(actor, way.line) <= stride)
		{
			const bool taken = LandingTaken(actor, way.land);
			held = ComputeWaitsForLanding(way.hold, taken, gametic);
			// [Doruk-Aksoy] Its landing spot has been taken for long, so the plain chase has the walkers for a while.
			if (taken && !held)
				return kRefused;
		}
		// [Doruk-Aksoy] Behind it others may keep it from stepping back to cross it again, so the line takes it from there.
		if (behind && !held)
		{
			const fixed_t x = actor->x, y = actor->y;
			P_ActivateLine(&lines[way.line], actor, 0, SPAC_MCross);
			return actor->x != x || actor->y != y ? kTaken : kRefused;
		}
	}
	else
	{
		to = way.path[(size_t)ComputeWayNext(way.path, look.wayAt, here.x, here.y, stride)];
		nearer = way.path[(size_t)look.wayAt];
	}
	const int64_t dx = to.x - here.x, dy = to.y - here.y;
	Outcome outcome = held ? kByActor : WalkTo(actor, dx, dy);
	if (outcome == kByWall && (nearer.x != here.x || nearer.y != here.y))
		outcome = WalkTo(actor, nearer.x - here.x, nearer.y - here.y);
	// [Doruk-Aksoy] Past another walker along one axis where that goes on, else now and then any way the plain chase finds, which steps off nothing either.
	if (outcome == kByActor && !held && dx != 0 && dy != 0)
	{
		const bool alongX = std::abs(dx) > std::abs(dy);
		outcome = WalkTo(actor, alongX ? dx : 0, alongX ? 0 : dy);
		if (outcome != kMoved)
			outcome = WalkTo(actor, alongX ? 0 : dx, alongX ? dy : 0) == kMoved ? kMoved : kByActor;
	}
	if (outcome == kMoved)
	{
		way.refused = 0;
		g_stats.waySteps++;
		if (actor->movedir != DI_NODIR)
			actor->FuaRoute = 1;
		zx::netreplication::SendWalkerTurned(actor);
		if (way.through.id != 0)
			GoThrough(actor, way);
		return kTaken;
	}
	if (outcome == kByActor)
	{
		g_stats.wayWaits++;
		if (held || (pr_smartchase() & 3) != 0)
			return kWaits;
		actor->FuaRoute = 2 + (pr_smartchase() & 1);
		return kRefused;
	}
	g_stats.wayRefused++;
	if (++way.refused >= kWayRefusals)
		DropWay(g, &way);
	return kRefused;
}

} // namespace

bool PassMouth(AActor *actor)
{
	const int g = GroupOf(actor);
	if (g < 0)
		return false;
	const WayPoint here = { Sixteenths(actor->x), Sixteenths(actor->y), Sixteenths(actor->z) };
	// [Doruk-Aksoy] By the side it is nearest to of the mouth it is in.
	Way *best = NULL;
	int64_t least = 0;
	for (Way &way : g_groups[g].ways)
	{
		const Mouths *const pair = MouthsOf(way);
		if (pair == NULL || actor->radius > way.wide * FRACUNIT || actor->height > way.tall * FRACUNIT || gametic < way.hold.until || !ComputeInMouth(*pair, way.through.mouth, here, Sixteenths(actor->height)))
			continue;
		const int64_t away = std::max(std::abs(way.path[0].x - here.x), std::abs(way.path[0].y - here.y));
		if (best != NULL && away >= least)
			continue;
		best = &way;
		least = away;
	}
	return best != NULL && GoThrough(actor, *best) == kThrough;
}

void BendStep(int speed, fixed_t &deltax, fixed_t &deltay)
{
	int64_t x, y;
	ComputeStepToward(g_aimX, g_aimY, speed, x, y);
	deltax = fixed_t::FromRaw(x);
	deltay = fixed_t::FromRaw(y);
}

// [Doruk-Aksoy] Whether a monster no way led from has nothing new to ask: nothing opened since, its target is the same player, and it is not the one time in 16 it asks anyway.
static bool StillApart(AActor *actor)
{
	const int g = GroupOf(actor);
	return g >= 0 && actor->target != NULL && actor->target->player != NULL &&
		actor->FuaRoute == ComputeRouteApart(g_groups[g].Openings(), (int)(actor->target->player - players)) && (pr_smartchase() & 15) != 0;
}

bool Turn(AActor *actor, fixed_t &deltax, fixed_t &deltay)
{
	const bool follows = Follows(actor);
	if (!follows && !fua_dev_smartchase)
		return false;
	if (ComputeIsApart(actor->FuaRoute))
	{
		if (StillApart(actor))
		{
			g_chase = kChaseNoRoute;
			g_stats.spared++;
			return false;
		}
	}
	else if (ComputeRouteStaysDropped(actor->FuaRoute))
	{
		Trace(actor, "leaves the map alone", Look(), DirOrder());
		return false;
	}
	actor->FuaRoute = 0;
	// [Doruk-Aksoy] An offset other than its target's means it flees, strafes or walks to a goal.
	g_chase = kChaseOther;
	if (!MapsServe(actor) || deltax != actor->target->x - actor->x || deltay != actor->target->y - actor->y)
		return false;
	if (!g_built || g_refused)
	{
		g_wanted |= follows;
		return false;
	}
	g_stats.choices++;
	g_stats.turns += follows;
	if (follows && GroupOf(actor) >= 0)
		TryWays(actor, GroupOf(actor));
	Look look;
	const bool route = LookUp(actor, look);
	g_chase = !route ? kChaseNoRoute : look.straight ? kChaseStraight : kChaseRoute;
	if (!route && follows && look.apart)
		actor->FuaRoute = ComputeRouteApart(look.group->Openings(), (int)(actor->target->player - players));
	if (!route || !follows)
		return false;
	if (look.straight)
	{
		g_stats.straight++;
		return false;
	}
	if (look.way != NULL)
	{
		const int olddir = actor->movedir;
		if (TakeWay(actor, look) == kRefused)
		{
			actor->movedir = (SBYTE)olddir;
			return false;
		}
		g_stats.followed++;
		actor->movecount = pr_smartchase() & 15;
		return true;
	}
	// [Doruk-Aksoy] Now and then it goes its own way.
	if ((pr_smartchase() & 7) == 0)
	{
		g_stats.leftAlone++;
		actor->FuaRoute = StrayCalls();
		Trace(actor, "left to chance", look, DirOrder());
		return false;
	}
	const DirOrder order = OrderFor(actor, look);
	if (order.count == 0)
		return false;
	const int olddir = actor->movedir;
	const Taken taken = TakeOne(actor, look, order);
	if (taken != kRefused)
	{
		g_stats.followed += taken == kTaken;
		actor->movecount = pr_smartchase() & 15;
		Trace(actor, taken == kTaken ? "follows" : "waits", look, order);
		return true;
	}
	g_stats.refused++;
	actor->movedir = (SBYTE)olddir;
	Trace(actor, "refused", look, order);
	if (actor->FuaRoute != 0)
		return false;
	actor->FuaRoute = StrayCalls();
	deltax = kDirX[order.dirs[0]] * 64 * FRACUNIT;
	deltay = kDirY[order.dirs[0]] * 64 * FRACUNIT;
	return false;
}

bool Step(AActor *actor)
{
	if (!ComputeOnLeg(actor->FuaRoute))
		return P_SmartMove(actor);
	if (!ComputeLegEnds(actor->FuaRoute))
	{
		if (P_SmartMove(actor))
			return true;
		actor->FuaRoute = 0;
		return false;
	}
	actor->FuaRoute = 0;
	Look look;
	if (!g_built || g_refused || !Follows(actor) || !MapsServe(actor) || actor->movedir == DI_NODIR || !LookUp(actor, look))
		return P_SmartMove(actor);
	g_stats.legs++;
	g_chase = look.straight ? kChaseStraight : kChaseRoute;
	// [Doruk-Aksoy] From here on today's walk gets there, which the re-plan that follows takes.
	if (look.straight)
		return false;
	if (look.way != NULL)
		return TakeWay(actor, look) != kRefused;
	const DirOrder order = OrderFor(actor, look);
	if (order.count == 0)
		return P_SmartMove(actor);
	const Taken taken = TakeOne(actor, look, order);
	if (taken != kRefused)
	{
		g_stats.legTurns += taken == kTaken;
		Trace(actor, taken == kTaken ? "turns" : "waits", look, order);
		return true;
	}
	g_stats.legRefused++;
	Trace(actor, "turn refused", look, order);
	return false;
}

}} // namespace zx::smartchase
