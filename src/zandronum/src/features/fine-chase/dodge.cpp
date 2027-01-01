// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/fine-chase/dodge.h"

#include <algorithm>
#include <cstdint>

#include "actor.h"
#include "d_player.h"
#include "g_level.h"
#include "info.h"
#include "m_random.h"
#include "p_local.h"
#include "features/fine-chase/computation/dodge_compute.h"
#include "features/fine-chase/pool.h"
#include "features/net-session/netrole.h"
#include "features/smart-chase/computation/walklinks_compute.h"
#include "features/smart-chase/follow.h"
#include "features/smooth-steps/smoothsteps.h"

static FRandom pr_dodge("FuaDodge");

namespace zx { namespace finechase {

namespace {

using smartchase::kUnit;
using smartchase::Sixteenths;
using smartchase::FromSixteenths;

// [Doruk-Aksoy] It thinks of dodging once in this many tics, looks this many ahead, and leaves this much room, in sixteenths, between itself and a shot.
const int kAgain = 18, kMostTics = 105;
const int64_t kRoom = 12 * kUnit;

// [Doruk-Aksoy] A shot it means to dodge: where it was fired from and how it flies, in sixteenths, how near it may pass, and when to step aside.
struct Shot
{
	int64_t x, y, vx, vy, reach;
	int from = 0, until = -1;
	int side = 0;		// it steps to, 0 until it starts
};
const int kShots = 6;

struct Dodger
{
	AActor *owner = NULL;
	int chance = 0, again = 0, shots = 0;
	Shot shot[kShots];
};
Pool<Dodger, &Course::dodger> g_dodgers;

} // namespace

void WatchForShots(AActor *actor)
{
	if (g_dodgers.Of(actor) != NULL)
		return;
	const int chance = OwnShare(actor, AMETA_FuaDodgeChance, AMETA_FuaDodgeChanceMost);
	if (chance <= 0)
		return;
	if (Dodger *dodger = g_dodgers.For(actor))
		dodger->chance = chance;
}

void ShotFired(AActor *missile)
{
	const AActor *shooter = missile->target;
	if (g_dodgers.items.empty() || shooter == NULL || !(missile->flags & MF_MISSILE) || zx::net::InClientMode())
		return;
	const int64_t vx = Sixteenths(missile->velx), vy = Sixteenths(missile->vely);
	for (Dodger &dodger : g_dodgers.items)
	{
		AActor *actor = dodger.owner;
		if (actor == NULL || actor->health <= 0 || actor->target == NULL || (shooter != actor->target && shooter->player == NULL) || actor->IsFriend(missile->target))
			continue;
		// [Doruk-Aksoy] A time further ahead than any it sets is left from another level's clock.
		if (level.maptime < dodger.again && dodger.again <= level.maptime + kAgain)
			continue;
		const int64_t reach = Sixteenths(actor->radius + missile->radius) + kRoom;
		const fixedvec2 off = missile->Vec2To(actor);
		const Threat threat = ComputeThreat(Sixteenths(off.x), Sixteenths(off.y), vx, vy, reach, kMostTics);
		if (threat.tics == 0)
			continue;
		const fixed_t z = missile->z + missile->velz * threat.tics;
		if (z > actor->z + actor->height || z + missile->height < actor->z || !P_CheckSight(actor, missile, SF_SEEPASTBLOCKEVERYTHING))
			continue;
		dodger.again = level.maptime + kAgain;
		if (pr_dodge(100) >= dodger.chance)
			continue;
		const int64_t pace = Sixteenths(actor->Speed) * 3 / 2 / std::max(smoothsteps::TicsAhead(actor), 1);
		const DodgeTimes times = ComputeDodgeTimes(level.maptime, threat, pace);
		Shot &shot = dodger.shot[dodger.shots++ % kShots];
		shot.x = Sixteenths(missile->x);
		shot.y = Sixteenths(missile->y);
		shot.vx = vx;
		shot.vy = vy;
		shot.reach = reach;
		shot.from = times.from;
		shot.until = times.until;
		shot.side = 0;
	}
}

bool Dodging(const AActor *actor, angle_t &heading)
{
	Dodger *dodger = g_dodgers.Of(actor);
	if (dodger == NULL)
		return false;
	for (Shot &shot : dodger->shot)
	{
		if (level.maptime < shot.from || level.maptime > shot.until)
			continue;
		// [Doruk-Aksoy] It walked on since the shot was fired, and may be out of its way by now.
		const Threat threat = ComputeThreat(Sixteenths(actor->x) - shot.x, Sixteenths(actor->y) - shot.y, shot.vx, shot.vy, shot.reach, 2 * kMostTics);
		if (threat.tics == 0)
			continue;
		if (shot.side == 0)
			shot.side = threat.side;
		heading = R_PointToAngle2(0, 0, FromSixteenths(shot.vx), FromSixteenths(shot.vy)) + (shot.side > 0 ? ANG90 : ANG270);
		return true;
	}
	return false;
}

void DodgeOtherWay(AActor *actor)
{
	if (Dodger *dodger = g_dodgers.Of(actor))
		for (Shot &shot : dodger->shot)
			if (level.maptime >= shot.from && level.maptime <= shot.until)
				shot.side = -shot.side;
}

void ForgetDodger(AActor *actor) { g_dodgers.Forget(actor); }

void ForgetDodgers() { g_dodgers.Clear(); }

}} // namespace zx::finechase
