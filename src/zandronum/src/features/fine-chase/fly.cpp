// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/fine-chase/fly.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>

#include "actor.h"
#include "d_player.h"
#include "g_level.h"
#include "info.h"
#include "m_random.h"
#include "p_3dfloors.h"
#include "p_local.h"
#include "p_trace.h"
#include "features/chase-trim/chasetrim.h"
#include "features/fine-chase/computation/fly_compute.h"
#include "features/fine-chase/computation/steer_compute.h"
#include "features/net-replication/actorstate.h"
#include "features/net-session/netrole.h"
#include "features/smart-chase/computation/sightlines_compute.h"
#include "features/smart-chase/maps.h"
#include "features/smooth-steps/smoothsteps.h"

static FRandom pr_dive("FuaDive");

namespace zx { namespace finechase {

namespace {

using smartchase::Sixteenths;
using smartchase::FromSixteenths;
using smartchase::kUnit;

// [Doruk-Aksoy] How far ahead, in map units, a flyer looks for edges, and at every how many.
const int kLookAhead = 288, kLookEvery = 32;
// [Doruk-Aksoy] Cells of a mapped way it looks along, the same and what it flies until it looks again.
const int kAheadCells = 13;
const int64_t kMargin = 8 * kUnit;
const int64_t kRawUnit = 65536;
// [Doruk-Aksoy] How long at least it climbs back before the next dive.
const int kClimbTics = 70, kClimbMore = 127;
// [Doruk-Aksoy] Tics a height it picked holds without a chase call, as in its attacks.
const int kHolds = 35;
// [Doruk-Aksoy] Refused on every side for so many calls while it flies off, it picks another way.
const int kPeelStuck = 3;

// [Doruk-Aksoy] The floor and the ceiling at a point round an actor's middle, 3D floors among them.
void RoomAt(const AActor *actor, fixed_t x, fixed_t y, int64_t &floor, int64_t &ceiling)
{
	const sector_t *sector = P_PointInSector(x, y);
	const int64_t middle = Sixteenths(actor->z + actor->height / 2);
	int64_t low = Sixteenths(sector->floorplane.ZatPoint(x, y)), high = Sixteenths(sector->ceilingplane.ZatPoint(x, y));
	for (unsigned k = 0; k < sector->e->XFloor.ffloors.Size(); k++)
	{
		const F3DFloor *slab = sector->e->XFloor.ffloors[k];
		if ((slab->flags & (FF_SOLID | FF_EXISTS)) != (FF_SOLID | FF_EXISTS))
			continue;
		const int64_t top = Sixteenths(slab->top.plane->ZatPoint(x, y)), bottom = Sixteenths(slab->bottom.plane->ZatPoint(x, y));
		if ((top + bottom) / 2 <= middle)
			low = std::max(low, top);
		else
			high = std::min(high, bottom);
	}
	floor = std::max(floor, low);
	ceiling = std::min(ceiling, high);
}

// [Doruk-Aksoy] How far a way is free of walls, up to this many map units, and at least a unit.
int64_t RoomAlong(AActor *actor, angle_t way, int most)
{
	const unsigned fine = way >> ANGLETOFINESHIFT;
	FTraceResults hit;
	return Trace(actor->x, actor->y, actor->z + actor->height / 2, actor->Sector, finecosine[fine], finesine[fine], 0, most * FRACUNIT, 0, ML_BLOCKING | ML_BLOCKMONSTERS | ML_BLOCKEVERYTHING, actor, hit) ? Sixteenths(hit.Distance) : most * kUnit;
}

// [Doruk-Aksoy] Whether it is up near the height it last picked, as a dive starts from there.
bool IsUp(const AActor *actor, int64_t cruise)
{
	const Course &course = actor->FuaCourse;
	return level.maptime < course.heightUntil && Sixteenths(actor->z) > course.height - cruise / 4;
}

} // namespace

void LookAlong(AActor *actor, const int *cells, int count)
{
	Course &course = actor->FuaCourse;
	course.aheadFloor = course.aheadCeiling = 0;
	if (!(actor->flags & MF_FLOAT) || count <= 0)
		return;
	int64_t floor = Sixteenths(actor->floorz), ceiling = Sixteenths(actor->ceilingz);
	for (int k = 0; k < std::min(count, kAheadCells); k++)
	{
		int64_t x, y;
		smartchase::ComputeCellMiddle(smartchase::g_grid, cells[k], x, y);
		RoomAt(actor, FromSixteenths(x), FromSixteenths(y), floor, ceiling);
	}
	course.aheadFloor = (int32_t)floor;
	course.aheadCeiling = (int32_t)ceiling;
}

// [Doruk-Aksoy] How far across the ground a target is, seen from the actor.
static int64_t AwayFrom(const AActor *actor, const AActor *target)
{
	const fixedvec2 to = actor->Vec2To(target);
	return ComputeAway(Sixteenths(to.x), Sixteenths(to.y));
}

bool PickHeight(AActor *actor, angle_t heading, int64_t distance)
{
	const AActor *target = actor->target;
	if (!(actor->flags & MF_FLOAT) || target == NULL)
		return false;
	Course &course = actor->FuaCourse;
	const int now = level.maptime;
	// [Doruk-Aksoy] Its way forward in a tic.
	const int64_t pace = Sixteenths(actor->Speed) * chasetrim::StepScale() / std::max(smoothsteps::TicsAhead(actor), 1);
	const int64_t cruise = (int64_t)actor->GetClass()->Meta.GetMetaInt(AMETA_FuaCruiseHeight) * kUnit;
	int64_t wanted = Sixteenths(target->z + actor->height / 2);
	bool dives = false;
	int due = ComputeClimbTics(distance, pace);
	if (cruise > 0)
	{
		const int64_t off = AwayFrom(actor, target), touch = Sixteenths(actor->radius + target->radius) + 24 * kUnit;
		if (course.diving && (now >= course.diveUntil || now < course.diveUntil - kMostDiveTics || off <= touch))
		{
			course.diving = false;
			course.diveUntil = now + kClimbTics + (pr_dive() & kClimbMore);
		}
		// [Doruk-Aksoy] A time further ahead than any it sets is left from another level's clock.
		else if (!course.diving && (now >= course.diveUntil || now < course.diveUntil - kClimbTics - kClimbMore) &&
			ComputeDives(off, cruise, IsUp(actor, cruise) && P_CheckSight(actor, actor->target, SF_SEEPASTBLOCKEVERYTHING)))
		{
			course.diving = true;
			course.diveUntil = now + ComputeDiveTics(off, pace * 3 / 2);
		}
		dives = course.diving;
		if (!dives)
			wanted = Sixteenths(target->z + target->height) + cruise;
		due = dives ? ComputeClimbTics(course.diveUntil - now, 1) : kMostClimbTics;
	}
	int64_t floor = Sixteenths(actor->floorz), ceiling = Sixteenths(actor->ceilingz);
	if (!course.direct && course.aheadCeiling != course.aheadFloor)
	{
		floor = std::max<int64_t>(floor, course.aheadFloor);
		ceiling = std::min<int64_t>(ceiling, course.aheadCeiling);
	}
	const int64_t tall = Sixteenths(actor->height);
	// [Doruk-Aksoy] How far ahead the first edge is that it has to go over or under, below 0 without one.
	int edge = ComputeFlyHeight(wanted, floor, ceiling, tall, kMargin) != wanted ? 0 : -1;
	const unsigned fine = heading >> ANGLETOFINESHIFT;
	const int most = (int)std::min<int64_t>((distance + Sixteenths(actor->radius)) / kUnit, kLookAhead);
	// [Doruk-Aksoy] By its middle and by both its sides.
	for (int ahead = kLookEvery; ahead <= most; ahead += kLookEvery)
	{
		for (int side = -1; side <= 1; side++)
			RoomAt(actor, actor->x + ahead * finecosine[fine] - side * FixedMul(actor->radius, finesine[fine]), actor->y + ahead * finesine[fine] + side * FixedMul(actor->radius, finecosine[fine]), floor, ceiling);
		if (edge < 0 && ComputeFlyHeight(wanted, floor, ceiling, tall, kMargin) != wanted)
			edge = ahead;
	}
	if (edge >= 0)
		due = std::min(due, ComputeClimbTics((edge - kLookEvery) * kUnit - Sixteenths(actor->radius), pace));
	// [Doruk-Aksoy] Off the ground first, as nothing lifts a flyer that rests on it.
	if (actor->z <= actor->floorz && wanted > Sixteenths(actor->z) && actor->z + actor->height + FRACUNIT <= actor->ceilingz)
		actor->z += FRACUNIT;
	course.height = (int32_t)ComputeFlyHeight(wanted, floor, ceiling, tall, kMargin);
	course.heightUntil = now + kHolds;
	course.due = now + due;
	return dives;
}

bool PeelsOff(AActor *actor)
{
	Course &course = actor->FuaCourse;
	const int64_t cruise = (int64_t)actor->GetClass()->Meta.GetMetaInt(AMETA_FuaCruiseHeight) * kUnit;
	const bool peeled = course.peels && course.stuck < kPeelStuck;
	course.peels = false;
	if (!(actor->flags & MF_FLOAT) || course.diving || actor->target == NULL)
		return false;
	const int left = course.diveUntil - level.maptime;
	const AActor *target = actor->target;
	if (!ComputePeels(AwayFrom(actor, target), cruise, left > 0 && left <= kClimbTics + kClimbMore))
		return false;
	if (!peeled)
	{
		const int64_t enough = cruise * 2 + Sixteenths(actor->radius);
		int64_t room[kPeelWays];
		for (int way = 0; way < kPeelWays; way++)
			room[way] = RoomAlong(actor, actor->angle + ComputePeelWay(way), (int)(enough / kUnit));
		course.peel = actor->angle + ComputePeelWay(ComputePeelPick(room, enough));
	}
	return course.peels = true;
}

bool Soar(AActor *actor)
{
	Course &course = actor->FuaCourse;
	if (!course.awake || !(actor->flags3 & MF3_ISMONSTER))
		return false;
	const int left = course.heightUntil - level.maptime;
	const bool holds = left > 0 && left <= kHolds;
	const int64_t wanted = FromSixteenths(holds ? course.height : Sixteenths(actor->target->z + actor->height / 2)).Raw();
	const int64_t gap = wanted - actor->z.Raw(), quick = (int64_t)actor->FloatSpeed.Raw() * 3 / 2;
	course.climb = (int32_t)ComputeClimb(course.climb, gap, ComputeClimbMost(gap, holds ? course.due - level.maptime : kMostClimbTics, quick / 2, course.diving ? quick * 3 : quick));
	// [Doruk-Aksoy] Within a unit of its height it hangs still, and sends nothing.
	if (std::abs(course.climb) < kRawUnit / 16 && std::abs(wanted - (int64_t)actor->z.Raw()) < kRawUnit)
	{
		course.climb = 0;
		return true;
	}
	actor->z += fixed_t::FromRaw(course.climb);
	zx::netreplication::SendSoared(actor);
	return true;
}

bool LeanDrawn(AActor &live, angle_t facing, angle_t &roll, angle_t &prevRoll)
{
	const int most = live.GetClass()->ActorInfo->Fields.FuaBankAngle;
	if (most == 0 || live.health <= 0)
		return false;
	// [Doruk-Aksoy] The copy may take an actor more than once a tic.
	if (live.FuaBank.tic != level.maptime)
		live.FuaBank = ComputeBank(live.FuaBank, facing, most * (int32_t)kDegree, level.maptime);
	// [Doruk-Aksoy] A roll above zero lowers its right side, a turn above zero is to its left.
	prevRoll -= (angle_t)live.FuaBank.before;
	roll -= (angle_t)live.FuaBank.lean;
	return live.FuaBank.before != 0 || live.FuaBank.lean != 0;
}

}} // namespace zx::finechase
