// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The rules UZDoom's Nov 2026 compat flags change (uzdoom@51d3520eb3 to uzdoom@4b3f20bdab), decided without the engine.

#ifndef ZX_COMPATRULES_COMPUTE_H
#define ZX_COMPATRULES_COMPUTE_H

#include <cstdint>

namespace zx { namespace compatrules {

// [Doruk-Aksoy] The action specials a Doom II monster's projectile may trigger by crossing under compat_monsterprojlines.
enum
{
	kDoorRaise = 12,
	kPlatDownWaitUpStay = 62,
	kTeleport = 70,
	kTeleportNoFog = 71,
	kPlatDownWaitUpStayLip = 206,
	kTeleportLine = 215,
};

// [Doruk-Aksoy] A charging skull's vertical speed after it meets the ceiling: it bounces down, or with compat_nosoulceilbounce only stops rising before turning (so it never bounces).
int64_t ComputeSkullCeilingVelZ(int64_t velz, bool skullFly, bool noSoulCeilBounce);

// [Doruk-Aksoy] Whether a thing that hits an impact line activates it: with compat_hitscanswitches a projectile never does.
bool ComputeImpactActivates(bool missile, bool hitscanSwitches);

// [Doruk-Aksoy] Whether a projectile crossing a shootable switch is refused under compat_hitscanswitches.
bool ComputeRefusesProjectileSwitch(bool hitscanSwitches, bool projectileCross, bool lineImpact, bool missile);

// [Doruk-Aksoy] Whether a projectile may use a player teleport line, which compat_monsterprojlines leaves to the Doom II rule instead.
bool ComputeLetsMissileTeleport(bool teleportSpecial, bool lineCross, bool projectileCross, bool missile, bool monsterProjLines);

// [Doruk-Aksoy] Whether a line's special is one a monster projectile may trigger under compat_monsterprojlines.
bool ComputeMonsterProjSpecial(int special);

// [Doruk-Aksoy] Whether a projectile that crossed a line without activating it triggers it as a monster would, as Doom II's monster projectiles do (the player weapons' and the first monsters' own projectiles excepted by the caller).
bool ComputeMonsterProjCrosses(bool activated, bool monsterProjLines, bool doomGame, bool missile, bool anyCross, int special);

// [Doruk-Aksoy] Whether a melee attack checks its target's height, which compat_nopassover and compat_infinitemelee turn off.
bool ComputeMeleeChecksHeight(bool noVerticalMeleeRange, bool noPassMobj, bool infiniteMelee);

// [Doruk-Aksoy] Whether a line with a special (or one the map load cleared) stops a use, under compat_useblocking or compat_boomuseblocking without Boom's PassUse.
bool ComputeUseBlocks(bool hasSpecial, bool useBlocking, bool boomUseBlocking, bool passUse);

// [Doruk-Aksoy] Whether a used line lets the use carry on to the lines behind it under either use-blocking rule.
bool ComputeUsePassesThrough(bool useThrough, bool passUse);

// [Doruk-Aksoy] Whether either use-blocking rule decides what a used line lets through.
bool ComputeStrictUse(bool useBlocking, bool boomUseBlocking);

// [Doruk-Aksoy] Whether Boom's PassUse survives a line's translation, which MBF21's reserved bit cancels under compat_reservedlineflag.
bool ComputePassUse(bool passThrough, bool reservedBit, bool compatReservedLineFlag);

// [Doruk-Aksoy] Whether a pusher moves a thing: ZDoom's WINDTHRUST rule, or under compat_mbfmonstermove anything sentient or shootable but a flying player, and for wind and currents nothing with noclip.
bool ComputePusherMoves(bool windThrust, bool noClip, bool sentient, bool shootable, bool flyingPlayer, bool mbfMonsterMove, bool constantPusher);

// [Doruk-Aksoy] An actor's velocity and this tic's move after a scrolling floor carries it; `carried` is the scroll times CARRYFACTOR.
struct ScrollCarry
{
	int64_t velx, vely, movex, movey;
	bool scrollMove;
};

// [Doruk-Aksoy] ZDoom adds a scroll faster than `carryStop` to the velocity and the whole scroll to the move; compat_boomscrollstrict adds any scroll to the velocity, clamps it to `maxmove` and moves by it.
ScrollCarry ComputeScrollCarry(int64_t velx, int64_t vely, int64_t movex, int64_t movey, int64_t scrollx, int64_t scrolly,
	int64_t carriedx, int64_t carriedy, int64_t carryStop, int64_t maxmove, bool strict);

// [Doruk-Aksoy] Whether a thing above a deep-water sector's floor ignores its scroller; compat_boomscrollstrict ignores it unless the thing is under the water.
bool ComputeScrollSkipsAboveFloor(bool strict, int64_t waterheight, int64_t floorheight, int64_t z);

// [Doruk-Aksoy] Whether neighbouring scrollers average rather than add: compat_boomscrollstrict adds them for everything, compat_boomscroll for all but players.
bool ComputeAveragesScrollers(bool strict, bool player, bool boomScroll);

// [Doruk-Aksoy] Whether a thing come to rest stops: always unless its player moves, except that a voodoo doll stops anyway, and under compat_fua_voodoocarry (MBF21) not while a scroller carries it.
bool ComputeStopsAtRest(bool hasPlayer, bool voodoo, bool playerMoving, bool carried, bool voodooCarry);

// [Doruk-Aksoy] Whether a monster counts towards the map's kills; +COMPATSOULCOUNT drops it under compat_nocountlost.
bool ComputeCountsAsKill(bool countKill, bool friendly, bool compatSoulCount, bool noCountLost);

// [Doruk-Aksoy] Vanilla Doom's side of a line, as UZDoom's P_VanillaPointOnLineSide gives it under compat_pointonline (uzdoom@39b18a3447, its math as of uzdoom@ff0b371582): 0 front, 1 back, every value 16.16 raw.
int ComputeVanillaPointOnLineSide(int64_t x, int64_t y, int64_t v1x, int64_t v1y, int64_t dx, int64_t dy);

}} // namespace zx::compatrules

#endif // ZX_COMPATRULES_COMPUTE_H
