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
#include "features/fine-chase/computation/stance_compute.h"
#include "features/fine-chase/computation/steer_compute.h"
#include "features/net-replication/actorstate.h"
#include "features/net-session/netrole.h"
#include "features/smart-chase/follow.h"
#include "features/smart-chase/smartchase.h"
#include "features/smooth-steps/smoothsteps.h"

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

// [Doruk-Aksoy] It sidesteps round a target within this many sixteenths.
const int64_t kStrafeReach = 1024 * kUnit;
// [Doruk-Aksoy] The shortest and the longest it goes on backing away, and the longest stretch of sidestepping.
const int kBackTics = 30, kBackMore = 31, kLegMost = 90;
// [Doruk-Aksoy] Frames of its walk looked along for one to start on.
const int kWalkFrames = 32;

// [Doruk-Aksoy] While it lives the monster walks at another speed.
class SpeedAs
{
public:
	SpeedAs(AActor *actor, fixed_t speed) : actor(actor), own(actor->Speed), other(speed)
	{
		if (speed > 0)
			actor->Speed = speed;
	}
	~SpeedAs()
	{
		// [Doruk-Aksoy] What a line it crossed set stands.
		if (other > 0 && actor->Speed == other)
			actor->Speed = own;
	}
private:
	AActor *const actor;
	const fixed_t own, other;
};

uint32_t TurnMost(const AActor *actor, uint32_t rate)
{
	return ComputeTurnMost(rate, std::max(smoothsteps::TicsAhead(actor), 1) * chasetrim::StepScale());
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

// [Doruk-Aksoy] Backs away from a target in plain view, or sidesteps round one it can walk straight to, facing it; false to walk as ever.
bool Dance(AActor *actor, const Gait &gait, int64_t stride, uint32_t most)
{
	Course &course = actor->FuaCourse;
	const int64_t keep = Sixteenths(gait.keep);
	const int64_t distance = ComputeAway(Sixteenths(actor->target->x) - Sixteenths(actor->x), Sixteenths(actor->target->y) - Sixteenths(actor->y));
	const int now = level.maptime;
	if ((!gait.sidesteps && keep <= 0) || (distance >= kStrafeReach && distance >= keep * 3 / 2) || !P_CheckSight(actor, actor->target, SF_SEEPASTBLOCKEVERYTHING))
	{
		course.backing = false;
		course.legSide = 0;
		return false;
	}
	const angle_t to = actor->AngleTo(actor->target);
	const bool sidesteps = gait.sidesteps && course.direct;
	if (!sidesteps)
		course.legSide = 0;
	const bool backs = ComputeBacks(course.backing, ComputeTimeOver(course.backUntil, now, kBackTics + kBackMore), distance, keep);
	if (backs && !course.backing)
		course.backUntil = now + kBackTics + (pr_finechase() & kBackMore);
	course.backing = backs;
	if (sidesteps && ComputeTimeOver(course.legUntil, now, kLegMost))
	{
		const Leg leg = ComputeLeg(pr_finechase(), course.legSide);
		course.legSide = (int8_t)leg.side;
		course.legUntil = now + leg.tics;
	}
	if (!backs && course.legSide == 0)
		return false;
	const int tries = backs ? kBackTries : 2;
	for (int k = 0; k < tries; k++)
	{
		const int side = k == 0 || backs ? course.legSide : -course.legSide;
		const angle_t heading = to + (angle_t)(backs ? ComputeBackTry(side, k) : ComputeStrafe(side, distance, keep, kStrafeReach));
		const Outcome outcome = StepAt(actor, heading, backs ? stride * 3 / 4 : stride);
		// [Doruk-Aksoy] P_SmartMove drops the direction where it leads onto a hurting floor, and P_Move at a door it used.
		if (outcome != kMoved && actor->movedir != DI_NODIR)
			continue;
		if (k > 0 || actor->movedir == DI_NODIR)
		{
			course.legSide = (int8_t)-course.legSide;
			course.legUntil = std::max(course.legUntil, now + kBackTics);
		}
		actor->angle = ComputeTurned(actor->angle, to, most);
		course.detour = 0;
		course.stuck = 0;
		return true;
	}
	if (!backs)
	{
		// [Doruk-Aksoy] No room on either side: straight on for a while.
		course.legSide = 0;
		course.legUntil = now + kBackTics;
		return false;
	}
	// [Doruk-Aksoy] With its back to a wall it stands and faces the target.
	actor->angle = ComputeTurned(actor->angle, to, most);
	return true;
}

void Steer(AActor *actor, const Gait &gait)
{
	// [Doruk-Aksoy] Its attacks come round at the pace A_Chase's turns give them.
	const bool comesRound = --actor->movecount < 0;
	if (comesRound)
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
	const int64_t distance = ComputeAway(dx, dy);
	const angle_t to = R_PointToAngle2(0, 0, FromSixteenths(dx), FromSixteenths(dy)) + (flees ? ANG180 : 0);
	const uint32_t most = TurnMost(actor, gait.turn);
	if (!toGoal && !flees && Dance(actor, gait, stride, most))
		return;
	if (course.jam > 0)
	{
		// [Doruk-Aksoy] It gives and takes way as a smart chaser among the others, its body kept towards where it is going.
		course.jam = toGoal || flees || !UsesMaps(actor) ? 0 : course.jam - 1;
		if (comesRound || !smartchase::Step(actor))
			P_NewChaseDir(actor);
		actor->angle = ComputeTurned(actor->angle, to, most);
		course.calls = 0;
		return;
	}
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
	actor->angle = ComputeTurned(actor->angle, wanted, most);
	const uint32_t apart = ComputeApart(actor->angle, wanted);
	const int share = flees || course.direct ? ComputeStride(apart) : ComputeStrideNear(apart, most, distance, stride);
	const int64_t length = std::min(stride * share / 256, flees ? stride : distance);
	if (length <= 0)
		return;
	if (StepAt(actor, course.tight ? to : actor->angle, length) == kMoved)
	{
		course.stuck = 0;
		course.free += course.detour == 0 && course.free < 255;
		// [Doruk-Aksoy] P_SmartMove drops the direction where it leads onto a hurting floor or off a shared lift.
		if (actor->movedir == DI_NODIR)
			TurnAside(actor);
		return;
	}
	course.calls = 0;
	// [Doruk-Aksoy] A door or another special line stands in the way and was used.
	const bool usedLine = actor->movedir == DI_NODIR;
	if (actor->BlockingMobj == NULL)
	{
		const Slides slides = ComputeSlides(dx, dy, stride);
		for (int k = 0; k < slides.count && !flees; k++)
		{
			if (WalkTo(actor, slides.x[k], slides.y[k]) != kMoved)
				continue;
			course.detour = 0;
			course.stuck = 0;
			return;
		}
	}
	if (usedLine)
		return;
	// [Doruk-Aksoy] One that found every heading refused lately asks less and less often.
	if (!ComputeLooksRound(course.stuck, pr_finechase()))
		return;
	const bool amongOthers = actor->BlockingMobj != NULL;
	const int roll = pr_finechase();
	if (ComputePicksSide(course.side, course.free))
		course.side = (int8_t)SideFor(actor, to);
	course.free = 0;
	// [Doruk-Aksoy] Its own way may be open while it still turns there, and it side-steps along while its body comes round.
	if (!course.tight && ComputeApart(actor->angle, to) > 5 * kDegree && StepAt(actor, to, std::min(stride, flees ? stride : distance)) == kMoved)
	{
		course.detour = 0;
		course.stuck = 0;
		return;
	}
	for (int k = 0; k < kDetours; k++)
	{
		const int32_t detour = ComputeDetour(course.side, k);
		const angle_t heading = to + (angle_t)detour;
		if (!ComputeTries(detour, amongOthers, roll) || StepAt(actor, heading, stride) != kMoved)
			continue;
		course.side = detour < 0 ? -1 : 1;
		course.detour = detour;
		course.hold = (uint8_t)(2 + (pr_finechase() & 3));
		course.stuck = 0;
		actor->angle = ComputeTurned(actor->angle, heading, most);
		return;
	}
	course.detour = 0;
	course.stuck += course.stuck < 255;
	if (!toGoal && !flees && UsesMaps(actor))
		course.jam = (uint8_t)ComputeJamCalls(course.stuck, amongOthers, roll >> 3);
	if (course.jam > 0)
		course.stuck = 0;
}

} // namespace

void Walk(AActor *actor, const Gait &gait)
{
	const int before = actor->movedir;
	{
		const SpeedAs speed(actor, gait.speed);
		Steer(actor, gait);
	}
	if (actor->movedir != before)
		zx::netreplication::SendWalkerTurned(actor);
}

void Watch(AActor *actor, const Gait &gait)
{
	if (actor->target != NULL)
		actor->angle = ComputeTurned(actor->angle, actor->AngleTo(actor->target), TurnMost(actor, gait.turn));
}

bool Aiming(const AActor *actor)
{
	return actor->FuaCourse.aim != 0;
}

Aim TakeAim(AActor *actor, const Gait &gait)
{
	uint8_t &left = actor->FuaCourse.aim;
	if (!gait.aims)
		return kFire;
	const angle_t to = actor->AngleTo(actor->target);
	const uint32_t turn = TurnMost(actor, gait.aim), apart = ComputeApart(actor->angle, to);
	const bool begins = left == 0, sees = begins || (P_CheckSight(actor, actor->target, SF_SEEPASTBLOCKEVERYTHING) && !actor->IsFriend(actor->target));
	if (sees && apart <= turn)
	{
		left = 0;
		actor->angle = to;
		return kFire;
	}
	if (begins)
		left = ComputeAimCalls(apart, turn);
	if (!sees || --left == 0)
	{
		// [Doruk-Aksoy] It walks a while before it thinks of attacking again.
		left = 0;
		actor->movecount = pr_finechase() & 15;
		return kLost;
	}
	actor->angle = ComputeTurned(actor->angle, to, turn);
	return kTurning;
}

bool StartsElsewhere(AActor *actor, FState *calling, bool staggers)
{
	Course &course = actor->FuaCourse;
	if (actor->target == NULL || course.awake || zx::net::InClientMode())
		return false;
	course.awake = true;
	if (!staggers || calling != actor->state)
		return false;
	// [Doruk-Aksoy] Only along frames of the same picture that all call this function, so nothing else a See state does is passed.
	FState *frames[kWalkFrames];
	int count = 0;
	for (FState *at = calling; count < kWalkFrames && at != NULL && at->ActionFunc == calling->ActionFunc && at->sprite == calling->sprite && (count == 0 || at != calling); at = at->GetNextState())
		frames[count++] = at;
	const int pick = pr_finechase(count);
	if (pick == 0)
		return false;
	zx::netreplication::SendThingFrame(actor, frames[pick]);
	actor->SetState(frames[pick]);
	return true;
}

void NoteAwake(AActor *actor)
{
	actor->FuaCourse.awake = actor->FuaCourse.awake && actor->target != NULL;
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
