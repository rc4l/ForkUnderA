// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/compat-rules/computation/compatrules_compute.h"

#include <cstdint>

namespace zx { namespace compatrules {

namespace {

int64_t Clamp(int64_t v, int64_t limit)
{
	return v < -limit ? -limit : (v > limit ? limit : v);
}

} // namespace

int64_t ComputeSkullCeilingVelZ(int64_t velz, bool skullFly, bool noSoulCeilBounce)
{
	if (!noSoulCeilBounce && skullFly) velz = -velz;
	if (velz > 0) velz = 0;
	if (noSoulCeilBounce && skullFly) velz = -velz;
	return velz;
}

bool ComputeImpactActivates(bool missile, bool hitscanSwitches)
{
	return !(missile && hitscanSwitches);
}

bool ComputeRefusesProjectileSwitch(bool hitscanSwitches, bool projectileCross, bool lineImpact, bool missile)
{
	return hitscanSwitches && projectileCross && lineImpact && missile;
}

bool ComputeLetsMissileTeleport(bool teleportSpecial, bool lineCross, bool projectileCross, bool missile, bool monsterProjLines)
{
	return teleportSpecial && lineCross && projectileCross && missile && !monsterProjLines;
}

bool ComputeMonsterProjSpecial(int special)
{
	switch (special)
	{
	case kDoorRaise:
	case kPlatDownWaitUpStay:
	case kPlatDownWaitUpStayLip:
	case kTeleport:
	case kTeleportNoFog:
	case kTeleportLine:
		return true;
	default:
		return false;
	}
}

bool ComputeMonsterProjCrosses(bool activated, bool monsterProjLines, bool doomGame, bool missile, bool anyCross, int special)
{
	return !activated && monsterProjLines && doomGame && missile && !anyCross && ComputeMonsterProjSpecial(special);
}

bool ComputeMeleeChecksHeight(bool noVerticalMeleeRange, bool noPassMobj, bool infiniteMelee)
{
	return !noVerticalMeleeRange && !noPassMobj && !infiniteMelee;
}

bool ComputeUseBlocks(bool hasSpecial, bool useBlocking, bool boomUseBlocking, bool passUse)
{
	return hasSpecial && (useBlocking || (boomUseBlocking && !passUse));
}

bool ComputeUsePassesThrough(bool useThrough, bool passUse)
{
	return useThrough || passUse;
}

bool ComputeStrictUse(bool useBlocking, bool boomUseBlocking)
{
	return useBlocking || boomUseBlocking;
}

bool ComputePassUse(bool passThrough, bool reservedBit, bool compatReservedLineFlag)
{
	return passThrough && !(reservedBit && compatReservedLineFlag);
}

bool ComputePusherMoves(bool windThrust, bool noClip, bool sentient, bool shootable, bool flyingPlayer, bool mbfMonsterMove, bool constantPusher)
{
	const bool zdoom = windThrust && !noClip;
	if (!mbfMonsterMove) return zdoom;
	return (zdoom || sentient || shootable) && !(constantPusher && noClip) && !flyingPlayer;
}

ScrollCarry ComputeScrollCarry(int64_t velx, int64_t vely, int64_t movex, int64_t movey, int64_t scrollx, int64_t scrolly,
	int64_t carriedx, int64_t carriedy, int64_t carryStop, int64_t maxmove, bool strict)
{
	ScrollCarry out = { velx, vely, movex, movey, false };
	if (strict)
	{
		if (scrollx != 0) { out.velx += carriedx; out.scrollMove = true; }
		if (scrolly != 0) { out.vely += carriedy; out.scrollMove = true; }
		if (out.scrollMove)
		{
			out.velx = Clamp(out.velx, maxmove);
			out.vely = Clamp(out.vely, maxmove);
		}
		out.movex = out.velx;
		out.movey = out.vely;
		return out;
	}
	int64_t addx = scrollx, addy = scrolly;
	if ((scrollx < 0 ? -scrollx : scrollx) > carryStop) { addx = carriedx; out.velx += addx; out.scrollMove = true; }
	if ((scrolly < 0 ? -scrolly : scrolly) > carryStop) { addy = carriedy; out.vely += addy; out.scrollMove = true; }
	out.movex += addx;
	out.movey += addy;
	return out;
}

bool ComputeScrollSkipsAboveFloor(bool strict, int64_t waterheight, int64_t floorheight, int64_t z)
{
	return strict ? (waterheight <= floorheight || z >= waterheight) : (waterheight > floorheight && z >= waterheight);
}

bool ComputeAveragesScrollers(bool strict, bool player, bool boomScroll)
{
	return !strict && (player || !boomScroll);
}

bool ComputeStopsAtRest(bool hasPlayer, bool voodoo, bool playerMoving, bool carried, bool voodooCarry)
{
	return !hasPlayer || !playerMoving || (voodoo && !(voodooCarry && carried));
}

bool ComputeCountsAsKill(bool countKill, bool friendly, bool compatSoulCount, bool noCountLost)
{
	return countKill && !friendly && !(compatSoulCount && noCountLost);
}

int ComputeVanillaPointOnLineSide(int64_t x, int64_t y, int64_t v1x, int64_t v1y, int64_t dx, int64_t dy)
{
	if (dx == 0) return x <= v1x ? dy > 0 : dy < 0;
	if (dy == 0) return y <= v1y ? dx < 0 : dx > 0;
	// [Doruk-Aksoy] The line's deltas keep 8 fraction bits, truncated toward zero, and every product is cut to 32 bits, as UZDoom's MulScale does.
	const int32_t px = (int32_t)(x - v1x), py = (int32_t)(y - v1y);
	const int32_t left = (int32_t)(((int64_t)(int32_t)(dy / 256) * px) >> 16);
	const int32_t right = (int32_t)(((int64_t)py * (int32_t)(dx / 256)) >> 16);
	return right < left ? 0 : 1;
}

}} // namespace zx::compatrules
