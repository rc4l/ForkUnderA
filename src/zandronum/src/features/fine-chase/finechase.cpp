// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/fine-chase/finechase.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>

#include "actor.h"
#include "d_player.h"
#include "doomstat.h"
#include "g_level.h"
#include "info.h"
#include "m_random.h"
#include "p_enemy.h"
#include "p_local.h"
#include "tables.h"
#include "features/chase-trim/chasetrim.h"
#include "features/fine-chase/computation/steer_compute.h"
#include "features/net-replication/actorstate.h"
#include "features/smart-chase/follow.h"

static FRandom pr_finechase("FuaFineChase");

namespace zx { namespace finechase {

namespace {

using namespace zx::smartchase;

// [Doruk-Aksoy] Cells of a way looked along for the farthest point in a straight line.
const int kAheadCells = 14;
// [Doruk-Aksoy] Most chase calls between looks at the map.
const int kMostCalls = 6;
const int32_t kSwayMost = 14 * kDegree;
// [Doruk-Aksoy] Within this many sixteenths of its point a walker sways less.
const int64_t kSwayReach = 256 * kUnit;

// [Doruk-Aksoy] The tics until the next step, past states that last none.
int TicsAhead(const AActor *actor)
{
	int tics = actor->tics;
	const FState *state = actor->state;
	for (int k = 0; tics == 0 && state != NULL && k < 8; k++)
	{
		state = state->GetNextState();
		tics = state != NULL ? state->GetTics() : 0;
	}
	return std::max(tics, 1);
}

bool Flees(AActor *actor)
{
	const AActor *target = actor->target;
	return target != NULL && !(actor->flags6 & MF6_NOFEAR) && ((target->player != NULL && (target->player->cheats & CF_FRIGHTENING)) ||
		(actor->flags4 & MF4_FRIGHTENED) || (target->flags8 & MF8_FRIGHTENING));
}

// [Doruk-Aksoy] The server's setting and the monster's own refusal hold here too, while its choice of function stands for +FUA_SMARTCHASE.
bool UsesMaps(AActor *actor)
{
	if (Setting() == 0 || (actor->fua_flags & FUAF_NOSMARTCHASE) || !MapsServe(actor) || GroupOf(actor) < 0)
		return false;
	if (g_built && !g_refused)
		return true;
	g_wanted = true;
	return false;
}

void Set(Course &course, int64_t x, int64_t y, bool tight)
{
	course.x = (int32_t)x;
	course.y = (int32_t)y;
	course.direct = false;
	course.tight = tight;
}

// [Doruk-Aksoy] Asks the map where to walk straight to now.
void Plan(AActor *actor, Course &course)
{
	course.direct = true;
	course.tight = false;
	Look look;
	TryWays(actor, GroupOf(actor));
	if (!LookUp(actor, look, true) || look.straight)
		return;
	if (look.way != NULL)
	{
		const Way &way = *look.way;
		const WayPoint here = { look.x, look.y, Sixteenths(actor->z) };
		const WayPoint to = way.line >= 0 ? CrossingFrom((int)(look.group - g_groups), way.line, here).second :
			way.path[(size_t)ComputeWayNext(way.path, look.wayAt, here.x, here.y, Sixteenths(actor->Speed) * chasetrim::StepScale())];
		Set(course, to.x, to.y, true);
		return;
	}
	const Links &links = look.group->links;
	const int facing = (int)((actor->angle + ANG45 / 2) >> 29), cell = look.cells.at[0];
	int64_t x, y;
	if (ComputeFarthest(g_grid, links, cell, look.x, look.y, kAheadCells, facing, [&look](int at) { return look.field.Dirs(at, 0); }, x, y))
	{
		Set(course, x, y, false);
		return;
	}
	// [Doruk-Aksoy] Through a narrow gap by the middle of what is free, then on out of it.
	const unsigned ways = look.field.Dirs(cell, 0);
	if (ways == 0)
		return;
	int dir = 0;
	while (!(ways >> dir & 1))
		dir++;
	ComputeExitPoint(g_grid, links, cell, dir, look.x, look.y, x, y);
	if (std::abs(x - look.x) <= kLinedUp && std::abs(y - look.y) <= kLinedUp)
	{
		x = look.x + kDirX[dir] * kCell / 2;
		y = look.y + kDirY[dir] * kCell / 2;
	}
	Set(course, x, y, true);
}

Outcome StepAt(AActor *actor, angle_t heading, int64_t length)
{
	const unsigned fine = heading >> ANGLETOFINESHIFT;
	return WalkTo(actor, (length * finecosine[fine].Raw()) >> 16, (length * finesine[fine].Raw()) >> 16);
}

// [Doruk-Aksoy] The side to go round what blocks it: away from the middle of an actor in the way, else either.
int SideFor(const AActor *actor, angle_t wanted)
{
	const AActor *by = actor->BlockingMobj;
	if (by == NULL)
		return (pr_finechase() & 1) ? 1 : -1;
	const angle_t to = R_PointToAngle2(actor->x, actor->y, by->x, by->y);
	return to - wanted < ANG180 ? -1 : 1;
}

void Steer(AActor *actor, const Gait &gait)
{
	// [Doruk-Aksoy] Its attacks come round at the pace A_Chase's turns give them.
	if (--actor->movecount < 0)
		actor->movecount = pr_finechase() & 15;
	// [Doruk-Aksoy] Hanging over a tall ledge it backs off as every monster does.
	if (actor->floorz - actor->dropoffz > actor->MaxDropOffHeight && actor->z <= actor->floorz && !(actor->flags & (MF_DROPOFF | MF_FLOAT)) &&
		!(actor->flags2 & MF2_ONMOBJ) && !(i_compatflags & COMPATF_DROPOFF))
	{
		P_NewChaseDir(actor);
		return;
	}
	Course &course = actor->FuaCourse;
	const bool toGoal = actor->goal != NULL && ((actor->flags5 & MF5_CHASEGOAL) || actor->goal == actor->target);
	const AActor *aim = toGoal ? actor->goal : actor->target;
	if (aim == NULL)
		return;
	const bool flees = !toGoal && Flees(actor);
	const int64_t stride = Sixteenths(actor->Speed) * chasetrim::StepScale();
	const int64_t hx = Sixteenths(actor->x), hy = Sixteenths(actor->y);
	if (toGoal || flees || !UsesMaps(actor))
	{
		course.direct = true;
		course.tight = false;
		course.calls = 0;
	}
	else if (course.calls > 0 && (course.direct || std::max(std::abs(course.x - hx), std::abs(course.y - hy)) > stride))
		course.calls--;
	else
	{
		Plan(actor, course);
		const int64_t away = course.direct ? kSwayReach : std::max(std::abs(course.x - hx), std::abs(course.y - hy));
		course.calls = course.tight || stride == 0 ? 0 : (uint8_t)std::min<int64_t>(kMostCalls, away / stride / 2);
	}

	const int64_t dx = (course.direct ? Sixteenths(aim->x) : course.x) - hx, dy = (course.direct ? Sixteenths(aim->y) : course.y) - hy;
	const int64_t distance = P_AproxDistance(FromSixteenths(dx), FromSixteenths(dy)).Raw() >> 12;
	const angle_t to = R_PointToAngle2(0, 0, FromSixteenths(dx), FromSixteenths(dy)) + (flees ? ANG180 : 0);
	if (course.hold > 0)
		course.hold--;
	else
		course.detour = ComputeEased(course.detour);
	angle_t wanted = to;
	if (!course.tight)
	{
		wanted += (angle_t)course.detour;
		if (gait.sways)
			wanted += (angle_t)ComputeSway((uint32_t)(actor->SpawnPoint[0].Raw() ^ actor->SpawnPoint[1].Raw() * 31) + (uint32_t)actor->tid, level.maptime,
				ComputeSwayMost(kSwayMost, distance, kSwayReach));
	}
	const uint32_t most = (uint32_t)std::min<uint64_t>((uint64_t)gait.turn * TicsAhead(actor) * chasetrim::StepScale(), ANG180);
	actor->angle = ComputeTurned(actor->angle, wanted, most);
	const uint32_t apart = ComputeApart(actor->angle, wanted);
	const int share = flees || course.direct ? ComputeStride(apart) : ComputeStrideNear(apart, most, distance, stride);
	const int64_t length = std::min(stride * share / 256, flees ? stride : distance);
	if (length <= 0)
		return;
	if (StepAt(actor, course.tight ? to : actor->angle, length) == kMoved)
	{
		course.stuck = 0;
		// [Doruk-Aksoy] P_SmartMove drops the direction where it leads onto a hurting floor or off a shared lift.
		if (actor->movedir == DI_NODIR)
			TurnAside(actor);
		return;
	}
	course.calls = 0;
	// [Doruk-Aksoy] A door or another special line stands in the way and was used.
	if (actor->movedir == DI_NODIR)
		return;
	// [Doruk-Aksoy] One that found every heading refused lately asks less and less often.
	if (course.stuck > 2 && ((level.maptime + actor->tid) & 3) != 0)
	{
		course.stuck -= course.stuck > 200;
		return;
	}
	if (course.side == 0 || course.detour == 0)
		course.side = (int8_t)SideFor(actor, to);
	for (int k = 0; k < kDetours; k++)
	{
		const int32_t detour = ComputeDetour(course.side, k);
		const angle_t heading = to + (angle_t)detour;
		if (StepAt(actor, heading, stride) != kMoved)
			continue;
		course.side = detour < 0 ? -1 : 1;
		course.detour = detour;
		course.hold = (uint8_t)(2 + (pr_finechase() & 3));
		course.stuck = 0;
		// [Doruk-Aksoy] It side-steps while its body comes round.
		actor->angle = ComputeTurned(actor->angle, heading, most);
		return;
	}
	course.side = (int8_t)-course.side;
	course.detour = 0;
	course.stuck += course.stuck < 255;
}

} // namespace

void Walk(AActor *actor, const Gait &gait)
{
	const int before = actor->movedir;
	Steer(actor, gait);
	if (actor->movedir != before)
		zx::netreplication::SendWalkerTurned(actor);
}

void TurnAside(AActor *actor)
{
	Course &course = actor->FuaCourse;
	course.side = course.side < 0 ? 1 : -1;
	course.detour = ComputeDetour(course.side, 5 + (pr_finechase() & 1) * 2);
	course.hold = (uint8_t)(4 + (pr_finechase() & 3));
	course.calls = 0;
}

}} // namespace zx::finechase
