// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/smart-chase/smartchase.h"

#include <algorithm>
#include <cstdlib>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <utility>
#include <vector>

#include "actor.h"
#include "d_player.h"
#include "doomstat.h"
#include "m_random.h"
#include "p_enemy.h"
#include "p_local.h"
#include "features/chase-trim/computation/chasetrim_compute.h"
#include "features/net-replication/actorstate.h"
#include "features/smart-chase/computation/crowd_compute.h"
#include "features/smart-chase/follow.h"
#include "features/smart-chase/maps.h"
#include "features/actor-hold/actorhold.h"

static FRandom pr_smartcrowd("FuaSmartCrowd");

// [Doruk-Aksoy] Whether monsters in each other's way settle who goes first, off to measure the maps alone.
CVAR(Bool, fua_dev_smartchase_crowd, true, CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY)

EXTERN_CVAR(Int, fua_dev_smartchase_trace)

namespace zx { namespace smartchase {

namespace {

// [Doruk-Aksoy] How near, in units, a target ends every wait.
const int kNearTarget = 384;
// [Doruk-Aksoy] Refusals in a row by the same monster and tics near one spot before it is asked to give way, and the longest wait for it to move.
const int kAskAfter = 3, kAskStuck = 35, kFreshTics = 20;
// [Doruk-Aksoy] Longest a monster gives way, how many behind it may be asked in turn to make room, and how long before it is asked again.
const int kYieldTics = 70, kYieldDepth = 4, kYieldAgain = 75;

// [Doruk-Aksoy] A monster noted without holding on to it: gone as soon as its record is.
struct Noted
{
	const AActor *actor = NULL;
	uint16_t number = 0;
};

// [Doruk-Aksoy] How many in its way are remembered, all watched by one that waits.
const int kAhead = 4;

// [Doruk-Aksoy] What is remembered of a monster in a jam, from the first one that refused it until it is a cell away.
struct Jam
{
	AActor *owner = NULL;
	Anchor anchor;
	// [Doruk-Aksoy] Who refused it last, with others in its way, how many times in a row the first did, and the place, in sixteenths, it wants to get to and how far that is.
	Noted by[kAhead];
	int times = 0;
	int64_t wantX = 0, wantY = 0, off = INT64_MAX;
	// [Doruk-Aksoy] Its wait for one it asked to move, over at until, and what it saw then.
	int until = 0, mapsSeen = 0;
	Sight sight = {};
	// [Doruk-Aksoy] Whom it gives way to, until when, when it may be asked again, and how many were asked before it.
	Noted to;
	int yieldUntil = 0, yieldAgain = 0, depth = 0;
	// [Doruk-Aksoy] Whether it found no room at its last try, so who asked it looks elsewhere.
	bool noRoom = false;
};
std::deque<Jam> g_jams;			// an actor's FuaJam is its place here plus one, and a place never moves
std::vector<uint16_t> g_freeJams;

Jam *JamOf(const AActor *actor)
{
	const size_t index = actor->FuaJam;
	return index > 0 && index <= g_jams.size() && g_jams[index - 1].owner == actor ? &g_jams[index - 1] : NULL;
}

// [Doruk-Aksoy] The record of a noted monster, NULL once either is gone.
Jam *JamOf(const Noted &noted)
{
	return noted.number > 0 && noted.number <= g_jams.size() && g_jams[noted.number - 1].owner == noted.actor ? &g_jams[noted.number - 1] : NULL;
}

Noted Note(const Jam &jam)
{
	Noted noted;
	noted.actor = jam.owner;
	noted.number = jam.owner->FuaJam;
	return noted;
}

// [Doruk-Aksoy] Its record, made on first use; NULL once 65535 monsters hold one.
Jam *JamFor(AActor *actor)
{
	if (Jam *jam = JamOf(actor))
		return jam;
	size_t index;
	if (!g_freeJams.empty())
	{
		index = g_freeJams.back();
		g_freeJams.pop_back();
	}
	else if (g_jams.size() < UINT16_MAX)
	{
		g_jams.push_back(Jam());
		index = g_jams.size();
	}
	else
		return NULL;
	Jam &jam = g_jams[index - 1];
	jam = Jam();
	jam.owner = actor;
	actor->FuaJam = (uint16_t)index;
	ComputeStaysNear(jam.anchor, Sixteenths(actor->x), Sixteenths(actor->y), gametic);
	return &jam;
}

// [Doruk-Aksoy] Another walker on a route of its own, which can be expected to move on, as a held one is not.
bool OnRoute(AActor *actor)
{
	return actor != NULL && actor->health > 0 && !zx::actorhold::Held(actor) && Follows(actor) && MapsServe(actor) && GroupOf(actor) >= 0;
}

Sight SightOf(AActor *actor, const Jam &jam, unsigned dirs)
{
	const fixedvec2 to = actor->Vec2To(actor->target);
	const int64_t dx = to.x.Raw(), dy = to.y.Raw();
	Sight sight = { actor->x.Raw(), actor->y.Raw(), 0, (AActor *)actor->target, actor->health, dirs,
		zx::chasetrim::ComputeAproxDistance(dx, dy) < (int64_t)kNearTarget << 16 };
	for (const Noted &by : jam.by)
	{
		const Jam *other = JamOf(by);
		const bool there = other != NULL && other->owner->health > 0;
		sight.ahead = ComputeSeen(sight.ahead, there ? other->owner->x.Raw() : 0, there ? other->owner->y.Raw() : 0);
	}
	return sight;
}

// [Doruk-Aksoy] One line of what a traced monster does about the others, for fua_dev_smartchase_trace.
void Say(const AActor *actor, const char *what, const AActor *other, int64_t x, int64_t y)
{
	if (fua_dev_smartchase_trace == 0 || actor->tid != fua_dev_smartchase_trace)
		return;
	const Jam *jam = JamOf(actor);
	Printf("crowd tic %d %s#%d at (%d, %d) %s %s#%d for (%d, %d), stuck %d\n", gametic, actor->GetClass()->TypeName.GetChars(), (int)actor->FuaJam, (int)(actor->x.Raw() >> 16), (int)(actor->y.Raw() >> 16), what,
		other != NULL ? other->GetClass()->TypeName.GetChars() : "none", other != NULL ? (int)other->FuaJam : 0, (int)(x / kUnit), (int)(y / kUnit), jam != NULL ? jam->anchor.stuck : 0);
}

// [Doruk-Aksoy] Asks a monster to give way to another, unless it did so for someone else a moment ago; whether it now does.
bool Ask(Jam &who, const Jam &to, int depth)
{
	if (JamOf(who.to) == &to)
		return true;
	if (JamOf(who.to) != NULL || gametic < who.yieldAgain)
		return false;
	who.to = Note(to);
	who.yieldUntil = gametic + kYieldTics;
	who.yieldAgain = gametic + kYieldAgain;
	who.depth = depth;
	who.noRoom = false;
	who.until = 0;
	g_stats.asked++;
	Say(to.owner, "asks", who.owner, to.wantX, to.wantY);
	return true;
}

// [Doruk-Aksoy] Goes that far one way along an axis, or what a wall leaves of a step, or what room there is up to another monster.
bool Shuffle(AActor *actor, int dir, int64_t far)
{
	const int64_t step = std::min<int64_t>(far, Sixteenths(actor->Speed));
	for (int64_t part = step; part >= kUnit; part /= 2)
	{
		if (WalkTo(actor, kDirX[dir] * part, kDirY[dir] * part) == kMoved)
			return true;
		if (AActor *const by = actor->BlockingMobj)
		{
			const fixedvec2 to = actor->Vec2To(by);
			const int64_t room = std::min(step, ComputeRoomTo(dir, Sixteenths(to.x), Sixteenths(to.y), Sixteenths(by->radius + actor->radius)));
			return room >= kUnit && room < part && WalkTo(actor, kDirX[dir] * room, kDirY[dir] * room) == kMoved;
		}
	}
	return false;
}

// [Doruk-Aksoy] One step out of the place another wants, by the shortest way no wall shuts; whoever stands in that way is asked in turn, and waited for.
void StepAside(AActor *actor, Jam &jam, const Jam &to, int64_t radii)
{
	const Shift shift = ComputeShift(Sixteenths(actor->x) - to.wantX, Sixteenths(actor->y) - to.wantY, radii, 0xff);
	const int olddir = actor->movedir;
	for (int k = 0; k < shift.count; k++)
	{
		const int d = shift.dirs[k];
		if (Shuffle(actor, d, shift.far[k]))
		{
			zx::netreplication::SendWalkerTurned(actor);
			jam.noRoom = false;
			g_stats.yields++;
			Say(actor, "makes way for", to.owner, to.wantX, to.wantY);
			return;
		}
		AActor *const by = actor->BlockingMobj;
		if (by == NULL || by == to.owner || !OnRoute(by) || jam.depth + 1 >= kYieldDepth)
			continue;
		Jam *const next = JamFor(by);
		if (next == NULL || (next->noRoom && JamOf(next->to) == &jam))
			continue;
		jam.wantX = Sixteenths(actor->x) + kDirX[d] * shift.far[k];
		jam.wantY = Sixteenths(actor->y) + kDirY[d] * shift.far[k];
		if (Ask(*next, jam, jam.depth + 1))
		{
			actor->movedir = (SBYTE)olddir;
			Say(actor, "waits for room by", by, jam.wantX, jam.wantY);
			return;
		}
	}
	actor->movedir = (SBYTE)olddir;
	jam.noRoom = true;
	g_stats.yieldRefused++;
	Say(actor, "has no room for", to.owner, to.wantX, to.wantY);
}

// [Doruk-Aksoy] Whether it still gives way: out of the place the other wants, then still until that one is past.
bool GivesWay(AActor *actor, Jam &jam)
{
	if (jam.to.number == 0)
		return false;
	const Jam *to = JamOf(jam.to);
	if (to != NULL && gametic < jam.yieldUntil)
	{
		const AActor *other = to->owner;
		const int64_t radii = Sixteenths(actor->radius + other->radius);
		if (ComputeBeside(Sixteenths(actor->x) - to->wantX, Sixteenths(actor->y) - to->wantY, radii, 0))
		{
			StepAside(actor, jam, *to, radii);
			return true;
		}
		const fixedvec2 off = other->Vec2To(actor);
		if (ComputeBeside(Sixteenths(off.x), Sixteenths(off.y), radii, kCell))
			return true;
	}
	jam.to = Noted();
	return false;
}

bool StillWaits(AActor *actor, Jam &jam)
{
	if (jam.until == 0)
		return false;
	unsigned dirs = jam.sight.dirs;
	if (jam.mapsSeen != g_mapsDone)
	{
		jam.mapsSeen = g_mapsDone;
		Look look;
		dirs = LookUp(actor, look) && !look.straight ? look.Dirs(0) : 0xffu;
	}
	if (ComputeStillWaits(jam.sight, SightOf(actor, jam, dirs), gametic, jam.until))
		return true;
	jam.until = 0;
	return false;
}

} // namespace

bool Holds(AActor *actor)
{
	NoteCall(actor);
	if (actor->FuaJam == 0)
		return false;
	Jam *jam = JamOf(actor);
	const bool near = jam != NULL && OnRoute(actor) && ComputeStaysNear(jam->anchor, Sixteenths(actor->x), Sixteenths(actor->y), gametic);
	if (jam == NULL || (!near && (jam->to.number == 0 || !OnRoute(actor))))
	{
		Forget(actor);
		return false;
	}
	if (!GivesWay(actor, *jam) && !StillWaits(actor, *jam))
		return false;
	// [Doruk-Aksoy] Its count to the next attack goes round at the pace of a monster stuck in the plain chase.
	if (--actor->movecount < 0)
		actor->movecount = pr_smartcrowd() % 11;
	g_chase = kChaseHeld;
	g_stats.held++;
	return true;
}

bool MeetCrowd(AActor *actor, const Look &look, const DirOrder &order, AActor *const (&by)[8])
{
	if (!fua_dev_smartchase_crowd)
		return false;
	Jam *const jam = JamFor(actor);
	if (jam == NULL)
		return false;
	const int first = order.dirs[0];
	ComputeExitPoint(g_grid, look.group->links, look.CellFor(first), first, look.x, look.y, jam->wantX, jam->wantY);
	jam->off = std::max(std::abs(look.x - jam->wantX), std::abs(look.y - jam->wantY));
	// [Doruk-Aksoy] Lined up already, it wants the place its next whole step ends.
	if (jam->off <= kLinedUp)
	{
		jam->wantX = look.x + kDirX[first] * Sixteenths(actor->Speed);
		jam->wantY = look.y + kDirY[first] * Sixteenths(actor->Speed);
	}
	const Claim mine = { look.field.here, jam->off, actor->FuaJam };
	// [Doruk-Aksoy] Everyone in its way on a route, the first that is nearer the target, and the first that is not.
	Jam *ahead = NULL, *beside = NULL;
	Noted seen[kAhead];
	int count = 0;
	for (int k = 0; k < order.count && count < kAhead; k++)
	{
		if (!OnRoute(by[k]) || std::find(by, by + k, by[k]) != by + k)
			continue;
		Jam *const other = JamFor(by[k]);
		if (other == NULL)
			return false;
		seen[count++] = Note(*other);
		// [Doruk-Aksoy] One that waits for this one or gives way to it is not waited for.
		const bool waitsForMe = (other->until > gametic && other->by[0].actor == actor) || JamOf(other->to) == jam;
		const int cell = CellOf(*look.group, by[k]);
		const Claim theirs = { cell >= 0 ? look.field.Dist(cell) : kUnreached, other->off, by[k]->FuaJam };
		Jam *&place = !waitsForMe && !ComputeGoesFirst(mine, theirs) ? ahead : beside;
		if (place == NULL)
			place = other;
	}
	if (count == 0)
		return false;
	Jam *const other = ahead != NULL ? ahead : beside;
	jam->times = jam->by[0].actor == other->owner ? jam->times + 1 : 1;
	std::swap(seen[0], *std::find_if(seen, seen + count, [other](const Noted &n) { return n.actor == other->owner; }));
	std::copy(seen, seen + kAhead, jam->by);
	// [Doruk-Aksoy] It asks once refused often enough, or at once whoever gives way to it already, and never close to its target.
	const bool asks = ahead == NULL && ((jam->times >= kAskAfter && jam->anchor.stuck >= kAskStuck) || JamOf(other->to) == jam);
	if (asks)
		jam->sight = SightOf(actor, *jam, look.Dirs(kSlack));
	if (!asks || jam->sight.close || !Ask(*other, *jam, 0) || other->noRoom)
	{
		Say(actor, ahead != NULL ? "is behind" : "is held up by", other->owner, jam->wantX, jam->wantY);
		return false;
	}
	jam->until = gametic + kFreshTics;
	jam->mapsSeen = g_mapsDone;
	Say(actor, "waits for way by", other->owner, jam->wantX, jam->wantY);
	actor->movedir = (SBYTE)first;
	actor->FuaRoute = 1;
	return true;
}

void Forget(AActor *actor)
{
	if (Jam *jam = JamOf(actor))
	{
		jam->owner = NULL;
		g_freeJams.push_back(actor->FuaJam);
	}
	actor->FuaJam = 0;
}

void ForgetCrowd()
{
	g_jams.clear();
	g_freeJams.clear();
}

}} // namespace zx::smartchase
