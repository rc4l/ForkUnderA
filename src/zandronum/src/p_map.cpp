//-----------------------------------------------------------------------------
//
// Copyright 1993-1996 id Software
// Copyright 1994-1996 Raven Software
// Copyright 1998-1998 Chi Hoang, Lee Killough, Jim Flynn, Rand Phares, Ty Halderman
// Copyright 1999-2016 Marisa Heit
// Copyright 2002-2017 Christoph Oelckers
// Copyright 2012-2024 Zandronum Development Team
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see http://www.gnu.org/licenses/
//
//-----------------------------------------------------------------------------
// DESCRIPTION:
//		Movement, collision handling.
//		Shooting and aiming.
//
//-----------------------------------------------------------------------------

#include "features/destructible/destructible.h"	// [Doruk-Aksoy] geometry damage
#include "features/smart-chase/smartchase.h"
#include "features/smooth-steps/smoothsteps.h"
#include "features/chase-trim/chasetrim.h"	// [Doruk-Aksoy] WorldChanged
#include "features/effects/effects.h"	// [Doruk-Aksoy] SectorMoved
#include <stdlib.h>
#include <math.h>
#include <climits>

#include "templates.h"

#include "m_bbox.h"
#include "m_random.h"
#include "i_system.h"
#include "c_dispatch.h"

#include "doomdef.h"
#include "p_local.h"
#include "features/decals/decals.h"   // [rc4l] every mark, made and judged in one place
#include "features/net-snapshot/capture.h"   // [Kaori-Chani] the cosmetic events route
#include "features/net-snapshot/movers.h"   // [Kaori-Chani] MoverDiscardsSectorVeto
#include "features/net-snapshot/ghostactor.h"   // [Kaori-Chani] ClientShotHit
#include "features/net-replication/actorstate.h"   // [rc4l] SendPuff, a rail's puff once it survived the sky
#include "features/net-session/netrole.h"
#include "p_lnspec.h"
#include "p_effect.h"
#include "p_terrain.h"
#include "features/mbf21/computation/damage_groups_compute.h"
#include "features/decorate-uzdoom/computation/radiusattack_compute.h"	// [Doruk-Aksoy] UZDoom's RADF_ flags
#include "features/decorate-uzdoom/computation/weaponparams_compute.h"	// [Doruk-Aksoy] a rail's hit limit
#include "features/decorate-uzdoom/classprops.h"	// [Doruk-Aksoy] MaxSlopeSteepness, PushSound
#include "features/mbf21/computation/lineblock_compute.h"	// [Doruk-Aksoy] P_IsBlockedByLine
#include "features/hitboxviz/hitboxviz.h"
#include "p_trace.h"
#include "p_3dmidtex.h"
#include "computation/rail_puff_compute.h"
#include "computation/skulltagscore_compute.h"

// [rc4l] rail_puff_compute mirrors these TRACE_Hit* values; keep synced.
static_assert(ZX_TRACE_HitNone == TRACE_HitNone, "TRACE_Hit mirror out of sync");
static_assert(ZX_TRACE_HitFloor == TRACE_HitFloor, "TRACE_Hit mirror out of sync");
static_assert(ZX_TRACE_HitCeiling == TRACE_HitCeiling, "TRACE_Hit mirror out of sync");
static_assert(ZX_TRACE_HitWall == TRACE_HitWall, "TRACE_Hit mirror out of sync");
static_assert(ZX_TRACE_HitActor == TRACE_HitActor, "TRACE_Hit mirror out of sync");

#include "s_sound.h"
#include "decallib.h"

// State.
#include "doomstat.h"
#include "r_state.h"
#include "r_sky.h"	// [rc4l] skyflatnum, for the rail endpoint sky-flat puff guard

#include "gi.h"

#include "a_sharedglobal.h"
#include "p_conversation.h"
#include "r_data/r_translate.h"
#include "g_level.h"
// [BB] New #includes.
#include "deathmatch.h"
#include "team.h"
#include "network.h"
#include "g_game.h"
#include "cooperative.h"
#include "sv_commands.h"
#include "cl_demo.h"
#include "cl_main.h"
#include "gamemode.h"
#include "unlagged.h"
#include "features/net-session/unlaggedreport.h"   // [rc4l] fua_unlagged_report
#include "d_netinf.h"
#include "v_video.h"
#include "features/ripper/computation/ripper_compute.h"	// [MGOOOOOO] rip budget decisions
#include "features/thing-walks/computation/thingwalk_compute.h"
#include "features/thru-bits/thrubits.h"	// [Doruk-Aksoy] UZDoom's ThruBits
#include "features/decorate-uzdoom/shadowaim.h"
#include "features/blockmap-filter/cellarrays.h"	// [Doruk-Aksoy] the cells' arrays the position check walks
#include "features/actor-hold/actorhold.h"   // [Doruk-Aksoy] Forget
#include "features/bounce/computation/bounce_compute.h"   // [Doruk-Aksoy] how bounces end, and what a client leaves to the server
#include "features/portals/portals.h"   // [Doruk-Aksoy] lines that lead elsewhere
#include "features/portals/linkedgroups.h"
#include "features/portals/portalcross.h"
#include "features/monster-stairs/monsterstairs.h"   // [Doruk-Aksoy] walkers on narrow stairs
#include "features/monster-stairs/computation/monsterstairs_compute.h"
#include "features/mbf21/dehflags.h"	// [Doruk-Aksoy] MBF bounce factors
#include "features/reverse-gravity/reversegravity.h"	// [MGOOOOOO] Reversed, the reverse gravity gate
#include "features/reverse-gravity/computation/reversegravity_compute.h"	// [MGOOOOOO] the mirrored ground rules
#include "features/autocompat/autocompat.h"   // [rc4l] MissileShouldClip
#include "features/testmobjz/computation/testmobjz_compute.h"   // [rc4l] a missile's clip height and what it passes
#include "features/compat-rules/computation/compatrules_compute.h"	// [Doruk-Aksoy] UZDoom's Nov 2026 compat flags
#include "features/burrow/burrow.h"   // [MGOOOOOO] burrowing missiles pass each other
#include "features/sticky/sticky.h"   // [MGOOOOOO] an actor and what rides it are one body
#include "features/actor-refs/actorrefs.h"	// [Doruk-Aksoy] Hates
#include "features/accurate-aim/accurateaim.h"	// [Doruk-Aksoy] sv_accuratecrosshair
static_assert(ZX_MF2_THRUACTORS == MF2_THRUACTORS, "features/thing-walks mirrors MF2_THRUACTORS");
using zx::thrubits::ActorsPass;
static_assert(zx::bounce::ZX_BOUNCE_Walls == BOUNCE_Walls && zx::bounce::ZX_BOUNCE_Floors == BOUNCE_Floors &&
	zx::bounce::ZX_BOUNCE_Ceilings == BOUNCE_Ceilings, "features/bounce mirrors the BOUNCE_ plane flags");

// [Doruk-Aksoy] features/bounce: keeps the refusing line the mover runs into most directly, since at a corner it also crosses the face it slides along.
static void NoteRefusingLine(FCheckPosition &tm, line_t *ld)
{
	const double headon = zx::bounce::ComputeHeadOn(FIXED2DBL(ld->dx), FIXED2DBL(ld->dy), FIXED2DBL(tm.thing->velx), FIXED2DBL(tm.thing->vely));
	if (zx::bounce::ComputeKeepsRefusedLine(tm.refusedline != NULL, tm.refusedheadon, headon))
	{
		tm.refusedline = ld;
		tm.refusedheadon = headon;
	}
}

// [Doruk-Aksoy] features/bounce: whether this client leaves the mover's actor collisions to the server, which sends each one's outcome with its position.
static bool ClientLeavesActorsToServer(const AActor *mover)
{
	return zx::bounce::ComputeClientLeavesActorsToServer(NETWORK_InClientModeAndActorNotClientHandled(mover),
		(mover->flags & MF_MISSILE) != 0, mover->BounceFlags);
}

// [Doruk-Aksoy] features/swept-missiles: whether P_CheckPosition walks the things near this mover at all.
bool P_MoverChecksThings(const AActor *mover)
{
	return !ComputeMoverPassesThings(mover->flags2) && !ClientLeavesActorsToServer(mover);
}

// [MGOOOOOO] Collects a ripping projectile's DECORATE-authored budget for the pure decision
// helpers. All-zero (the default) means unlimited, so a ripper that sets none of these resolves
// to RIP_DAMAGE forever and behaves exactly as it did before features/ripper existed.
static zx::ripper::FRipLimits P_RipLimitsOf( AActor *projectile )
{
	zx::ripper::FRipLimits limits;
	limits.maxDamage = projectile->Cls().RipperMaxDamage;
	limits.perVictimHits = projectile->Cls().RipperCount;
	limits.totalHits = projectile->Cls().RipperMaxCount;
	limits.explodeOnLimit = !!( projectile->fua_flags & FUAF_RIPEXPLODEONLIMIT );
	return limits;
}

// [BB] Helper function to handle ZADF_UNBLOCK_PLAYERS.
bool P_CheckUnblock ( AActor *pActor1, AActor *pActor2 )
{
	if ( ( pActor1 == NULL ) || ( pActor2 == NULL ) )
		return false;

	if (( pActor1->IsKindOf( RUNTIME_CLASS( APlayerPawn )) == false )
		 || ( pActor2->IsKindOf( RUNTIME_CLASS( APlayerPawn )) == false ))
	{
		return false;
	}

	// [TP] Unblock if sv_unblockallies is true and these are teammates.
	if (( zadmflags & ZADF_UNBLOCK_ALLIES ) && ( pActor1->IsTeammate( pActor2 )))
		return true;

	if ( zadmflags & ZADF_UNBLOCK_PLAYERS )
		return true;

	return false;
}

CVAR(Bool, cl_bloodsplats, true, CVAR_ARCHIVE)
CVAR(Int, sv_smartaim, 0, CVAR_ARCHIVE | CVAR_SERVERINFO)
CVAR(Bool, cl_doautoaim, false, CVAR_ARCHIVE)

static void CheckForPushSpecial(line_t *line, int side, AActor *mobj, bool windowcheck);
static void SpawnDeepSplash(AActor *t1, const FTraceResults &trace, AActor *puff);

static FRandom pr_tracebleed("TraceBleed");
static FRandom pr_checkthing("CheckThing");
static FRandom pr_lineattack("LineAttack");
static FRandom pr_crunch("DoCrunch");
static FRandom pr_shadowaimz("VerticalShadowAim");	// [Doruk-Aksoy] uzdoom@814c6f21

static int		tmunstuck;     /* killough 8/1/98: whether to allow unsticking */

// keep track of special lines as they are hit,
// but don't process them until the move is proven valid
TArray<line_t *> spechit;

// [rc4l] Secnode replay: P_CreateSecNodeList used to re-sweep the same blockmap lines
// P_CheckPosition had just enumerated for the same (thing, x, y) box. P_CheckPosition
// records its completed line enumeration here and AActor::LinkToWorld's
// P_CreateSecNodeList replays it in identical order instead of sweeping again.
// One-shot: every P_CreateSecNodeList call consumes or discards the recording, so a
// stale list can never replay -- the world can change between unrelated calls, but not
// between a move's check and its link, which run back to back inside P_TryMove with no
// thinkers in between.
static TArray<line_t *> SecnodeReplayLines;
static AActor *SecnodeReplayThing;
static fixed_t SecnodeReplayX, SecnodeReplayY;
static fixed_t SecnodeReplayRadius;	// [Doruk-Aksoy] features/blockmap-filter: the recording holds only lines whose box meets this radius' box
static bool SecnodeReplayValid;

// Temporary holder for thing_sectorlist threads
msecnode_t* sector_list = NULL;		// phares 3/16/98

void P_DiscardSecnodeReplay()
{
	SecnodeReplayValid = false;
}

//==========================================================================
//
// GetCoefficientClosestPointInLine24
//
// [rc4l] uzdoom@9ccb839ae -> 4b2af7074 -> cc4e66f97 -> 8fbed78c2 -> 629f3c1a8,
// taken as the settled form. Formula: (dot(tm - ldv1, ld) << 24) / dot(ld, ld),
// truncated to [0, 1 << 24].
//
// This replaces a float computation. Upstream's motive was that float lost
// precision on large maps; ours is stronger, because our fixed_t is 48.16 and a
// float has 24 bits of mantissa -- it cannot represent our coordinates at all
// once they exceed that, so the old expression was lossy by construction here.
//
// The bit budget: dx/dy and the coordinate deltas are fixed_t, and for map
// geometry within the classic +/-32767-unit range their RAW values stay within
// +/-2^31 -- widening fixed_t to 64 bits changed the container, not the
// magnitudes -- so each product occupies at most 62 bits and their sum at most
// 63. That is the same budget upstream reasoned about, which is why their
// analysis carries over unchanged.
//
//==========================================================================

static fixed_t GetCoefficientClosestPointInLine24(line_t *ld, FCheckPosition &tm)
{
	const SQWORD ldx = ld->dx.Raw();
	const SQWORD ldy = ld->dy.Raw();

	SQWORD r_num = ((tm.x - ld->v1->x).Raw() * ldx) + ((tm.y - ld->v1->y).Raw() * ldy);

	// The denominator is always positive. Use this to avoid useless calculations.
	SQWORD r_den = (ldx * ldx) + (ldy * ldy);

	if (r_num <= 0)
	{ // The closest point on the line is the first vertex. Truncate to 0.
		return fixed_t::FromRaw(0);
	}

	if (r_num >= r_den)
	{ // The division is >= 1, so the closest point is the second vertex.
		return fixed_t::FromRaw(1 << 24);
	}

	// Deal with the limited bits. The original formula is r = (r_num << 24) / r_den,
	// but r_num may be big enough that the shift overflows. The numerator cannot be
	// widened further, so the denominator is right shifted instead -- safe here
	// because on this path the denominator exceeds the numerator, so checking the
	// top 24 bits of the numerator rules out a division by zero.
	if ((r_num >> (63 - 24)) != 0)
	{
		return fixed_t::FromRaw(r_num / (r_den >> 24));
	}
	return fixed_t::FromRaw((r_num << 24) / r_den);
}


//==========================================================================
//
// PIT_FindFloorCeiling
//
// only3d set means to only check against 3D floors and midtexes.
//
//==========================================================================

// [Doruk-Aksoy] features/portals: kLinked also looks through linked planes, its walk over every group a thing reaches told when to stop.
template<bool kLinked>
static bool PIT_FindFloorCeiling(line_t *ld, const FBoundingBox &box, FCheckPosition &tmf, int flags, FGroupLinesIterator *walk = NULL)
{
	if (box.Right() <= ld->bbox[BOXLEFT]
		|| box.Left() >= ld->bbox[BOXRIGHT]
		|| box.Top() <= ld->bbox[BOXBOTTOM]
		|| box.Bottom() >= ld->bbox[BOXTOP])
		return true;

	if (box.BoxOnLineSide(ld) != -1)
		return true;

	// A line has been hit

	if (!ld->backsector)
	{ // One sided line
		return true;
	}

	fixed_t sx, sy;
	FLineOpening open;

	// set openrange, opentop, openbottom
	if (!kLinked && (((ld->frontsector->floorplane.a | ld->frontsector->floorplane.b) |
		(ld->backsector->floorplane.a | ld->backsector->floorplane.b) |
		(ld->frontsector->ceilingplane.a | ld->frontsector->ceilingplane.b) |
		(ld->backsector->ceilingplane.a | ld->backsector->ceilingplane.b)) == 0)
		&& ld->backsector->e->XFloor.ffloors.Size() == 0 && ld->frontsector->e->XFloor.ffloors.Size() == 0)
	{
		P_LineOpening(open, tmf.thing, ld, sx = tmf.x, sy = tmf.y, tmf.x, tmf.y, flags);
	}
	else
	{ // Find the point on the line closest to the actor's center, and use
		// that to calculate openings
		double dx = (double)(ld->dx);
		double dy = (double)(ld->dy);
		fixed_t r = xs_CRoundToInt(((double)(tmf.x - ld->v1->x) * dx +
			(double)(tmf.y - ld->v1->y) * dy) /
			(dx*dx + dy*dy) * 16777216.f);
		if (r <= 0)
		{
			P_LineOpening(open, tmf.thing, ld, sx = ld->v1->x, sy = ld->v1->y, tmf.x, tmf.y, flags);
		}
		else if (r >= (1 << 24))
		{
			P_LineOpening(open, tmf.thing, ld, sx = ld->v2->x, sy = ld->v2->y, kLinked ? tmf.x : tmf.thing->x, kLinked ? tmf.y : tmf.thing->y, flags);
		}
		else
		{
			P_LineOpening(open, tmf.thing, ld, sx = ld->v1->x + MulScale24(r, ld->dx),
				sy = ld->v1->y + MulScale24(r, ld->dy), tmf.x, tmf.y, flags);
		}
	}

	if (kLinked)
	{
		P_NarrowByOpening(open, tmf, flags, *walk);
		return true;
	}

	// adjust floor / ceiling heights
	if (open.top < tmf.ceilingz)
	{
		tmf.ceilingz = open.top;
	}

	if (open.bottom > tmf.floorz)
	{
		tmf.floorz = open.bottom;
		if (open.bottomsec != NULL) tmf.floorsector = open.bottomsec;
		tmf.touchmidtex = open.touchmidtex;
		tmf.abovemidtex = open.abovemidtex;
	}
	else if (open.bottom == tmf.floorz)
	{
		tmf.touchmidtex |= open.touchmidtex;
		tmf.abovemidtex |= open.abovemidtex;
	}

	if (open.lowfloor < tmf.dropoffz)
		tmf.dropoffz = open.lowfloor;

	return true;
}

// [Doruk-Aksoy] Every line round a spot taken in by PIT_FindFloorCeiling, with those of the portal groups it reaches on a level that has any.
static void P_FindThroughLines(FCheckPosition &tmf, int flags)
{
	FBoundingBox box(tmf.x, tmf.y, tmf.thing->radius);
	FBlockLinesIterator it(box);
	line_t *ld;
	if (!P_LinkedNear(tmf.sector, tmf.x, tmf.y, tmf.thing->radius))
	{
		while ((ld = it.Next())) PIT_FindFloorCeiling<false>(ld, box, tmf, flags);
		return;
	}
	FPortalGroupArray groups;
	P_CollectGroups(groups, tmf.sector, tmf.x, tmf.y, tmf.z, tmf.z + tmf.thing->height, tmf.thing->radius);
	FGroupLinesIterator past(groups, tmf.sector, tmf.x, tmf.y, tmf.thing->radius);
	// [Doruk-Aksoy] uzdoom: a floor or ceiling in the spot's own sector needs none looked for past it.
	if (tmf.floorsector == tmf.sector) past.StopDown();
	if (tmf.ceilingsector == tmf.sector) past.StopUp();
	while ((ld = it.Next())) PIT_FindFloorCeiling<true>(ld, box, tmf, flags, &past);
	const fixed_t x = tmf.x, y = tmf.y;
	FGroupLinesIterator::CheckResult met;
	while (past.Next(met))
	{
		tmf.x = met.x;
		tmf.y = met.y;
		PIT_FindFloorCeiling<true>(met.line, past.Box(), tmf, flags | met.portalflags, &past);
	}
	tmf.x = x;
	tmf.y = y;
}


//==========================================================================
//
//
//
//==========================================================================

void P_GetFloorCeilingZ(FCheckPosition &tmf, int flags)
{
	sector_t *sec;
	if (!(flags & FFCF_ONLYSPAWNPOS))
	{
		sec = !(flags & FFCF_SAMESECTOR) ? P_PointInSector(tmf.x, tmf.y) : tmf.thing->Sector;
		tmf.floorsector = sec;
		tmf.ceilingsector = sec;

		tmf.floorz = tmf.dropoffz = sec->floorplane.ZatPoint(tmf.x, tmf.y);
		tmf.ceilingz = sec->ceilingplane.ZatPoint(tmf.x, tmf.y);
		tmf.floorpic = sec->GetTexture(sector_t::floor);
		tmf.ceilingpic = sec->GetTexture(sector_t::ceiling);
	}
	else
	{
		sec = tmf.thing->Sector;
	}
	tmf.sector = sec;
	// [Doruk-Aksoy] features/portals
	if (portalGroupsActive && P_HasOpenPlane(sec))
	{
		P_GetLinkedFloorCeilingZ(tmf, sec, flags);
		return;
	}

#ifdef _3DFLOORS
	for (unsigned int i = 0; i<sec->e->XFloor.ffloors.Size(); i++)
	{
		F3DFloor*  rover = sec->e->XFloor.ffloors[i];

		if (!(rover->flags & FF_SOLID) || !(rover->flags & FF_EXISTS)) continue;

		fixed_t ff_bottom = rover->bottom.plane->ZatPoint(tmf.x, tmf.y);
		fixed_t ff_top = rover->top.plane->ZatPoint(tmf.x, tmf.y);

		// [BB] Added FFCF_INCLUDE3DFLOORS as workaround for client side spawning.
		const bool steps = !(flags & FFCF_3DRESTRICT) || (flags & FFCF_INCLUDE3DFLOORS);
		// [MGOOOOOO] features/reverse-gravity: which of its planes this one is, by the face its feet are nearest.
		const zx::reversegravity::SlabSides sides = zx::reversegravity::SlabSidesOf (tmf.thing, tmf.z, steps, ff_bottom, ff_top, tmf.floorz, tmf.ceilingz);
		if (sides.floor)
		{
			tmf.dropoffz = tmf.floorz = ff_top;
			tmf.floorpic = *rover->top.texture;
		}
		if (sides.ceiling)
		{
			tmf.ceilingz = ff_bottom;
			tmf.ceilingpic = *rover->bottom.texture;
		}
	}
#endif
}

//==========================================================================
//
// P_FindFloorCeiling
//
//==========================================================================

void P_FindFloorCeiling(AActor *actor, int flags)
{
	FCheckPosition tmf;

	tmf.thing = actor;
	tmf.x = actor->x;
	tmf.y = actor->y;
	tmf.z = actor->z;

	if (flags & FFCF_ONLYSPAWNPOS)
	{
		flags |= FFCF_3DRESTRICT;
	}
	if (!(flags & FFCF_ONLYSPAWNPOS))
	{
		P_GetFloorCeilingZ(tmf, flags);
	}
	else
	{
		tmf.ceilingsector = tmf.floorsector = actor->Sector;

		tmf.floorz = tmf.dropoffz = actor->floorz;
		tmf.ceilingz = actor->ceilingz;
		tmf.floorpic = actor->floorpic;
		tmf.ceilingpic = actor->ceilingpic;
		P_GetFloorCeilingZ(tmf, flags);
	}
	actor->floorz = tmf.floorz;
	actor->dropoffz = tmf.dropoffz;
	actor->ceilingz = tmf.ceilingz;
	actor->floorpic = tmf.floorpic;
	actor->floorsector = tmf.floorsector;
	actor->ceilingpic = tmf.ceilingpic;
	actor->ceilingsector = tmf.ceilingsector;

	tmf.touchmidtex = false;
	tmf.abovemidtex = false;
	validcount++;
	P_FindThroughLines(tmf, flags);

	if (tmf.touchmidtex) tmf.dropoffz = tmf.floorz;

	// [Doruk-Aksoy] uzdoom: a floor or ceiling past a linked plane is only known from here, whatever the flags.
	const bool pastplane = portalGroupsActive && (tmf.floorsector->PortalGroup != actor->Sector->PortalGroup || tmf.ceilingsector->PortalGroup != actor->Sector->PortalGroup);
	if (pastplane || !(flags & FFCF_ONLYSPAWNPOS) || (tmf.abovemidtex && (tmf.floorz <= actor->z)))
	{
		actor->floorz = tmf.floorz;
		actor->dropoffz = tmf.dropoffz;
		actor->ceilingz = tmf.ceilingz;
		actor->floorpic = tmf.floorpic;
		actor->floorsector = tmf.floorsector;
		actor->ceilingpic = tmf.ceilingpic;
		actor->ceilingsector = tmf.ceilingsector;
	}
	else
	{
		actor->floorsector = actor->ceilingsector = actor->Sector;
		// [BB] Don't forget to update floorpic and ceilingpic.
		if (actor->Sector != NULL)
		{
			actor->floorpic = actor->Sector->GetTexture(sector_t::floor);
			actor->ceilingpic = actor->Sector->GetTexture(sector_t::ceiling);
		}
	}
}

//==========================================================================
//
// TELEPORT MOVE
// 

//
// P_TeleportMove
//
// [RH] Added telefrag parameter: When true, anything in the spawn spot
//		will always be telefragged, and the move will be successful.
//		Added z parameter. Originally, the thing's z was set *after* the
//		move was made, so the height checking I added for 1.13 could
//		potentially erroneously indicate the move was okay if the thing
//		was being teleported between two non-overlapping height ranges.
//
//==========================================================================

bool P_TeleportMove(AActor *thing, fixed_t x, fixed_t y, fixed_t z, bool telefrag)
{
	FCheckPosition tmf;
	sector_t *oldsec = thing->Sector;

	// kill anything occupying the position


	// The base floor/ceiling is from the subsector that contains the point.
	// Any contacted lines the step closer together will adjust them.
	tmf.thing = thing;
	tmf.x = x;
	tmf.y = y;
	tmf.z = z;
	tmf.touchmidtex = false;
	tmf.abovemidtex = false;
	P_GetFloorCeilingZ(tmf, 0);

	spechit.Clear();

	bool StompAlwaysFrags = ((thing->flags2 & MF2_TELESTOMP) || (level.flags & LEVEL_MONSTERSTELEFRAG) || telefrag) && !(thing->flags7 & MF7_NOTELESTOMP);

	// P_LineOpening requires the thing's z to be the destination z in order to work.
	fixed_t savedz = thing->z;
	thing->z = z;
	P_FindThroughLines(tmf, 0);
	thing->z = savedz;

	if (tmf.touchmidtex) tmf.dropoffz = tmf.floorz;

	FMultiThingsIterator it2(tmf.sector, x, y, z, z + thing->height, thing->radius);	// [Doruk-Aksoy] features/portals
	AActor *th;

	while ((th = it2.Next()))
	{
		// [BC] Don't allow spectators to telefrag/be telefragged.
		if ((( th->player ) && ( th->player->bSpectating )) || (( thing->player ) && ( thing->player->bSpectating )))
			continue;

		if (!(th->flags & MF_SHOOTABLE))
			continue;

		// [Kaori-Chani] features/net-snapshot: a mirror neither blocks a teleport nor is fragged.
		if (th->NetworkFlags & NETFL_MIRROR)
			continue;

		// don't clip against self
		if (th == thing)
			continue;

		fixed_t blockdist = th->radius + tmf.thing->radius;
		const fixedvec2 at = it2.At(th);
		if (abs(th->x - at.x) >= blockdist || abs(th->y - at.y) >= blockdist)
			continue;

		if ((th->flags2 | tmf.thing->flags2) & MF2_THRUACTORS)
			continue;

		if (ActorsPass(tmf.thing, th))
			continue;

		if (tmf.thing->flags6 & MF6_THRUSPECIES && tmf.thing->GetSpecies() == th->GetSpecies())
			continue;

		// [RH] Z-Check
		// But not if not MF2_PASSMOBJ or MF3_DONTOVERLAP are set!
		// Otherwise those things would get stuck inside each other.
		if ((thing->flags2 & MF2_PASSMOBJ || th->flags4 & MF4_ACTLIKEBRIDGE) && !(i_compatflags & COMPATF_NO_PASSMOBJ))
		{
			if (!(th->flags3 & thing->flags3 & MF3_DONTOVERLAP))
			{
				if (z > th->z + th->height ||	// overhead
					z + thing->height < th->z)	// underneath
					continue;
			}
		}

		// monsters don't stomp things except on boss level
		// [RH] Some Heretic/Hexen monsters can telestomp
		// ... and some items can never be telefragged while others will be telefragged by everything that teleports upon them.
		if ((StompAlwaysFrags && !(th->flags6 & MF6_NOTELEFRAG)) || (th->flags7 & MF7_ALWAYSTELEFRAG))
		{
			// [BC] Damage is never done client-side.
			if ( NETWORK_InClientMode() == false )
				P_DamageMobj(th, thing, thing, TELEFRAG_DAMAGE, NAME_Telefrag, DMG_THRUSTLESS);
			continue;
		}
		return false;
	}

	// the move is ok, so link the thing into its new position
	thing->SetOrigin(x, y, z);
	thing->FuaRoute = 0;	// [Doruk-Aksoy] features/smart-chase: it looks at the map afresh from here
	zx::smoothsteps::Forget(thing);
	thing->floorz = tmf.floorz;
	thing->ceilingz = tmf.ceilingz;
	thing->floorsector = tmf.floorsector;
	thing->floorpic = tmf.floorpic;
	thing->ceilingsector = tmf.ceilingsector;
	thing->ceilingpic = tmf.ceilingpic;
	thing->dropoffz = tmf.dropoffz;        // killough 11/98
	thing->BlockingLine = NULL;

	if (thing->flags2 & MF2_FLOORCLIP)
	{
		thing->AdjustFloorClip();
	}

	if (thing == players[consoleplayer].camera)
	{
		R_ResetViewInterpolation();
	}

	thing->PrevX = x;
	thing->PrevY = y;
	thing->PrevZ = z;

	// If this teleport was caused by a move, P_TryMove() will handle the
	// sector transition messages better than we can here.
	if (!(thing->flags6 & MF6_INTRYMOVE))
	{
		thing->CheckSectorTransition(oldsec);
	}

	return true;
}

//==========================================================================
//
// [RH] P_PlayerStartStomp
//
// Like P_TeleportMove, but it doesn't move anything, and only monsters and other
// players get telefragged.
//
//==========================================================================

void P_PlayerStartStomp(AActor *actor)
{
	// [BB] Spectators don't telefrag anything.
	if ( actor->player && actor->player->bSpectating )
		return;

	AActor *th;
	FMultiThingsIterator it(actor->Sector, actor->x, actor->y, actor->z, actor->z + actor->height, actor->radius);	// [Doruk-Aksoy] features/portals

	while ((th = it.Next()))
	{
		if (!(th->flags & MF_SHOOTABLE))
			continue;

		// [Kaori-Chani] features/net-snapshot: a mirror is never stomped, its actor the server's.
		if (th->NetworkFlags & NETFL_MIRROR)
			continue;

		// don't clip against self, and don't kill your own voodoo dolls
		if (th == actor || (th->player == actor->player && th->player != NULL))
			continue;

		if (!th->intersects(actor))
			continue;

		// only kill monsters and other players
		if (th->player == NULL && !(th->flags3 & MF3_ISMONSTER))
			continue;

		if (actor->z > th->z + th->height)
			continue;        // overhead
		if (actor->z + actor->height < th->z)
			continue;        // underneath

		// [BB] ST distinguishes between NAME_SpawnTelefrag and NAME_Telefrag.
		P_DamageMobj(th, actor, actor, TELEFRAG_DAMAGE, NAME_SpawnTelefrag);
	}
}

//==========================================================================
//
//
//
//==========================================================================

inline fixed_t secfriction(const sector_t *sec)
{
	fixed_t friction = Terrains[sec->GetTerrain(sector_t::floor)].Friction;
	return friction != 0 ? friction : sec->friction;
}

inline fixed_t secmovefac(const sector_t *sec)
{
	fixed_t movefactor = Terrains[sec->GetTerrain(sector_t::floor)].MoveFactor;
	return movefactor != 0 ? movefactor : sec->movefactor;
}

//==========================================================================
//
// killough 8/28/98:
//
// P_GetFriction()
//
// Returns the friction associated with a particular mobj.
//
//==========================================================================

// [MGOOOOOO] features/reverse-gravity: takes a ceiling surface's TERRAIN friction for a reversed actor touching it, the lowest found winning as on floors.
static void P_TakeCeilingFriction(int terrain, bool touches, int &friction, int &movefactor)
{
	const FTerrainDef &def = Terrains[terrain];
	if (zx::reversegravity::ComputeTakesSurfaceFriction(touches, def.Friction.Raw(), friction, ORIG_FRICTION))
	{
		friction = (int)(def.Friction);
		movefactor = (int)(def.MoveFactor);
	}
}

int P_GetFriction(const AActor *mo, int *frictionfactor)
{
	int friction = ORIG_FRICTION;
	int movefactor = ORIG_FRICTION_FACTOR;
	fixed_t newfriction;
	const msecnode_t *m;
	const sector_t *sec;

	if (mo->IsNoClip2())
	{
		// The default values are fine for noclip2 mode
	}
	else if (mo->flags2 & MF2_FLY && mo->flags & MF_NOGRAVITY)
	{
		friction = FRICTION_FLY;
	}
	else if ((!(mo->flags & MF_NOGRAVITY) && mo->waterlevel > 1) ||
		(mo->waterlevel == 1 && mo->z > mo->floorz + 6 * FRACUNIT))
	{
		friction = (int)(secfriction(mo->Sector));
		movefactor = (int)(secmovefac(mo->Sector) >> 1);
	}
	// [MGOOOOOO] features/reverse-gravity: a reversed actor grips by the ceiling flats its top meets, a sector's own friction staying on its floor.
	else if (var_friction && !(mo->flags & (MF_NOCLIP | MF_NOGRAVITY)) && zx::reversegravity::Reversed(mo))
	{
		const fixed_t top = mo->z + mo->height;
		for (m = mo->touching_sectorlist; m; m = m->m_tnext)
		{
			sec = m->m_sector;
#ifdef _3DFLOORS
			for (unsigned i = 0; i < sec->e->XFloor.ffloors.Size(); i++)
			{
				F3DFloor *rover = sec->e->XFloor.ffloors[i];
				if (!(rover->flags & FF_EXISTS)) continue;
				if (!(rover->flags & FF_SOLID)) continue;
				P_TakeCeilingFriction(rover->model->GetTerrain(rover->bottom.isceiling), top == rover->bottom.plane->ZatPoint(mo->x, mo->y), friction, movefactor);
			}
#endif
			P_TakeCeilingFriction(sec->GetTerrain(sector_t::ceiling), top >= sec->ceilingplane.ZatPoint(mo->x, mo->y), friction, movefactor);
		}
	}
	else if (var_friction && !(mo->flags & (MF_NOCLIP | MF_NOGRAVITY)))
	{	// When the object is straddling sectors with the same
		// floor height that have different frictions, use the lowest
		// friction value (muddy has precedence over icy).

		for (m = mo->touching_sectorlist; m; m = m->m_tnext)
		{
			sec = m->m_sector;

#ifdef _3DFLOORS
			// 3D floors must be checked, too
			for (unsigned i = 0; i < sec->e->XFloor.ffloors.Size(); i++)
			{
				F3DFloor *rover = sec->e->XFloor.ffloors[i];
				if (!(rover->flags & FF_EXISTS)) continue;
				if (!(rover->flags & FF_SOLID)) continue;

				// Player must be on top of the floor to be affected...
				if (mo->z != rover->top.plane->ZatPoint(mo->x, mo->y)) continue;
				newfriction = secfriction(rover->model);
				if (newfriction < friction || friction == ORIG_FRICTION)
				{
					friction = (int)(newfriction);
					movefactor = (int)(secmovefac(rover->model));
				}
			}
#endif

			if (!(sec->special & FRICTION_MASK) &&
				Terrains[sec->GetTerrain(sector_t::floor)].Friction == 0)
			{
				continue;
			}
			newfriction = secfriction(sec);
			if ((newfriction < friction || friction == ORIG_FRICTION) &&
				(mo->z <= sec->floorplane.ZatPoint(mo->x, mo->y) ||
				(sec->GetHeightSec() != NULL &&
				mo->z <= sec->heightsec->floorplane.ZatPoint(mo->x, mo->y))))
			{
				friction = (int)(newfriction);
				movefactor = (int)(secmovefac(sec));
			}
		}
	}

	// [rc4l] uzdoom@ea7ba9dba: an actor can scale the friction it experiences. Applied last so it
	// modulates whatever the sector/3D-floor logic above settled on.
	if (mo->Friction != FRACUNIT)
	{
		// friction/movefactor are plain ints here, and fixed_t is a strong type, so the round trip
		// is written out rather than left implicit.
		friction = (int)clamp<fixed_t>(FixedMul(fixed_t(friction), mo->Friction), 0, FRACUNIT);
		movefactor = (int)FrictionToMoveFactor(fixed_t(friction));
	}

	if (frictionfactor)
		*frictionfactor = movefactor;

	return friction;
}

//==========================================================================
//
// phares 3/19/98
// P_GetMoveFactor() returns the value by which the x,y
// movements are multiplied to add to player movement.
//
// killough 8/28/98: rewritten
//
//==========================================================================

int P_GetMoveFactor(const AActor *mo, int *frictionp)
{
	int movefactor, friction;

	// If the floor is icy or muddy, it's harder to get moving. This is where
	// the different friction factors are applied to 'trying to move'. In
	// p_mobj.c, the friction factors are applied as you coast and slow down.

	if ((friction = P_GetFriction(mo, &movefactor)) < ORIG_FRICTION)
	{
		// phares 3/11/98: you start off slowly, then increase as
		// you get better footing

		int velocity = (int)(P_AproxDistance(mo->velx, mo->vely));

		if (velocity > MORE_FRICTION_VELOCITY << 2)
			movefactor <<= 3;
		else if (velocity > MORE_FRICTION_VELOCITY << 1)
			movefactor <<= 2;
		else if (velocity > MORE_FRICTION_VELOCITY)
			movefactor <<= 1;
	}

	if (frictionp)
		*frictionp = friction;

	return movefactor;
}

//
// MOVEMENT ITERATOR FUNCTIONS
//

// [BB] This old function still lives on in the bot code...
int P_BoxOnLineSide (const fixed_t *tmbox, const line_t *ld);
// [BC] ugh old code for people who just have to have doom2.exe style movement.
/* killough 8/1/98: used to test intersection between thing and line
 * assuming NO movement occurs -- used to avoid sticky situations.
 */
static int untouched(line_t *ld, FCheckPosition &tm)
{
  fixed_t x, y, tmbbox[4];
  return 
    (tmbbox[BOXRIGHT] = (x=tm.thing->x)+tm.thing->radius) <= ld->bbox[BOXLEFT] ||
    (tmbbox[BOXLEFT] = x-tm.thing->radius) >= ld->bbox[BOXRIGHT] ||
    (tmbbox[BOXTOP] = (y=tm.thing->y)+tm.thing->radius) <= ld->bbox[BOXBOTTOM] ||
    (tmbbox[BOXBOTTOM] = y-tm.thing->radius) >= ld->bbox[BOXTOP] ||
    P_BoxOnLineSide(tmbbox, ld) != -1;
}

//==========================================================================
//
//
// PIT_CheckLine
// Adjusts tmfloorz and tmceilingz as lines are contacted
//
//
//==========================================================================

// [Doruk-Aksoy] uzdoom@c4ed0cefd: whether a line blocks an actor, one rule for moving, sliding and a polyobject's push (zx::mbf21::ComputeLineBlocks).
bool P_IsBlockedByLine (AActor *actor, line_t *line)
{
	zx::mbf21::LineBlockInput in;
	in.lineBlocksAll = (line->flags & (ML_BLOCKING | ML_BLOCKEVERYTHING)) != 0;
	in.lineBlocksMonsters = (line->flags & ML_BLOCKMONSTERS) != 0;
	in.lineBlocksLandMonsters = (line->flags & ML_BLOCKLANDMONSTERS) != 0;
	in.lineBlocksPlayers = (line->flags & ML_BLOCK_PLAYERS) != 0;
	in.lineBlocksFloaters = (line->flags & ML_BLOCK_FLOATERS) != 0;
	// MBF considers that friendly monsters are not blocked by monster-blocking lines.
	// This is added here as a compatibility option. Note that monsters that are dehacked
	// into being friendly with the MBF flag automatically gain MF3_NOBLOCKMONST, so this
	// just optionally generalizes the behavior to other friendly monsters.
	in.passesMonsterLines = (actor->flags3 & MF3_NOBLOCKMONST)
		|| ((i_compatflags & COMPATF_NOBLOCKFRIENDS) && (actor->flags & MF_FRIENDLY));
	in.floats = (actor->flags & MF_FLOAT) != 0;
	in.blockedAsPlayer = (actor->player != NULL) || (actor->flags8 & MF8_BLOCKASPLAYER);
	return zx::mbf21::ComputeLineBlocks (in);
}

// [Doruk-Aksoy] features/portals: kPortals is the check on a level with portals, kLinked beside a linked one, tm.x and tm.y the spot as the line's group sees it and portalflags how that group lies to the mover's.
template<bool kPortals, bool kLinked>
static // killough 3/26/98: make static
bool PIT_CheckLine(line_t *ld, const FBoundingBox &box, FCheckPosition &tm, int portalflags = 0)
{
	bool rail = false;

	if (box.Right() <= ld->bbox[BOXLEFT]
		|| box.Left() >= ld->bbox[BOXRIGHT]
		|| box.Top() <= ld->bbox[BOXBOTTOM]
		|| box.Bottom() >= ld->bbox[BOXTOP])
		return true;

	if (box.BoxOnLineSide(ld) != -1)
		return true;

	// A line has been hit
	/*
	=
	= The moving thing's destination position will cross the given line.
	= If this should not be allowed, return false.
	= If the line is special, keep track of it to process later if the move
	=       is proven ok.  NOTE: specials are NOT sorted by order, so two special lines
	=       that are only 8 pixels apart could be crossed in either order.
	*/

	if (!ld->backsector)
	{ // One sided line
		// [Doruk-Aksoy] uzdoom: a polyobject's one-sided portal line lets things through.
		if (kPortals && (ld->sidedef[0]->Flags & WALLF_POLYOBJ) && P_LinePortalPassable(ld))
		{
			portalhit.Push(ld);
			return true;
		}
		if (kLinked && P_PassesOneSidedLine(ld, tm, portalflags)) return true;
		if (tm.thing->flags2 & MF2_BLASTED)
		{
			P_DamageMobj(tm.thing, NULL, NULL, tm.thing->Mass >> 5, NAME_Melee);
		}
		tm.thing->BlockingLine = ld;
		NoteRefusingLine(tm, ld);
		CheckForPushSpecial(ld, 0, tm.thing, false);
		return false;
	}

	// MBF bouncers are treated as missiles here.
	bool Projectile = (tm.thing->flags & MF_MISSILE || tm.thing->BounceFlags & BOUNCE_MBF);
	// [Doruk-Aksoy] UZDoom: a BLOCKASPLAYER missile stops at player and blocking lines too.
	DWORD ProjectileBlocking = ML_BLOCKEVERYTHING | ML_BLOCKPROJECTILE;
	if (tm.thing->flags8 & MF8_BLOCKASPLAYER)
		ProjectileBlocking |= ML_BLOCK_PLAYERS | ML_BLOCKING;

	if (!(Projectile) || (ld->flags & ProjectileBlocking))
	{
		if (ld->flags & ML_RAILING)
		{
			rail = true;
		}
		// [Doruk-Aksoy] uzdoom@c4ed0cefd: the shared rule, which also blocks a BLOCKASPLAYER actor at player lines.
		else if (P_IsBlockedByLine(tm.thing, ld) ||
			((Projectile) && (ld->flags & ML_BLOCKPROJECTILE)))				// block projectiles
		{
			if (kLinked && portalflags != 0)
			{
				if (P_PassesBlockingLine(ld, tm, portalflags)) return true;
			}
			else
			{
				if (tm.thing->flags2 & MF2_BLASTED)
				{
					P_DamageMobj(tm.thing, NULL, NULL, tm.thing->Mass >> 5, NAME_Melee);
				}
				tm.thing->BlockingLine = ld;
				NoteRefusingLine(tm, ld);
				// Calculate line side based on the actor's original position, not the new one.
				const fixedvec3 from = tm.thing->PosRelative(ld);
				CheckForPushSpecial(ld, P_PointOnLineSide(from.x, from.y, ld), tm.thing, false);
				return false;
			}
		}
	}

	// [RH] Steep sectors count as dropoffs (unless already in one)
	if (!(tm.thing->flags & MF_DROPOFF) &&
		!(tm.thing->flags & (MF_NOGRAVITY | MF_NOCLIP)))
	{
		secplane_t frontplane = ld->frontsector->floorplane;
		secplane_t backplane = ld->backsector->floorplane;
#ifdef _3DFLOORS
		// Check 3D floors as well
		const fixedvec3 from = tm.thing->PosRelative(ld);
		frontplane = P_FindFloorPlane(ld->frontsector, from.x, from.y, tm.thing->floorz);
		backplane = P_FindFloorPlane(ld->backsector, from.x, from.y, tm.thing->floorz);
#endif
		// [Doruk-Aksoy] The mover's MaxSlopeSteepness (uzdoom@a72fdd7e), looked up only beside a sloped floor.
		const fixed_t steep = (frontplane.c < FRACUNIT || backplane.c < FRACUNIT) ? zx::decorateuzdoom::MaxSlopeSteepness(tm.thing) : 0;
		if (frontplane.c < steep || backplane.c < steep)
		{
			const msecnode_t *node = tm.thing->touching_sectorlist;
			bool allow = false;
			int count = 0;
			while (node != NULL)
			{
				count++;
				if (node->m_sector->floorplane.c < steep)
				{
					allow = true;
					break;
				}
				node = node->m_tnext;
			}
			if (!allow)
			{
				return false;
			}
		}
	}

	fixed_t sx = 0, sy = 0;
	FLineOpening open;

	// set openrange, opentop, openbottom
	if (!kLinked && (((ld->frontsector->floorplane.a | ld->frontsector->floorplane.b) |
		(ld->backsector->floorplane.a | ld->backsector->floorplane.b) |
		(ld->frontsector->ceilingplane.a | ld->frontsector->ceilingplane.b) |
		(ld->backsector->ceilingplane.a | ld->backsector->ceilingplane.b)) == 0)
		&& ld->backsector->e->XFloor.ffloors.Size() == 0 && ld->frontsector->e->XFloor.ffloors.Size() == 0)
	{
		P_LineOpening(open, tm.thing, ld, sx = tm.x, sy = tm.y, tm.x, tm.y, portalflags);
	}
	else
	{ // Find the point on the line closest to the actor's center, and use
		// that to calculate openings
		fixed_t r = GetCoefficientClosestPointInLine24(ld, tm);
		/*		Printf ("%d:%d: %d  (%d %d %d %d)  (%d %d %d %d)\n", level.time, ld-lines, r,
		ld->frontsector->floorplane.a,
		ld->frontsector->floorplane.b,
		ld->frontsector->floorplane.c,
		ld->frontsector->floorplane.ic,
		ld->backsector->floorplane.a,
		ld->backsector->floorplane.b,
		ld->backsector->floorplane.c,
		ld->backsector->floorplane.ic);*/
		if (r <= 0)
		{
			P_LineOpening(open, tm.thing, ld, sx = ld->v1->x, sy = ld->v1->y, tm.x, tm.y, portalflags);
		}
		else if (r >= (1 << 24))
		{
			P_LineOpening(open, tm.thing, ld, sx = ld->v2->x, sy = ld->v2->y, kLinked ? tm.x : tm.thing->x, kLinked ? tm.y : tm.thing->y, portalflags);
		}
		else
		{
			P_LineOpening(open, tm.thing, ld, sx = ld->v1->x + MulScale24(r, ld->dx),
				sy = ld->v1->y + MulScale24(r, ld->dy), tm.x, tm.y, portalflags);
		}

		// the floorplane on both sides is identical with the current one
		// so don't mess around with the z-position
		if (ld->frontsector->floorplane == ld->backsector->floorplane &&
			ld->frontsector->floorplane == tm.thing->Sector->floorplane &&
			!ld->frontsector->e->XFloor.ffloors.Size() && !ld->backsector->e->XFloor.ffloors.Size() &&
			!open.abovemidtex)
		{
			open.bottom = INT_MIN;
		}
		/*	Printf ("    %d %d %d\n", sx, sy, openbottom);*/
	}

	if (kLinked && P_StepsThroughCeiling(ld, tm)) return true;

	if (rail &&
		// Eww! Gross! This check means the rail only exists if you stand on the
		// high side of the rail. So if you're walking on the low side of the rail,
		// it's possible to get stuck in the rail until you jump out. Unfortunately,
		// there is an area on Strife MAP04 that requires this behavior. Still, it's
		// better than Strife's handling of rails, which lets you jump into rails
		// from either side. How long until somebody reports this as a bug and I'm
		// forced to say, "It's not a bug. It's a feature?" Ugh.
		(!(level.flags2 & LEVEL2_RAILINGHACK) ||
		open.bottom == tm.thing->Sector->floorplane.ZatPoint(sx, sy)))
	{
		open.bottom += 32 * FRACUNIT;
	}

	// adjust floor / ceiling heights
	const bool nearceiling = !kLinked || !(portalflags & FFCF_NOCEILING);
	const bool nearfloor = !kLinked || !(portalflags & FFCF_NOFLOOR) || (tm.portalstep && open.bottomsec != NULL && open.bottomsec->PortalGroup == tm.portalgroup);
	if (nearceiling && open.top < tm.ceilingz)
	{
		tm.ceilingz = open.top;
		tm.ceilingsector = open.topsec;
		tm.ceilingpic = open.ceilingpic;
		tm.ceilingline = ld;
		tm.thing->BlockingLine = ld;
	}

	if (nearfloor && open.bottom > tm.floorz)
	{
		tm.floorz = open.bottom;
		tm.floorsector = open.bottomsec;
		tm.floorpic = open.floorpic;
		tm.touchmidtex = open.touchmidtex;
		tm.abovemidtex = open.abovemidtex;
		tm.floorline = ld;   // [rc4l] which line this was, for the step check in P_TryMove
		tm.thing->BlockingLine = ld;
	}
	else if (nearfloor && open.bottom == tm.floorz)
	{
		tm.touchmidtex |= open.touchmidtex;
		tm.abovemidtex |= open.abovemidtex;
	}

	// [Doruk-Aksoy] uzdoom: a layer below a linked floor leaves a drop-off the mover's own lines made alone.
	if (nearfloor && open.lowfloor < tm.dropoffz && (!kLinked || nearceiling || tm.dropoffisportal))
	{
		tm.dropoffz = open.lowfloor;
		if (kLinked) tm.dropoffisportal = open.lowfloorthroughportal;
	}

	// [Doruk-Aksoy] features/monster-stairs: this line's own drop, so a run of small steps is not read as one cliff.
	const fixed_t linedrop = fixed_t::FromRaw(zx::monsterstairs::ComputeLineFloorDrop(open.bottom.Raw(), open.lowfloor.Raw()));
	if (nearfloor && linedrop > tm.maxlinedrop)
		tm.maxlinedrop = linedrop;

	// if contacted a special line, add it to the list
	if (ld->special)
	{
		spechit.Push(ld);
	}
	// [Doruk-Aksoy] features/portals: a line that leads elsewhere, for the far side's check and the crossing.
	if (kPortals && P_LinePortalPassable(ld))
	{
		portalhit.Push(ld);
	}

	return true;
}

//==========================================================================
//
// PIT_CheckThing
//
//==========================================================================

bool PIT_CheckThing(AActor *thing, FCheckPosition &tm)
{
	fixed_t topz;
	bool 	solid;
	int 	damage;

	if (!((thing->flags & (MF_SOLID | MF_SPECIAL | MF_SHOOTABLE)) || thing->flags6 & MF6_TOUCHY))
		return true;	// can't hit thing

	// [MGOOOOOO] Missiles clip against the target's attack radius (ProjectilePassRadius) rather than
	// its movement radius, so an actor can be shot at a wider/narrower horizontal extent without
	// affecting movement collision. All non-missile movers keep using the physical radius.
	fixed_t hitradius = (tm.thing->flags & MF_MISSILE) ? thing->GetAttackRadius() : thing->radius;
	fixed_t blockdist = hitradius + tm.thing->radius;
	if (abs(thing->x - tm.x) >= blockdist || abs(thing->y - tm.y) >= blockdist)
		return true;

	// [MGOOOOOO] features/hitshape: a missile also misses a polygon hit shape's trimmed corners, its own radius widening that polygon evenly.
	if (tm.thing->flags & MF_MISSILE)
	{
		const int hitsides = thing->GetAttackSides();
		if (hitsides > zx::hitshape::kHitSidesBox && zx::hitshape::ComputeHitGauge((thing->x - tm.x).Raw(), (thing->y - tm.y).Raw(), hitsides) >= blockdist.Raw())
			return true;
	}

	// don't clip against self
	if (thing == tm.thing)
		return true;

	// [MGOOOOOO] features/burrow: two burrowing missiles pass each other, as wherever they meet one is inside the solid.
	if (zx::burrow::ComputeRunsPass(zx::burrow::Running(tm.thing), zx::burrow::Running(thing)))
		return true;

	// [MGOOOOOO] features/sticky: an actor and what rides it are one body, and a missile passes its shooter's body as it does its shooter, unless +HITOWNER.
	if (zx::sticky::OneBody(tm.thing, thing) || ((tm.thing->flags & MF_MISSILE) && !(tm.thing->flags8 & MF8_HITOWNER) && zx::sticky::OneBody(thing, tm.thing->target)))
		return true;

	if ((thing->flags2 | tm.thing->flags2) & MF2_THRUACTORS)
		return true;

	if (ActorsPass(tm.thing, thing))
		return true;

	// [BB] Adapted this for ZADF_UNBLOCK_PLAYERS.
	if (P_CheckUnblock(tm.thing, thing) || ((tm.thing->flags6 & MF6_THRUSPECIES) && (tm.thing->GetSpecies() == thing->GetSpecies())))
		return true;

	tm.thing->BlockingMobj = thing;
	topz = thing->z + thing->height;
	if (!(i_compatflags & COMPATF_NO_PASSMOBJ) && !(tm.thing->flags & (MF_FLOAT | MF_MISSILE | MF_SKULLFLY | MF_NOGRAVITY)) &&
		(thing->flags & MF_SOLID) && (thing->flags4 & MF4_ACTLIKEBRIDGE))
	{
		// [RH] Let monsters walk on actors as well as floors
		if ((tm.thing->flags3 & MF3_ISMONSTER) &&
			topz >= tm.floorz && topz <= tm.thing->z + tm.thing->MaxStepHeight)
		{
			// The commented-out if is an attempt to prevent monsters from walking off a
			// thing further than they would walk off a ledge. I can't think of an easy
			// way to do this, so I restrict them to only walking on bridges instead.
			// Uncommenting the if here makes it almost impossible for them to walk on
			// anything, bridge or otherwise.
			//			if (abs(thing->x - tmx) <= thing->radius &&
			//				abs(thing->y - tmy) <= thing->radius)
			{
				tm.stepthing = thing;
				tm.floorz = topz;
			}
		}
	}

	// Both things overlap in x or y direction
	bool unblocking = false;

	// [rc4l] uzdoom@0a16855232 -- players get the same unstick handling as a P_PlayerMove, so two
	// overlapping players can separate instead of staying wedged together.
	if (tm.FromPMove || tm.thing->player != NULL)
	{
		// Both actors already overlap. To prevent them from remaining stuck allow the move if it
		// takes them further apart or the move does not change the position (when called from P_ChangeSector.)
		if (tm.x == tm.thing->x && tm.y == tm.thing->y)
		{
			unblocking = true;
		}
		else
		{
			fixed_t newdist = P_AproxDistance(thing->x - tm.x, thing->y - tm.y);
			fixed_t olddist = thing->AproxDistance(tm.thing);

			if (newdist > olddist)
			{
				// ... but not if they did not overlap in z-direction before but would after the move.
				unblocking = !((tm.thing->z >= thing->z + thing->height && tm.z < thing->z + thing->height) ||
					(tm.thing->z + tm.thing->height <= thing->z && tm.z + tm.thing->height > thing->z));
			}
		}
	}

	// [RH] If the other thing is a bridge, then treat the moving thing as if it had MF2_PASSMOBJ, so
	// [rc4l] uzdoom@e5340ad63: a reflective actor with THRUREFLECT lets missiles pass through
	// instead of reflecting them, keeping their speed and angle. A seeker retargets so it does
	// not immediately home back onto what it just passed.
	if ((thing->flags7 & MF7_THRUREFLECT) && (thing->flags2 & MF2_REFLECTIVE) && (tm.thing->flags & MF_MISSILE))
	{
		if (tm.thing->flags2 & MF2_SEEKERMISSILE)
		{
			tm.thing->tracer = tm.thing->target;
		}
		tm.thing->target = thing;
		return true;
	}

	// you can use a scrolling floor to move scenery items underneath a bridge.
	if ((tm.thing->flags2 & MF2_PASSMOBJ || thing->flags4 & MF4_ACTLIKEBRIDGE) && !(i_compatflags & COMPATF_NO_PASSMOBJ))
	{ // check if a mobj passed over/under another object
		// [MGOOOOOO] A projectile that cannot rip the victim (P_RipsThrough: +DONTRIP, the RipperLevel window, +NOBOSSRIP) takes the pass-over/under branch.
		if (!(tm.thing->flags & MF_MISSILE) || !P_RipsThrough(tm.thing, thing))
		{
			if (tm.thing->flags3 & thing->flags3 & MF3_DONTOVERLAP)
			{ // Some things prefer not to overlap each other, if possible
				return unblocking;
			}
			if ((tm.thing->z >= topz) || (tm.thing->z + tm.thing->height <= thing->z))
				return true;
		}
	}

	// [Kaori-Chani] features/net-snapshot: a mirror blocks and can be stood on, nothing else, and
	// never against an actor the server positions. Below the pass-over block, above touchy.
	if (thing->NetworkFlags & NETFL_MIRROR)
	{
		solid = ((tm.thing->STFlags & STFL_SNAPGHOSTHIDDEN) == 0) &&
			(thing->flags & MF_SOLID) &&
			!(thing->flags & MF_NOCLIP) &&
			((tm.thing->flags & MF_SOLID) || (tm.thing->flags6 & MF6_BLOCKEDBYSOLIDACTORS));
		return !solid || unblocking;
	}

	if ((tm.thing->player == NULL) || (thing->flags6 & MF6_TOUCHY) || (tm.thing->flags6 & MF6_TOUCHY)) // || !(tm.thing->player->cheats & CF_PREDICTING)) // [BB] // [RK] Added checks.
	{
		// touchy object is alive, toucher is solid
		if (thing->flags6 & MF6_TOUCHY && tm.thing->flags & MF_SOLID && thing->health > 0 &&
			// Thing is an armed mine or a sentient thing
			(thing->flags6 & MF6_ARMED || thing->IsSentient()) &&
			// either different classes or players
			(thing->player || thing->GetClass() != tm.thing->GetClass()) &&
			// or different species if DONTHARMSPECIES
			(!(thing->flags6 & MF6_DONTHARMSPECIES) || thing->GetSpecies() != tm.thing->GetSpecies()) &&
			// touches vertically
			thing->z + thing->height >= tm.thing->z && tm.thing->z + tm.thing->height >= thing->z &&
			// prevents lost souls from exploding when fired by pain elementals
			(thing->master != tm.thing && tm.thing->master != thing))
			// Difference with MBF: MBF hardcodes the LS/PE check and lets actors of the same species
			// but different classes trigger the touchiness, but that seems less straightforwards.
		{
			thing->flags6 &= ~MF6_ARMED; // Disarm
			P_DamageMobj(thing, NULL, NULL, thing->health, NAME_None, DMG_FORCED);  // kill object
			return true;
		}

		/* [BB] Zandronum keeps Skulltag's BUMPSPECIAL implementation for now.
		// Check for MF6_BUMPSPECIAL
		// By default, only players can activate things by bumping into them
		if ((thing->flags6 & MF6_BUMPSPECIAL) && ((tm.thing->player != NULL)
			|| ((thing->activationtype & THINGSPEC_MonsterTrigger) && (tm.thing->flags3 & MF3_ISMONSTER))
			|| ((thing->activationtype & THINGSPEC_MissileTrigger) && (tm.thing->flags & MF_MISSILE))
			) && (level.maptime > thing->Ext().lastbump)) // Leave the bumper enough time to go away
		{
			if (P_ActivateThingSpecial(thing, tm.thing))
				thing->SetExt(&ZxActorExt::lastbump, level.maptime + TICRATE);
		}
		*/
	}

	// Check for skulls slamming into things
	if (tm.thing->flags & MF_SKULLFLY)
	{
		bool res = tm.thing->Slam(tm.thing->BlockingMobj);
		tm.thing->BlockingMobj = NULL;
		return res;
	}

	// [ED850] Player Prediction ends here. There is nothing else they could/should do.
	/* [BB] Zandronum handles prediction differently.
	if (tm.thing->player != NULL && (tm.thing->player->cheats & CF_PREDICTING))
	{
		solid = (thing->flags & MF_SOLID) &&
			!(thing->flags & MF_NOCLIP) &&
			((tm.thing->flags & MF_SOLID) || (tm.thing->flags6 & MF6_BLOCKEDBYSOLIDACTORS));

		return !solid || unblocking;
	}
	*/

	// Check for blasted thing running into another
	if ((tm.thing->flags2 & MF2_BLASTED) && (thing->flags & MF_SHOOTABLE))
	{
		if (!(thing->flags2 & MF2_BOSS) && (thing->flags3 & MF3_ISMONSTER) && !(thing->flags3 & MF3_DONTBLAST))
		{
			// ideally this should take the mass factor into account
			thing->velx += tm.thing->velx;
			thing->vely += tm.thing->vely;
			if ((thing->velx + thing->vely) > 3 * FRACUNIT)
			{
				int newdam;
				damage = (tm.thing->Mass / 100) + 1;
				newdam = P_DamageMobj(thing, tm.thing, tm.thing, damage, tm.thing->DamageType);
				P_TraceBleed(newdam > 0 ? newdam : damage, thing, tm.thing);
				damage = (thing->Mass / 100) + 1;
				newdam = P_DamageMobj(tm.thing, thing, thing, damage >> 2, tm.thing->DamageType);
				P_TraceBleed(newdam > 0 ? newdam : damage, tm.thing, thing);
			}
			return false;
		}
	}
	// Check for missile or non-solid MBF bouncer
	if (tm.thing->flags & MF_MISSILE || ((tm.thing->BounceFlags & BOUNCE_MBF) && !(tm.thing->flags & MF_SOLID)))
	{
		// Check for a non-shootable mobj
		if (thing->flags2 & MF2_NONSHOOTABLE)
		{
			return true;
		}
		// Check for passing through a ghost
		if ((thing->flags3 & MF3_GHOST) && (tm.thing->flags2 & MF2_THRUGHOST))
		{
			return true;
		}

		if ((tm.thing->flags6 & MF6_MTHRUSPECIES)
			&& tm.thing->target // NULL pointer check
			&& (tm.thing->target->GetSpecies() == thing->GetSpecies()))
			return true;

		// [AK] Check if this projectile was shot by a player and can pass through their
		// teammates if ZADF_SHOOT_THROUGH_ALLIES is enabled.
		if ( PLAYER_CannotAffectAllyWith( tm.thing->target, thing, tm.thing, ZADF_SHOOT_THROUGH_ALLIES ))
			return true;

		// Check for rippers passing through corpses
		if ((thing->flags & MF_CORPSE) && (tm.thing->flags2 & MF2_RIP) && !(thing->flags & MF_SHOOTABLE))
		{
			return true;
		}

		// [MGOOOOOO] Use the (crouch-scaled) attack height so projectile Z-hits stay consistent
		// with hitscan/splash, which already resolve through GetAttackHeight().
		// [rc4l] uzdoom@83789d1cf: missile clipping by compat_missileclip or sv_autocompat; the rule is shared with P_TestMobjZ.
		const fixed_t clipheight = fixed_t::FromRaw(zx::testmobjz::ComputeProjectileClipHeight(thing->projectilepassheight.Raw(),
			thing->projectilepassheight > 0 ? thing->GetAttackHeight().Raw() : 0, thing->height.Raw(), zx::autocompat::MissileShouldClip()));

		// [MGOOOOOO] features/reverse-gravity: counted from its feet, a reversed player's top.
		const fixed_t clipz = zx::reversegravity::HitZ(thing, clipheight);

		// Check if it went over / under
		if (tm.thing->z > clipz + clipheight)
		{ // Over thing
			return true;
		}
		if (tm.thing->z + tm.thing->height < clipz)
		{ // Under thing
			return true;
		}

		// [MGOOOOOO] Anti-bleed: only a widened attack box can stick out through thin geometry, so
		// if this actor's hitbox is larger than its physical box, require line of sight before the
		// missile connects -- otherwise the widened margin could hit a body that is actually behind
		// a wall/window. Physical-size (or smaller) boxes cannot bleed and skip this entirely.
		if (thing->AttackHitboxEnlarged() &&
			!P_CheckSight(thing, tm.thing, SF_IGNOREVISIBILITY | SF_IGNOREWATERBOUNDARY))
		{
			return true;
		}

		// [RH] What is the point of this check, again? In Hexen, it is unconditional,
		// but here we only do it if the missile's damage is 0.
		// MBF bouncer might have a non-0 damage value, but they must not deal damage on impact either.
		if ((tm.thing->BounceFlags & BOUNCE_Actors) && (tm.thing->Damage == 0 || !(tm.thing->flags & MF_MISSILE)))
		{
			return ((tm.thing->target == thing && !(tm.thing->flags8 & MF8_HITOWNER)) || !(thing->flags & MF_SOLID));
		}

		switch (tm.thing->SpecialMissileHit(thing))
		{
		case 0:		return false;
		case 1:		return true;
		default:	break;
		}

		// [RH] Extend DeHacked infighting to allow for monsters
		// to never fight each other

		// [Graf Zahl] Why do I have the feeling that this didn't really work anymore now
		// that ZDoom supports friendly monsters?


		if (tm.thing->target != NULL)
		{
			// [Doruk-Aksoy] uzdoom: a +HITOWNER missile can hit the one who fired it (features/decorate-uzdoom).
			if (thing == tm.thing->target && !(tm.thing->flags8 & MF8_HITOWNER))
			{ // Don't missile self
				return true;
			}
			// [Kaori-Chani] features/net-snapshot: nor, below level 3, a mirror's missile the
			// shooter's hidden legacy copy, which stands where the mirror does.
			if ((thing->STFlags & STFL_SNAPGHOSTHIDDEN)
				&& zx::netsnapshot::MissilePassesOwnCopy(tm.thing, thing))
				return true;

			// players are never subject to infighting settings and are always allowed
			// to harm / be harmed by anything.
			if (!thing->player && !tm.thing->target->player)
			{
				int infight;
				if (level.flags2 & LEVEL2_TOTALINFIGHTING) infight = 1;
				else if (level.flags2 & LEVEL2_NOINFIGHTING) infight = -1;
				else infight = infighting;
				// [Doruk-Aksoy] uzdoom: a +FORCEINFIGHTING victim takes the species rule even with infighting off.
				if (infight < 0 && (thing->flags7 & MF7_FORCEINFIGHTING)) infight = 0;

				// [BC] No infighting during invasion mode.
				if (infight < 0 || invasion)
				{
					// -1: Monsters cannot hurt each other, but make exceptions for
					//     friendliness and hate status.
					if (tm.thing->target->flags & MF_SHOOTABLE)
					{
						// Question: Should monsters be allowed to shoot barrels in this mode?
						// The old code does not.
						if (thing->flags3 & MF3_ISMONSTER)
						{
							// Monsters that are clearly hostile can always hurt each other
							if (!thing->IsHostile(tm.thing->target))
							{
								// The same if the shooter hates the target
								if (!zx::actorrefs::Hates (tm.thing->target, thing))
								{
									return false;
								}
							}
						}
					}
				}
				else if (infight == 0)
				{
					//  0: Monsters cannot hurt same species except 
					//     cases where they are clearly supposed to do that
					if (thing->IsFriend(tm.thing->target))
					{
						// [rc4l] uzdoom@5ac7e4fc3: friends never harm each other, unless the shooter
						// has HARMFRIENDS set. The species and TIDtoHate tests below now only apply
						// when the two are NOT friends, which is what the else was added for.
						// [rc4l] uzdoom@123da6873 -- the flag belongs to the SHOOTER, not the victim;
						// it was read off `thing` (the thing being hit) until now.
						if (!(tm.thing->target->flags7 & MF7_HARMFRIENDS)) return false;
					}
					else
					{
						if (thing->TIDtoHate != 0 && thing->TIDtoHate == tm.thing->target->TIDtoHate)
						{
							// [RH] Don't hurt monsters that hate the same thing as you do
							return false;
						}
						// [Doruk-Aksoy] UZDoom's P_ProjectileImmune: the victim's MBF21 projectile group stands in for the species test, which holds without one.
						if (zx::mbf21::ComputeProjectileImmune(thing->Cls().ProjectileGroup, tm.thing->target->Cls().ProjectileGroup,
								thing->GetSpecies() == tm.thing->target->GetSpecies() && !(thing->flags6 & MF6_DOHARMSPECIES),
								thing == tm.thing->target))
						{
							// Don't hurt same species or any relative -
							// but only if the target isn't one's hostile.
							if (!thing->IsHostile(tm.thing->target))
							{
								// Allow hurting monsters the shooter hates.
								if (!zx::actorrefs::Hates (tm.thing->target, thing))
								{
									return false;
								}
							}
						}
					}
				}
				// else if (infight==1) any shot hurts anything - no further tests
			}
		}
		if (!(thing->flags & MF_SHOOTABLE))
		{ // Didn't do any damage
			return !(thing->flags & MF_SOLID);
		}
		if ((thing->flags4 & MF4_SPECTRAL) && !(tm.thing->flags4 & MF4_SPECTRAL))
		{
			return true;
		}
		// [MGOOOOOO] Tiered ripping: a victim outside the projectile's RipperLevel window is not
		// rippable, and falls through to the normal missile impact below exactly like +DONTRIP.
		if (tm.DoRipping && !(thing->flags5 & MF5_DONTRIP) &&
			zx::ripper::ComputeRipLevelAllows(tm.thing->Ext().RipperLevel, thing->Ext().RipLevelMin, thing->Ext().RipLevelMax))
		{
			if (!(tm.thing->flags6 & MF6_NOBOSSRIP) || !(thing->flags2 & MF2_BOSS))
			{
				// [MGOOOOOO] Resolve the rip budget (features/ripper). RIP_EXPLODE leaves the rip
				// path entirely and reports the victim as blocking, so P_XYMovement's ordinary
				// blocked-missile handling detonates us -- deliberately not P_ExplodeMissile from
				// here, because entering a Death state can Destroy tm.thing mid-blockmap-walk.
				const zx::ripper::FRipLimits ripLimits = P_RipLimitsOf(tm.thing);
				zx::ripper::FRipProgress ripProgress;
				ripProgress.damageDone = tm.thing->Ext().RipperDamageDone;
				ripProgress.hitsDone = tm.thing->Ext().RipperHitsDone;
				ripProgress.hitsOnVictim = tm.thing->RipHitsOn(thing);

				const zx::ripper::ERipOutcome ripOutcome = zx::ripper::ComputeRipOutcome(ripLimits, ripProgress);
				if (ripOutcome == zx::ripper::RIP_EXPLODE)
				{
					return false;
				}

				// RIP_INERT falls through to the pass-through below without touching the victim.
				if (ripOutcome == zx::ripper::RIP_DAMAGE && tm.LastRipped != thing)
				{
					tm.LastRipped = thing;
					if (!(thing->flags & MF_NOBLOOD) &&
						!(thing->flags2 & MF2_REFLECTIVE) &&
						!(tm.thing->flags3 & MF3_BLOODLESSIMPACT) &&
						!(thing->flags2 & (MF2_INVULNERABLE | MF2_DORMANT)))
					{ // Ok to spawn blood
						P_RipperBlood(tm.thing, thing);
					}
					// [rc4l] MBF21: a ripper can override the default rip sound via its RipSound.
					// [MGOOOOOO] +NORIPSOUND silences it outright, which RipSound alone cannot do.
					if (!(tm.thing->fua_flags & FUAF_NORIPSOUND))
					{
						// [MGOOOOOO] Resolve to an id up front so +RIPSOUNDNORESTART can ask
						// whether this exact sound is still playing. Note misc/ripslop is only
						// defined for Heretic/Hexen in sndinfo, so on Doom it resolves to 0 and
						// the fallback is silent -- Doom-based rippers want an explicit RipSound.
						const FSoundID ripSnd = (tm.thing->Cls().RipSound != 0)
							? FSoundID(tm.thing->Cls().RipSound)
							: FSoundID("misc/ripslop");

						// A rip fires once per tic for as long as the projectile is inside a
						// victim, and S_StartSound stops the channel before restarting it (there
						// is no CHAN_NOSTOP here). That machine-guns the short vanilla squelch,
						// which is the intended shredding effect, but chops any longer sound down
						// to a few milliseconds. +RIPSOUNDNORESTART lets it run to completion.
						// [MGOOOOOO] CHAN_NOSTOP leaves that to each client online, as a server plays nothing.
						S_Sound(tm.thing, (tm.thing->fua_flags & FUAF_RIPSOUNDNORESTART) ? (CHAN_BODY | CHAN_NOSTOP) : CHAN_BODY,
							ripSnd, 1, ATTN_IDLE);
					}

					// Do poisoning (if using new style poison)
					if (tm.thing->Ext().PoisonDamage > 0 && tm.thing->Ext().PoisonDuration != INT_MIN)
					{
						P_PoisonMobj(thing, tm.thing, tm.thing->target, tm.thing->Ext().PoisonDamage, tm.thing->Ext().PoisonDuration, tm.thing->Ext().PoisonPeriod, tm.thing->Ext().PoisonDamageType);
					}

					// [MGOOOOOO] RipperDamageFactor compounds over the hits this projectile has
					// already landed on THIS victim. Both sides book the hit, so the roll matches.
					// .Raw() because fixed_t is the strong zx::Fixed type; the helper takes the
					// same 16.16 bits as a plain integer so it can stay engine-header-free.
					damage = zx::ripper::ComputeScaledRipDamage(tm.thing->GetMissileDamage(3, 2),
						tm.thing->Cls().RipperDamageFactor.Raw(), ripProgress.hitsOnVictim);
					// [MGOOOOOO] +RIPPERNOPAIN suppresses pain for the rip only; the terminal
					// explosion still goes through P_DamageMobj without the flag.
					const int ripDmgFlags = (tm.thing->fua_flags & FUAF_RIPPERNOPAIN) ? DMG_NO_PAIN : 0;
					// [BB] The server handles the damage of RIPPER weapons.
					int newdam = 0;
					if ( NETWORK_InClientMode() == false )
						newdam = P_DamageMobj(thing, tm.thing, tm.thing->target, damage, tm.thing->DamageType, ripDmgFlags);
					if (!(tm.thing->flags3 & MF3_BLOODLESSIMPACT))
					{
						P_TraceBleed(newdam > 0 ? newdam : damage, thing, tm.thing);
					}
					if (thing->flags2 & MF2_PUSHABLE
						&& !(tm.thing->flags2 & MF2_CANNOTPUSH))
					{ // Push thing
						if (thing->Ext().lastpush != tm.PushTime)
						{
							thing->velx += FixedMul(tm.thing->velx, thing->Cls().pushfactor);
							thing->vely += FixedMul(tm.thing->vely, thing->Cls().pushfactor);
							thing->SetExt(&ZxActorExt::lastpush, tm.PushTime);
						}
					}

					// [MGOOOOOO] Book the hit. The counts advance on clients too (no RNG involved)
					// so the budget gate stays in sync; RipperDamageDone only moves on the server,
					// because P_DamageMobj above is server-gated -- clients learn about a
					// RipperMaxDamage detonation from SERVERCOMMANDS_MissileExplode instead.
					tm.thing->RecordRipHit(thing);
					if (newdam > 0)
						tm.thing->ExtW().RipperDamageDone += newdam;

					// [MGOOOOOO] +USERIPSTATE: hand the state change to the mover rather than
					// doing it here -- see FCheckPosition::RipStatePending for why.
					if (tm.thing->fua_flags & FUAF_USERIPSTATE)
						tm.RipStatePending = true;

					// Detonate on the very bite that spends a budget, not on the next contact.
					ripProgress.damageDone = tm.thing->Ext().RipperDamageDone;
					ripProgress.hitsDone = tm.thing->Ext().RipperHitsDone;
					ripProgress.hitsOnVictim++;
					if (zx::ripper::ComputeRipSpendsProjectile(ripLimits, ripProgress))
					{
						return false;
					}
				}
				spechit.Clear();
				return true;
			}
		}

		// Do poisoning (if using new style poison)
		if (tm.thing->Ext().PoisonDamage > 0 && tm.thing->Ext().PoisonDuration != INT_MIN)
		{
			P_PoisonMobj(thing, tm.thing, tm.thing->target, tm.thing->Ext().PoisonDamage, tm.thing->Ext().PoisonDuration, tm.thing->Ext().PoisonPeriod, tm.thing->Ext().PoisonDamageType);
		}

		// Do damage
		damage = tm.thing->GetMissileDamage((tm.thing->flags4 & MF4_STRIFEDAMAGE) ? 3 : 7, 1);
		if ( NETWORK_InClientMode() == false )
		{
			if ((damage > 0) || (tm.thing->flags6 & MF6_FORCEPAIN) || (tm.thing->flags7 & MF7_CAUSEPAIN))
			{
				if (( tm.thing->target ) &&
					( tm.thing->target->player ) &&
					( thing->player ) &&
					( thing->IsTeammate( tm.thing->target ) == false ))
				{
					tm.thing->target->player->bStruckPlayer = true;
				}

				int newdam = P_DamageMobj(thing, tm.thing, tm.thing->target, damage, tm.thing->DamageType);
				if (damage > 0)
				{
					if ((tm.thing->flags5 & MF5_BLOODSPLATTER) &&
						!(thing->flags & MF_NOBLOOD) &&
						!(thing->flags2 & MF2_REFLECTIVE) &&
						!(thing->flags2 & (MF2_INVULNERABLE | MF2_DORMANT)) &&
						!(tm.thing->flags3 & MF3_BLOODLESSIMPACT) &&
						(pr_checkthing() < 192))
					{
						// [RK] Clients will use the morph projectile as originator since they destroyed their copy of the thing in P_DamageMobj.
						if ( NETWORK_GetState() == NETSTATE_SERVER && tm.thing->IsKindOf( RUNTIME_CLASS( AMorphProjectile )))
							P_BloodSplatter(tm.thing->x, tm.thing->y, tm.thing->z, tm.thing);
						else
							P_BloodSplatter(tm.thing->x, tm.thing->y, tm.thing->z, thing);
					}
					if (!(tm.thing->flags3 & MF3_BLOODLESSIMPACT))
					{
						P_TraceBleed(newdam > 0 ? newdam : damage, thing, tm.thing);
					}
				}
			}
			else
			{
				P_GiveBody(thing, -damage);

				// [BB] If this affected a player, let the clients know.
				if ( thing->player && ( NETWORK_GetState( ) == NETSTATE_SERVER ) )
					SERVERCOMMANDS_SetPlayerHealth ( static_cast<ULONG> ( thing->player - players ) );
			}
		}
		return false;		// don't traverse any more
	}
	// [BC] Don't push things in client mode.
	if (thing->flags2 & MF2_PUSHABLE && !(tm.thing->flags2 & MF2_CANNOTPUSH)
		&& ( NETWORK_InClientMode() == false ))
	{ // Push thing
		if (thing->Ext().lastpush != tm.PushTime)
		{
			// [Doruk-Aksoy] Its PushSound, unless it already plays it, sent to clients (uzdoom@a21d0c70).
			const int push = zx::decorateuzdoom::PushSound(thing);
			if (push != 0)
				S_Sound(thing, CHAN_BODY | CHAN_NOSTOP, FSoundID(push), 1, ATTN_NORM, true);
			thing->velx += FixedMul(tm.thing->velx, thing->Cls().pushfactor);
			thing->vely += FixedMul(tm.thing->vely, thing->Cls().pushfactor);
			thing->SetExt(&ZxActorExt::lastpush, tm.PushTime);
		}

		// [BC] If we're the server, tell clients to update the thing's position and
		// velocity.
		if ( NETWORK_GetState( ) == NETSTATE_SERVER )
			SERVERCOMMANDS_MoveThingExact( thing, CM_X|CM_Y|CM_Z|CM_VELX|CM_VELY|CM_VELZ );
	}
	solid = (thing->flags & MF_SOLID) &&
		!(thing->flags & MF_NOCLIP) &&
		((tm.thing->flags & MF_SOLID) || (tm.thing->flags6 & MF6_BLOCKEDBYSOLIDACTORS));

	// Check for special pickup
	if ((thing->flags & MF_SPECIAL) && (tm.thing->flags & MF_PICKUP)
		// [RH] The next condition is to compensate for the extra height
		// that gets added by P_CheckPosition() so that you cannot pick
		// up things that are above your true height.
		// [MGOOOOOO] features/reverse-gravity: below a reversed player's true bottom, its reach being stretched down.
		&& zx::reversegravity::ComputePickupInReach(zx::reversegravity::Reversed(tm.thing), thing->z.Raw(), thing->height.Raw(), tm.thing->z.Raw(), tm.thing->height.Raw(), tm.thing->MaxStepHeight.Raw()))
	{ // Can be picked up by tmthing
		// Server decides what items are touched.
		if ( NETWORK_InClientMode() == false )
		{
			P_TouchSpecialThing(thing, tm.thing);	// can remove thing
		}
	}

	// If this object has the bumpspecial flag, try to activate the item's special.
	if (( NETWORK_InClientMode() == false ) &&
		( solid ) &&
		( thing->flags6 & MF6_BUMPSPECIAL ))
	{
		if (( TEAM_GetSimpleCTFSTMode( )) && ( tm.thing->player ) && ( tm.thing->player->bOnTeam ))
		{
			// [BB] With the addition of sv_maxteams and the subsequent definition of four teams in
			// zandronum.pk3, we can't check thing->args[0] against teams.Size( ) anymore. As workaround,
			// we check against the number of teams that have starts on the map to guess how many teams
			// the mapper thought were available. Note: This is not going to work properly, if the map
			// has starts for teams 0 and 2, but not for team 1 for example.
			if (( thing->STFlags & STFL_SCOREPILLAR ) &&
				( TEAM_FindOpposingTeamsItemInPlayersInventory ( tm.thing->player ) ) &&
				( thing->args[0] == static_cast<int> (TEAM_GetNumTeamsWithStarts()) || static_cast<signed>( tm.thing->player->Team ) == thing->args[0] ) &&
				( thing->args[1] > 0 ))
			{
				// [rc4l] Ported from zandronum@f5b68175b468f0fdfb7119369fa10d5ba87f2464: sv_requireskulltoscore 0 lets a carrier score with its own skull taken.
				if ( zx::ComputeScoresSkulltagPoint( sv_requireskulltoscore, TEAM_GetItemTaken( tm.thing->player->Team )))
					TEAM_ScoreSkulltagPoint( tm.thing->player, thing->args[1], thing );
				else
					TEAM_DisplayNeedToReturnSkullMessage( tm.thing->player );
			}
		}

		// [Doruk-Aksoy] Through P_ExecuteSpecial, whose range check a special past the table needs.
		P_ExecuteSpecial( thing->special, NULL, tm.thing, false, thing->args[0],
			thing->args[1], thing->args[2], thing->args[3], thing->args[4] );
	}

	// killough 3/16/98: Allow non-solid moving objects to move through solid
	// ones, by allowing the moving thing (tmthing) to move if it's non-solid,
	// despite another solid thing being in the way.
	// killough 4/11/98: Treat no-clipping things as not blocking

	return !solid || unblocking;

	// return !(thing->flags & MF_SOLID);	// old code -- killough
}



/*
===============================================================================

MOVEMENT CLIPPING

===============================================================================
*/

//==========================================================================
//
// P_CheckPosition
// This is purely informative, nothing is modified
// (except things picked up and missile damage applied).
// 
// in:
//	a AActor (can be valid or invalid)
//	a position to be checked
//	 (doesn't need to be related to the AActor->x,y)
//
// during:
//	special things are touched if MF_PICKUP
//	early out on solid lines?
//
// out:
//	newsubsec
//	floorz
//	ceilingz
//	tmdropoffz = the lowest point contacted (monsters won't move to a dropoff)
//	speciallines[]
//	numspeciallines
//  AActor *BlockingMobj = pointer to thing that blocked position (NULL if not
//   blocked, or blocked by a line).
//
//==========================================================================

// [Doruk-Aksoy] features/portals: kPortals false is the whole check on a level without portals, so its movers pay for none; `groups` takes the groups past linked portals the spot reaches.
template<bool kPortals>
static bool CheckPosition(AActor *thing, fixed_t x, fixed_t y, FCheckPosition &tm, bool actorsonly, FPortalGroupArray *groups)
{
	sector_t *newsec;
	AActor *thingblocker;
	fixed_t realheight = thing->height;

	tm.thing = thing;
	tm.hardblocker = NULL;

	tm.x = x;
	tm.y = y;

	newsec = P_PointInSector(x, y);
	tm.ceilingline = thing->BlockingLine = NULL;
	tm.floorline = NULL;
	tm.refusedline = NULL;
	tm.refusedheadon = 0;

	// The base floor / ceiling is from the subsector that contains the point.
	// Any contacted lines the step closer together will adjust them.
	tm.floorz = tm.dropoffz = newsec->floorplane.ZatPoint(x, y);
	tm.maxlinedrop = 0;   // [Doruk-Aksoy] features/monster-stairs
	tm.ceilingz = newsec->ceilingplane.ZatPoint(x, y);
	tm.floorpic = newsec->GetTexture(sector_t::floor);
	tm.floorsector = newsec;
	tm.ceilingpic = newsec->GetTexture(sector_t::ceiling);
	tm.ceilingsector = newsec;
	tm.touchmidtex = false;
	tm.abovemidtex = false;

	//Added by MC: Fill the tmsector.
	tm.sector = newsec;
	// [Doruk-Aksoy] features/portals
	if (kPortals && portalGroupsActive)
	{
		tm.z = thing->z;
		tm.dropoffisportal = tm.portalstep = false;
		if (P_HasOpenPlane(newsec)) P_StartLinkedPosition(tm);
	}
	sector_t *const above = tm.ceilingsector, *const below = tm.floorsector;

#ifdef _3DFLOORS
	//Check 3D floors
	if (!thing->IsNoClip2() && newsec->e->XFloor.ffloors.Size())
	{
		F3DFloor*  rover;
		fixed_t    delta1;
		fixed_t    delta2;
		int        thingtop = (int)(thing->z + (thing->height == 0 ? 1 : thing->height));

		for (unsigned i = 0; i<newsec->e->XFloor.ffloors.Size(); i++)
		{
			rover = newsec->e->XFloor.ffloors[i];
			if (!(rover->flags & FF_SOLID) || !(rover->flags & FF_EXISTS)) continue;

			fixed_t ff_bottom = rover->bottom.plane->ZatPoint(x, y);
			fixed_t ff_top = rover->top.plane->ZatPoint(x, y);

			delta1 = thing->z - (ff_bottom + ((ff_top - ff_bottom) / 2));
			delta2 = thingtop - (ff_bottom + ((ff_top - ff_bottom) / 2));

			if (ff_top > tm.floorz && abs(delta1) < abs(delta2))
			{
				tm.floorz = tm.dropoffz = ff_top;
				if (kPortals) tm.dropoffisportal = false;	// [Doruk-Aksoy] features/portals
				tm.floorpic = *rover->top.texture;
			}
			if (ff_bottom < tm.ceilingz && abs(delta1) >= abs(delta2))
			{
				tm.ceilingz = ff_bottom;
				tm.ceilingpic = *rover->bottom.texture;
			}
		}
	}
#endif

	tm.middlefloorz = tm.floorz;

	validcount++;
	spechit.Clear();

	// [AK] Ignore spectators without physical restrictions; they have noclip.
	if ((thing->flags & MF_NOCLIP) && !(thing->flags & MF_SKULLFLY) && P_IsSpectatorUnrestricted(thing) == false)
		return true;

	// Check things first, possibly picking things up.
	thing->BlockingMobj = NULL;
	thingblocker = NULL;
	// [MGOOOOOO] features/reverse-gravity: a reversed player's step goes down, so its reach stretches below its head and moves its z.
	const bool rev = zx::reversegravity::Reversed(thing);
	fixed_t reachShift = 0;
	auto restoreReach = [&]() { thing->height = realheight; thing->z += reachShift; reachShift = 0; };
	if (thing->player)
	{ // [RH] Fake taller height to catch stepping up into things.
		const zx::reversegravity::Box reach = zx::reversegravity::ComputeStepReachBox(rev, thing->z.Raw(), realheight.Raw(), thing->MaxStepHeight.Raw());
		reachShift = thing->z - fixed_t::FromRaw(reach.z);
		thing->z = fixed_t::FromRaw(reach.z);
		thing->height = fixed_t::FromRaw(reach.height);
	}

	tm.stepthing = NULL;
	FBoundingBox box(x, y, thing->radius);

	// [Doruk-Aksoy] features/portals: whether a linked portal is near enough to matter.
	const bool linked = kPortals && P_LinkedNear(newsec, x, y, thing->radius);
	if (linked) P_CollectGroups(*groups, newsec, x, y, thing->z, thing->z + thing->height, thing->radius);

	// [Doruk-Aksoy] features/thing-walks: a THRUACTORS mover clips against no thing, so the walk that would pass each one is skipped.
	// [Doruk-Aksoy] features/bounce: so does a client's copy of a server's bouncing missile, which froze against a monster the server's copy missed.
	if (P_MoverChecksThings(thing))
	{
		// [Doruk-Aksoy] Whether the thing PIT_CheckThing just refused ends the move.
		const auto stopsMove = [&]() -> bool
		{
			// [RH] If a thing can be stepped up on, we need to continue checking
			// other things in the blocks and see if we hit something that is
			// definitely blocking. Otherwise, we need to check the lines, or we
			// could end up stuck inside a wall.
			AActor *BlockingMobj = thing->BlockingMobj;

			if (BlockingMobj == NULL || (i_compatflags & COMPATF_NO_PASSMOBJ))
			{ // Thing slammed into something; don't let it move now.
				restoreReach();
				return true;
			}
			// [MGOOOOOO] features/reverse-gravity: a reversed player steps under a thing, the lowest bottomed kept.
			else if (!BlockingMobj->player && !(thing->flags & (MF_FLOAT | MF_MISSILE | MF_SKULLFLY)) &&
				fixed_t::FromRaw(zx::reversegravity::ComputeThingRest(rev, thing->z.Raw(), thing->height.Raw(), BlockingMobj->z.Raw(), BlockingMobj->height.Raw()).rise) <= thing->MaxStepHeight)
			{
				if (thingblocker == NULL ||
					zx::reversegravity::ComputeStepThingOutranks(rev, BlockingMobj->z.Raw(), BlockingMobj->height.Raw(), thingblocker->z.Raw(), thingblocker->height.Raw()))
				{
					thingblocker = BlockingMobj;
				}
				thing->BlockingMobj = NULL;
			}
			// [MGOOOOOO] features/reverse-gravity: met only in the reach past its head, below it when reversed.
			else if (thing->player &&
				fixed_t::FromRaw(zx::reversegravity::ComputeFarGap(rev, thing->z.Raw(), thing->height.Raw(), BlockingMobj->z.Raw(), BlockingMobj->height.Raw())) <= thing->MaxStepHeight)
			{
				if (thingblocker)
				{ // There is something to step up on. Return this thing as
					// the blocker so that we don't step up.
					restoreReach();
					return true;
				}
				// Nothing is blocking us, but this actor potentially could
				// if there is something else to step on.
				thing->BlockingMobj = NULL;
			}
			else
			{ // Definitely blocking
				restoreReach();
				tm.hardblocker = BlockingMobj;	// [Doruk-Aksoy] features/chase-trim
				return true;
			}
			return false;
		};
		// [Doruk-Aksoy] features/portals: the move checked against a thing where that thing's group sees it, false when it stops there.
		auto meets = [&](AActor *other, const fixedvec2 &o) -> bool
		{
			tm.x = x + o.x;
			tm.y = y + o.y;
			const bool stops = !PIT_CheckThing(other, tm) && stopsMove();
			tm.x = x;
			tm.y = y;
			return !stops;
		};
		AActor *th;
		if (!linked)
		{
			FBlockThingsIterator it2(box);
			// [Doruk-Aksoy] features/blockmap-filter: the candidates come from the cells' arrays, less those too far to touch.
			it2.FuaCompactFor(thing, tm.x, tm.y);
			while ((th = it2.Next()))
			{
				// [Doruk-Aksoy] features/portals: a large thing may reach here from another group with no portal near the mover.
				if (kPortals && portalGroupsActive && th->Sector->PortalGroup != newsec->PortalGroup)
				{
					if (!meets(th, P_GroupOffset(newsec->PortalGroup, th->Sector->PortalGroup))) return false;
				}
				else if (!PIT_CheckThing(th, tm) && stopsMove()) return false;
			}
		}
		else
		{
			FMultiThingsIterator it2(newsec, x, y, thing->z, thing->z + thing->height, thing->radius, groups);
			it2.CompactFor(thing);
			while ((th = it2.Next()))
			{
				if (!meets(th, P_GroupOffset(newsec->PortalGroup, th->Sector->PortalGroup))) return false;
			}
		}
	}

	// check lines

	// [RH] We need to increment validcount again, because a function above may
	// have already set some lines to equal the current validcount.
	//
	// Specifically, when DehackedPickup spawns a new item in its TryPickup()
	// function, that new actor will set the lines around it to match validcount
	// when it links itself into the world. If we just leave validcount alone,
	// that will give the player the freedom to walk through walls at will near
	// a pickup they cannot get, because their validcount will prevent them from
	// being considered for collision with the player.
	validcount++;
	if (kPortals) portalhit.Clear();	// [Doruk-Aksoy] uzdoom: what a move a pickup above made may have left

	thing->BlockingMobj = NULL;
	restoreReach();
	// [AK] Ignore spectators without physical restrictions; they have noclip.
	if (actorsonly || ((thing->flags & MF_NOCLIP) && P_IsSpectatorUnrestricted(thing) == false))
		return (thing->BlockingMobj = thingblocker) == NULL;

	line_t *ld;

	fixed_t thingdropoffz = tm.floorz;
	//bool onthing = (thingdropoffz != tmdropoffz);
	tm.floorz = tm.dropoffz;

	bool good = true;

	// [rc4l] Loop-invariant: the answer depends only on `thing` and per-tic client state, so hoist
	// it out of the line loop. It was being recomputed (network state + demo lookups) once per
	// blockmap line, per move, per actor -- measurable during mass-death actor storms.
	const bool specUnrestricted = P_IsSpectatorUnrestricted(thing);

	SecnodeReplayValid = false;
	SecnodeReplayLines.Clear();

	// [Doruk-Aksoy] features/relink-in-place: no line straddles a radius-0 box, so PIT_CheckLine would pass every line and the walk is skipped.
	if (specUnrestricted || ComputeLinesCanStraddle(thing->radius.Raw()))
	{
		auto visit = [&](line_t *ld)
		{
			SecnodeReplayLines.Push(ld); // [rc4l] record the enumeration for the secnode replay

			// [AK] Spectators without physical restrictions should only be executing
			// line specials if they reached this point.
			if (specUnrestricted)
			{
				if (ld->special)
					spechit.Push(ld);
				if (kPortals) P_NoteStraddledPortal(ld, box);

				return;
			}

			good &= linked ? PIT_CheckLine<kPortals, kPortals>(ld, box, tm) : PIT_CheckLine<kPortals, false>(ld, box, tm);
		};
		// [Doruk-Aksoy] features/blockmap-filter: on a map without polyobjects the lines come from the cells' arrays, less those whose box misses this one, which PIT_CheckLine and the secnode replay pass by.
		if (!specUnrestricted && po_NumPolyobjs == 0)
		{
			zx::cells::LineWalk it(box);
			while ((ld = it.Next())) visit(ld);
		}
		else
		{
			FBlockLinesIterator it(box);
			while ((ld = it.Next())) visit(ld);
		}
		// [Doruk-Aksoy] features/portals: then the lines of the groups past it, and up and down to the floor and ceiling its planes leave open.
		if (linked && !specUnrestricted)
		{
			FGroupLinesIterator past(*groups, newsec, x, y, thing->radius);
			past.Know(above, below);
			FGroupLinesIterator::CheckResult met;
			while (past.Next(met))
			{
				tm.x = met.x;
				tm.y = met.y;
				good &= PIT_CheckLine<kPortals, kPortals>(met.line, past.Box(), tm, met.portalflags);
			}
			tm.x = x;
			tm.y = y;
		}
	}
	// [rc4l] The enumeration completed, so it is a faithful line list for this
	// (thing, x, y) box -- publish it for the matching LinkToWorld.
	SecnodeReplayThing = thing;
	SecnodeReplayX = x;
	SecnodeReplayY = y;
	SecnodeReplayRadius = thing->radius;
	SecnodeReplayValid = true;

	if (!good)
	{
		return false;
	}
	// [Doruk-Aksoy] features/portals: the floors and ceilings on the far side of the portals touched narrow the move too.
	if (kPortals && portalhit.Size() > 0 && !specUnrestricted) P_CheckPastPortals(tm);
	// [AK] Ignore spectators without physical restrictions; they have noclip.
	// [rc4l] Ported from zandronum@236f06df1450a63d8bdf3d73aaccbc0feb1f258f: unrestricted spectators pass through slopes.
	if (tm.ceilingz - tm.floorz < thing->height && P_IsSpectatorUnrestricted(thing) == false)
	{
		return false;
	}
	if (tm.touchmidtex)
	{
		tm.dropoffz = tm.floorz;
	}
	else if (tm.stepthing != NULL)
	{
		tm.dropoffz = thingdropoffz;
	}

	return (thing->BlockingMobj = thingblocker) == NULL;
}

static bool CheckPositionByPortals(AActor *thing, fixed_t x, fixed_t y, FCheckPosition &tm, bool actorsonly)
{
	FPortalGroupArray groups;
	return CheckPosition<true>(thing, x, y, tm, actorsonly, &groups);
}

bool P_CheckPosition(AActor *thing, fixed_t x, fixed_t y, FCheckPosition &tm, bool actorsonly)
{
	portalhit.Clear();
	return P_LevelHasPortals() ? CheckPositionByPortals(thing, x, y, tm, actorsonly) : CheckPosition<false>(thing, x, y, tm, actorsonly, NULL);
}

bool P_CheckPosition(AActor *thing, fixed_t x, fixed_t y, bool actorsonly)
{
	FCheckPosition tm;
	return P_CheckPosition(thing, x, y, tm, actorsonly);
}

//----------------------------------------------------------------------------
//
// FUNC P_TestMobjLocation
//
// Returns true if the mobj is not blocked by anything at its current
// location, otherwise returns false.
//
//----------------------------------------------------------------------------

bool P_TestMobjLocation(AActor *mobj)
{
	ActorFlags flags;

	flags = mobj->flags;
	mobj->flags &= ~MF_PICKUP;
	if (P_CheckPosition(mobj, mobj->x, mobj->y))
	{ // XY is ok, now check Z
		mobj->flags = flags;
		if ((mobj->z < mobj->floorz) || (mobj->z + mobj->height > mobj->ceilingz))
		{ // Bad Z
			return false;
		}
		return true;
	}
	mobj->flags = flags;
	return false;
}


//----------------------------------------------------------------------------
//
// AActor :: SetSize
//
// [ZandroX] Adjusts the actor's radius/height at runtime. The actor is unlinked
// from the world before the change and relinked afterwards, because blockmap
// links and the touching_sectorlist depend on the radius. When testpos is true
// the change is reverted (and false returned) if the actor no longer fits.
//
// Modeled on GZDoom/UZDoom's A_SetSize:
// https://github.com/UZDoom/UZDoom/blob/master/src/playsim/p_actionfunctions.cpp
//
//----------------------------------------------------------------------------

bool AActor::SetSize (fixed_t newradius, fixed_t newheight, bool testpos)
{
	fixed_t oldradius = radius;
	fixed_t oldheight = height;

	UnlinkFromWorld();
	radius = newradius;
	height = newheight;
	LinkToWorld();

	if (testpos && !P_TestMobjLocation(this))
	{
		UnlinkFromWorld();
		radius = oldradius;
		height = oldheight;
		LinkToWorld();
		return false;
	}

	// [ZandroX] For a player, the pawn's height is re-derived every tic from
	// FullHeight * crouchfactor (see APlayerPawn::Tick), so update the base
	// standing height too or the new size would be overwritten next tic.
	if (player != NULL && player->mo == this)
		static_cast<APlayerPawn *>(this)->FullHeight = newheight;

	return true;
}


//----------------------------------------------------------------------------
//
// AActor :: SetHitSize
//
// [ZandroX] Adjusts the attack extent (HitRadius/HitHeight -> projectilepass
// radius/height) at runtime. The blockmap link radius is MAX(radius,
// GetAttackRadius()) (see p_maputl.cpp), so a change to the attack radius must
// relink the actor. Unlike SetSize there is no position test: the attack extent
// is not the movement radius, so widening it cannot get the actor stuck. The
// extent is server-authoritative and, like the DECORATE HitRadius/HitHeight
// properties, is not networked -- except while sv_debugexplosions + sv_cheats
// are on, where it is replicated purely so the client-side hitbox overlay can
// draw a truthful attack box (see features/hitboxviz).
//
//----------------------------------------------------------------------------

void AActor::SetHitSize (fixed_t hitradius, fixed_t hitheight)
{
	UnlinkFromWorld();
	projectilepassradius = hitradius;
	projectilepassheight = hitheight;
	LinkToWorld();

	// [MGOOOOOO] Debug-only replication: without this a netgame client would draw the class-default
	// attack box and silently miss every runtime change. Costs production servers nothing, since
	// ServerDebugActive() is false unless an admin has explicitly turned the debug feed on.
	zx::netreplication::SendAttackBox( this, ACTORSIZE_HITRADIUS | ACTORSIZE_HITHEIGHT );
}

//----------------------------------------------------------------------------
//
// AActor :: SetHitSides
//
// [MGOOOOOO] features/hitshape: the polygon lies inside the square the blockmap link already covers, so unlike SetHitSize nothing is relinked.
//
//----------------------------------------------------------------------------

void AActor::SetHitSides (int hitsides)
{
	SetExt(&ZxActorExt::HitSides, zx::hitshape::ComputeHitSides(hitsides));

	// [MGOOOOOO] Replicated only for the debug overlay, as SetHitSize's extent is.
	zx::netreplication::SendAttackBox( this, ACTORSIZE_HITSIDES );
}


//=============================================================================
//
// P_CheckOnmobj(AActor *thing)
//
//				Checks if the new Z position is legal
//=============================================================================

AActor *P_CheckOnmobj(AActor *thing)
{
	fixed_t oldz;
	bool good;
	AActor *onmobj;

	oldz = thing->z;
	P_FakeZMovement(thing);
	good = P_TestMobjZ(thing, false, &onmobj);
	thing->z = oldz;

	return good ? NULL : onmobj;
}

//=============================================================================
//
// P_TestMobjZ
//
//=============================================================================

bool P_TestMobjZ(AActor *actor, bool quick, AActor **pOnmobj)
{
	AActor *onmobj = NULL;
	// [Kaori-Chani] features/net-snapshot: a mirror stands where the snapshot puts it, on no thing.
	if ((actor->flags & MF_NOCLIP) || (actor->NetworkFlags & NETFL_MIRROR))
	{
		if (pOnmobj) *pOnmobj = NULL;
		return true;
	}

	// [BB] For people want to have the buggy behavior of non-SOLID things dropping through bridges.
	if ( ( zacompatflags & ZACOMPATF_OLD_BRIDGE_DROPS ) && !(actor->flags & MF_SOLID) )
	{
		if (pOnmobj) *pOnmobj = NULL;
		return true;
	}

	// [Doruk-Aksoy] features/thing-walks: a THRUACTORS actor stands on no thing, which the walk would pass one by one.
	// [Doruk-Aksoy] features/bounce: nor does a client's copy of a server's bouncing missile, whose landings on actors the server sends.
	if (ComputeMoverPassesThings(actor->flags2) || ClientLeavesActorsToServer(actor))
	{
		if (pOnmobj) *pOnmobj = NULL;
		return true;
	}

	FMultiThingsIterator it(actor->Sector, actor->x, actor->y, actor->z, actor->z + actor->height, actor->radius);	// [Doruk-Aksoy] features/portals
	AActor *thing;
	// [MGOOOOOO] features/reverse-gravity: a reversed actor stands under the lowest thing, not on the highest.
	const bool rev = zx::reversegravity::Reversed(actor);

	// [rc4l] uzdoom@878c5f0857: the checks in PIT_CheckThing's order, a touchy thing passed, and a missile held to PIT_CheckThing's missile rules.
	while ((thing = it.Next()))
	{
		if (!quick && onmobj != NULL && zx::reversegravity::ComputeOnmobjPassed(rev, thing->z.Raw(), thing->height.Raw(), onmobj->z.Raw(), onmobj->height.Raw()))
		{ // something higher is in the way
			continue;
		}
		if (thing == actor)
		{ // Don't clip against self
			continue;
		}
		if ((actor->flags2 | thing->flags2) & MF2_THRUACTORS)
		{
			continue;
		}
		if (ActorsPass(actor, thing))
		{
			continue;
		}
		// [MGOOOOOO] features/sticky: an actor and what rides it are one body, which stands on no part of itself.
		if (zx::sticky::OneBody(actor, thing))
		{
			continue;
		}
		if (!(thing->flags & MF_SOLID))
		{ // Can't hit thing
			continue;
		}
		if ((thing->flags & (MF_SPECIAL | MF_NOCLIP)) || (thing->flags6 & MF6_TOUCHY))
		{ // [RH] Specials and noclippers don't block moves
			continue;
		}
		if (!thing->intersects(actor))
		{
			continue;
		}
		// [BB] Adapted this for ZADF_UNBLOCK_PLAYERS.
		if (P_CheckUnblock(actor, thing) || ((actor->flags6 & MF6_THRUSPECIES) && (thing->GetSpecies() == actor->GetSpecies())))
		{
			continue;
		}
		if (thing->flags & (MF_CORPSE))
		{ // Corpses need a few more checks
			if (!(actor->flags & MF_ICECORPSE))
				continue;
		}
		if (!(thing->flags4 & MF4_ACTLIKEBRIDGE) && (actor->flags & MF_SPECIAL))
		{ // [RH] Only bridges block pickup items
			continue;
		}
		// [MGOOOOOO] features/reverse-gravity: over or under it, touching the face it stands against being on it, which reversed is the thing's underside.
		if (zx::reversegravity::ComputeClearOfThing(rev, actor->z.Raw(), actor->height.Raw(), thing->z.Raw(), thing->height.Raw()))
		{
			continue;
		}
		if ((actor->flags & MF_MISSILE) || ((actor->BounceFlags & BOUNCE_MBF) && !(actor->flags & MF_SOLID)))
		{
			zx::testmobjz::FMissileThing m;
			m.nonShootable = !!(thing->flags2 & MF2_NONSHOOTABLE);
			m.ghostPassed = (thing->flags3 & MF3_GHOST) && (actor->flags2 & MF2_THRUGHOST);
			m.shooterSpecies = (actor->flags6 & MF6_MTHRUSPECIES) && actor->target != NULL && actor->target->GetSpecies() == thing->GetSpecies();
			m.isShooter = actor->target == thing;
			m.hitOwner = !!(actor->flags8 & MF8_HITOWNER);
			m.allyPassed = PLAYER_CannotAffectAllyWith(actor->target, thing, actor, ZADF_SHOOT_THROUGH_ALLIES);
			m.thruReflect = (thing->flags7 & MF7_THRUREFLECT) && (thing->flags2 & MF2_REFLECTIVE) && (actor->flags & MF_MISSILE);
			m.ripsThrough = P_RipsThrough(actor, thing);
			m.missileZ = actor->z.Raw();
			m.missileTop = (actor->z + actor->height).Raw();
			m.clipHeight = zx::testmobjz::ComputeProjectileClipHeight(thing->projectilepassheight.Raw(),
				thing->projectilepassheight > 0 ? thing->GetAttackHeight().Raw() : 0, thing->height.Raw(), zx::autocompat::MissileShouldClip());
			m.thingZ = zx::reversegravity::HitZ(thing, fixed_t::FromRaw(m.clipHeight)).Raw();
			if (zx::testmobjz::ComputeMissilePassesThing(m))
				continue;
		}
		onmobj = thing;
		if (quick) break;
	}

	if (pOnmobj) *pOnmobj = onmobj;
	return onmobj == NULL;
}

//=============================================================================
//
// P_FakeZMovement
//
//				Fake the zmovement so that we can check if a move is legal
//=============================================================================

void P_FakeZMovement(AActor *mo)
{
	//
	// adjust height
	//
	mo->z += mo->velz;
	if ((mo->flags&MF_FLOAT) && mo->target)
	{ // float down towards target if too close
		if (!(mo->flags & MF_SKULLFLY) && !(mo->flags & MF_INFLOAT))
		{
			fixed_t dist = mo->AproxDistance(mo->target);
			fixed_t delta = (mo->target->z + (mo->height >> 1)) - mo->z;
			if (delta < 0 && dist < -(delta * 3))
				mo->z -= mo->FloatSpeed;
			else if (delta > 0 && dist < (delta * 3))
				mo->z += mo->FloatSpeed;
		}
	}
	// [MGOOOOOO] features/reverse-gravity: a reversed flyer's bob, off its ceiling and mirrored, as in P_ZMovement.
	const bool rev = zx::reversegravity::Reversed(mo);
	if (mo->player && mo->flags&MF_NOGRAVITY && zx::reversegravity::GroundGap(rev, mo) > 0 && !mo->IsNoClip2())
	{
		mo->z += zx::reversegravity::GroundVelZ(rev, fixed_t(finesine[(FINEANGLES / 80 * level.maptime)&FINEMASK] / 8));
	}

	//
	// clip movement
	//
	if (mo->z <= mo->floorz)
	{ // hit the floor
		mo->z = mo->floorz;
	}

	if (mo->z + mo->height > mo->ceilingz)
	{ // hit the ceiling
		mo->z = mo->ceilingz - mo->height;
	}
}

//===========================================================================
//
// CheckForPushSpecial
//
//===========================================================================

static void CheckForPushSpecial(line_t *line, int side, AActor *mobj, bool windowcheck)
{
	if (line->special && !(mobj->flags6 & MF6_NOTRIGGER))
	{
		if (windowcheck && !(i_compatflags2 & COMPATF2_PUSHWINDOW) && line->backsector != NULL)
		{ // Make sure this line actually blocks us and is not a window
			// or similar construct we are standing inside of.
			const fixedvec3 at = mobj->PosRelative(line);	// [Doruk-Aksoy] features/portals
			fixed_t fzt = line->frontsector->ceilingplane.ZatPoint(at.x, at.y);
			fixed_t fzb = line->frontsector->floorplane.ZatPoint(at.x, at.y);
			fixed_t bzt = line->backsector->ceilingplane.ZatPoint(at.x, at.y);
			fixed_t bzb = line->backsector->floorplane.ZatPoint(at.x, at.y);
			if (fzt >= mobj->z + mobj->height && bzt >= mobj->z + mobj->height &&
				fzb <= mobj->z && bzb <= mobj->z)
			{
				if (line->flags & ML_3DMIDTEX)
				{
					fixed_t top, bot;
					P_GetMidTexturePosition(line, side, &top, &bot);
					if (bot < mobj->z + mobj->height && top > mobj->z)
					{
						goto isblocking;
					}
				}
				// we must also check if some 3D floor in the backsector may be blocking
#ifdef _3DFLOORS
				for (unsigned int i = 0; i<line->backsector->e->XFloor.ffloors.Size(); i++)
				{
					F3DFloor* rover = line->backsector->e->XFloor.ffloors[i];

					if (!(rover->flags & FF_SOLID) || !(rover->flags & FF_EXISTS)) continue;

					fixed_t ff_bottom = rover->bottom.plane->ZatPoint(mobj->x, mobj->y);
					fixed_t ff_top = rover->top.plane->ZatPoint(mobj->x, mobj->y);

					if (ff_bottom < mobj->z + mobj->height && ff_top > mobj->z)
					{
						goto isblocking;
					}
				}
#endif
				return;
			}
		}
	isblocking:
		// [BC] In a netgame, since mobj->target is never valid, we must go this route to avoid a crash.
		if ((mobj->flags2 & MF2_PUSHWALL) || NETWORK_InClientMode() )
		{
			P_ActivateLine(line, mobj, side, SPAC_Push);
		}
		// [Doruk-Aksoy] uzdoom@6a91a4320b: under compat_hitscanswitches a projectile never activates an impact line.
		else if ((mobj->flags2 & MF2_IMPACT) && zx::compatrules::ComputeImpactActivates((mobj->flags & MF_MISSILE) != 0, (i_compatflags2 & COMPATF2_HITSCANSWITCHES) != 0))
		{
			if ((level.flags2 & LEVEL2_MISSILESACTIVATEIMPACT) ||
				!(mobj->flags & MF_MISSILE) ||
				(mobj->target == NULL))
			{
				P_ActivateLine(line, mobj, side, SPAC_Impact);
			}
			else
			{
				P_ActivateLine(line, mobj->target, side, SPAC_Impact);
			}
		}
	}
}

//==========================================================================
//
// [Doruk-Aksoy] uzdoom@39f01620e9: a projectile crossing a line, which under compat_monsterprojlines triggers Doom II's monster lines.
//
//==========================================================================

// [Doruk-Aksoy] ComputeMonsterProjSpecial numbers the specials as the engine does.
static_assert(Door_Raise == zx::compatrules::kDoorRaise && Plat_DownWaitUpStay == zx::compatrules::kPlatDownWaitUpStay &&
	Plat_DownWaitUpStayLip == zx::compatrules::kPlatDownWaitUpStayLip && Teleport == zx::compatrules::kTeleport &&
	Teleport_NoFog == zx::compatrules::kTeleportNoFog && Teleport_Line == zx::compatrules::kTeleportLine, "line special numbers");

static void P_ActivateProjectileCross(line_t *ld, AActor *thing, int oldside)
{
	const bool activated = P_ActivateLine(ld, thing, oldside, SPAC_PCross);
	if (!zx::compatrules::ComputeMonsterProjCrosses(activated, (i_compatflags2 & COMPATF2_MONSTERPROJLINES) != 0, (gameinfo.gametype & GAME_DoomChex) != 0,
		(thing->flags & MF_MISSILE) != 0, (ld->activation & SPAC_AnyCross) != 0, ld->special))
		return;
	// [Doruk-Aksoy] The projectiles UZDoom names (the player weapons', the imp's, the cacodemon's and the baron's) stay out.
	static const char *const kOwnRules[] = { "Rocket", "PlasmaBall", "BFGBall", "DoomImpBall", "CacodemonBall", "BaronBall" };
	for (const char *name : kOwnRules)
	{
		const PClass *cls = PClass::FindClass(name);
		if (cls != NULL && thing->IsKindOf(cls)) return;
	}
	P_ActivateLine(ld, thing, oldside, SPAC_MCross);
}

//==========================================================================
//
// P_TryMove
// Attempt to move to a new position,
// crossing special lines unless MF_TELEPORT is set.
//
//==========================================================================

bool P_TryMove(AActor *thing, fixed_t x, fixed_t y,
	int dropoff, // killough 3/15/98: allow dropoff as option
	const secplane_t *onfloor, // [RH] Let P_TryMove keep the thing on the floor
	FCheckPosition &tm,
	bool missileCheck)	// [GZ] Fired missiles ignore the drop-off test
{
	fixed_t 	oldx;
	fixed_t 	oldy;
	fixed_t		oldz;
	int 		side;
	int 		oldside;
	line_t* 	ld;
	sector_t*	oldsec = thing->Sector;	// [RH] for sector actions
	sector_t*	newsec;
	PortalCrossing crossing = PortalCrossing::kNone;

	tm.floatok = false;
	tm.portalcrossed = false;
	oldz = thing->z;
	// [MGOOOOOO] features/reverse-gravity: a reversed walker's ground is its ceiling, the plane it is kept on included.
	const bool rev = zx::reversegravity::Reversed(thing);
	if (onfloor)
	{
		const fixed_t planez = onfloor->ZatPoint(x, y);
		thing->z = zx::reversegravity::RestZ(rev, thing, planez, planez);
	}
	thing->flags6 |= MF6_INTRYMOVE;
	// [WS] For clients, check to see if we are allowed to clip our actor's movement.
	if (!P_CheckPosition(thing, x, y, tm) && CLIENT_CanClipMovement(thing))
	{
		AActor *BlockingMobj = thing->BlockingMobj;
		// Solid wall or thing
		if (!BlockingMobj || BlockingMobj->player || !thing->player)
		{
			goto pushline;
		}
		else
		{
			if (BlockingMobj->player || !thing->player)
			{
				goto pushline;
			}
			// [MGOOOOOO] features/reverse-gravity: a reversed player steps under the blocker, with room down to the floors.
			else if (zx::reversegravity::ComputeBlockerStepRefused(rev, thing->z.Raw(), thing->height.Raw(), thing->MaxStepHeight.Raw(),
				BlockingMobj->z.Raw(), BlockingMobj->height.Raw(),
				zx::reversegravity::HeadPlaneOf(rev, BlockingMobj->Sector).ZatPoint(x, y).Raw(),
				zx::reversegravity::ComputeHeadOf(rev, tm.floorz, tm.ceilingz).Raw()))
			{
				goto pushline;
			}
		}
		if (!(tm.thing->flags2 & MF2_PASSMOBJ) || (i_compatflags & COMPATF_NO_PASSMOBJ))
		{
			thing->z = oldz;
			thing->flags6 &= ~MF6_INTRYMOVE;
			return false;
		}
	}

	if (thing->flags3 & MF3_FLOORHUGGER)
	{
		thing->z = tm.floorz;
	}
	else if (thing->flags3 & MF3_CEILINGHUGGER)
	{
		thing->z = tm.ceilingz - thing->height;
	}

	// [MGOOOOOO] features/reverse-gravity: kept on its ceiling when reversed.
	if (onfloor && zx::reversegravity::ComputeGroundOf(rev, tm.floorsector, tm.ceilingsector) == zx::reversegravity::GroundSector(rev, thing))
	{
		thing->z = zx::reversegravity::RestZ(rev, thing, tm.floorz, tm.ceilingz);
	}
	// [WS] For clients, check to see if we are allowed to clip our actor's movement.
	if (!(thing->flags & MF_NOCLIP) && CLIENT_CanClipMovement(thing))
	{
		if (tm.ceilingz - tm.floorz < thing->height)
		{
			goto pushline;		// doesn't fit
		}

		tm.floatok = true;

		// [MGOOOOOO] features/reverse-gravity: the room over its feet to its head plane, the floor for a reversed walker.
		if (!(thing->flags & MF_TELEPORT)
			&& zx::reversegravity::HeadRoom(rev, thing, thing->z, tm.floorz, tm.ceilingz) < thing->height
			&& !(thing->flags3 & MF3_CEILINGHUGGER)
			&& (!(thing->flags2 & MF2_FLY) || !(thing->flags & MF_NOGRAVITY)))
		{
			goto pushline;		// mobj must lower itself to fit
		}
		if (thing->flags2 & MF2_FLY && thing->flags & MF_NOGRAVITY)
		{
#if 1
			if (zx::reversegravity::HeadRoom(rev, thing, thing->z, tm.floorz, tm.ceilingz) < thing->height)
				goto pushline;
#else
			// When flying, slide up or down blocking lines until the actor
			// is not blocked.
			if (thing->z + thing->height > tm.ceilingz)
			{
				thing->velz = -8 * FRACUNIT;
				goto pushline;
			}
			else if (thing->z < tm.floorz && tm.floorz - tm.dropoffz > thing->MaxDropOffHeight)
			{
				thing->velz = 8 * FRACUNIT;
				goto pushline;
			}
#endif
		}
		if (!(thing->flags & MF_TELEPORT) && !(thing->flags3 & MF3_FLOORHUGGER))
		{
			if ((thing->flags & MF_MISSILE) && !(thing->flags6 & MF6_STEPMISSILE) && tm.floorz > thing->z)
			{ // [RH] Don't let normal missiles climb steps
				goto pushline;
			}
			// [MGOOOOOO] features/reverse-gravity: a reversed walker's step is down to a lower ceiling.
			const fixed_t steprise = zx::reversegravity::StepRise(rev, thing, thing->z, tm.floorz, tm.ceilingz);
			// [Doruk-Aksoy] features/monster-stairs: a monster's step is judged line by line when the level asks, so a ramp's end is none.
			const bool ramps = steprise > thing->MaxStepHeight && !rev && (thing->flags3 & MF3_ISMONSTER) && !(thing->flags2 & MF2_ONMOBJ) && tm.stepthing == NULL && zx::monsterstairs::Active();
			if (zx::monsterstairs::ComputeStepBlocked(steprise.Raw(), (tm.middlefloorz - thing->z).Raw(), tm.maxlinedrop.Raw(), thing->MaxStepHeight.Raw(), ramps))
			{ // too big a step up
				goto pushline;
			}
			else if (steprise > 0)
			{ // [RH] Check to make sure there's nothing in the way for the step up
				fixed_t savedz = thing->z;
				bool good;
				thing->z = zx::reversegravity::RestZ(rev, thing, tm.floorz, tm.ceilingz);
				good = P_TestMobjZ(thing);
				thing->z = savedz;
				if (!good)
				{
					goto pushline;
				}
				if (thing->flags6 & MF6_STEPMISSILE)
				{
					thing->z = tm.floorz;
					// If moving down, cancel vertical component of the velocity
					if (thing->velz < 0)
					{
						// If it's a bouncer, let it bounce off its new floor, too.
						if (thing->BounceFlags & BOUNCE_Floors)
						{
							thing->FloorBounceMissile(tm.floorsector->floorplane);
						}
						else
						{
							thing->velz = 0;
						}
					}
				}
			}
		}

		// compatibility check: Doom originally did not allow monsters to cross dropoffs at all.
		// If the compatibility flag is on, only allow this when the velocity comes from a scroller
		if ((i_compatflags & COMPATF_CROSSDROPOFF) && !(thing->flags4 & MF4_SCROLLMOVE))
		{
			dropoff = false;
		}

		if (dropoff == 2 &&  // large jump down (e.g. dogs)
			(tm.floorz - tm.dropoffz > 128 * FRACUNIT || thing->target == NULL || thing->target->z >tm.dropoffz))
		{
			dropoff = false;
		}


		// killough 3/15/98: Allow certain objects to drop off
		if ((!dropoff && !(thing->flags & (MF_DROPOFF | MF_FLOAT | MF_MISSILE))) || (thing->flags5&MF5_NODROPOFF))
		{
			if (!(thing->flags5&MF5_AVOIDINGDROPOFF))
			{
				fixed_t floorz = tm.floorz;
				// [RH] If the thing is standing on something, use its current z as the floorz.
				// This is so that it does not walk off of things onto a drop off.
				if (thing->flags2 & MF2_ONMOBJ)
				{
					floorz = MAX(thing->z, tm.floorz);
				}

				// [Doruk-Aksoy] features/monster-stairs: judged line by line when the level asks, except on top of a thing, which no line measures.
				const bool stairs = !(thing->flags2 & MF2_ONMOBJ) && tm.stepthing == NULL && zx::monsterstairs::Active();
				if (zx::monsterstairs::ComputeDropoffBlocked(floorz.Raw(), tm.dropoffz.Raw(), tm.maxlinedrop.Raw(), thing->MaxDropOffHeight.Raw(), stairs) &&
					!(thing->flags2 & MF2_BLASTED) && !missileCheck)
				{ // Can't move over a dropoff unless it's been blasted
					// [GZ] Or missile-spawned
					thing->z = oldz;
					thing->flags6 &= ~MF6_INTRYMOVE;
					return false;
				}
			}
			else
			{
				// special logic to move a monster off a dropoff
				// this intentionally does not check for standing on things.
				if (thing->floorz - tm.floorz > thing->MaxDropOffHeight ||
					thing->dropoffz - tm.dropoffz > thing->MaxDropOffHeight)
				{
					thing->flags6 &= ~MF6_INTRYMOVE;
					return false;
				}
			}
		}
		if (thing->flags2 & MF2_CANTLEAVEFLOORPIC
			&& (tm.floorpic != thing->floorpic
			|| tm.floorz - thing->z != 0))
		{ // must stay within a sector of a certain floor type
			// [BB] For some reason the client slightly mispredicts the actor position,
			// i.e. if an actor with MF2_CANTLEAVEFLOORPIC touches the boundary of the floorpic
			// region, the client sometimes thinks the actor is outside the region.
			// Therefore, doing the following on the client would completely mess up the
			// client side monster movement prediction.
			if ( NETWORK_InClientMode() == false )
			{
				thing->z = oldz;
				thing->flags6 &= ~MF6_INTRYMOVE;
				return false;
			}
		}

		/* [BB] Zandronum doesn't use ZDoom's bot code.
		//Added by MC: To prevent bot from getting into dangerous sectors.
		if (thing->player && thing->player->isbot && thing->flags & MF_SHOOTABLE)
		{
			if (tm.sector != thing->Sector
				&& bglobal.IsDangerous(tm.sector))
			{
				thing->player->prev = thing->player->dest;
				thing->player->dest = NULL;
				thing->velx = 0;
				thing->vely = 0;
				thing->z = oldz;
				thing->flags6 &= ~MF6_INTRYMOVE;
				return false;
			}
		}
		*/
	}

	// [RH] Check status of eyes against fake floor/ceiling in case
	// it slopes or the player's eyes are bobbing in and out.

	bool oldAboveFakeFloor, oldAboveFakeCeiling;
	fixed_t viewheight;

	viewheight = thing->player ? thing->player->viewheight : thing->height / 2;
	oldAboveFakeFloor = oldAboveFakeCeiling = false;	// pacify GCC

	if (oldsec->heightsec)
	{
		// [MGOOOOOO] features/reverse-gravity: a reversed walker's eye is down from its top.
		fixed_t eyez = zx::reversegravity::HeightFromFeet(rev, thing, oldz, viewheight);

		oldAboveFakeFloor = eyez > oldsec->heightsec->floorplane.ZatPoint(thing->x, thing->y);
		oldAboveFakeCeiling = eyez > oldsec->heightsec->ceilingplane.ZatPoint(thing->x, thing->y);
	}

	// Borrowed from MBF: 
	if (thing->BounceFlags & BOUNCE_MBF &&  // killough 8/13/98
		!(thing->flags & (MF_MISSILE | MF_NOGRAVITY)) &&
		!thing->IsSentient() && tm.floorz - thing->z > 16 * FRACUNIT)
	{ // too big a step up for MBF bouncers under gravity
		thing->flags6 &= ~MF6_INTRYMOVE;
		return false;
	}

	oldx = thing->x;
	oldy = thing->y;
	// [Doruk-Aksoy] features/portals: a move into a portal line ends on its far side, linked there, with the lines it touched here left alone.
	if (portalhit.Size() > 0) crossing = P_CrossLinePortal(thing, x, y, tm);
	if (crossing == PortalCrossing::kBlocked)
	{
		thing->z = oldz;
		thing->flags6 &= ~MF6_INTRYMOVE;
		return false;
	}

	// [BC] Flag this thing as having moved.
	thing->STFlags |= STFL_POSITIONCHANGED;

	if (crossing == PortalCrossing::kCrossed)
	{
		x = thing->x;
		y = thing->y;
	}
	else
	{
	// the move is ok, so link the thing into its new position
	thing->UnlinkFromWorld();

	thing->floorz = tm.floorz;
	thing->ceilingz = tm.ceilingz;
	thing->dropoffz = tm.dropoffz;		// killough 11/98: keep track of dropoffs
	thing->floorpic = tm.floorpic;
	thing->floorsector = tm.floorsector;
	thing->ceilingpic = tm.ceilingpic;
	thing->ceilingsector = tm.ceilingsector;
	thing->x = x;
	thing->y = y;

	// [rc4l] P_CheckPosition already resolved this exact (x, y) into tm.sector at the top of this
	// move; the parameterless LinkToWorld() would walk the gameplay BSP again for the identical
	// answer. Bit-exact elision -- measured against mass simultaneous deaths (a "kill monsters"
	// storm of ~5k effect actors), where the per-move re-walk was a top sim hotspot.
	thing->LinkToWorld(tm.sector);
	}

	if (thing->flags2 & MF2_FLOORCLIP)
	{
		thing->AdjustFloorClip();
	}
/*
	// [RH] Don't activate anything if just predicting
	if (thing->player && (thing->player->cheats & CF_PREDICTING))
	{
		thing->flags6 &= ~MF6_INTRYMOVE;
		return true;
	}
*/
	// if any special lines were hit, do the effect
	// [AK] Allow spectators without physical restrictions to execute line specials.
	if (!(thing->flags & (MF_TELEPORT | MF_NOCLIP)) || P_IsSpectatorUnrestricted(thing))
	{
		while (spechit.Pop(ld))
		{
			// see if the line was crossed
			// [Doruk-Aksoy] features/portals: both ends as the line's group sees them.
			fixed_t herex, herey, seenx = oldx, seeny = oldy;
			thing->PlaceSeen(ld, herex, herey);
			P_ToSeen(oldsec, ld, seenx, seeny);
			side = P_PointOnLineSide(herex, herey, ld);
			oldside = P_PointOnLineSide(seenx, seeny, ld);
			if (side != oldside && ld->special && !(thing->flags6 & MF6_NOTRIGGER))
			{
				if (thing->player)
				{
					P_ActivateLine(ld, thing, oldside, SPAC_Cross);
				}
				else if (thing->flags2 & MF2_MCROSS)
				{
					P_ActivateLine(ld, thing, oldside, SPAC_MCross);
				}
				else if (thing->flags2 & MF2_PCROSS)
				{
					P_ActivateProjectileCross(ld, thing, oldside);
				}
				else if ((ld->special == Teleport ||
					ld->special == Teleport_NoFog ||
					ld->special == Teleport_Line))
				{	// [RH] Just a little hack for BOOM compatibility
					P_ActivateLine(ld, thing, oldside, SPAC_MCross);
				}
				else
				{
					P_ActivateLine(ld, thing, oldside, SPAC_AnyCross);
				}
			}
		}
	}

	// [RH] Check for crossing fake floor/ceiling
	newsec = thing->Sector;
	if (newsec->heightsec && oldsec->heightsec && newsec->SecActTarget)
	{
		const sector_t *hs = newsec->heightsec;
		fixed_t eyez = zx::reversegravity::HeightFromFeet(rev, thing, thing->z, viewheight);
		fixed_t fakez = hs->floorplane.ZatPoint(x, y);

		if (!oldAboveFakeFloor && eyez > fakez)
		{ // View went above fake floor
			newsec->SecActTarget->TriggerAction(thing, SECSPAC_EyesSurface);
		}
		else if (oldAboveFakeFloor && eyez <= fakez)
		{ // View went below fake floor
			newsec->SecActTarget->TriggerAction(thing, SECSPAC_EyesDive);
		}

		if (!(hs->MoreFlags & SECF_FAKEFLOORONLY))
		{
			fakez = hs->ceilingplane.ZatPoint(x, y);
			if (!oldAboveFakeCeiling && eyez > fakez)
			{ // View went above fake ceiling
				newsec->SecActTarget->TriggerAction(thing, SECSPAC_EyesAboveC);
			}
			else if (oldAboveFakeCeiling && eyez <= fakez)
			{ // View went below fake ceiling
				newsec->SecActTarget->TriggerAction(thing, SECSPAC_EyesBelowC);
			}
		}
	}

	if (tm.portalstep) P_FinishPortalStep(thing, tm);	// [Doruk-Aksoy] features/portals

	// [RH] If changing sectors, trigger transitions
	thing->CheckSectorTransition(oldsec);
	thing->flags6 &= ~MF6_INTRYMOVE;
	return true;

pushline:
	// [rc4l] A missile is about to explode here, so name the line it actually ran into.
	//
	// BlockingLine is assigned by every clause that narrows the movement box, and PIT_CheckLine
	// keeps iterating after one has, so it ends up holding whichever line was visited LAST rather
	// than the one that stopped anything. P_ExplodeMissile is handed it and the decal is offered to
	// its sidedef, so the mark goes to a line the missile never touched -- on dbab02 a plasma ball
	// stopped by a wall was reported against an invisible sector divider nine units in front of it,
	// which carries no texture at any height, so vanilla made no mark at all while bullets marked
	// the wall behind it perfectly well.
	//
	// Decided here because this is the one exit every failed move passes through, with both
	// candidates in hand: whichever plane the missile is outside of is the one it hit.
	// [Doruk-Aksoy] features/bounce: a wall that refused the move comes first, which is the line P_BounceWall falls back on when its corner trace misses.
	if ((thing->flags & MF_MISSILE || thing->BounceFlags & BOUNCE_MBF) && !(thing->flags & MF_NOCLIP))
	{
		thing->BlockingLine = zx::bounce::ComputeBlockedLine(tm.refusedline, tm.floorline, tm.ceilingline, thing->BlockingLine,
			thing->z < tm.floorz, thing->z + thing->height > tm.ceilingz);
	}
	thing->flags6 &= ~MF6_INTRYMOVE;
/*
	// [RH] Don't activate anything if just predicting
	if (thing->player && (thing->player->cheats & CF_PREDICTING))
	{
		return false;
	}
*/
	thing->z = oldz;
	if (!(thing->flags&(MF_TELEPORT | MF_NOCLIP)))
	{
		int numSpecHitTemp;

		if (tm.thing->flags2 & MF2_BLASTED)
		{
			P_DamageMobj(tm.thing, NULL, NULL, tm.thing->Mass >> 5, NAME_Melee);
		}
		numSpecHitTemp = (int)spechit.Size();
		while (numSpecHitTemp > 0)
		{
			// see which lines were pushed
			ld = spechit[--numSpecHitTemp];
			fixed_t herex, herey;	// [Doruk-Aksoy] features/portals
			thing->PlaceSeen(ld, herex, herey);
			side = P_PointOnLineSide(herex, herey, ld);
			CheckForPushSpecial(ld, side, thing, true);
		}
	}
	return false;
}

bool P_TryMove(AActor *thing, fixed_t x, fixed_t y,
	int dropoff, // killough 3/15/98: allow dropoff as option
	const secplane_t *onfloor) // [RH] Let P_TryMove keep the thing on the floor
{
	FCheckPosition tm;
	return P_TryMove(thing, x, y, dropoff, onfloor, tm);
}

//*****************************************************************************
//
// [BC] ugh old code for people who just have to have doom2.exe style movement.
bool P_OldTryMove (AActor *thing, fixed_t x, fixed_t y,
				bool dropoff, // killough 3/15/98: allow dropoff as option
				bool /*onfloor*/, // [RH] Let P_TryMove keep the thing on the floor
				FCheckPosition &tm)
{
	fixed_t		oldx, oldy;
	line_t* 	ld;
	int 		side;
	int 		oldside;

//  felldown = 
	tm.floatok = false;               // killough 11/98

//	if (!P_OldCheckPosition (thing, x, y))
	if (!P_CheckPosition (thing, x, y, tm))
		return false;   // solid wall or thing

	if ( !(thing->flags & MF_NOCLIP) )
	{
		// killough 7/26/98: reformatted slightly
		// killough 8/1/98: Possibly allow escape if otherwise stuck

		// [MGOOOOOO] features/reverse-gravity: head room and step measured from a reversed walker's ceiling.
		const bool rev = zx::reversegravity::Reversed(thing);
		if (tm.ceilingz - tm.floorz < thing->height ||     // doesn't fit
			// mobj must lower to fit
			(tm.floatok = true, !(thing->flags & MF_TELEPORT) &&
			zx::reversegravity::HeadRoom(rev, thing, thing->z, tm.floorz, tm.ceilingz) < thing->height) ||
			// too big a step up
			(!(thing->flags & MF_TELEPORT) &&
			zx::reversegravity::StepRise(rev, thing, thing->z, tm.floorz, tm.ceilingz) > 24*FRACUNIT))
		{	
			return tmunstuck 
				&& !(tm.ceilingline && untouched(tm.ceilingline, tm));
				/*&& !(  floorline && untouched(  floorline));*/
		}

		/* killough 3/15/98: Allow certain objects to drop off
		* killough 7/24/98, 8/1/98: 
		* Prevent monsters from getting stuck hanging off ledges
		* killough 10/98: Allow dropoffs in controlled circumstances
		* killough 11/98: Improve symmetry of clipping on stairs
		*/

		if (!(thing->flags & (MF_DROPOFF|MF_FLOAT)))
		{
//			if (comp[comp_dropoff])
			if ( 1 )
			{
				if ((0/*compatibility*/ || !dropoff) && (tm.floorz - tm.dropoffz > 24*FRACUNIT))
					return false;                      // don't stand over a dropoff
			}
			else
			{
				// [BB] dropoff is a bool, it can't be equal to 2
				if (!dropoff || (/*dropoff==2 &&*/ // large jump down (e.g. dogs)
					(tm.floorz-tm.dropoffz > 128*FRACUNIT || 
					!thing->target || thing->target->z >tm.dropoffz)))
				{
					if (/*!monkeys ||*/ /*!mbf_features*/ 1 ?
						( tm.floorz - tm.dropoffz > 24*FRACUNIT ) :
						thing->floorz  - tm.floorz > 24*FRACUNIT ||
						thing->dropoffz - tm.dropoffz > 24*FRACUNIT)
					{
						return false;
					}
				}
				else
				{ /* dropoff allowed -- check for whether it fell more than 24 */
//					felldown = !(thing->flags & MF_NOGRAVITY) &&
//					thing->z - tm.floorz > 24*FRACUNIT;
				}
			}

			if (thing->BounceFlags &&    // killough 8/13/98
			!(thing->flags & (MF_MISSILE|MF_NOGRAVITY)) &&
			/*!sentient(thing) &&*/ tm.floorz - thing->z > 16*FRACUNIT)
				return false; // too big a step up for bouncers under gravity
/*
			// killough 11/98: prevent falling objects from going up too many steps
			if (thing->intflags & MIF_FALLING && tm.floorz - thing->z >
				FixedMul(thing->velx,thing->velx)+FixedMul(thing->vely,thing->vely))
			{
				return false;
			}
*/
		}
	}

	// the move is ok,
	// so unlink from the old position and link into the new position

	thing->UnlinkFromWorld( );

	oldx = thing->x;
	oldy = thing->y;
	thing->floorz = tm.floorz;
	thing->ceilingz = tm.ceilingz;
	thing->dropoffz = tm.dropoffz;      // killough 11/98: keep track of dropoffs
	thing->x = x;
	thing->y = y;

	// [rc4l] Same elision as P_TryMove: tm.sector is P_CheckPosition's answer for this (x, y).
	thing->LinkToWorld( tm.sector );

	// if any special lines were hit, do the effect
	// [AK] Allow spectators without physical restrictions to execute line specials.
	if (!(thing->flags & (MF_TELEPORT|MF_NOCLIP)) || P_IsSpectatorUnrestricted(thing))
	{
		while (spechit.Pop (ld))
		{
			// see if the line was crossed
			side = P_PointOnLineSide (thing->x, thing->y, ld);
			oldside = P_PointOnLineSide (oldx, oldy, ld);
			if (side != oldside && ld->special)
			{
				if (thing->player)
				{
					P_ActivateLine (ld, thing, oldside, SPAC_Cross);
				}
				else if (thing->flags2 & MF2_MCROSS)
				{
					P_ActivateLine (ld, thing, oldside, SPAC_MCross);
				}
				else if (thing->flags2 & MF2_PCROSS)
				{
					P_ActivateProjectileCross(ld, thing, oldside);
				}
				else if ((ld->special == Teleport ||
						  ld->special == Teleport_NoFog ||
						  ld->special == Teleport_Line))
				{	// [RH] Just a little hack for BOOM compatibility
					P_ActivateLine (ld, thing, oldside, SPAC_MCross);
				}
			}
		}
	}

	return true;
}

//*****************************************************************************
//
bool P_OldTryMove (AActor *thing, fixed_t x, fixed_t y,
				bool dropoff, // killough 3/15/98: allow dropoff as option
				bool onfloor) // [RH] Let P_TryMove keep the thing on the floor
{
	FCheckPosition tm;
	return P_OldTryMove(thing, x, y, dropoff, onfloor, tm);
}

//==========================================================================
//
// P_CheckMove
// Similar to P_TryMove but doesn't actually move the actor. Used for polyobject crushing
//
//==========================================================================

bool P_CheckMove(AActor *thing, fixed_t x, fixed_t y)
{
	FCheckPosition tm;
	fixed_t		newz = thing->z;

	if (!P_CheckPosition(thing, x, y, tm))
	{
		return false;
	}

	if (thing->flags3 & MF3_FLOORHUGGER)
	{
		newz = tm.floorz;
	}
	else if (thing->flags3 & MF3_CEILINGHUGGER)
	{
		newz = tm.ceilingz - thing->height;
	}

	if (!(thing->flags & MF_NOCLIP))
	{
		if (tm.ceilingz - tm.floorz < thing->height)
		{
			return false;
		}

		if (!(thing->flags & MF_TELEPORT)
			&& tm.ceilingz - newz < thing->height
			&& !(thing->flags3 & MF3_CEILINGHUGGER)
			&& (!(thing->flags2 & MF2_FLY) || !(thing->flags & MF_NOGRAVITY)))
		{
			return false;
		}
		if (thing->flags2 & MF2_FLY && thing->flags & MF_NOGRAVITY)
		{
			if (thing->z + thing->height > tm.ceilingz)
				return false;
		}
		if (!(thing->flags & MF_TELEPORT) && !(thing->flags3 & MF3_FLOORHUGGER))
		{
			if (tm.floorz - newz > thing->MaxStepHeight)
			{ // too big a step up
				return false;
			}
			else if ((thing->flags & MF_MISSILE) && !(thing->flags6 & MF6_STEPMISSILE) && tm.floorz > newz)
			{ // [RH] Don't let normal missiles climb steps
				return false;
			}
			else if (newz < tm.floorz)
			{ // [RH] Check to make sure there's nothing in the way for the step up
				fixed_t savedz = thing->z;
				thing->z = newz = tm.floorz;
				bool good = P_TestMobjZ(thing);
				thing->z = savedz;
				if (!good)
				{
					return false;
				}
			}
		}

		if (thing->flags2 & MF2_CANTLEAVEFLOORPIC
			&& (tm.floorpic != thing->floorpic
			|| tm.floorz - newz != 0))
		{ // must stay within a sector of a certain floor type
			return false;
		}
	}

	return true;
}



//==========================================================================
//
// SLIDE MOVE
// Allows the player to slide along any angled walls.
//
//==========================================================================

struct FSlide
{
	fixed_t 		bestslidefrac;
	fixed_t 		secondslidefrac;

	line_t* 		bestslideline;
	line_t* 		secondslideline;

	AActor* 		slidemo;

	fixed_t 		tmxmove;
	fixed_t 		tmymove;

	void HitSlideLine(line_t *ld);
	void SlideTraverse(fixed_t startx, fixed_t starty, fixed_t endx, fixed_t endy);
	void SlideMove(AActor *mo, fixed_t tryx, fixed_t tryy, int numsteps);

	// [BB] Old code for people who just have to have doom2.exe style movement, converted to work with the latest ZDoom version.
	void OldHitSlideLine(line_t *ld);
	void OldSlideMove (AActor *mo);
	void OldSlideTraverse (fixed_t startx, fixed_t starty, fixed_t endx, fixed_t endy);

	// The bouncing code uses the same data structure
	bool BounceTraverse(fixed_t startx, fixed_t starty, fixed_t endx, fixed_t endy);
	bool BounceWall(AActor *mo);
};

//==========================================================================
//
// P_HitSlideLine
// Adjusts the xmove / ymove
// so that the next move will slide along the wall.
// If the floor is icy, then you can bounce off a wall.				// phares
//
//==========================================================================

void FSlide::HitSlideLine(line_t* ld)
{
	int 	side;

	angle_t lineangle;
	angle_t moveangle;
	angle_t deltaangle;

	fixed_t movelen;
	bool	icyfloor;	// is floor icy?							// phares
	//   |
	// Under icy conditions, if the angle of approach to the wall	//   V
	// is more than 45 degrees, then you'll bounce and lose half
	// your velocity. If less than 45 degrees, you'll slide along
	// the wall. 45 is arbitrary and is believable.

	// Check for the special cases of horz or vert walls.

	// killough 10/98: only bounce if hit hard (prevents wobbling)
	icyfloor =
		!(slidemo->flags8 & MF8_NOFRICTIONBOUNCE) &&	// [Doruk-Aksoy] uzdoom@d2d684a3
		(P_AproxDistance(tmxmove, tmymove) > 4 * FRACUNIT) &&
		var_friction &&  // killough 8/28/98: calc friction on demand
		slidemo->z <= slidemo->floorz &&
		P_GetFriction(slidemo, NULL) > ORIG_FRICTION;

	if (ld->dy == 0)
	{ // ST_HORIZONTAL
		if (icyfloor && (abs(tmymove) > abs(tmxmove)))
		{
			tmxmove /= 2; // absorb half the velocity
			tmymove = -tmymove / 2;
			// [BB] Adapted to Skulltag's prediction.
			if (slidemo->player && ( slidemo->player->bSpectating == false ) && slidemo->health > 0 && ( CLIENT_PREDICT_IsPredicting( ) == false ) )// && !(slidemo->player->cheats & CF_PREDICTING))
			{
				S_Sound(slidemo, CHAN_VOICE, "*grunt", 1, ATTN_IDLE); // oooff!

				// [BC] Tell clients of the "oof" sound.
				// [BB] Skip the player who made the sound, he plays it himself while predicting.
				if ( NETWORK_GetState( ) == NETSTATE_SERVER )
					SERVERCOMMANDS_SoundActor( slidemo, CHAN_VOICE, "*grunt", 1, ATTN_IDLE, static_cast<ULONG> ( slidemo->player - players ), SVCF_SKIPTHISCLIENT );
			}
		}
		else
			tmymove = 0; // no more movement in the Y direction
		return;
	}

	if (ld->dx == 0)
	{ // ST_VERTICAL
		if (icyfloor && (abs(tmxmove) > abs(tmymove)))
		{
			tmxmove = -tmxmove/2; // absorb half the velocity
			tmymove /= 2;
			// [BB/WS] Adapted to Skulltag's prediction.
			if (slidemo->player && ( slidemo->player->bSpectating == false ) && slidemo->health > 0 && ( CLIENT_PREDICT_IsPredicting( ) == false ) )// && !(slidemo->player->cheats & CF_PREDICTING))
			{
				S_Sound (slidemo, CHAN_VOICE, "*grunt", 1, ATTN_IDLE); // oooff!//   ^

				// [BC] Tell clients of the "oof" sound.
				// [BB/WS] Skip the player who made the sound, he plays it himself while predicting.
				if ( NETWORK_GetState( ) == NETSTATE_SERVER )
					SERVERCOMMANDS_SoundActor( slidemo, CHAN_VOICE, "*grunt", 1, ATTN_IDLE, static_cast<ULONG> ( slidemo->player - players ), SVCF_SKIPTHISCLIENT );
			}
		}																		//   |
		else																	// phares
			tmxmove = 0; // no more movement in the X direction
		return;
	}

	// The wall is angled. Bounce if the angle of approach is		// phares
	// less than 45 degrees.										// phares

	side = P_PointOnLineSide(slidemo->x, slidemo->y, ld);

	lineangle = R_PointToAngle2(0, 0, ld->dx, ld->dy);

	if (side == 1)
		lineangle += ANG180;

	moveangle = R_PointToAngle2(0, 0, tmxmove, tmymove);

	moveangle += 10;		// prevents sudden path reversal due to	// phares
	// rounding error						//   |
	deltaangle = moveangle - lineangle;								//   V
	movelen = P_AproxDistance(tmxmove, tmymove);
	if (icyfloor && (deltaangle > ANG45) && (deltaangle < ANG90 + ANG45))
	{
		moveangle = lineangle - deltaangle;
		movelen /= 2; // absorb
		// [BB/WS] Adapted to Skulltag's prediction.
		if (slidemo->player && ( slidemo->player->bSpectating == false ) && slidemo->health > 0 && ( CLIENT_PREDICT_IsPredicting( ) == false ) )// && !(slidemo->player->cheats & CF_PREDICTING))
		{
			S_Sound(slidemo, CHAN_VOICE, "*grunt", 1, ATTN_IDLE); // oooff!

			// [WS] Tell clients of the "oof" sound.
			// [BB/WS] Skip the player who made the sound, he plays it himself while predicting.
			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				SERVERCOMMANDS_SoundActor( slidemo, CHAN_VOICE, "*grunt", 1, ATTN_IDLE, static_cast<ULONG> ( slidemo->player - players ), SVCF_SKIPTHISCLIENT );
		}
		moveangle >>= ANGLETOFINESHIFT;
		tmxmove = FixedMul(movelen, finecosine[moveangle]);
		tmymove = FixedMul(movelen, finesine[moveangle]);
	}																//   ^
	else															//   |
	{																// phares
		// Doom's original algorithm here does not work well due to imprecisions of the sine table.
		// However, keep it active if the wallrunning compatibility flag is on
		if (i_compatflags & COMPATF_WALLRUN)
		{
			fixed_t newlen;

			if (deltaangle > ANG180)
				deltaangle += ANG180;
			//	I_Error ("SlideLine: ang>ANG180");

			lineangle >>= ANGLETOFINESHIFT;
			deltaangle >>= ANGLETOFINESHIFT;

			newlen = FixedMul(movelen, finecosine[deltaangle]);

			tmxmove = FixedMul(newlen, finecosine[lineangle]);
			tmymove = FixedMul(newlen, finesine[lineangle]);
		}
		else
		{
			divline_t dll, dlv;
			fixed_t inter1, inter2, inter3;

			P_MakeDivline(ld, &dll);

			dlv.x = slidemo->x;
			dlv.y = slidemo->y;
			dlv.dx = dll.dy;
			dlv.dy = -dll.dx;

			inter1 = P_InterceptVector(&dll, &dlv);

			dlv.dx = tmxmove;
			dlv.dy = tmymove;
			inter2 = P_InterceptVector(&dll, &dlv);
			inter3 = P_InterceptVector(&dlv, &dll);

			if (inter3 != 0)
			{
				tmxmove = Scale(inter2 - inter1, dll.dx, inter3);
				tmymove = Scale(inter2 - inter1, dll.dy, inter3);
			}
			else
			{
				tmxmove = tmymove = 0;
			}
		}
	}																// phares
}

// [BC] ugh old code for people who just have to have doom2.exe style movement.
void FSlide::OldHitSlideLine(line_t *ld)
{
	int     side;
	angle_t lineangle;
	angle_t moveangle;
	angle_t deltaangle;
	fixed_t movelen;
	fixed_t newlen;
	bool icyfloor;  // is floor icy?                               // phares
	//   |
	// Under icy conditions, if the angle of approach to the wall     //   V
	// is more than 45 degrees, then you'll bounce and lose half
	// your momentum. If less than 45 degrees, you'll slide along
	// the wall. 45 is arbitrary and is believable.

	// Check for the special cases of horz or vert walls.

	/* killough 10/98: only bounce if hit hard (prevents wobbling)
	* cph - DEMOSYNC - should only affect players in Boom demos? */
	icyfloor = 0;/*
				 (mbf_features ? 
				 P_AproxDistance(tmxmove, tmymove) > 4*FRACUNIT : !compatibility) &&
				 variable_friction &&  // killough 8/28/98: calc friction on demand
				 slidemo->z <= slidemo->floorz &&
				 P_GetFriction(slidemo, NULL) > ORIG_FRICTION;
				 */
	if (ld->dy == 0)
	{ // ST_HORIZONTAL
		if (icyfloor && (abs(tmymove) > abs(tmxmove)))
		{
			tmxmove /= 2; // absorb half the momentum
			tmymove = -tmymove/2;
			//S_StartSound(slidemo,sfx_oof); // oooff!
		}
		else
			tmymove = 0; // no more movement in the Y direction
		return;
	}

	if (ld->dx == 0)
	{ // ST_VERTICAL
		if (icyfloor && (abs(tmxmove) > abs(tmymove)))
		{
			tmxmove = -tmxmove/2; // absorb half the momentum
			tmymove /= 2;
			//S_StartSound(slidemo,sfx_oof); // oooff!                      //   ^
		}                                                             //   |
		else                                                            // phares
			tmxmove = 0; // no more movement in the X direction
		return;
	}

	// The wall is angled. Bounce if the angle of approach is         // phares
	// less than 45 degrees.                                          // phares

	side = P_PointOnLineSide (slidemo->x, slidemo->y, ld);

	lineangle = R_PointToAngle2 (0,0, ld->dx, ld->dy);
	if (side == 1)
		lineangle += ANG180;
	moveangle = R_PointToAngle2 (0,0, tmxmove, tmymove);

	// killough 3/2/98:
	// The moveangle+=10 breaks v1.9 demo compatibility in
	// some demos, so it needs demo_compatibility switch.

	if (0)//!demo_compatibility)
		moveangle += 10; // prevents sudden path reversal due to        // phares
	// rounding error                              //   |
	deltaangle = moveangle-lineangle;                                 //   V
	movelen = P_AproxDistance (tmxmove, tmymove);
	if (icyfloor && (deltaangle > ANG45) && (deltaangle < ANG90+ANG45))
	{
		moveangle = lineangle - deltaangle;
		movelen /= 2; // absorb
		//S_StartSound(slidemo,sfx_oof); // oooff!
		moveangle >>= ANGLETOFINESHIFT;
		tmxmove = FixedMul (movelen, finecosine[moveangle]);
		tmymove = FixedMul (movelen, finesine[moveangle]);
	}                                                               //   ^
	else                                                              //   |
	{                                                               // phares
		if (deltaangle > ANG180)
			deltaangle += ANG180;

		//  I_Error ("SlideLine: ang>ANG180");

		lineangle >>= ANGLETOFINESHIFT;
		deltaangle >>= ANGLETOFINESHIFT;
		newlen = FixedMul (movelen, finecosine[deltaangle]);
		tmxmove = FixedMul (newlen, finecosine[lineangle]);
		tmymove = FixedMul (newlen, finesine[lineangle]);
	}                                                               // phares
}


//==========================================================================
//
// PTR_SlideTraverse
//
//==========================================================================

void FSlide::SlideTraverse(fixed_t startx, fixed_t starty, fixed_t endx, fixed_t endy)
{
	FLineOpening open;
	FPathTraverse it(startx, starty, endx, endy, PT_ADDLINES);
	intercept_t *in;
	// [MGOOOOOO] features/reverse-gravity: a reversed slider fits and steps against the opening's top.
	const bool rev = zx::reversegravity::Reversed(slidemo);

	while ((in = it.Next()))
	{
		line_t* 	li;

		if (!in->isaline)
		{
			// should never happen
			Printf("PTR_SlideTraverse: not a line?");
			continue;
		}

		li = in->d.line;

		if (!(li->flags & ML_TWOSIDED) || !li->backsector)
		{
			if (P_PointOnLineSide(slidemo->x, slidemo->y, li))
			{
				// don't hit the back side
				continue;
			}
			goto isblocking;
		}
		// [Doruk-Aksoy] uzdoom@c4ed0cefd: the shared rule, floater lines and BLOCKASPLAYER included.
		if (P_IsBlockedByLine(slidemo, li))
		{
			goto isblocking;
		}

		// set openrange, opentop, openbottom
		P_LineOpening(open, slidemo, li, it.Trace().x + FixedMul(it.Trace().dx, in->frac),
			it.Trace().y + FixedMul(it.Trace().dy, in->frac));

		if (open.range < slidemo->height)
			goto isblocking;				// doesn't fit

		if (zx::reversegravity::HeadRoom(rev, slidemo, slidemo->z, open.bottom, open.top) < slidemo->height)
			goto isblocking;				// mobj is too high

		if (zx::reversegravity::StepRise(rev, slidemo, slidemo->z, open.bottom, open.top) > slidemo->MaxStepHeight)
		{
			goto isblocking;				// too big a step up
		}
		else if (zx::reversegravity::StepRise(rev, slidemo, slidemo->z, open.bottom, open.top) > 0)
		{ // [RH] Check to make sure there's nothing in the way for the step up
			fixed_t savedz = slidemo->z;
			slidemo->z = zx::reversegravity::RestZ(rev, slidemo, open.bottom, open.top);
			bool good = P_TestMobjZ(slidemo);
			slidemo->z = savedz;
			if (!good)
			{
				goto isblocking;
			}
		}

		// this line doesn't block movement
		continue;

		// the line does block movement,
		// see if it is closer than best so far
	isblocking:
		if (in->frac < bestslidefrac)
		{
			secondslidefrac = bestslidefrac;
			secondslideline = bestslideline;
			bestslidefrac = in->frac;
			bestslideline = li;
		}

		return;		// stop
	}
}

// [BC] ugh old code for people who just have to have doom2.exe style movement.
void FSlide::OldSlideTraverse (fixed_t startx, fixed_t starty, fixed_t endx, fixed_t endy)
{
	line_t* li;
	FLineOpening open;

	FPathTraverse it(startx, starty, endx, endy, PT_ADDLINES);
	intercept_t *in;
	// [MGOOOOOO] features/reverse-gravity: a reversed slider fits and steps against the opening's top.
	const bool rev = zx::reversegravity::Reversed(slidemo);

	while ((in = it.Next()))
	{
		if (!in->isaline)
			I_Error ("PTR_SlideTraverse: not a line?");

		li = in->d.line;

		if ( ! (li->flags & ML_TWOSIDED) )
		{
			if (P_PointOnLineSide (slidemo->x, slidemo->y, li))
				continue; // don't hit the back side
			goto isblocking;
		}

		// set openrange, opentop, openbottom.
		// These define a 'window' from one sector to another across a line

		//  P_LineOpening (li);

		P_LineOpening (open, slidemo, li, it.Trace().x + FixedMul (it.Trace().dx, in->frac),
			it.Trace().y + FixedMul (it.Trace().dy, in->frac));	// set openrange, opentop, openbottom

		if (open.range < slidemo->height)
			goto isblocking;  // doesn't fit

		if (zx::reversegravity::HeadRoom(rev, slidemo, slidemo->z, open.bottom, open.top) < slidemo->height)
			goto isblocking;  // mobj is too high

		if (zx::reversegravity::StepRise(rev, slidemo, slidemo->z, open.bottom, open.top) > 24*FRACUNIT )
			goto isblocking;  // too big a step up

		// this line doesn't block movement

		continue;

		// the line does block movement,
		// see if it is closer than best so far

isblocking:

		if (in->frac < bestslidefrac)
		{
			secondslidefrac = bestslidefrac;
			secondslideline = bestslideline;
			bestslidefrac = in->frac;
			bestslideline = li;
		}

		return; // stop
	}
}


//==========================================================================
//
// P_SlideMove
//
// The velx / vely move is bad, so try to slide along a wall.
//
// Find the first line hit, move flush to it, and slide along it
//
// This is a kludgy mess.
//
//==========================================================================

void FSlide::SlideMove(AActor *mo, fixed_t tryx, fixed_t tryy, int numsteps)
{
	fixed_t leadx, leady;
	fixed_t trailx, traily;
	fixed_t newx, newy;
	fixed_t xmove, ymove;
	const secplane_t * walkplane;
	int hitcount;

	hitcount = 3;
	slidemo = mo;

	if (mo->player && mo->player->mo == mo && mo->reactiontime > 0)
		return;	// player coming right out of a teleporter.

retry:
	if (!--hitcount)
		goto stairstep; 		// don't loop forever

	// trace along the three leading corners
	if (tryx > 0)
	{
		leadx = mo->x + mo->radius;
		trailx = mo->x - mo->radius;
	}
	else
	{
		leadx = mo->x - mo->radius;
		trailx = mo->x + mo->radius;
	}

	if (tryy > 0)
	{
		leady = mo->y + mo->radius;
		traily = mo->y - mo->radius;
	}
	else
	{
		leady = mo->y - mo->radius;
		traily = mo->y + mo->radius;
	}

	bestslidefrac = FRACUNIT + 1;

	SlideTraverse(leadx, leady, leadx + tryx, leady + tryy);
	SlideTraverse(trailx, leady, trailx + tryx, leady + tryy);
	SlideTraverse(leadx, traily, leadx + tryx, traily + tryy);

	// move up to the wall
	if (bestslidefrac == FRACUNIT + 1)
	{
		// the move must have hit the middle, so stairstep
	stairstep:
		// killough 3/15/98: Allow objects to drop off ledges
		xmove = 0, ymove = tryy;
		walkplane = P_CheckSlopeWalk(mo, xmove, ymove);
		if (!P_TryMove(mo, mo->x + xmove, mo->y + ymove, true, walkplane))
		{
			xmove = tryx, ymove = 0;
			walkplane = P_CheckSlopeWalk(mo, xmove, ymove);
			P_TryMove(mo, mo->x + xmove, mo->y + ymove, true, walkplane);
		}
		return;
	}

	// fudge a bit to make sure it doesn't hit
	bestslidefrac -= FRACUNIT / 32;
	if (bestslidefrac > 0)
	{
		newx = FixedMul(tryx, bestslidefrac);
		newy = FixedMul(tryy, bestslidefrac);

		// [BL] We need to abandon this function if we end up going through a teleporter
		const fixed_t startvelx = mo->velx;
		const fixed_t startvely = mo->vely;

		// killough 3/15/98: Allow objects to drop off ledges
		if (!P_TryMove(mo, mo->x + newx, mo->y + newy, true))
			goto stairstep;

		if (mo->velx != startvelx || mo->vely != startvely)
			return;
	}

	// Now continue along the wall.
	bestslidefrac = FRACUNIT - (bestslidefrac + FRACUNIT / 32);	// remainder
	if (bestslidefrac > FRACUNIT)
		bestslidefrac = FRACUNIT;
	else if (bestslidefrac <= 0)
		return;

	tryx = tmxmove = FixedMul(tryx, bestslidefrac);
	tryy = tmymove = FixedMul(tryy, bestslidefrac);

	HitSlideLine(bestslideline); 	// clip the moves

	mo->velx = tmxmove * numsteps;
	mo->vely = tmymove * numsteps;

	// killough 10/98: affect the bobbing the same way (but not voodoo dolls)
	if (mo->player && mo->player->mo == mo)
	{
		if (abs(mo->player->velx) > abs(mo->velx))
			mo->player->velx = mo->velx;
		if (abs(mo->player->vely) > abs(mo->vely))
			mo->player->vely = mo->vely;
	}

	walkplane = P_CheckSlopeWalk(mo, tmxmove, tmymove);

	// killough 3/15/98: Allow objects to drop off ledges
	if (!P_TryMove(mo, mo->x + tmxmove, mo->y + tmymove, true, walkplane))
	{
		goto retry;
	}
}

void P_SlideMove(AActor *mo, fixed_t tryx, fixed_t tryy, int numsteps)
{
	FSlide slide;
	slide.SlideMove(mo, tryx, tryy, numsteps);
}

//*****************************************************************************
//
// [BC] ugh old code for people who just have to have doom2.exe style movement.
void FSlide::OldSlideMove (AActor *mo)
{
	int hitcount = 3;

	slidemo = mo; // the object that's sliding

	do 
	{
		fixed_t leadx, leady, trailx, traily;

		if (!--hitcount)
			goto stairstep;   // don't loop forever

		// trace along the three leading corners

		if (mo->velx > 0)
			leadx = mo->x + mo->radius, trailx = mo->x - mo->radius;
		else
			leadx = mo->x - mo->radius, trailx = mo->x + mo->radius;

		if (mo->vely > 0)
			leady = mo->y + mo->radius, traily = mo->y - mo->radius;
		else
			leady = mo->y - mo->radius, traily = mo->y + mo->radius;

		bestslidefrac = FRACUNIT+1;

		OldSlideTraverse(leadx, leady, leadx+mo->velx, leady+mo->vely);
		OldSlideTraverse(trailx, leady, trailx+mo->velx, leady+mo->vely);
		OldSlideTraverse(leadx, traily, leadx+mo->velx, traily+mo->vely);

		// move up to the wall

		if (bestslidefrac == FRACUNIT+1)
		{
			// the move must have hit the middle, so stairstep

stairstep:

			/* killough 3/15/98: Allow objects to drop off ledges
			*
			* phares 5/4/98: kill momentum if you can't move at all
			* This eliminates player bobbing if pressed against a wall
			* while on ice.
			*
			* killough 10/98: keep buggy code around for old Boom demos
			*
			* cph 2000/09//23: buggy code was only in Boom v2.01
			*/

			if (!P_OldTryMove(mo, mo->x, mo->y + mo->vely, true))
				if (!P_OldTryMove(mo, mo->x + mo->velx, mo->y, true))
					if (0)//compatibility_level == boom_201_compatibility)
						mo->velx = mo->vely = 0;

			break;
		}

		// fudge a bit to make sure it doesn't hit

		if ((bestslidefrac -= 0x800) > 0)
		{
			fixed_t newx = FixedMul(mo->velx, bestslidefrac);
			fixed_t newy = FixedMul(mo->vely, bestslidefrac);

			// killough 3/15/98: Allow objects to drop off ledges

			if (!P_OldTryMove(mo, mo->x+newx, mo->y+newy, true))
				goto stairstep;
		}

		// Now continue along the wall.
		// First calculate remainder.

		bestslidefrac = FRACUNIT-(bestslidefrac+0x800);

		if (bestslidefrac > FRACUNIT)
			bestslidefrac = FRACUNIT;

		if (bestslidefrac <= 0)
			break;

		tmxmove = FixedMul(mo->velx, bestslidefrac);
		tmymove = FixedMul(mo->vely, bestslidefrac);

		OldHitSlideLine(bestslideline); // clip the moves

		mo->velx = tmxmove;
		mo->vely = tmymove;

		/* killough 10/98: affect the bobbing the same way (but not voodoo dolls)
		* cph - DEMOSYNC? */
		if (mo->player && mo->player->mo == mo)
		{
			if (abs(mo->player->velx) > abs(tmxmove))
				mo->player->velx = tmxmove;
			if (abs(mo->player->vely) > abs(tmymove))
				mo->player->vely = tmymove;
		}
	}  // killough 3/15/98: Allow objects to drop off ledges:
	while (!P_OldTryMove(mo, mo->x+tmxmove, mo->y+tmymove, true));
}

//*****************************************************************************
//
void P_OldSlideMove (AActor *mo)
{
	FSlide slide;
	slide.OldSlideMove(mo);
}

//============================================================================
//
// P_CheckSlopeWalk
//
//============================================================================

// [MGOOOOOO] features/reverse-gravity: a plane's coefficients in ground space, turned over for a reversed walker so a ceiling reads as a floor.
static secplane_core_t P_GroundPlane(bool rev, const secplane_core_t &real)
{
	const zx::reversegravity::Plane g = zx::reversegravity::ComputeGroundPlane(rev, { real.a.Raw(), real.b.Raw(), real.c.Raw(), real.d.Raw(), real.ic.Raw() });
	secplane_core_t plane = real;
	plane.c = fixed_t::FromRaw(g.c);
	plane.ic = fixed_t::FromRaw(g.ic);
	return plane;
}

// [MGOOOOOO] features/reverse-gravity: a real plane's height at a point in ground space.
static fixed_t P_GroundZatPoint(bool rev, const secplane_core_t &real, fixed_t x, fixed_t y)
{
	return fixed_t::FromRaw(zx::reversegravity::ComputeGroundZ(rev, real.ZatPoint(x, y).Raw()));
}

const secplane_t * P_CheckSlopeWalk(AActor *actor, fixed_t &xmove, fixed_t &ymove)
{
	static secplane_t copyplane;
	if (actor->flags & MF_NOGRAVITY)
	{
		return NULL;
	}

	// [MGOOOOOO] features/reverse-gravity: worked in ground space, where a reversed walker's ceiling is its floor and its top its feet; the plane returned is the real one.
	const bool rev = zx::reversegravity::Reversed(actor);
	sector_t *groundsector = zx::reversegravity::GroundSector(rev, actor);
	const secplane_t *glueplane = &zx::reversegravity::GroundPlaneOf(rev, groundsector);
	secplane_core_t plane = P_GroundPlane(rev, *glueplane);
	const fixed_t feetz = fixed_t::FromRaw(zx::reversegravity::ComputeGroundFeetZ(rev, actor->z.Raw(), actor->height.Raw()));
	fixedvec3 at = actor->PosRelative(groundsector);	// [Doruk-Aksoy] features/portals: as the ground's own group sees it
	fixed_t planezhere = P_GroundZatPoint(rev, *glueplane, at.x, at.y);

#ifdef _3DFLOORS
	// [MGOOOOOO] A 3D floor within a step of the feet takes over, its bottom for a reversed walker.
	auto takeRover = [&](F3DFloor *rover)
	{
		if (!(rover->flags & FF_SOLID) || !(rover->flags & FF_EXISTS)) return;

		const secplane_t *roverplane = rev ? rover->bottom.plane : rover->top.plane;
		fixed_t thisplanez = P_GroundZatPoint(rev, *roverplane, at.x, at.y);

		if (thisplanez>planezhere && thisplanez <= feetz + actor->MaxStepHeight)
		{
			copyplane = *roverplane;
			if (!rev && copyplane.c<0) copyplane.FlipVert();
			plane = P_GroundPlane(rev, *roverplane);
			if (plane.c<0) plane.FlipVert();
			glueplane = &copyplane;
			planezhere = thisplanez;
		}
	};
	for (unsigned int i = 0; i<groundsector->e->XFloor.ffloors.Size(); i++)
	{
		takeRover(groundsector->e->XFloor.ffloors[i]);
	}

	if (groundsector != actor->Sector)
	{
		at = actor->PosRelative(actor->Sector);
		for (unsigned int i = 0; i<actor->Sector->e->XFloor.ffloors.Size(); i++)
		{
			takeRover(actor->Sector->e->XFloor.ffloors[i]);
		}
	}
#endif

	if (groundsector != actor->Sector)
	{
		// this additional check prevents sliding on sloped dropoffs
		if (planezhere>fixed_t::FromRaw(zx::reversegravity::ComputeGroundZ(rev, zx::reversegravity::ComputeGroundOf(rev, actor->floorz, actor->ceilingz).Raw())) + 4 * FRACUNIT)
			return NULL;
	}

	if (feetz - planezhere > FRACUNIT)
	{ // not on floor
		return NULL;
	}

	if ((plane.a | plane.b) != 0)
	{
		fixed_t destx, desty;
		fixed_t t;

		destx = actor->x + xmove;
		desty = actor->y + ymove;
		t = TMulScale16(plane.a, destx, plane.b, desty, plane.c, feetz) + plane.d;
		if (t < 0)
		{ // Desired location is behind (below) the plane
			// (i.e. Walking up the plane)
			// [Doruk-Aksoy] The walker's MaxSlopeSteepness (uzdoom@a72fdd7e).
			const fixed_t steep = zx::decorateuzdoom::MaxSlopeSteepness(actor);
			if (plane.c < steep)
			{ // Can't climb up slopes of ~45 degrees or more
				if (actor->flags & MF_NOCLIP)
				{
					return (groundsector == actor->Sector) ? glueplane : NULL;
				}
				else
				{
					const msecnode_t *node;
					bool dopush = true;

					if (plane.c > steep * 2 / 3)
					{
						for (node = actor->touching_sectorlist; node; node = node->m_tnext)
						{
							const sector_t *sec = node->m_sector;
							const secplane_t &secground = zx::reversegravity::GroundPlaneOf(rev, sec);
							if (P_GroundPlane(rev, secground).c >= steep)
							{
								if (P_GroundZatPoint(rev, secground, destx, desty) >= feetz - actor->MaxStepHeight)
								{
									dopush = false;
									break;
								}
							}
						}
					}
					if (dopush)
					{
						xmove = actor->velx = plane.a * 2;
						ymove = actor->vely = plane.b * 2;
					}
					return (groundsector == actor->Sector) ? glueplane : NULL;
				}
			}
			// Slide the desired location along the plane's normal
			// so that it lies on the plane's surface
			destx -= FixedMul(plane.a, t);
			desty -= FixedMul(plane.b, t);
			xmove = destx - actor->x;
			ymove = desty - actor->y;
			return (groundsector == actor->Sector) ? glueplane : NULL;
		}
		else if (t > 0)
		{ // Desired location is in front of (above) the plane
			if (planezhere == feetz)
			{ // Actor's current spot is on/in the plane, so walk down it
				// Same principle as walking up, except reversed
				destx += FixedMul(plane.a, t);
				desty += FixedMul(plane.b, t);
				xmove = destx - actor->x;
				ymove = desty - actor->y;
				return (groundsector == actor->Sector) ? glueplane : NULL;
			}
		}
	}
	return NULL;
}

//============================================================================
//
// PTR_BounceTraverse
//
//============================================================================

bool FSlide::BounceTraverse(fixed_t startx, fixed_t starty, fixed_t endx, fixed_t endy)
{
	FLineOpening open;
	FPathTraverse it(startx, starty, endx, endy, PT_ADDLINES);
	intercept_t *in;

	while ((in = it.Next()))
	{

		line_t  *li;

		if (!in->isaline)
		{
			Printf("PTR_BounceTraverse: not a line?");
			continue;
		}

		li = in->d.line;
		assert(((size_t)li - (size_t)lines) % sizeof(line_t) == 0);
		if (li->flags & ML_BLOCKEVERYTHING)
		{
			goto bounceblocking;
		}
		if (!(li->flags&ML_TWOSIDED) || !li->backsector)
		{
			if (P_PointOnLineSide(slidemo->x, slidemo->y, li))
				continue;			// don't hit the back side
			goto bounceblocking;
		}


		P_LineOpening(open, slidemo, li, it.Trace().x + FixedMul(it.Trace().dx, in->frac),
			it.Trace().y + FixedMul(it.Trace().dy, in->frac));	// set openrange, opentop, openbottom
		if (open.range < slidemo->height)
			goto bounceblocking;				// doesn't fit

		if (open.top - slidemo->z < slidemo->height)
			goto bounceblocking;				// mobj is too high

		if (open.bottom > slidemo->z)
			goto bounceblocking;				// mobj is too low

		continue;			// this line doesn't block movement

		// the line does block movement, see if it is closer than best so far
	bounceblocking:
		if (in->frac < bestslidefrac)
		{
			secondslidefrac = bestslidefrac;
			secondslideline = bestslideline;
			bestslidefrac = in->frac;
			bestslideline = li;
		}
		return false;   // stop
	}
	return true;
}

//============================================================================
//
// P_BounceWall
//
//============================================================================

bool FSlide::BounceWall(AActor *mo)
{
	fixed_t         leadx, leady;
	int             side;
	line_t			*line;

	// [Doruk-Aksoy] uzdoom@72ed0c437: the plane flags count too, since a ramp stops an XY move with no line in the way.
	if (!zx::bounce::ComputeTriesWallBounce(mo->BounceFlags))
	{
		return false;
	}

	slidemo = mo;
	//
	// trace along the three leading corners
	//
	if (mo->velx > 0)
	{
		leadx = mo->x + mo->radius;
	}
	else
	{
		leadx = mo->x - mo->radius;
	}
	if (mo->vely > 0)
	{
		leady = mo->y + mo->radius;
	}
	else
	{
		leady = mo->y - mo->radius;
	}
	bestslidefrac = FRACUNIT + 1;
	bestslideline = mo->BlockingLine;
	if (BounceTraverse(leadx, leady, leadx + mo->velx, leady + mo->vely) && mo->BlockingLine == NULL)
	{ // Could not find a wall, so bounce off the floor/ceiling instead.
		fixed_t floordist = mo->z - mo->floorz;
		fixed_t ceildist = mo->ceilingz - mo->z;
		secplane_t &plane = floordist <= ceildist ? mo->Sector->floorplane : mo->Sector->ceilingplane;
		// [Doruk-Aksoy] uzdoom@72ed0c437: a plane it does not bounce off is no bounce, so it explodes as any missile would instead of pressing into it forever.
		if (!zx::bounce::ComputeBouncesOffPlane(mo->BounceFlags, plane.c < 0))
		{
			return false;
		}
		mo->FloorBounceMissile(plane);
		return true;
	}

	if (!(mo->BounceFlags & BOUNCE_Walls))
	{
		return false;
	}
	line = bestslideline;

	// [DA] -- Bouncing projectiles never bounced off properly from/exploded on line horizons like normal projectiles did.
	// [Doruk-Aksoy] uzdoom: +DONTBOUNCEONSKY vanishes into a sky wall too, above a back sector whose ceiling is sky (features/decorate-uzdoom).
	if ((line->special == Line_Horizon && !(mo->flags3 & MF3_SKYEXPLODE)) ||
		((mo->BounceFlags & BOUNCE_NotOnSky) && line->backsector && line->backsector->GetTexture(sector_t::ceiling) == skyflatnum &&
		 mo->z >= line->backsector->ceilingplane.ZatPoint(mo->x, mo->y)))
	{
		mo->ExtW().SeeSound = 0;	// it might make a sound otherwise
		if ( NETWORK_GetState( ) == NETSTATE_SERVER )
			SERVERCOMMANDS_DestroyThing( mo );
		mo->Destroy();
		return true;
	}

	// [Doruk-Aksoy] features/destructible: a bouncer that damages the line dies on it, as UZDoom's, its explosion not damaging the line again.
	if (zx::destructible::ProjectileHitLinedef(mo, line) && mo->bouncecount > 0)
	{
		mo->velx = mo->vely = mo->velz = 0;
		mo->Speed = 0;
		mo->bouncecount = 0;
		if (mo->flags & MF_MISSILE)
			P_ExplodeMissile(mo, line, NULL, true, false);
		else
			mo->Die(NULL, NULL);
		return true;
	}

	// The amount of bounces is limited
	if (zx::bounce::ComputeBounceSpent(mo->bouncecount))
	{
		if (mo->flags & MF_MISSILE)
			P_ExplodeMissile(mo, line, NULL);
		else
			mo->Die(NULL, NULL);
		return true;
	}

	side = P_PointOnLineSide(mo->x, mo->y, line);
	// [Doruk-Aksoy] uzdoom: the mirrored angle, the speed and the push off the line with exact trig, as the fine tables' truncated angles and entries lost speed every bounce.
	const double deltaangle = zx::bounce::ComputeWallBounceAngle(line->dx.Raw(), line->dy.Raw(), side == 1, mo->velx.Raw(), mo->vely.Raw());
	// [Doruk-Aksoy] uzdoom: +KEEPBOUNCEANGLE keeps its yaw through a bounce.
	if (!(mo->BounceFlags & BOUNCE_KeepAngle))
		mo->angle = zx::bounce::ComputeAngleToBam(deltaangle);

	const double movelen = zx::bounce::ComputeWallBounceSpeed(mo->velx.Raw(), mo->vely.Raw(), zx::mbf21::GetWallBounceFactor(mo).Raw());	// [Doruk-Aksoy] uzdoom@9082ef7d

	FBoundingBox box(mo->x, mo->y, mo->radius);
	if (box.BoxOnLineSide(line) == -1)
	{
		const zx::bounce::RawVector push = zx::bounce::ComputeAlongAngle(double(mo->radius.Raw()), deltaangle);
		fixed_t x = mo->x + fixed_t::FromRaw(push.x), y = mo->y + fixed_t::FromRaw(push.y);
		P_PortalOffset(mo->x, mo->y, x, y);
		mo->SetOrigin(x, y, mo->z);
	}
	const zx::bounce::RawVector vel = zx::bounce::ComputeAlongAngle(movelen, deltaangle);
	mo->velx = fixed_t::FromRaw(vel.x);
	mo->vely = fixed_t::FromRaw(vel.y);
	if (mo->BounceFlags & BOUNCE_UseBounceState)
	{
		FState *bouncestate = mo->FindState(NAME_Bounce, NAME_Wall);
		if (bouncestate != NULL)
		{
			mo->SetState(bouncestate);
		}
	}
	return true;
}

bool P_BounceWall(AActor *mo)
{
	FSlide slide;
	return slide.BounceWall(mo);
}

//==========================================================================
//
//
//
//==========================================================================

// [MGOOOOOO] features/ripper: whether a missile rips this victim instead of stopping on it (ComputeRipsThrough).
bool P_RipsThrough(const AActor *missile, const AActor *victim)
{
	return zx::ripper::ComputeRipsThrough(!!(missile->flags2 & MF2_RIP), !!(victim->flags5 & MF5_DONTRIP),
		missile->Ext().RipperLevel, victim->Ext().RipLevelMin, victim->Ext().RipLevelMax,
		!!(missile->flags6 & MF6_NOBOSSRIP), !!(victim->flags2 & MF2_BOSS));
}

extern FRandom pr_bounce;
bool P_BounceActor(AActor *mo, AActor *BlockingMobj, bool ontop)
{
	// [rc4l] uzdoom@e5340ad63: a reflective actor with THRUREFLECT wants missiles to pass
	// straight through, so there is nothing here to bounce off.
	if (BlockingMobj && ((BlockingMobj->flags2 & MF2_REFLECTIVE) && (BlockingMobj->flags7 & MF7_THRUREFLECT)))
		return true;

	if (mo && BlockingMobj && ((mo->BounceFlags & BOUNCE_AllActors)
		// [MGOOOOOO] A missile that cannot rip this reflective actor (P_RipsThrough, as PIT_CheckThing asks) bounces instead of passing through.
		|| ((mo->flags & MF_MISSILE) && !P_RipsThrough(mo, BlockingMobj) && (BlockingMobj->flags2 & MF2_REFLECTIVE))
		|| ((BlockingMobj->player == NULL) && (!(BlockingMobj->flags3 & MF3_ISMONSTER)))
		))
	{
		// [Doruk-Aksoy] uzdoom: a ripper rips through shootable actors rather than bouncing, unless +BOUNCEONUNRIPPABLES meets a DONTRIP one.
		if ((mo->flags & MF_MISSILE) && (mo->flags2 & MF2_RIP) && (BlockingMobj->flags & MF_SHOOTABLE)
			&& !((mo->BounceFlags & BOUNCE_BounceOnUnrips) && (BlockingMobj->flags5 & MF5_DONTRIP)))
			return true;

		// [Doruk-Aksoy] uzdoom: +DONTBOUNCEONSHOOTABLES explodes on a shootable actor instead of bouncing.
		if ((BlockingMobj->flags & MF_SHOOTABLE) && (mo->BounceFlags & BOUNCE_NotOnShootables))
			mo->bouncecount = 1;

		// [Doruk-Aksoy] uzdoom@1eb2c7532, uzdoom@46ee2c5ec: the last bounce ends the bouncer here, since callers that ignored a false left a spent 0 meaning unlimited.
		if (zx::bounce::ComputeBounceSpent(mo->bouncecount))
		{
			if (mo->flags & MF_MISSILE)
			{
				// [Doruk-Aksoy] Credited as the side hit's caller credits it.
				if ((mo->STFlags & STFL_EXPLODEONDEATH) == false)
					PLAYER_CheckStruckPlayer(mo->target);
				P_ExplodeMissile(mo, NULL, BlockingMobj);
			}
			else
				mo->Die(BlockingMobj, NULL);
			return true;
		}

		if (mo->flags7 & MF7_HITTARGET)	mo->target = BlockingMobj;
		if (mo->flags7 & MF7_HITMASTER)	mo->master = BlockingMobj;
		if (mo->flags7 & MF7_HITTRACER)	mo->tracer = BlockingMobj;

		if (!ontop)
		{
			// [Doruk-Aksoy] uzdoom: the exact angle and speed along it with exact trig, so a bouncer wedged against an actor neither gains speed (P_AproxDistance) nor loses it (the fine tables).
			const double angle = zx::bounce::ComputeAngleTo(BlockingMobj->x.Raw(), BlockingMobj->y.Raw(), mo->x.Raw(), mo->y.Raw())
				+ zx::bounce::ComputeDegrees((pr_bounce() % 16) - 8);
			const double speed = zx::bounce::ComputeBounceSpeed(mo->velx.Raw(), mo->vely.Raw(), zx::mbf21::GetWallBounceFactor(mo).Raw()); // [GZ] was 0.75, using wallbouncefactor seems more consistent
			if (!(mo->BounceFlags & BOUNCE_KeepAngle))
				mo->angle = zx::bounce::ComputeAngleToBam(angle);
			const zx::bounce::RawVector vel = zx::bounce::ComputeAlongAngle(speed, angle);
			mo->velx = fixed_t::FromRaw(vel.x);
			mo->vely = fixed_t::FromRaw(vel.y);
			mo->PlayBounceSound(true);
			if (mo->BounceFlags & BOUNCE_UseBounceState)
			{
				FName names[] = { NAME_Bounce, NAME_Actor, NAME_Creature };
				FState *bouncestate;
				int count = 2;

				if ((BlockingMobj->flags & MF_SHOOTABLE) && !(BlockingMobj->flags & MF_NOBLOOD))
				{
					count = 3;
				}
				bouncestate = mo->FindState(count, names);
				if (bouncestate != NULL)
				{
					mo->SetState(bouncestate);
				}
			}
		}
		else
		{
			fixed_t dot = mo->velz;

			if (mo->BounceFlags & (BOUNCE_HereticType | BOUNCE_MBF))
			{
				mo->velz -= MulScale15(FRACUNIT, dot);
				if (!(mo->BounceFlags & BOUNCE_MBF)) // Heretic projectiles die, MBF projectiles don't.
				{
					mo->flags |= MF_INBOUNCE;
					zx::actorhold::Forget(mo);	// [Doruk-Aksoy] features/actor-hold: its hold ends before its death states
					mo->SetState(mo->FindState(NAME_Death));
					mo->flags &= ~MF_INBOUNCE;
					// [Doruk-Aksoy] features/bounce: it is dying already, so its caller must not explode it a second time.
					return true;
				}
				else
				{
					mo->velz = FixedMul(mo->velz, zx::mbf21::GetMBFBounceFactor(mo));	// [Doruk-Aksoy] uzdoom@9082ef7d
				}
			}
			else // Don't run through this for MBF-style bounces
			{
				// The reflected velocity keeps only about 70% of its original speed
				mo->velz = FixedMul(mo->velz - MulScale15(FRACUNIT, dot), mo->Ext().bouncefactor);
			}

			// [Doruk-Aksoy] uzdoom: +BOUNCEMODIFIESPITCH points along its new velocity.
			if (mo->BounceFlags & BOUNCE_ModifyPitch)
				mo->pitch = (int)FLOAT2ANGLE(zx::bounce::ComputeBouncePitch(FIXED2DBL(mo->velx), FIXED2DBL(mo->vely), FIXED2DBL(mo->velz)));

			mo->PlayBounceSound(true);
			if (mo->BounceFlags & BOUNCE_MBF) // Bring it to rest below a certain speed
			{
				if (abs(mo->velz) < (fixed_t)(mo->Mass * mo->GetGravity() / 64))
					mo->velz = 0;
			}
			else if (mo->BounceFlags & (BOUNCE_AutoOff | BOUNCE_AutoOffFloorOnly))
			{
				if (!(mo->flags & MF_NOGRAVITY) && (mo->velz < 3 * FRACUNIT))
					mo->BounceFlags &= ~BOUNCE_TypeMask;
			}
		}

		// [BB] Inform the clients.
		if ( NETWORK_GetState( ) == NETSTATE_SERVER )
		{
			SERVERCOMMANDS_PlayBounceSound( mo, true );
			// [BB] We need to inform the clients about the new velocity and sync the position,
			// but can only do this after calling P_ZMovement. Mark the actor accordingly.
			mo->NetworkFlags |= NETFL_BOUNCED_OFF_ACTOR;
		}

		return true;
	}
	return false;
}

//============================================================================
//
// Aiming
//
//============================================================================

struct aim_t
{
	// [Doruk-Aksoy] What an aim found and how far along, so the nearest of what lies past each linked plane is taken.
	struct Found
	{
		FTranslatedLineTarget target;
		int pitch;
		fixed_t frac;
	};
	enum { aim_up = 1, aim_down = 2 };

	fixed_t			attackrange;
	fixed_t			shootz;			// Height if not aiming up or down
	AActor*			shootthing;
	AActor*			friender;		// actor to check friendliness again

	fixed_t			toppitch, bottompitch;
	AActor *		only;			// what alone it looks for, NULL for anything
	Found			linetarget, thing_friend, thing_other;
	FPortalPos		ray;			// [Doruk-Aksoy] features/portals: where the aim starts as what it meets sees it, and the portals' turn
	fixed_t			dx, dy;			// its whole way from there
	fixed_t			startfrac;		// how far along that it begins, past a linked plane
	fixed_t			limitz;			// the last linked plane it went through
	int				aimdir;			// the planes it may go through, as it goes on the way it went through the last
	bool			unlinked;		// it went through a portal that is not linked
	int				flags;
#ifdef _3DFLOORS
	sector_t *		lastsector;
	secplane_t *	lastfloorplane;
	secplane_t *	lastceilingplane;

	bool			crossedffloors;

	bool AimTraverse3DFloors(const divline_t &trace, intercept_t * in);
#endif

	void Take(Found &found, AActor *thing, int pitch, fixed_t frac) const;
	void TakeNearest(Found &found, const Found &past) const;
	void Note3DFloors(fixed_t x, fixed_t y, fixed_t bottom, fixed_t top);
	void EnterLinePortal(const FLinePortal &portal, const divline_t &trace, fixed_t z, fixed_t frac);
	void EnterPlanes(const sector_t *sec, fixed_t frac, bool up, bool down);
	void EnterPlane(const sector_t *sec, int plane, fixed_t frac, fixed_t top, fixed_t bottom);
	void AimTraverse();

};

#ifdef _3DFLOORS
//============================================================================
//
// AimTraverse3DFloors
//
//============================================================================
bool aim_t::AimTraverse3DFloors(const divline_t &trace, intercept_t * in)
{
	sector_t * nextsector;
	secplane_t * nexttopplane, *nextbottomplane;
	line_t * li = in->d.line;

	nextsector = NULL;
	nexttopplane = nextbottomplane = NULL;

	if (li->backsector == NULL) return true;	// shouldn't really happen but crashed once for me...
	if (li->frontsector->e->XFloor.ffloors.Size() || li->backsector->e->XFloor.ffloors.Size())
	{
		int  frontflag;
		F3DFloor* rover;
		int    highpitch, lowpitch;

		fixed_t trX = trace.x + FixedMul(trace.dx, in->frac);
		fixed_t trY = trace.y + FixedMul(trace.dy, in->frac);
		fixed_t dist = FixedMul(attackrange, in->frac);


		frontflag = P_PointOnLineSidePrecise(ray.x, ray.y, li);

		// 3D floor check. This is not 100% accurate but normally sufficient when
		// combined with a final sight check
		for (int i = 1; i <= 2; i++)
		{
			sector_t * s = i == 1 ? li->frontsector : li->backsector;

			for (unsigned k = 0; k<s->e->XFloor.ffloors.Size(); k++)
			{
				crossedffloors = true;
				rover = s->e->XFloor.ffloors[k];

				if ((rover->flags & FF_SHOOTTHROUGH) || !(rover->flags & FF_EXISTS)) continue;

				fixed_t ff_bottom = rover->bottom.plane->ZatPoint(trX, trY);
				fixed_t ff_top = rover->top.plane->ZatPoint(trX, trY);


				highpitch = -(int)R_PointToAngle2(0, shootz, dist, ff_top);
				lowpitch = -(int)R_PointToAngle2(0, shootz, dist, ff_bottom);

				if (highpitch <= toppitch)
				{
					// blocks completely
					if (lowpitch >= bottompitch) return false;
					// blocks upper edge of view
					if (lowpitch>toppitch)
					{
						toppitch = lowpitch;
						if (frontflag != i - 1)
						{
							nexttopplane = rover->bottom.plane;
						}
					}
				}
				else if (lowpitch >= bottompitch)
				{
					// blocks lower edge of view
					if (highpitch<bottompitch)
					{
						bottompitch = highpitch;
						if (frontflag != i - 1)
						{
							nextbottomplane = rover->top.plane;
						}
					}
				}
				// trace is leaving a sector with a 3d-floor

				if (frontflag == i - 1)
				{
					if (s == lastsector)
					{
						// upper slope intersects with this 3d-floor
						if (rover->bottom.plane == lastceilingplane && lowpitch > toppitch)
						{
							toppitch = lowpitch;
						}
						// lower slope intersects with this 3d-floor
						if (rover->top.plane == lastfloorplane && highpitch < bottompitch)
						{
							bottompitch = highpitch;
						}
					}
				}
				if (toppitch >= bottompitch) return false;		// stop
			}
		}
	}

	lastsector = nextsector;
	lastceilingplane = nexttopplane;
	lastfloorplane = nextbottomplane;
	return true;
}
#endif

void aim_t::Take(Found &found, AActor *thing, int pitch, fixed_t frac) const
{
	// [Doruk-Aksoy] uzdoom: one past a linked plane stays when it is the nearer.
	if (portalGroupsActive && found.target != NULL && found.frac <= frac) return;
	FTranslatedLineTarget t(thing);
	t.x = ray.x;
	t.y = ray.y;
	t.turn = ray.angle;
	t.unlinked = unlinked;
	found.target = t;
	found.pitch = pitch;
	found.frac = frac;
}

void aim_t::TakeNearest(Found &found, const Found &past) const
{
	if (past.target != NULL && (found.target == NULL || past.frac < found.frac)) found = past;
}

// [Doruk-Aksoy] The 3D floors over and under what stands at a point of the sector the aim begins in.
void aim_t::Note3DFloors(fixed_t x, fixed_t y, fixed_t bottom, fixed_t top)
{
	lastfloorplane = lastceilingplane = NULL;
#ifdef _3DFLOORS
	crossedffloors = lastsector->e->XFloor.ffloors.Size() != 0;
	for (unsigned i = 0; i < lastsector->e->XFloor.ffloors.Size(); i++)
	{
		F3DFloor *const rover = lastsector->e->XFloor.ffloors[i];
		if (rover->bottom.plane->ZatPoint(x, y) >= top) lastceilingplane = rover->bottom.plane;
		if (rover->top.plane->ZatPoint(x, y) <= bottom) lastfloorplane = rover->top.plane;
	}
#endif
}

// [Doruk-Aksoy] features/portals: the rest of the aim is measured from the portal's far side, as uzdoom aim_t::EnterLinePortal.
void aim_t::EnterLinePortal(const FLinePortal &portal, const divline_t &trace, fixed_t z, fixed_t frac)
{
	limitz += ray.z - z;
	dx = trace.dx;
	dy = trace.dy;
	shootz = ray.z;
	if (portal.mType != zx::portaltable::kPorttLinked) unlinked = true;
	lastsector = portal.mDestination->frontsector;
	lastfloorplane = lastceilingplane = NULL;
	if (portalGroupsActive) EnterPlanes(lastsector, frac, true, true);
}

// [Doruk-Aksoy] uzdoom aim_t::EnterSectorPortal: aims on through a sector's linked plane, between two pitches.
void aim_t::EnterPlane(const sector_t *sec, int plane, fixed_t frac, fixed_t top, fixed_t bottom)
{
	const fixed_t portz = P_PortalPlaneZ(sec, plane);
	if (plane == sector_t::ceiling ? portz < limitz : portz > limitz) return;
	const fixedvec2 move = P_PlaneDisplacement(sec, plane);
	aim_t past = *this;
	past.linetarget.target = past.thing_friend.target = past.thing_other.target = NULL;
	past.toppitch = top;
	past.bottompitch = bottom;
	past.aimdir = plane == sector_t::ceiling ? aim_up : aim_down;
	past.ray.x += move.x;
	past.ray.y += move.y;
	past.startfrac = frac + FixedDiv(FRACUNIT, attackrange);	// past the line the plane begins at, whose opening means nothing there
	past.limitz = portz;
	const fixed_t x = past.ray.x + FixedMul(dx, past.startfrac), y = past.ray.y + FixedMul(dy, past.startfrac);
	past.lastsector = P_PointInSector(x, y);
	past.Note3DFloors(x, y, portz, portz);
	past.AimTraverse();
	TakeNearest(linetarget, past.linetarget);
	TakeNearest(thing_friend, past.thing_friend);
	TakeNearest(thing_other, past.thing_other);
}

// [Doruk-Aksoy] The linked planes of a sector the aim comes into, each looked through as far as the aim reaches past the horizontal and no 3D floor is before it.
void aim_t::EnterPlanes(const sector_t *sec, fixed_t frac, bool up, bool down)
{
	if (up && (aimdir & aim_up) && lastceilingplane == NULL && toppitch < 0 && !sec->PortalBlocksMovement(sector_t::ceiling))
		EnterPlane(sec, sector_t::ceiling, frac, toppitch, MIN<fixed_t>(0, bottompitch));
	if (down && (aimdir & aim_down) && lastfloorplane == NULL && bottompitch > 0 && !sec->PortalBlocksMovement(sector_t::floor))
		EnterPlane(sec, sector_t::floor, frac, MAX<fixed_t>(0, toppitch), bottompitch);
}

//============================================================================
//
// PTR_AimTraverse
// Sets linetaget and aimpitch when a target is aimed at.
//
//============================================================================

void aim_t::AimTraverse()
{
	if (portalGroupsActive) EnterPlanes(lastsector, startfrac, true, true);

	// [MGOOOOOO] Autoaim selects actors by their attack radius (ProjectilePassRadius) for parity with
	// the damage trace, so a widened/narrowed attack box also governs what can be aimed at.
	FPathTraverse it(ray.x, ray.y, ray.x + dx, ray.y + dy, PT_ADDLINES | PT_ADDTHINGS | PT_COMPATIBLE, true, 0, startfrac);
	intercept_t *in;

	while ((in = it.Next()))
	{
		const fixed_t frac = in->frac;	// [Doruk-Aksoy] kept, since an aim past a portal refills the intercepts
		if (linetarget.target != NULL && frac > linetarget.frac) return;	// what it found past a linked plane is nearer
		line_t* 			li;
		AActor* 			th;
		fixed_t 			pitch;
		fixed_t 			thingtoppitch;
		fixed_t 			thingbottompitch;
		fixed_t 			dist;
		int					thingpitch;

		if (in->isaline)
		{
			li = in->d.line;

			// [Doruk-Aksoy] features/portals: a shot goes through a portal line whatever its flags, between the floor and ceiling behind it.
			const int frontflag = P_PointOnLineSide(ray.x, ray.y, li);
			const bool portal = P_LinePortalPassable(li) && frontflag == 0 &&
				(!(flags & ALF_PORTALRESTRICT) || P_GetLinePortal(li)->mType == zx::portaltable::kPorttLinked);
			const fixed_t z = ray.z;
			if (portal && li->backsector == NULL && it.PortalRelocate(in, PT_ADDLINES | PT_ADDTHINGS | PT_COMPATIBLE, ray))
			{
				EnterLinePortal(*P_GetLinePortal(li), it.Trace(), z, frac);
				continue;
			}

			if (!(li->flags & ML_TWOSIDED) || ((li->flags & ML_BLOCKEVERYTHING) && !portal))
				return;				// stop

			// Crosses a two sided line.
			// A two sided line will restrict the possible target ranges.
			FLineOpening open;
			P_LineOpening(open, NULL, li, it.Trace().x + FixedMul(it.Trace().dx, in->frac),
				it.Trace().y + FixedMul(it.Trace().dy, in->frac));

			if (open.bottom >= open.top)
				return;				// stop

			dist = FixedMul(attackrange, in->frac);

			if (open.bottom != LINEOPEN_MIN)
			{
				pitch = -(int)R_PointToAngle2(0, shootz, dist, open.bottom);
				if (pitch < bottompitch)
					bottompitch = pitch;
			}

			if (open.top != LINEOPEN_MAX)
			{
				pitch = -(int)R_PointToAngle2(0, shootz, dist, open.top);
				if (pitch > toppitch)
					toppitch = pitch;
			}

			if (toppitch >= bottompitch)
				return;				// stop

			if (portal && it.PortalRelocate(in, PT_ADDLINES | PT_ADDTHINGS | PT_COMPATIBLE, ray))
			{
				EnterLinePortal(*P_GetLinePortal(li), it.Trace(), z, frac);
				continue;
			}

#ifdef _3DFLOORS
			if (!AimTraverse3DFloors(it.Trace(), in)) return;
#endif
			// [Doruk-Aksoy] uzdoom: a linked plane open on both sides of the line was looked through before it.
			if (portalGroupsActive && (li->flags & ML_PORTALCONNECT))
			{
				lastsector = frontflag ? li->frontsector : li->backsector;
				EnterPlanes(lastsector, frac, open.top != LINEOPEN_MAX, open.bottom != LINEOPEN_MIN);
			}
			continue;					// shot continues
		}

		// shoot a thing
		th = in->d.thing;
		// [MGOOOOOO] features/sticky: nor what rides it, nor what it rides.
		if (th == shootthing || zx::sticky::OneBody(th, shootthing))
			continue;					// can't shoot self

		if (only != NULL && th != only)
			continue;					// only care about target, and you're not it

		// If we want to start a conversation anything that has one should be
		// found, regardless of other settings.
		if (!(flags & ALF_CHECKCONVERSATION) || th->Ext().Conversation == NULL)
		{
			if (!(flags & ALF_CHECKNONSHOOTABLE))			// For info CCMD, ignore stuff about GHOST and SHOOTABLE flags
			{
				if (!(th->flags&MF_SHOOTABLE))
					continue;					// corpse or something

				// check for physical attacks on a ghost
				if ((th->flags3 & MF3_GHOST) &&
					shootthing->player &&	// [RH] Be sure shootthing is a player
					shootthing->player->ReadyWeapon &&
					(shootthing->player->ReadyWeapon->flags2 & MF2_THRUGHOST))
				{
					continue;
				}
			}
		}
		dist = FixedMul(attackrange, in->frac);

		// Don't autoaim certain special actors
		if (!cl_doautoaim && th->flags6 & MF6_NOTAUTOAIMED)
		{
			continue;
		}

#ifdef _3DFLOORS
		// we must do one last check whether the trace has crossed a 3D floor
		if (lastsector == th->Sector && th->Sector->e->XFloor.ffloors.Size())
		{
			if (lastceilingplane)
			{
				fixed_t ff_top = lastceilingplane->ZatPoint(th->x, th->y);
				fixed_t pitch = -(int)R_PointToAngle2(0, shootz, dist, ff_top);
				// upper slope intersects with this 3d-floor
				if (pitch > toppitch)
				{
					toppitch = pitch;
				}
			}
			if (lastfloorplane)
			{
				fixed_t ff_bottom = lastfloorplane->ZatPoint(th->x, th->y);
				fixed_t pitch = -(int)R_PointToAngle2(0, shootz, dist, ff_bottom);
				// lower slope intersects with this 3d-floor
				if (pitch < bottompitch)
				{
					bottompitch = pitch;
				}
			}
		}
#endif

		// check angles to see if the thing can be aimed at

		// [MGOOOOOO] Aim against the actor's attack height so ProjectilePassHeight governs autoaim too.
		// [MGOOOOOO] features/reverse-gravity: counted from its feet, a reversed player's top.
		const fixed_t hitheight = th->GetAttackHeight();
		const fixed_t hitz = zx::reversegravity::HitZ(th, hitheight);
		thingtoppitch = -(int)R_PointToAngle2(0, shootz, dist, hitz + hitheight);

		if (thingtoppitch > bottompitch)
			continue;					// shot over the thing

		thingbottompitch = -(int)R_PointToAngle2(0, shootz, dist, hitz);

		if (thingbottompitch < toppitch)
			continue;					// shot under the thing

#ifdef _3DFLOORS
		// [Doruk-Aksoy] features/portals: nothing past a portal is in sight of the shooter, as in UZDoom.
		if (crossedffloors && !unlinked)
		{
			// if 3D floors were in the way do an extra visibility check for safety
			if (!P_CheckSight(shootthing, th, SF_IGNOREVISIBILITY | SF_IGNOREWATERBOUNDARY))
			{
				// the thing can't be seen so we can safely exclude its range from our aiming field
				if (thingtoppitch<toppitch)
				{
					if (thingbottompitch>toppitch) toppitch = thingbottompitch;
				}
				else if (thingbottompitch>bottompitch)
				{
					if (thingtoppitch<bottompitch) bottompitch = thingtoppitch;
				}
				if (toppitch < bottompitch) continue;
				else return;
			}
		}
#endif

		// this thing can be hit!
		if (thingtoppitch < toppitch)
			thingtoppitch = toppitch;

		if (thingbottompitch > bottompitch)
			thingbottompitch = bottompitch;

		thingpitch = (int)(thingtoppitch / 2 + thingbottompitch / 2);

		if (flags & ALF_CHECK3D)
		{
			// We need to do a 3D distance check here because this is nearly always used in
			// combination with P_LineAttack. P_LineAttack uses 3D distance but FPathTraverse
			// only 2D. This causes some problems with Hexen's weapons that use different
			// attack modes based on distance to target
			fixed_t cosine = finecosine[thingpitch >> ANGLETOFINESHIFT];
			if (cosine != 0)
			{
				fixed_t d3 = FixedDiv(FixedMul(P_AproxDistance(it.Trace().dx, it.Trace().dy), in->frac), cosine);
				if (d3 > attackrange)
				{
					return;
				}
			}
		}

		// [AK] Unless we forced the aim to check for allies, we also need to check if the
		// shooter shouldn't pick the target, in case sv_shootthroughallies is enabled.
		if (!( flags & ALF_FORCEALLYCHECK ) && ( PLAYER_CannotAffectAllyWith( shootthing, th, NULL, ZADF_SHOOT_THROUGH_ALLIES )))
			continue;

		if ((flags & ALF_NOFRIENDS) && th->IsFriend(friender))
		{
			continue;
		}
		else if (sv_smartaim != 0 && !(flags & ALF_FORCENOSMART))
		{
			// try to be a little smarter about what to aim at!
			// In particular avoid autoaiming at friends and barrels.
			if (th->IsFriend(friender)
				// [BB] If shooter and target are both players, they are only considered to be friends,
				// if they are teammates. For the time being I don't want to put this in IsFriend
				// to not risk any negative side effects in 97d3.
				&& ( th->IsTeammate( friender ) || ( th->player == NULL ) || ( friender->player == NULL ) ) )
			{
				if (sv_smartaim < 2)
				{
					// friends don't aim at friends (except players), at least not first
					Take(thing_friend, th, thingpitch, frac);
				}
			}
			else if (!(th->flags3 & MF3_ISMONSTER) && th->player == NULL)
			{
				if (sv_smartaim < 3)
				{
					// don't autoaim at barrels and other shootable stuff unless no monsters have been found
					Take(thing_other, th, thingpitch, frac);
				}
			}
			else
			{
				Take(linetarget, th, thingpitch, frac);
				return;
			}
		}
		else
		{
			Take(linetarget, th, thingpitch, frac);
			return;
		}
	}
}

//============================================================================
//
// P_AimLineAttack
//
//============================================================================

fixed_t P_AimLineAttack(AActor *t1, angle_t angle, fixed_t distance, FTranslatedLineTarget *pLineTarget, fixed_t vrange,
	int flags, AActor *target, AActor *friender)
{
	aim_t aim;

	// [Spleen]
	if(!(flags & ALF_NOUNLAGGED))
	{
		UNLAGGED_Reconcile( t1, !(flags & ALF_MISSILEAIM) );
	}

	angle >>= ANGLETOFINESHIFT;
	aim.flags = flags;
	aim.shootthing = t1;
	aim.friender = (friender == NULL) ? t1 : friender;

	aim.only = target;
	aim.dx = (int)(distance >> FRACBITS)*finecosine[angle];
	aim.dy = (int)(distance >> FRACBITS)*finesine[angle];
	// [MGOOOOOO] The height every attack fires from, P_RailShootZ's, which features/reverse-gravity mirrors.
	aim.shootz = zx::accurateaim::HitscanZ(t1);	// [Doruk-Aksoy] or the eye's, under sv_accuratecrosshair
	aim.ray = { t1->x, t1->y, aim.shootz, 0 };
	aim.startfrac = 0;
	aim.limitz = aim.shootz;
	aim.aimdir = aim_t::aim_up | aim_t::aim_down;
	aim.unlinked = false;

	// can't shoot outside view angles
	if (vrange == 0)
	{
		if (t1->player == NULL || !level.IsFreelookAllowed())
		{
			vrange = ANGLE_1 * 35;
		}
		else
		{
			// [BB] Disable autoaim on weapons with WIF_NOAUTOAIM.
			AWeapon *weapon = t1->player->ReadyWeapon;
			if (weapon && (weapon->WeaponFlags & WIF_NOAUTOAIM))
			{
				vrange = ANGLE_1 / 2;
			}
			else
			{
				// 35 degrees is approximately what Doom used. You cannot have a
				// vrange of 0 degrees, because then toppitch and bottompitch will
				// be equal, and PTR_AimTraverse will never find anything to shoot at
				// if it crosses a line.
				vrange = clamp(t1->player->userinfo.GetAimDist(), ANGLE_1 / 2, ANGLE_1 * 35);
			}
		}
	}
	aim.toppitch = t1->pitch - vrange;
	aim.bottompitch = t1->pitch + vrange;

	aim.attackrange = distance;
	aim.linetarget.target = aim.thing_friend.target = aim.thing_other.target = NULL;

	aim.lastsector = t1->Sector;
	aim.Note3DFloors(t1->x, t1->y, t1->z, t1->z + t1->height);
	// [Doruk-Aksoy] features/portals: what fires from past a linked plane of its sector aims from the space there.
	if (portalGroupsActive) P_ThroughLinkedPlanes(aim.ray.x, aim.ray.y, aim.shootz, aim.lastsector, true);

	aim.AimTraverse();

	const FTranslatedLineTarget found = aim.linetarget.target ? aim.linetarget.target : aim.thing_other.target ? aim.thing_other.target : aim.thing_friend.target;
	// [Doruk-Aksoy] The pitch of a second choice has always gone out with its sign bit as a number, which every caller's int takes back.
	fixed_t aimpitch = aim.linetarget.target ? fixed_t(aim.linetarget.pitch) :
		fixed_t::FromUnsignedBits(aim.thing_other.target ? aim.thing_other.pitch : aim.thing_friend.pitch);
	if (pLineTarget)
	{
		*pLineTarget = found;
	}

	// [Spleen]
	if(!(flags & ALF_NOUNLAGGED))
	{
		UNLAGGED_Restore( t1 );
	}

	// [Doruk-Aksoy] uzdoom@814c6f21: a SHADOWAIMVERT monster's aim at a shadow takes a random pitch, roughly the SSG's spread.
	fixed_t shadowPenalty;
	if (t1->player == NULL && (t1->flags9 & MF9_SHADOWAIMVERT) &&
		zx::decorateuzdoom::PerformShadowChecks(t1, target != NULL ? target : found.linetarget, t1->x, t1->y, aim.shootz, shadowPenalty))
	{
		const fixed_t pitch = fixed_t::FromSignedBits(zx::decorateuzdoom::ShadowSpread(t1, pr_shadowaimz.Random2(), zx::decorateuzdoom::SHADOW_STEP_AIMVERT, shadowPenalty));
		if (found)
			aimpitch = pitch;
		else
			t1->pitch = pitch;
	}

	return found ? aimpitch : t1->pitch;
}

angle_t FTranslatedLineTarget::AttackAngle(const AActor *source) const
{
	return unlinked ? R_PointToAngle2(x, y, linetarget->x, linetarget->y) : source->AngleTo(linetarget);
}


//==========================================================================
//
//
//
//==========================================================================

struct Origin
{
	AActor *Caller;
	bool hitGhosts;
	bool hitSameSpecies;
	// [Doruk-Aksoy] features/thru-bits: what an ALLOWTHRUFLAGS puff lets the shot pass, and the puff's species.
	zx::thrubits::PuffThru puffThru;
	FName puffSpecies;
	bool spectral;	// [Doruk-Aksoy] uzdoom@b5f80bb69c: the puff is +SPECTRAL

	// [AK] Added hitscan puff and check for P_LinePickActor.
	AActor *pPuff;
	bool bIsLinePick;
};

// [Doruk-Aksoy] A point of a shot this far along it, on the side it ended on, or back through the portal it has just come out of.
static fixedvec3 ShotPoint(const FTraceResults &trace, fixed_t dist)
{
	fixedvec3 p = { trace.SrcX + FixedMul(trace.Vx, dist), trace.SrcY + FixedMul(trace.Vy, dist), trace.SrcZ + FixedMul(trace.Vz, dist) };
	if (trace.relocated) P_PortalOffset(trace.X, trace.Y, p.x, p.y);
	return p;
}

static ETraceStatus CheckForActor(FTraceResults &res, void *userdata)
{
	if (res.HitType != TRACE_HitActor)
	{
		return TRACE_Stop;
	}

	Origin *data = (Origin *)userdata;

	// check for physical attacks on spectrals
	// [Doruk-Aksoy] uzdoom@b5f80bb69c: a spectral puff's shot hits spectral actors.
	if (!data->spectral && res.Actor->flags4 & MF4_SPECTRAL)
	{
		return TRACE_Skip;
	}

	if (data->hitSameSpecies && res.Actor->GetSpecies() == data->Caller->GetSpecies()) 
	{
		return TRACE_Skip;
	}
	if (data->hitGhosts && res.Actor->flags3 & MF3_GHOST)
	{
		return TRACE_Skip;
	}

	// [Doruk-Aksoy] features/thru-bits: a ghost here is already passed above by any THRUGHOST puff.
	if (zx::thrubits::ComputePuffPasses(data->puffThru, res.Actor->ThruBits, (res.Actor->flags3 & MF3_GHOST) != 0,
		[&] { return res.Actor->GetSpecies() == data->puffSpecies; }))
	{
		return TRACE_Skip;
	}

	// [AK] Check if this player can shoot through their teammates if ZADF_SHOOT_THROUGH_ALLIES is enabled.
	// Ignore this if this was triggered by P_LinePickActor.
	if (( !data->bIsLinePick ) && ( PLAYER_CannotAffectAllyWith( data->Caller, res.Actor, data->pPuff, ZADF_SHOOT_THROUGH_ALLIES )))
	{
		return TRACE_Skip;
	}

	return TRACE_Stop;
}

//==========================================================================
//
// P_LineAttack
//
// if damage == 0, it is just a test trace that will leave linetarget set
//
//==========================================================================

AActor *P_LineAttack(AActor *t1, angle_t angle, fixed_t distance,
	int pitch, int damage, FName damageType, const PClass *pufftype, int flags, FTranslatedLineTarget *victim, int *actualdamage)
{
	// [rc4l] features/net-session: fua_unlagged_report's record of a client's own shot, where it finds the other players.
	// [Kaori-Chani] And the angle and pitch it fires at, each player where this client draws them.
	zx::netsession::NoteClientShot( t1, angle, pitch, zx::netsnapshot::DrawnPlayerActor,
		zx::netsnapshot::ShownAtCommand );

	// [BB] The only reason the client should try to execute P_LineAttack, is the online hitscan decal fix.
	// [CK] And also predicted puffs and blood decals.
	if ( NETWORK_InClientMode()
		&& cl_hitscandecalhack == false
		&& CLIENT_ShouldPredictPuffs( ) == false )
	{
		return NULL;
	}
	fixed_t vx, vy, vz, shootz;
	FTraceResults trace;
	Origin TData;
	TData.Caller = t1;
	angle_t srcangle = angle;
	int srcpitch = pitch;
	bool killPuff = false;
	AActor *puff = NULL;
	int pflag = 0;
	int puffFlags = (flags & LAF_ISMELEEATTACK) ? PF_MELEERANGE : 0;
	if (flags & LAF_NORANDOMPUFFZ)
		puffFlags |= PF_NORANDOMZ;

	if (victim != NULL)
	{
		*victim = FTranslatedLineTarget();
	}
	if (actualdamage != NULL)
	{
		*actualdamage = 0;
	}

	angle >>= ANGLETOFINESHIFT;
	pitch = (angle_t)(pitch) >> ANGLETOFINESHIFT;

	vx = FixedMul(finecosine[pitch], finecosine[angle]);
	vy = FixedMul(finecosine[pitch], finesine[angle]);
	vz = -finesine[pitch];

	// [Spleen]
	// [Kaori-Chani] A no-interact shot aims a missile, which leaves from the shooter's body.
	UNLAGGED_Reconcile( t1, !(flags & LAF_NOINTERACT) );

	// [MGOOOOOO] every attack's height, mirrored by features/reverse-gravity
	shootz = zx::accurateaim::HitscanZ(t1);	// [Doruk-Aksoy] or the eye's, under sv_accuratecrosshair
	if (t1->player != NULL)
	{
		if (damageType == NAME_Melee || damageType == NAME_Hitscan)
		{
			// this is coming from a weapon attack function which needs to transfer information to the obituary code,
			// We need to preserve this info from the damage type because the actual damage type can get overridden by the puff
			pflag = DMG_PLAYERATTACK;
		}
	}

	// We need to check the defaults of the replacement here
	AActor *puffDefaults = GetDefaultByType(pufftype->GetReplacement());

	// [AK] Remember the puff actor that is supposed to spawn with this hitscan.
	TData.pPuff = puffDefaults;
	TData.bIsLinePick = false;

	TData.hitGhosts = (t1->player != NULL &&
		t1->player->ReadyWeapon != NULL &&
		(t1->player->ReadyWeapon->flags2 & MF2_THRUGHOST)) ||
		(puffDefaults && (puffDefaults->flags2 & MF2_THRUGHOST));

	TData.hitSameSpecies = (puffDefaults && (puffDefaults->flags6 & MF6_MTHRUSPECIES));
	// [Doruk-Aksoy] uzdoom@62afe5f0a9 spawns the puff for these and destroys it; its class's defaults say the same without the spawn.
	TData.puffThru = zx::thrubits::ComputePuffThru(puffDefaults->flags2.GetValue(), puffDefaults->flags6.GetValue(), puffDefaults->flags7.GetValue(),
		puffDefaults->flags8.GetValue(), puffDefaults->ThruBits);
	TData.puffSpecies = TData.puffThru.thruSpecies ? AActor::SpeciesOfType(pufftype->GetReplacement()) : FName(NAME_None);
	TData.spectral = (puffDefaults && (puffDefaults->flags4 & MF4_SPECTRAL));

	// if the puff uses a non-standard damage type, this will override default, hitscan and melee damage type.
	// All other explicitly passed damage types (currenty only MDK) will be preserved.
	if ((damageType == NAME_None || damageType == NAME_Melee || damageType == NAME_Hitscan) &&
		puffDefaults != NULL && puffDefaults->DamageType != NAME_None)
	{
		damageType = puffDefaults->DamageType;
	}

	// [Doruk-Aksoy] uzdoom@10fabc3ab7 and uzdoom@02064437c5: a no-interact shot activates no line.
	const bool nointeract = (flags & LAF_NOINTERACT) != 0;
	int tflags;
	if (nointeract || (puffDefaults != NULL && puffDefaults->flags6 & MF6_NOTRIGGER)) tflags = TRACE_NoSky;
	else tflags = TRACE_NoSky | TRACE_Impact;

	// [Spleen]
	const bool hitSomething = Trace(t1->x, t1->y, shootz, t1->Sector, vx, vy, vz, distance,
		MF_SHOOTABLE, ML_BLOCKEVERYTHING | ML_BLOCKHITSCAN, t1, trace,
		tflags, CheckForActor, &TData);

	// [rc4l] features/net-session: fua_unlagged_report's record of the trace, the others still where unlagged put them.
	// [Doruk-Aksoy] A no-interact shot only aims a missile, so the report never counts it.
	if (!nointeract)
	{
		zx::netsession::NoteServerShot( t1,
			( hitSomething && trace.HitType == TRACE_HitActor ) ? trace.Actor : NULL,
			srcangle, srcpitch, distance );
		// [Kaori-Chani] features/net-snapshot: a mirror, hit or near the shot's line, is logged by
		// its snapshot id, the NetID.
		zx::netsession::NoteClientTrace( t1, zx::netsnapshot::ClientShotHit( t1,
			( hitSomething && trace.HitType == TRACE_HitActor ) ? trace.Actor : NULL ),
			srcangle, distance, zx::netsnapshot::NetIDOf );
	}

	// [Spleen]
	UNLAGGED_Restore( t1 );

	// [Doruk-Aksoy] features/portals: what follows happens on the side the shot ended on, where it flies the way its portals turned it.
	angle += trace.PortalTurn;
	srcangle += trace.PortalTurn;
	if (victim != NULL)
	{
		victim->x = trace.SrcX;
		victim->y = trace.SrcY;
		victim->turn = trace.PortalTurn;
		victim->unlinked = trace.unlinked;
	}

	const fixedvec2 shotstart = { trace.SrcX, trace.SrcY };
	const fixedvec2 *const shotfrom = trace.relocated ? &shotstart : NULL;	// [Doruk-Aksoy] features/portals: what its puff faces

	// [Doruk-Aksoy] uzdoom@10fabc3ab7: the stand-in puff alone, where the shot lands, never sent to clients.
	if (nointeract)
	{
		if (NETWORK_InClientMode())
			return NULL;
		const NoInteractPuff spot = ComputeNoInteractPuff(hitSomething, hitSomething && trace.HitType == TRACE_HitActor,
			trace.Distance.Raw(), (i_compatflags & COMPATF_HITSCAN) != 0);
		const fixedvec3 at = ShotPoint(trace, fixed_t::FromRaw(spot.distance));
		return P_SpawnPuff(t1, pufftype, at.x, at.y, at.z,
			angle - (spot.facesShooterSide ? ANG90 : ANG180), spot.updown, puffFlags | (spot.hitThing ? PF_HITTHING : 0),
			spot.hitThing ? trace.Actor : NULL, false, shotfrom);
	}

	if (!hitSomething)
	{ // hit nothing
		// [BB] No decal will be spawned, so the client stops here.
		// [CK] But continue on if we want clientside puffs since it may occur.
		if ( NETWORK_InClientMode() && CLIENT_ShouldPredictPuffs( ) == false )
			return NULL;

		if (puffDefaults == NULL)
		{
		}
		else if (puffDefaults->Ext().ActiveSound)
		{ // Play miss sound
			S_Sound(t1, CHAN_WEAPON, puffDefaults->Ext().ActiveSound, 1, ATTN_NORM);

			// [BC] Play the hit sound to clients.
			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				SERVERCOMMANDS_SoundActor( t1, CHAN_WEAPON, S_GetName( puffDefaults->Ext().ActiveSound ), 1, ATTN_NORM );
		}
		if (puffDefaults != NULL && puffDefaults->flags3 & MF3_ALWAYSPUFF)
		{ // Spawn the puff anyway
			puff = P_SpawnPuff(t1, pufftype, trace.X, trace.Y, trace.Z, angle - ANG180, 2, puffFlags, NULL, true, shotfrom);

			// [CK] We don't want this function returning an actor if it's a
			// client predicting. The client would be done regardless.
			if ( NETWORK_InClientMode() )
				return NULL;
		}
		else
		{
			return NULL;
		}
	}
	else
	{
		fixed_t hitx = 0, hity = 0, hitz = 0;

		if (trace.HitType != TRACE_HitActor)
		{
			// [Doruk-Aksoy] features/destructible: the geometry the shot ended on takes its damage, on the server.
			zx::destructible::GeometryLineAttack(trace, t1, damage);

			// [BB] The client only spawns decals, no puffs.
			// [CK] Now there is an option for clientside puffs.
			if ( ( NETWORK_InClientMode() == false ) || CLIENT_ShouldPredictPuffs( ) )
			{
				// position a bit closer for puffs
				if (trace.HitType != TRACE_HitWall || trace.Line->special != Line_Horizon)
				{
					const fixedvec3 closer = ShotPoint(trace, trace.Distance - 4 * FRACUNIT);
					puff = P_SpawnPuff(t1, pufftype, closer.x, closer.y, closer.z, angle - ANG90, 0, puffFlags, NULL, true, shotfrom);
				}
			}

			// [CK] If we don't want decals, stop before entering.
			if ( NETWORK_InClientMode() && cl_hitscandecalhack == false ) 
				return NULL;

			// [RH] Spawn a decal
			// [rc4l] features/decals: a floor or ceiling hit is marked too, beside the game's own handling of it and never instead of it.
			const bool fuaHitWall = ( trace.HitType == TRACE_HitWall && trace.Line->special != Line_Horizon );
			const bool fuaHitFlat = ( trace.HitType == TRACE_HitFloor || trace.HitType == TRACE_HitCeiling );
			const bool fuaMarks = !(flags & LAF_NOIMPACTDECAL) && !(puffDefaults->flags7 & MF7_NODECAL);
			if ((fuaHitWall || fuaHitFlat) && fuaMarks)
			{
				AActor *decalSource;
				// [TN] If the actor or weapon has a decal defined, use that one.
				if (t1->Ext().DecalGenerator != NULL ||
					(t1->player != NULL && t1->player->ReadyWeapon != NULL && t1->player->ReadyWeapon->Ext().DecalGenerator != NULL))
				{
					// [ZK] If puff has FORCEDECAL set, do not use the weapon's decal
					if (zx::decals::ComputeMarksWithPuff(puffDefaults->flags7 & MF7_FORCEDECAL, puff != NULL, puff != NULL && puff->Ext().DecalGenerator != NULL))
						decalSource = puff;
					else
						decalSource = t1;
				}
				// Else, look if the bulletpuff has a decal defined.
				else if (puff != NULL && puff->Ext().DecalGenerator)
				{
					decalSource = puff;
				}
				// [BB] Clients dont' spawn the puff, so we have to look if the default puff has a decal defined.
				else if( NETWORK_InClientMode()
							&& pufftype && (GetDefaultByType (pufftype) != NULL) && GetDefaultByType (pufftype)->Ext().DecalGenerator)
				{
					decalSource = GetDefaultByType (pufftype);
				}
				else
				{
					decalSource = t1;
				}

				zx::decals::MarkShot(t1, trace, zx::decals::kSourceHitscan, decalSource);
			}
			// [rc4l] Stock's splash test exactly: only a wall decal stands in for it, so a marked floor still splashes.
			if (!(fuaHitWall && fuaMarks) && puff != NULL &&
				trace.CrossedWater == NULL &&
				trace.Sector->heightsec == NULL &&
				trace.HitType == TRACE_HitFloor)
			{
				// [CK] We are not predicting water splashes.
				if ( NETWORK_InClientMode() )
					return NULL;

				// Using the puff's position is not accurate enough.
				// Instead make it splash at the actual hit position
				const fixedvec3 hit = ShotPoint(trace, trace.Distance);
				hitx = hit.x;
				hity = hit.y;
				hitz = hit.z;
				P_HitWater(puff, P_PointInSector(hitx, hity), hitx, hity, hitz);
			}
			// [BB] Decal has been spawned, so the client stops here. 
			if ( NETWORK_InClientMode() )
			{
				return NULL;
			}
		}
		else
		{
			// [BB] No decal will be spawned, so the client stops here.
			// [CK] Also exit if we don't want puffs, or blood decals.
			if ( NETWORK_InClientMode()
					&& CLIENT_ShouldPredictPuffs( ) == false
					&& cl_hitscandecalhack == false )
				return NULL;

			bool bloodsplatter = (t1->flags5 & MF5_BLOODSPLATTER) ||
				(t1->player != NULL &&	t1->player->ReadyWeapon != NULL &&
				(t1->player->ReadyWeapon->WeaponFlags & WIF_AXEBLOOD));

			bool axeBlood = (t1->player != NULL &&
				t1->player->ReadyWeapon != NULL &&
				(t1->player->ReadyWeapon->WeaponFlags & WIF_AXEBLOOD));

			// Hit a thing, so it could be either a puff or blood
			fixed_t dist = trace.Distance;
			// position a bit closer for puffs/blood if using compatibility mode.
			if (i_compatflags & COMPATF_HITSCAN) dist -= 10 * FRACUNIT;
			const fixedvec3 hit = ShotPoint(trace, dist);
			hitx = hit.x;
			hity = hit.y;
			hitz = hit.z;

			// [BB] If reconciliation moved the actor we hit, move the hit accordingly.
			hitx += trace.unlaggedHitOffset[0];
			hity += trace.unlaggedHitOffset[1];
			hitz += trace.unlaggedHitOffset[2];

			

			// Spawn bullet puffs or blood spots, depending on target type.
			// [CK] We don't want to enter here unless we're predicting puffs.
			if (((puffDefaults != NULL && puffDefaults->flags3 & MF3_PUFFONACTORS) ||
				(trace.Actor->flags & MF_NOBLOOD) ||
				(trace.Actor->flags2 & (MF2_INVULNERABLE | MF2_DORMANT)))
				&& ( NETWORK_InClientMode() == false || CLIENT_ShouldPredictPuffs( ) ) )
			{
				if (!(trace.Actor->flags & MF_NOBLOOD))
					puffFlags |= PF_HITTHINGBLEED;

				// We must pass the unreplaced puff type here 
				puff = P_SpawnPuff(t1, pufftype, hitx, hity, hitz, angle - ANG180, 2, puffFlags | PF_HITTHING, trace.Actor, true, shotfrom);
			}

			// [CK] The client by this point has predicted their desired
			// puff and should only be here if they want puff prediction,
			// so we can exit. We will only continue on if we want blood decals.
			if ( NETWORK_InClientMode() && cl_hitscandecalhack == false )
				return NULL;

			// Allow puffs to inflict poison damage, so that hitscans can poison, too.
			// [EP] Skip this for clients.
			if ( ( NETWORK_InClientMode( ) == false ) && puffDefaults != NULL && puffDefaults->Ext().PoisonDamage > 0 && puffDefaults->Ext().PoisonDuration != INT_MIN)
			{
				P_PoisonMobj(trace.Actor, puff ? puff : t1, t1, puffDefaults->Ext().PoisonDamage, puffDefaults->Ext().PoisonDuration, puffDefaults->Ext().PoisonPeriod, puffDefaults->Ext().PoisonDamageType);
			}

			// [GZ] If MF6_FORCEPAIN is set, we need to call P_DamageMobj even if damage is 0!
			// Note: The puff may not yet be spawned here so we must check the class defaults, not the actor.
			int newdam = damage;
			// [EP] Skip this for clients.
			if ( ( NETWORK_InClientMode( ) == false ) && (damage || (puffDefaults != NULL && puffDefaults->flags6 & MF6_FORCEPAIN)))
			{
				int dmgflags = DMG_INFLICTOR_IS_PUFF | pflag;
				// Allow MF5_PIERCEARMOR on a weapon as well.
				if (t1->player != NULL && (dmgflags & DMG_PLAYERATTACK) && t1->player->ReadyWeapon != NULL &&
					t1->player->ReadyWeapon->flags5 & MF5_PIERCEARMOR)
				{
					dmgflags |= DMG_NO_ARMOR;
				}
				
				if (puff == NULL)
				{
					// Since the puff is the damage inflictor we need it here 
					// regardless of whether it is displayed or not.
					// [BB] In case the puff has a custom obituary, the clients need to spawn it too.
					const bool bTellClientToSpawn = pufftype && ( pufftype->Meta.GetMetaString (AMETA_Obituary) != NULL );
					puff = P_SpawnPuff(t1, pufftype, hitx, hity, hitz, angle - ANG180, 2, puffFlags | PF_HITTHING | PF_TEMPORARY, NULL, bTellClientToSpawn, shotfrom);
					killPuff = true;
				}
				if (trace.unlinked) dmgflags |= DMG_USEANGLE;
				newdam = P_DamageMobj(trace.Actor, puff ? puff : t1, t1, damage, damageType, dmgflags, srcangle);
				if (actualdamage != NULL)
				{
					*actualdamage = newdam;
				}
			}
			if (!(puffDefaults != NULL && puffDefaults->flags3&MF3_BLOODLESSIMPACT))
			{
				// [CK] Do not perform if we are a client.
				if (!bloodsplatter && !axeBlood &&
					!(trace.Actor->flags & MF_NOBLOOD) &&
					!(trace.Actor->flags2 & (MF2_INVULNERABLE | MF2_DORMANT)) &&
					NETWORK_InClientMode() == false )
				{
					P_SpawnBlood(hitx, hity, hitz, angle - ANG180, newdam > 0 ? newdam : damage, trace.Actor);
				}

				if (damage)
				{
					// [CK] Do not do any blood splatters, that is not the function
					// we intend to predict with blood decals.
					if ((bloodsplatter || axeBlood) && NETWORK_InClientMode() == false )
					{
						if (!(trace.Actor->flags&MF_NOBLOOD) &&
							!(trace.Actor->flags2&(MF2_INVULNERABLE | MF2_DORMANT)))
						{
							if (axeBlood)
							{
								P_BloodSplatter2(hitx, hity, hitz, trace.Actor);
							}
							if (pr_lineattack() < 192)
							{
								P_BloodSplatter(hitx, hity, hitz, trace.Actor);
							}
						}
					}

					// [BC] If the attacker is a player and struck another player, flag it.
					if (( trace.Actor->player ) && ( t1->player ) && ( t1->IsTeammate( trace.Actor ) == false ))
						t1->player->bStruckPlayer = true;

					// [RH] Stick blood to walls
					P_TraceBleed(newdam > 0 ? newdam : damage, trace.X, trace.Y, trace.Z,
						trace.Actor, srcangle, srcpitch);
				}
			}
			if (victim != NULL)
			{
				victim->linetarget = trace.Actor;
			}
		}
		if (trace.Crossed3DWater || trace.CrossedWater)
		{
			// [CK] We do not want to predict splashes right now. This puff is
			// destroyed further down, so we can assume it would be bad to do
			// any prediction here.
			if ( NETWORK_InClientMode() )
				return NULL;

			if (puff == NULL)
			{ // Spawn puff just to get a mass for the splash
				// [TP] Parameters to vict and bTellClientToSpawn were added here.
				puff = P_SpawnPuff(t1, pufftype, hitx, hity, hitz, angle - ANG180, 2, puffFlags | PF_HITTHING | PF_TEMPORARY, NULL, false, shotfrom);
				killPuff = true;
			}
			SpawnDeepSplash(t1, trace, puff);
		}
	}

	// [CK] In case the client ever gets this far, it should end now.
	if ( NETWORK_InClientMode() )
		return NULL;

	if (killPuff && puff != NULL)
	{
		// [BB] Remove the temporary puff from the clients.
		if (( NETWORK_GetState( ) == NETSTATE_SERVER ) && ( puff->NetID != 0 ))
			SERVERCOMMANDS_DestroyThing( puff );

		puff->Destroy();
		puff = NULL;
	}
	return puff;
}

AActor *P_LineAttack(AActor *t1, angle_t angle, fixed_t distance,
	int pitch, int damage, FName damageType, FName pufftype, int flags, FTranslatedLineTarget *victim, int *actualdamage)
{
	const PClass * type = PClass::FindClass(pufftype);
	if (victim != NULL)
	{
		*victim = FTranslatedLineTarget();
	}
	if (type == NULL)
	{
		Printf("Attempt to spawn unknown actor type '%s'\n", pufftype.GetChars());
	}
	else
	{
		return P_LineAttack(t1, angle, distance, pitch, damage, damageType, type, flags, victim, actualdamage);
	}
	return NULL;
}

//==========================================================================
//
// P_LinePickActor
//
//==========================================================================

AActor *P_LinePickActor(AActor *t1, angle_t angle, fixed_t distance, int pitch,
						DWORD actorMask, DWORD wallMask)
{
	fixed_t vx, vy, vz, shootz;
	
	angle >>= ANGLETOFINESHIFT;
	pitch = (angle_t)(pitch) >> ANGLETOFINESHIFT;

	vx = FixedMul(finecosine[pitch], finecosine[angle]);
	vy = FixedMul(finecosine[pitch], finesine[angle]);
	vz = -finesine[pitch];

	// [MGOOOOOO] every attack's height, mirrored by features/reverse-gravity
	shootz = zx::accurateaim::HitscanZ(t1);	// [Doruk-Aksoy] or the eye's, under sv_accuratecrosshair

	FTraceResults trace;
	Origin TData;
	
	TData.Caller = t1;
	TData.hitGhosts = true;
	
	// [AK] Explicity set hitSameSpecies to false. We are allowed to pick actors that are the
	// same species, but this isn't always the case if called by the server.
	// This doesn't spawn a puff actor, but indicate that this is a line pick hitscan.
	TData.hitSameSpecies = false;
	TData.puffThru = zx::thrubits::PuffThru{ false, false, false, false, 0 };
	TData.puffSpecies = NAME_None;
	TData.spectral = false;
	TData.pPuff = NULL;
	TData.bIsLinePick = true;

	if (Trace(t1->x, t1->y, shootz, t1->Sector, vx, vy, vz, distance,
		actorMask, wallMask, t1, trace, TRACE_NoSky | TRACE_PortalRestrict, CheckForActor, &TData))
	{
		if (trace.HitType == TRACE_HitActor)
		{
			return trace.Actor;
		}
	}

	return NULL;
}

//==========================================================================
//
//
//
//==========================================================================

void P_TraceBleed(int damage, fixed_t x, fixed_t y, fixed_t z, AActor *actor, angle_t angle, int pitch)
{
	if (!cl_bloodsplats)
		return;

	const char *bloodType = "BloodSplat";
	int count;
	int noise;


	if ((actor->flags & MF_NOBLOOD) ||
		(actor->flags5 & MF5_NOBLOODDECALS) ||
		(actor->flags2 & (MF2_INVULNERABLE | MF2_DORMANT)) ||
		(actor->player && actor->player->cheats & CF_GODMODE))
	{
		return;
	}
	if (damage < 15)
	{	// For low damages, there is a chance to not spray blood at all
		if (damage <= 10)
		{
			if (pr_tracebleed() < 160)
			{
				return;
			}
		}
		count = 1;
		noise = 18;
	}
	else if (damage < 25)
	{
		count = 2;
		noise = 19;
	}
	else
	{	// For high damages, there is a chance to spray just one big glob of blood
		if (pr_tracebleed() < 24)
		{
			bloodType = "BloodSmear";
			count = 1;
			noise = 20;
		}
		else
		{
			count = 3;
			noise = 20;
		}
	}

	for (; count; --count)
	{
		FTraceResults bleedtrace;

		angle_t bleedang = (angle + ((pr_tracebleed() - 128) << noise)) >> ANGLETOFINESHIFT;
		angle_t bleedpitch = (angle_t)(pitch + ((pr_tracebleed() - 128) << noise)) >> ANGLETOFINESHIFT;
		fixed_t vx = FixedMul(finecosine[bleedpitch], finecosine[bleedang]);
		fixed_t vy = FixedMul(finecosine[bleedpitch], finesine[bleedang]);
		fixed_t vz = -finesine[bleedpitch];

		if (Trace(x, y, z, actor->Sector,
			vx, vy, vz, 172 * FRACUNIT, 0, ML_BLOCKEVERYTHING, actor,
			bleedtrace, TRACE_NoSky))
		{
			// [rc4l] features/decals: blood marks the wall, floor or ceiling its trace reached, refused on a server as every impact is.
			if (bleedtrace.HitType == TRACE_HitWall || bleedtrace.HitType == TRACE_HitFloor || bleedtrace.HitType == TRACE_HitCeiling)
			{
				PalEntry bloodcolor = actor->GetBloodColor();
				if (bloodcolor != 0)
				{
					bloodcolor.r >>= 1;	// the full color is too bright for blood decals
					bloodcolor.g >>= 1;
					bloodcolor.b >>= 1;
					bloodcolor.a = 1;
				}
				zx::decals::MarkBlood(bloodType, bleedtrace, bleedtrace.Vx, bleedtrace.Vy, bleedtrace.Vz, bloodcolor);
			}
		}
	}
}

void P_TraceBleed(int damage, AActor *target, angle_t angle, int pitch)
{
	P_TraceBleed(damage, target->x, target->y, target->z + target->height / 2,
		target, angle, pitch);
}

//==========================================================================
//
//
//
//==========================================================================

void P_TraceBleed(int damage, AActor *target, AActor *missile)
{
	int pitch;

	if (target == NULL || missile->flags3 & MF3_BLOODLESSIMPACT)
	{
		return;
	}

	if (missile->velz != 0)
	{
		double aim;

		aim = atan((double)missile->velz / (double)missile->AproxDistance(target));
		pitch = -(int)(aim * ANGLE_180 / PI);
	}
	else
	{
		pitch = 0;
	}
	P_TraceBleed(damage, target->x, target->y, target->z + target->height / 2,
		target, missile->AngleTo(target),
		pitch);
}

//==========================================================================
//
//
//
//==========================================================================

void P_TraceBleed(int damage, AActor *target)
{
	if (target != NULL)
	{
		fixed_t one = pr_tracebleed() << 24;
		fixed_t two = (pr_tracebleed() - 128) << 16;

		P_TraceBleed(damage, target->x, target->y, target->z + target->height / 2,
			target,(angle_t)( one),(int)( two));
	}
}

void P_TraceBleed(int damage, const FTranslatedLineTarget &target, AActor *source)
{
	if (target.unlinked) P_TraceBleed(damage, target, target.AttackAngle(source), 0);
	else P_TraceBleed(damage, target.linetarget, source);
}

int P_DamageLineTarget(const FTranslatedLineTarget &target, AActor *inflictor, AActor *source, int damage, FName mod, int flags)
{
	return P_DamageMobj(target, inflictor, source, damage, mod, target.unlinked ? flags | DMG_USEANGLE : flags, target.unlinked ? target.AttackAngle(source) : 0);
}

//==========================================================================
//
// [RH] Rail gun stuffage
//
//==========================================================================

struct SRailHit
{
	AActor *HitActor;
	fixedvec3 Pos;	// [Doruk-Aksoy] features/portals: on the hit actor's side, as is the angle
	fixedvec2 From;	// uzdoom: where the rail itself came from as that side sees it, which its puff faces
	angle_t Turn;
	bool unlinked;
};
struct RailData
{
	TArray<SRailHit> RailHits;
	TArray<FRailSegment> Trail;	// [Doruk-Aksoy] a stretch of the rail's way for each side of a portal it went through
	bool StopAtOne;
	bool StopAtInvul;
	bool ThruSpecies;
	// [Doruk-Aksoy] uzdoom@2d4eb8dde4: the hits the rail stops after, 0 for none.
	int limit;
	// [Doruk-Aksoy] features/thru-bits: what an ALLOWTHRUFLAGS puff lets the rail pass, and the puff's species.
	zx::thrubits::PuffThru puffThru;
	FName puffSpecies;

	// [AK] Added caller and hitscan puff actor pointers.
	AActor *pCaller;
	AActor *pPuff;
};

// [Doruk-Aksoy] Whether the rail flies through an actor, which ProcessRailHit and the rail's sight line (features/accurate-aim) both ask.
static bool RailPasses(AActor *met, const void *userdata)
{
	const RailData *data = (const RailData *)userdata;

	// [AK] Check if this player can shoot through their teammates if ZADF_SHOOT_THROUGH_ALLIES is enabled.
	if ( PLAYER_CannotAffectAllyWith( data->pCaller, met, data->pPuff, ZADF_SHOOT_THROUGH_ALLIES ))
	{
		return true;
	}

	// [Doruk-Aksoy] features/thru-bits: before the invulnerable stop, as in UZDoom's ProcessRailHit.
	if (zx::thrubits::ComputePuffPasses(data->puffThru, met->ThruBits, (met->flags3 & MF3_GHOST) != 0,
		[&] { return met->GetSpecies() == data->puffSpecies; }))
	{
		return true;
	}

	// Invulnerable things completely block the shot
	if (data->StopAtInvul && met->flags2 & MF2_INVULNERABLE)
	{
		return false;
	}

	// Skip actors with the same species if the puff has MTHRUSPECIES.
	return data->ThruSpecies && met->GetSpecies() == data->pCaller->GetSpecies();
}

static ETraceStatus ProcessRailHit(FTraceResults &res, void *userdata)
{
	RailData *data = (RailData *)userdata;
	if (res.HitType == TRACE_CrossingPortal)
	{
		const fixedvec3 out = { res.SrcX + FixedMul(res.Vx, res.Distance), res.SrcY + FixedMul(res.Vy, res.Distance), res.SrcZ + FixedMul(res.Vz, res.Distance) };
		data->Trail.Last().end = FVector3(FIXED2FLOAT(res.X), FIXED2FLOAT(res.Y), FIXED2FLOAT(res.Z));
		const FRailSegment next = { FVector3(FIXED2FLOAT(out.x), FIXED2FLOAT(out.y), FIXED2FLOAT(out.z)), FVector3(0, 0, 0) };
		data->Trail.Push(next);
		return TRACE_Continue;
	}
	if (res.HitType != TRACE_HitActor)
	{
		return TRACE_Stop;
	}

	if (RailPasses(res.Actor, data))
	{
		return TRACE_Skip;
	}

	// Invulnerable things completely block the shot
	if (data->StopAtInvul && res.Actor->flags2 & MF2_INVULNERABLE)
	{
		return TRACE_Stop;
	}

	// Save this thing for damaging later, and continue the trace
	SRailHit newhit;
	newhit.HitActor = res.Actor;
	newhit.Pos = ShotPoint(res, res.Distance - 10 * FRACUNIT);	// put blood in front
	newhit.From = { res.SrcX, res.SrcY };
	newhit.Turn = res.PortalTurn;
	newhit.unlinked = res.unlinked;
	data->RailHits.Push(newhit);

	// [Doruk-Aksoy] uzdoom: a +STOPRAILS actor takes the rail and stops it, as does its limit-th hit (features/decorate-uzdoom).
	return ComputeRailHitStops(data->StopAtOne, (res.Actor->flags8 & MF8_STOPRAILS) != 0, data->limit, data->RailHits.Size()) ? TRACE_Stop : TRACE_Continue;
}

//==========================================================================
//
// [Doruk-Aksoy] The height a rail fires from, which the shadow check of a rail's aim traces from too.
//
//==========================================================================
// [MGOOOOOO] Every hitscan and aim fires from it too, measured from the shooter's feet and turned down from its top when reversed (features/reverse-gravity).
fixed_t P_RailShootZ(const AActor *source, fixed_t offset_z, int flags)
{
	fixed_t fromFeet = (source->height >> 1) + offset_z;

	if (!(flags & RAF_CENTERZ))
	{
		// [BB] In ST, right after a map change, mo apparently can be zero.
		if (source->player != NULL && source->player->mo != NULL)
		{
			fromFeet += FixedMul(source->player->mo->AttackZOffset, source->player->crouchfactor);
		}
		else
		{
			fromFeet += 8 * FRACUNIT;
		}
	}
	return zx::reversegravity::AttackZ(source, fromFeet);
}

//==========================================================================
//
//
//
//==========================================================================
void P_RailAttack(const FRailParams &railParams)
{
	// [MGOOOOOO] features/reverse-gravity: a half-turned shooter's side offset and its turn and pitch off its aim turn over with it.
	FRailParams p = railParams;
	p.offset_xy = zx::reversegravity::BodySide(p.source, p.offset_xy);
	p.angleoffset = zx::reversegravity::BodyTurn(p.source, p.angleoffset);
	p.pitchoffset = zx::reversegravity::BodyTurn(p.source, p.pitchoffset);
	AActor *source = p.source;
	const PClass *puffclass = p.puff;
	int damage = p.damage;
	fixed_t vx, vy, vz;
	angle_t angle, pitch;
	fixed_t x1, y1;
	FVector3 start, end;
	FTraceResults trace;
	fixed_t shootz;

	// [Spleen]
	UNLAGGED_Reconcile( source );

	if (puffclass == NULL) puffclass = PClass::FindClass(NAME_BulletPuff);

	pitch = ((angle_t)(-source->pitch) + p.pitchoffset) >> ANGLETOFINESHIFT;
	angle = (source->angle + p.angleoffset) >> ANGLETOFINESHIFT;

	vx = FixedMul(finecosine[pitch], finecosine[angle]);
	vy = FixedMul(finecosine[pitch], finesine[angle]);
	vz = finesine[pitch];

	x1 = source->x;
	y1 = source->y;

	shootz = P_RailShootZ(source, p.offset_z, p.flags);

	angle = ((source->angle + p.angleoffset) - ANG90) >> ANGLETOFINESHIFT;
	x1 += p.offset_xy * finecosine[angle];
	y1 += p.offset_xy * finesine[angle];
	sector_t *const startsector = P_PortalOffset(source->x, source->y, x1, y1) ? P_PointInSector(x1, y1) : source->Sector;

	RailData rail_data;

	rail_data.StopAtOne = !!(p.flags & RAF_NOPIERCE);
	rail_data.limit = p.limit;
	// [Doruk-Aksoy] uzdoom@4d6532d303: every puff of a NORANDOMPUFFZ rail keeps the hit's height.
	const int basePuffFlags = (p.flags & RAF_NORANDOMPUFFZ) ? PF_NORANDOMZ : 0;
	start.X = FIXED2FLOAT(x1);
	start.Y = FIXED2FLOAT(y1);
	start.Z = FIXED2FLOAT(shootz);

	int flags;

	assert(puffclass != NULL);		// Because we set it to a default above
	AActor *puffDefaults = GetDefaultByType(puffclass->GetReplacement()); //Contains all the flags such as FOILINVUL, etc.

	flags = (puffDefaults->flags6 & MF6_NOTRIGGER) ? TRACE_ReportPortals : TRACE_PCross | TRACE_Impact | TRACE_ReportPortals;
	const FRailSegment first = { start, start };
	rail_data.Trail.Push(first);
	rail_data.StopAtInvul = (puffDefaults->flags3 & MF3_FOILINVUL) ? false : true;
	rail_data.ThruSpecies = (puffDefaults->flags6 & MF6_MTHRUSPECIES) ? true : false;
	rail_data.puffThru = zx::thrubits::ComputePuffThru(puffDefaults->flags2.GetValue(), puffDefaults->flags6.GetValue(), puffDefaults->flags7.GetValue(),
		puffDefaults->flags8.GetValue(), puffDefaults->ThruBits);
	rail_data.puffSpecies = rail_data.puffThru.thruSpecies ? AActor::SpeciesOfType(puffclass->GetReplacement()) : FName(NAME_None);

	// [AK] Remember the actor who fired the rail and the puff actor that is supposed to spawn.
	rail_data.pCaller = source;
	rail_data.pPuff = puffDefaults;

	// [Doruk-Aksoy] Ported from qzandronum@adec502db138d842629aee6ae5144742e496ab7b: under sv_accuratecrosshair the rail turns from its muzzle to what the eye sees along its aim.
	if (zx::accurateaim::Active(source))
	{
		const zx::accurateaim::Aim sight = { source->angle + p.angleoffset, (angle_t)source->pitch - p.pitchoffset };
		const zx::accurateaim::Aim turned = zx::accurateaim::FromMuzzle(source, sight, x1, y1, shootz, p.distance, ML_BLOCKEVERYTHING, RailPasses, &rail_data);
		p.angleoffset = turned.angle - source->angle;
		pitch = (0u - turned.pitch) >> ANGLETOFINESHIFT;
		angle = turned.angle >> ANGLETOFINESHIFT;
		vx = FixedMul(finecosine[pitch], finecosine[angle]);
		vy = FixedMul(finecosine[pitch], finesine[angle]);
		vz = finesine[pitch];
	}

	Trace(x1, y1, shootz, startsector, vx, vy, vz,
		p.distance, MF_SHOOTABLE, ML_BLOCKEVERYTHING, source, trace,
		flags, ProcessRailHit, &rail_data);

	// [Spleen]
	UNLAGGED_Restore( source );
	
	// Hurt anything the trace hit
	unsigned int i;
	FName damagetype = (puffDefaults == NULL || puffDefaults->DamageType == NAME_None) ? FName(NAME_Railgun) : puffDefaults->DamageType;

	// used as damage inflictor
	AActor *thepuff = NULL;

	if (puffclass != NULL) thepuff = Spawn(puffclass, source->x, source->y, source->z, ALLOW_REPLACE);

	// [Spleen] Don't do damage, don't award medals, don't spawn puffs,
	// and don't spawn blood in clients on a network.
	// [BB] Actually client spawn the puffs to draw decals / splashes.
	if ( NETWORK_InClientMode() == false )
	{
		for (i = 0; i < rail_data.RailHits.Size(); i++)
		{
			bool spawnpuff;
			bool bleed = false;

			int puffflags = basePuffFlags | PF_HITTHING;
			const SRailHit &hit = rail_data.RailHits[i];
			AActor *hitactor = hit.HitActor;
			const fixed_t x = hit.Pos.x, y = hit.Pos.y, z = hit.Pos.z;
			// [Doruk-Aksoy] features/portals: the way the rail flies where it meets this actor.
			const angle_t hitangle = source->angle + p.angleoffset + hit.Turn;

			// [rc4l] uzdoom@71ce4bcf0: a FOILINVUL puff must still draw blood on an
			// invulnerable target; only DORMANT unconditionally suppresses it.
			if ((hitactor->flags & MF_NOBLOOD) ||
				(hitactor->flags2 & MF2_DORMANT || ((hitactor->flags2 & MF2_INVULNERABLE) && !(puffDefaults->flags3 & MF3_FOILINVUL))))
			{
				spawnpuff = (puffclass != NULL);
			}
			else
			{
				spawnpuff = (puffclass != NULL && puffDefaults->flags3 & MF3_ALWAYSPUFF);
				puffflags |= PF_HITTHINGBLEED; // [XA] Allow for puffs to jump to XDeath state.
				if (!(puffDefaults->flags3 & MF3_BLOODLESSIMPACT))
				{
					bleed = true;
				}
			}
			if (spawnpuff)
			{
				P_SpawnPuff(source, puffclass, x, y, z, hitangle - ANG90, 1, puffflags, hitactor, true, &hit.From);
			}
			// [BC] Damage is server side.
			if ( NETWORK_InClientMode() == false )
			{
				// [BC/BB] Support for instagib.
				if ( instagib )
					damage = 999;

				// [RK] If the attack source is a player, send the DMG_PLAYERATTACK flag.
				// [rc4l] uzdoom@71ce4bcf0: pass the puff's FOILINVUL/FOILBUDDHA through, which
				// the old call dropped entirely. uzdoom@375c0ac73 then folded the poison check and
				// the flag reads under one puffDefaults guard -- the flag reads were dereferencing
				// it unconditionally, immediately after a line that admits it can be NULL.
				int dmgFlagPass = DMG_INFLICTOR_IS_PUFF | (source->player ? DMG_PLAYERATTACK : 0);
				if (puffDefaults != NULL)	// is this even possible?
				{
					if (puffDefaults->Ext().PoisonDamage > 0 && puffDefaults->Ext().PoisonDuration != INT_MIN)
					{
						P_PoisonMobj(hitactor, thepuff ? thepuff : source, source, puffDefaults->Ext().PoisonDamage, puffDefaults->Ext().PoisonDuration, puffDefaults->Ext().PoisonPeriod, puffDefaults->Ext().PoisonDamageType);
					}
					if (puffDefaults->flags3 & MF3_FOILINVUL) dmgFlagPass |= DMG_FOILINVUL;
					if (puffDefaults->flags7 & MF7_FOILBUDDHA) dmgFlagPass |= DMG_FOILBUDDHA;
				}
				if (hit.unlinked) dmgFlagPass |= DMG_USEANGLE;
				int newdam = P_DamageMobj(hitactor, thepuff ? thepuff : source, source, damage, damagetype, dmgFlagPass, hitangle);

				if (bleed)
				{
					P_SpawnBlood(x, y, z, hitangle - ANG180, newdam > 0 ? newdam : damage, hitactor);
					P_TraceBleed(newdam > 0 ? newdam : damage, x, y, z, hitactor, source->angle + hit.Turn, pitch);
				}
			}

			if (( hitactor->player ) && ( source->IsTeammate( hitactor ) == false ) && ( source->player ))
			{
				source->player->ulConsecutiveRailgunHits++;

				// If the player has made 2 straight consecutive hits with the railgun, award a medal.
				// Award a "Most Impressive" medal if they get 4+ straight hits. Otherwise, award an "Impressive" medal.
				if (( NETWORK_InClientMode( ) == false ) && (( source->player->ulConsecutiveRailgunHits % 2 ) == 0 ))
					MEDAL_GiveMedal( static_cast<ULONG>( source->player - players ), source->player->ulConsecutiveRailgunHits >= 4 ? "MostImpressive" : "Impressive" );
			}
		}
	}

	// [Doruk-Aksoy] features/destructible: the geometry the rail ended on takes its damage, on the server.
	zx::destructible::GeometryLineAttack(trace, source, damage);

	// Spawn a decal or puff at the point where the trace ended.
	// [rc4l] Ported from uzdoom@7bfbf612d9d8197c36bb77ab171005bce521a514: the endpoint puff now spawns
	// on floor/ceiling hits too, not only walls (older Zandronum was wall-only), and is destroyed when it
	// went into the sky (ComputeRailPuffInSky, unless the puff is MF3_SKYEXPLODE). The mark goes
	// wherever the puff does, judged by features/decals. Hit-type branching is the pure ComputeRailEndpointSpawn.
	const RailEndpointSpawn railEnd = ComputeRailEndpointSpawn(trace.HitType);
	AActor *endPuff = NULL;
	// [rc4l] Ported from zandronum@a8d26c5591fafdaa655603fc42e1198ecf860d5b: the puff whose decal a client that did not predict the rail marks with.
	const PClass *decalPuffClass = NULL;
	if (railEnd.puff && puffclass != NULL && puffDefaults->flags3 & MF3_ALWAYSPUFF)
	{
		// [rc4l] Ported from qzandronum@d33dacfb1ca1dfa3eef1989b1e5c6d5f8443ddce: pull the endpoint puff
		// 4 units back toward the shooter along the rail trajectory (vx,vy,vz) so it renders in front of
		// the surface instead of embedded in it -- otherwise a wall/ledge hit leaves the puff stuck in the
		// geometry. UZDoom spawns at the exact hit point and has no equivalent nudge.
		fixedvec3 at = { trace.X - FixedMul(trace.Vx, 4 * FRACUNIT), trace.Y - FixedMul(trace.Vy, 4 * FRACUNIT), trace.Z - FixedMul(trace.Vz, 4 * FRACUNIT) };
		if (trace.relocated) P_PortalOffset(trace.X, trace.Y, at.x, at.y);
		const fixedvec2 shotstart = { trace.SrcX, trace.SrcY };
		// [rc4l] Ported from zandronum@7d12f80d364050901f782f5e013f780956202611: clients hear of the puff only once it survived the sky, below.
		endPuff = P_SpawnPuff(source, puffclass, at.x, at.y, at.z, (source->angle + p.angleoffset + trace.PortalTurn) - ANG90, 1, basePuffFlags, NULL, false, &shotstart);
	}
	if (railEnd.decal)
	{
		// [rc4l] Ported from zandronum@7d12f80d364050901f782f5e013f780956202611: a client spawns no puff, so the puff class's own actor lends its decal.
		AActor *decalPuff = endPuff;
		if (decalPuff == NULL && zx::net::InClientMode() && railEnd.puff && (puffDefaults->flags3 & MF3_ALWAYSPUFF)) decalPuff = puffDefaults;
		// [rc4l] Ported from zandronum@deffd2fbd79203c4237bd511a2a97ff3626e699c: a FORCEDECAL puff with a decal of its own marks the surface in place of the shooter's weapon.
		const bool puffMarks = zx::decals::ComputeMarksWithPuff(puffDefaults->flags7 & MF7_FORCEDECAL, decalPuff != NULL, decalPuff != NULL && decalPuff->Ext().DecalGenerator != NULL);
		zx::decals::MarkShot(source, trace, zx::decals::kSourceRail, puffMarks ? decalPuff : NULL);
		// [rc4l] The spawned puff's class, never the stand-in's, since a class's default actor has no class of its own to ask (netrailpuff crashed a client so).
		if (puffMarks && decalPuff == endPuff) decalPuffClass = endPuff->GetClass();
	}
	// [rc4l] Ported from zandronum@2e629a9b7b960b49e722e8f183f57ba43c27e9c3: a wall puff on a horizon line went into the sky too.
	// [rc4l] Ported from zandronum@26d900809dfc306df34373129d97a3d6099b7c3e: a hit with no line is no horizon.
	if (endPuff != NULL && ComputeRailPuffInSky(trace.HitType, trace.Line != NULL && trace.Line->special == Line_Horizon,
		endPuff->floorpic == skyflatnum, endPuff->ceilingpic == skyflatnum, (endPuff->flags3 & MF3_SKYEXPLODE) != 0))
	{
		endPuff->Destroy();
	}
	// [Kaori-Chani] features/net-snapshot: not a routed puff, which reaches clients as an event
	// that this send would hand a NetID.
	else if (( endPuff != NULL ) && ( zx::netsnapshot::CosmeticRouted( endPuff ) == false ))
	{
		zx::netreplication::SendPuff(endPuff, source, endPuff->FindState(NAME_Crash) != NULL ? STATE_CRASH : STATE_SPAWN, 0);
	}
	if (thepuff != NULL)
	{
		if (trace.HitType == TRACE_HitFloor &&
			trace.CrossedWater == NULL &&
			trace.Sector->heightsec == NULL)
		{
			thepuff->SetOrigin(trace.X, trace.Y, trace.Z);
			P_HitWater(thepuff, trace.Sector);
		}
		if (trace.Crossed3DWater || trace.CrossedWater)
		{
			SpawnDeepSplash(source, trace, thepuff);
		}
		thepuff->Destroy();
	}

	// Draw the slug's trail.
	end.X = FIXED2FLOAT(trace.X);
	end.Y = FIXED2FLOAT(trace.Y);
	end.Z = FIXED2FLOAT(trace.Z);
	rail_data.Trail.Last().end = end;
	P_DrawRailTrail(source, rail_data.Trail, p.color1, p.color2, p.maxdiff, p.flags, p.spawnclass, source->angle + p.angleoffset, p.duration, p.sparsity, p.drift, p.SpiralOffset);

	// [BC] If we're the server, tell clients to create a railgun trail.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
	{
		const unsigned int playerIndex = source->player ? static_cast<unsigned>( source->player - players ) : MAXPLAYERS;
		SERVERCOMMANDS_WeaponRailgun( source, start, end, p.color1, p.color2, p.maxdiff, p.flags,
			p.angleoffset, p.spawnclass, p.duration, p.sparsity, p.drift, p.SpiralOffset, railEnd.decal, decalPuffClass, playerIndex,
			UNLAGGED_DrawRailClientside( source ) ? SVCF_SKIPTHISCLIENT : ServerCommandFlags( 0 ) );
	}
}

//==========================================================================
//
// [BB] P_RailAttackWithPossibleSpread
//
// Shoot a railgun with spread applied if necessary.
//
//==========================================================================

void P_RailAttackWithPossibleSpread (FRailParams p)
{
	AActor *source = p.source;
	// [BB] Sanity check.
	if ( source == NULL )
		return;

	// [BC]
	LONG	lOuterColor;
	LONG	lInnerColor;

	// [BC] If this is a player, use the player's custom colors.
	// [BB] Only apply the color change if color1 and color2 are at the default value.
	if ( source->player && (p.color1 == 0) && (p.color2 == 0) )
	{
		if (( GAMEMODE_GetCurrentFlags() & GMF_PLAYERSONTEAMS ) &&
			( source->player->bOnTeam ))
		{
			lOuterColor = TEAM_GetRailgunColor( source->player->Team );
			lInnerColor = PLAYER_GetRailgunColor( source->player );
		}
		else
		{
			lOuterColor = PLAYER_GetRailgunColor( source->player );
			lInnerColor = V_GetColorFromString( NULL, "ff ff ff" );
		}
	}
	else
	{
		lOuterColor = p.color1;
		lInnerColor = p.color2;
	}

	p.color1 = lOuterColor;
	p.color2 = lInnerColor;

	// [BB] Recall ulConsecutiveRailgunHits from before the attack to handle medals.
	const ULONG ulConsecutiveRailgunHitsBefore = ( source->player ) ? source->player->ulConsecutiveRailgunHits : 0;

	P_RailAttack (p);

	// [BB] Apply spread and handle the Railgun medals.
	if (NULL != source->player )
	{
		if ( source->player->cheats2 & CF2_SPREAD )
		{
			fixed_t		SavedActorAngle;

			SavedActorAngle = fixed_t::FromUnsignedBits(source->angle);

			source->angle += ( ANGLE_45 / 3 );
			P_RailAttack (p);
			source->angle = (angle_t)(SavedActorAngle);

			source->angle -= ( ANGLE_45 / 3 );
			P_RailAttack (p);
			source->angle = (angle_t)(SavedActorAngle);
		}

		// Player did not strike a player with his railgun. Reset consecutive hits to 0.
		if ( ulConsecutiveRailgunHitsBefore == source->player->ulConsecutiveRailgunHits )
			source->player->ulConsecutiveRailgunHits = 0;
	}
}

//==========================================================================
//
// [AK] FreeChasecam
//
// A namespace containing everything used to control the free chasecam.
//
//==========================================================================

namespace FreeChasecam
{

angle_t cameraAngle = 0;
fixed_t cameraPitch = 0;
bool enabled = false;

// [AK] Controls if whether to use the free chasecam or not.
CUSTOM_CVAR( Bool, cl_freechase, false, CVAR_ARCHIVE | CVAR_GLOBALCONFIG )
{
	if ( self )
		FreeChasecam::Reset( );
}

//==========================================================================
//
// [AK] FreeChasecam::IsBeingUsed
//
// Checks if the free chasecam is being used by the local player.
//
//==========================================================================

bool IsBeingUsed( void )
{
	// [AK] We can't use the free chasecam if it's disabled or if we're not using the chasecam at all.
	if (( cl_freechase == false ) || (( players[consoleplayer].cheats & CF_CHASECAM ) == false ))
		return false;

	// [AK] We can't use the free chasecam while spying on ourselves (unless we're playing a demo) or
	// if we're in free spectator mode.
	if ((( players[consoleplayer].camera == players[consoleplayer].mo ) && ( CLIENTDEMO_IsPlaying( ) == false )) || ( CLIENTDEMO_IsInFreeSpectateMode( )))
		return false;

	return true;
}

bool IsBeingUsed( player_t *player )
{
	if ( player != nullptr )
	{
		// [AK] While playing a demo, only the free spectator player controls the free chasecam.
		if ( CLIENTDEMO_IsPlaying( ))
		{
			if ( player == CLIENTDEMO_GetFreeSpectatorPlayer( ))
				return IsBeingUsed( );
		}
		// [AK] Otherwise, only the local player controls it.
		else if ( player == &players[consoleplayer] )
		{
			return IsBeingUsed( );
		}
	}

	return false;
}

//==========================================================================
//
// [AK] FreeChasecam::Reset
//
// Resets the free chasecam's orientation if being used right now.
//
//==========================================================================

void Reset( void )
{
	if ( IsBeingUsed( ))
	{
		cameraAngle = players[consoleplayer].camera->angle;
		cameraPitch = players[consoleplayer].camera->pitch;
	}
}

}

//==========================================================================
//
// [RH] P_AimCamera
//
//==========================================================================

CVAR(Float, chase_height, -8.f, CVAR_ARCHIVE | CVAR_GLOBALCONFIG)
// [BB] Negative chase_dist values don't make sense, you wouldn't be chasing anymore.
CUSTOM_CVAR(Float, chase_dist, 90.f, CVAR_ARCHIVE | CVAR_GLOBALCONFIG)
{
	// [BB] Don't allow negative chase_dist values. 
	if ( self < 0 )
		self = 0;
}

void P_AimCamera(AActor *t1, fixed_t &CameraX, fixed_t &CameraY, fixed_t &CameraZ, sector_t *&CameraSector, FTraceResults &trace)
{
	// [rc4l] uzdoom@e0667544d: unclamped these overflow fixed_t and throw the camera off the map.
	fixed_t distance = FLOAT2FIXED(clamp<float>(chase_dist, 0.f, 30000.f));
	// [AK] If we're using free chasecam, use the angle and pitch of the camera.
	// If not, use the passed actor's angle and pitch.
	const bool usingFreeChasecam = FreeChasecam::IsBeingUsed();
	angle_t angle = ((usingFreeChasecam ? FreeChasecam::cameraAngle : t1->angle) - ANG180) >> ANGLETOFINESHIFT;
	angle_t pitch = (angle_t)(usingFreeChasecam ? FreeChasecam::cameraPitch : t1->pitch) >> ANGLETOFINESHIFT;
	fixed_t vx, vy, vz, sz;

	vx = FixedMul(finecosine[pitch], finecosine[angle]);
	vy = FixedMul(finecosine[pitch], finesine[angle]);
	vz = finesine[pitch];

	// [MGOOOOOO] features/reverse-gravity: over its top, or under a reversed one's, its feet's side being its top.
	sz = zx::reversegravity::AttackZ(t1, t1->height + FLOAT2FIXED(clamp<float>(chase_height, -1000.f, 1000.f)));	// [rc4l] uzdoom@e0667544d

	if (Trace(t1->x, t1->y, sz, t1->Sector,
		vx, vy, vz, distance, 0, 0, NULL, trace) &&
		trace.Distance > 10 * FRACUNIT)
	{
		// Position camera slightly in front of hit thing
		fixed_t dist = trace.Distance - 5 * FRACUNIT;
		const fixedvec3 at = ShotPoint(trace, dist);
		CameraX = at.x;
		CameraY = at.y;
		CameraZ = at.z;
	}
	else
	{
		CameraX = trace.X;
		CameraY = trace.Y;
		CameraZ = trace.Z;
	}
	CameraSector = trace.Sector;
}


//==========================================================================
//
// P_TalkFacing
//
// Looks for something within 5.625 degrees left or right of the player
// to talk to.
//
//==========================================================================

bool P_TalkFacing(AActor *player)
{
	FTranslatedLineTarget linetarget;

	// [SB] Added ALF_FORCEALLYCHECK to all of these so that conversations can be started
	// with actors that have the FRIENDLY flag when sv_shootthroughallies is enabled.
	P_AimLineAttack(player, player->angle, TALKRANGE, &linetarget, ANGLE_1 * 35, ALF_FORCENOSMART | ALF_CHECKCONVERSATION | ALF_FORCEALLYCHECK | ALF_PORTALRESTRICT);
	if (linetarget == NULL)
	{
		P_AimLineAttack(player, player->angle + (ANGLE_90 >> 4), TALKRANGE, &linetarget, ANGLE_1 * 35, ALF_FORCENOSMART | ALF_CHECKCONVERSATION | ALF_FORCEALLYCHECK | ALF_PORTALRESTRICT);
		if (linetarget == NULL)
		{
			P_AimLineAttack(player, player->angle - (ANGLE_90 >> 4), TALKRANGE, &linetarget, ANGLE_1 * 35, ALF_FORCENOSMART | ALF_CHECKCONVERSATION | ALF_FORCEALLYCHECK | ALF_PORTALRESTRICT);
			if (linetarget == NULL)
			{
				return false;
			}
		}
	}
	// Dead things can't talk.
	if (linetarget->health <= 0)
	{
		return false;
	}
	// Fighting things don't talk either.
	if (linetarget->flags4 & MF4_INCOMBAT)
	{
		return false;
	}
	// [SB] In multiplayer, the server initiates conversations.
	if (linetarget->Ext().Conversation != NULL && !NETWORK_InClientMode())
	{
		// Give the NPC a chance to play a brief animation
		linetarget->ConversationAnimation(0);
		P_StartConversation(linetarget, player, true, true);
		return true;
	}
	return false;
}

//==========================================================================
//
// USE LINES
//
//==========================================================================

bool P_UseTraverse(AActor *usething, const fixedvec2 &start, const fixedvec2 &end, bool &foundline)
{
	FPathTraverse it(start.x, start.y, end.x, end.y, PT_ADDLINES | PT_ADDTHINGS);
	intercept_t *in;
	// [Doruk-Aksoy] features/portals: the user as the trace sees them, past each portal it goes through.
	FPortalPos user = { start.x, start.y, usething->z, usething->angle };

	while ((in = it.Next()))
	{
		// [RH] Check for things to talk with or use a puzzle item on
		if (!in->isaline)
		{
			if (usething == in->d.thing)
				continue;
			// [Kaori-Chani] features/net-snapshot: a mirror's special is the server actor's to run.
			if (in->d.thing->NetworkFlags & NETFL_MIRROR)
				continue;
			// Check thing

			// Check for puzzle item use or USESPECIAL flag
			// Extended to use the same activationtype mechanism as BUMPSPECIAL does
			if (in->d.thing->flags5 & MF5_USESPECIAL || in->d.thing->special == UsePuzzleItem)
			{
				if (P_ActivateThingSpecial(in->d.thing, usething))
					return true;
			}
			continue;
		}

		if (it.PortalRelocate(in, PT_ADDLINES | PT_ADDTHINGS, user)) continue;

		FLineOpening open;
		if (in->d.line->special == 0 || !(in->d.line->activation & (SPAC_Use | SPAC_UseThrough | SPAC_UseBack)))
		{
		blocked:
			if (in->d.line->flags & (ML_BLOCKEVERYTHING | ML_BLOCKUSE))
			{
				open.range = 0;
			}
			else
			{
				P_LineOpening(open, NULL, in->d.line, it.Trace().x + FixedMul(it.Trace().dx, in->frac),
					it.Trace().y + FixedMul(it.Trace().dy, in->frac));
			}
			// [Doruk-Aksoy] uzdoom@4776da4b70: compat_boomuseblocking blocks at a special line, one the load cleared included, unless Boom's PassUse is set.
			if (open.range <= 0 ||
				zx::compatrules::ComputeUseBlocks(in->d.line->special != 0 || (in->d.line->flags2 & ML2_STATIC_SPECIAL),
					(i_compatflags & COMPATF_USEBLOCKING) != 0, (i_compatflags2 & COMPATF2_BOOMUSEBLOCKING) != 0, (in->d.line->flags2 & ML2_PASSUSE) != 0))
			{
				// [RH] Give sector a chance to intercept the use

				sector_t * sec;

				sec = usething->Sector;

				// [BC] Just skip right over this in client mode so we don't try to trigger any
				// actions.
				if (( NETWORK_InClientMode() == false ) && sec->SecActTarget && sec->SecActTarget->TriggerAction(usething, SECSPAC_Use))
				{
					return true;
				}

				sec = P_PointOnLineSide(user.x, user.y, in->d.line) == 0 ?
					in->d.line->frontsector : in->d.line->backsector;

				if (sec != NULL && sec->SecActTarget &&
					sec->SecActTarget->TriggerAction(usething, SECSPAC_UseWall))
				{
					return true;
				}

				if (usething->player)
				{
					// [BC] Tell clients of the sound.
					if ( NETWORK_GetState( ) == NETSTATE_SERVER )
						SERVERCOMMANDS_SoundActor( usething, CHAN_VOICE,"*usefail", 1, ATTN_IDLE, ULONG( usething->player - players ), SVCF_SKIPTHISCLIENT );

					S_Sound(usething, CHAN_VOICE, "*usefail", 1, ATTN_IDLE);
				}
				return true;		// can't use through a wall
			}
			foundline = true;
			continue;			// not a special line, but keep checking
		}

		if (P_PointOnLineSide(user.x, user.y, in->d.line) == 1)
		{
			if (!(in->d.line->activation & SPAC_UseBack))
			{
				// [RH] continue traversal for two-sided lines
				//return in->d.line->backsector != NULL;		// don't use back side
				goto blocked;	// do a proper check for back sides of triggers
			}
			else
			{
				P_ActivateLine(in->d.line, usething, 1, SPAC_UseBack, &user);
				return true;
			}
		}
		else
		{
			if ((in->d.line->activation & (SPAC_Use | SPAC_UseThrough | SPAC_UseBack)) == SPAC_UseBack)
			{
				goto blocked; // Line cannot be used from front side so treat it as a non-trigger line
			}

			P_ActivateLine(in->d.line, usething, 0, SPAC_Use, &user);

			//WAS can't use more than one special line in a row
			//jff 3/21/98 NOW multiple use allowed with enabling line flag
			//[RH] And now I've changed it again. If the line is of type
			//	   SPAC_USE, then it eats the use. Everything else passes
			//	   it through, including SPAC_USETHROUGH.
			if (zx::compatrules::ComputeStrictUse((i_compatflags & COMPATF_USEBLOCKING) != 0, (i_compatflags2 & COMPATF2_BOOMUSEBLOCKING) != 0))
			{
				if (zx::compatrules::ComputeUsePassesThrough((in->d.line->activation & SPAC_UseThrough) != 0, (in->d.line->flags2 & ML2_PASSUSE) != 0)) continue;
				else return true;
			}
			else
			{
				if (!(in->d.line->activation & SPAC_Use)) continue;
				else return true;
			}

		}

	}
	return false;
}

//==========================================================================
//
// Returns false if a "oof" sound should be made because of a blocking
// linedef. Makes 2s middles which are impassable, as well as 2s uppers
// and lowers which block the player, cause the sound effect when the
// player tries to activate them. Specials are excluded, although it is
// assumed that all special linedefs within reach have been considered
// and rejected already (see P_UseLines).
//
// by Lee Killough
//
//==========================================================================

bool P_NoWayTraverse(AActor *usething, const fixedvec2 &start, const fixedvec2 &end)
{
	FPathTraverse it(start.x, start.y, end.x, end.y, PT_ADDLINES);
	intercept_t *in;

	while ((in = it.Next()))
	{
		line_t *ld = in->d.line;
		FLineOpening open;

		// [GrafZahl] de-obfuscated. Was I the only one who was unable to make sense out of
		// this convoluted mess?
		if (ld->special) continue;
		if (P_LinePortalPassable(ld)) return false;	// [Doruk-Aksoy] features/portals
		if (ld->flags&(ML_BLOCKING | ML_BLOCKEVERYTHING | ML_BLOCK_PLAYERS)) return true;
		P_LineOpening(open, NULL, ld, it.Trace().x + FixedMul(it.Trace().dx, in->frac),
			it.Trace().y + FixedMul(it.Trace().dy, in->frac));
		// [MGOOOOOO] features/reverse-gravity: a reversed user's step and head room count from the opening's top.
		const bool rev = zx::reversegravity::Reversed(usething);
		if (open.range <= 0 ||
			zx::reversegravity::StepRise(rev, usething, usething->z, open.bottom, open.top) > usething->MaxStepHeight ||
			zx::reversegravity::HeadRoom(rev, usething, usething->z, open.bottom, open.top) < usething->height) return true;
	}
	return false;
}

//==========================================================================
//
// P_UseLines
//
// Looks for special lines in front of the player to activate
//
//==========================================================================

void P_UseLines(player_t *player)
{
	angle_t angle;
	fixed_t usedist;
	bool foundline;

	foundline = false;

	angle = player->mo->angle >> ANGLETOFINESHIFT;
	usedist = player->mo->UseRange;

	// [NS] Now queries the Player's UseRange.
	const fixedvec2 start = P_MiddleOf(player->mo);	// [Doruk-Aksoy] features/portals
	const fixedvec2 end = { start.x + FixedMul(usedist, finecosine[angle]), start.y + FixedMul(usedist, finesine[angle]) };

	// old code:
	//
	// P_PathTraverse ( x1, y1, x2, y2, PT_ADDLINES, PTR_UseTraverse );
	//
	// This added test makes the "oof" sound work on 2s lines -- killough:

	if (!P_UseTraverse(player->mo, start, end, foundline))
	{ // [RH] Give sector a chance to eat the use
		sector_t *sec = player->mo->Sector;
		int spac = SECSPAC_Use;
		if (foundline) spac |= SECSPAC_UseWall;
		// [BC] Don't try to trigger sector actions in client mode.
		if (( NETWORK_InClientMode() ||
			!sec->SecActTarget || !sec->SecActTarget->TriggerAction(player->mo, spac)) &&
			P_NoWayTraverse(player->mo, start, end))
		{
			S_Sound(player->mo, CHAN_VOICE, "*usefail", 1, ATTN_IDLE);

			// [BC] Tell clients of the "oof" sound.
			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				SERVERCOMMANDS_SoundActor( player->mo, CHAN_VOICE, "*usefail", 1, ATTN_IDLE, ULONG( player - players ), SVCF_SKIPTHISCLIENT );
		}
	}
}

/*
================
=
= [BC] P_UseItems
=
= Looks for special items in front of the player to activate
================
*/

// [BB] Not compatible with the latest ZDoom changes, but do we really need this?
/*
void P_UseItems( player_t *pPlayer )
{
	fixed_t 	x1;
	fixed_t 	y1;
	fixed_t 	x2;
	fixed_t 	y2;		
	fixed_t		vrange;

	usething = pPlayer->mo;
	if ( usething == NULL )
		return;

	x1 = usething->x;
	y1 = usething->y;
	x2 = x1 + ((USERANGE+8)>>FRACBITS)*finecosine[usething->angle >> ANGLETOFINESHIFT];
	y2 = y1 + ((USERANGE+8)>>FRACBITS)*finesine[usething->angle >> ANGLETOFINESHIFT];
	vrange = clamp( pPlayer->userinfo.aimdist, ANGLE_1/2, ANGLE_1*35 );
	aim.toppitch = usething->pitch - vrange;
	aim.bottompitch = usething->pitch + vrange;

	linetarget = NULL;

	P_PathTraverse( x1, y1, x2, y2, PT_ADDTHINGS, PTR_UsethingTraverse );

	if ( linetarget )
	{
		// Don't try to trigger sector actions in client mode.
		if (( NETWORK_InClientMode() == false ) &&
			( linetarget->special ) &&
			( linetarget->STFlags & STFL_USESPECIAL ))
		{
			// [Doruk-Aksoy] Through P_ExecuteSpecial, whose range check a special past the table needs.
			P_ExecuteSpecial( linetarget->special, NULL, usething, false, linetarget->args[0],
									   linetarget->args[1], linetarget->args[2],
									   linetarget->args[3], linetarget->args[4] );
		}
		else
		{
			S_Sound( usething, CHAN_VOICE, "*usefail", 1, ATTN_IDLE );

			// Tell clients of the "oof" sound.
			if ( NETWORK_GetState( ) == NETSTATE_SERVER )
				SERVERCOMMANDS_SoundActor( usething, CHAN_VOICE, "*usefail", 1, ATTN_IDLE, ULONG( pPlayer - players ), SVCF_SKIPTHISCLIENT );
		}
	}
}
*/

//==========================================================================
//
// P_UsePuzzleItem
//
// Returns true if the puzzle item was used on a line or a thing.
//
//==========================================================================

bool P_UsePuzzleItem(AActor *PuzzleItemUser, int PuzzleItemType)
{
	int angle;
	fixed_t x1, y1, x2, y2, usedist;

	angle = PuzzleItemUser->angle >> ANGLETOFINESHIFT;
	const fixedvec2 start = P_MiddleOf(PuzzleItemUser);	// [Doruk-Aksoy] features/portals
	x1 = start.x;
	y1 = start.y;

	// [NS] If it's a Player, get their UseRange.
	if (PuzzleItemUser->player)
		usedist = PuzzleItemUser->player->mo->UseRange;
	else
		usedist = USERANGE;

	x2 = x1 + FixedMul(usedist, finecosine[angle]);
	y2 = y1 + FixedMul(usedist, finesine[angle]);

	FPathTraverse it(x1, y1, x2, y2, PT_ADDLINES | PT_ADDTHINGS);
	intercept_t *in;

	while ((in = it.Next()))
	{
		AActor *mobj;
		FLineOpening open;

		if (in->isaline)
		{ // Check line
			if (in->d.line->special != UsePuzzleItem)
			{
				P_LineOpening(open, NULL, in->d.line, it.Trace().x + FixedMul(it.Trace().dx, in->frac),
					it.Trace().y + FixedMul(it.Trace().dy, in->frac));
				if (open.range <= 0)
				{
					return false; // can't use through a wall
				}
				continue;
			}
			if (P_PointOnLineSide(x1, y1, in->d.line) == 1)
			{ // Don't use back sides
				return false;
			}
			if (PuzzleItemType != in->d.line->args[0])
			{ // Item type doesn't match
				return false;
			}
			int args[3] = { in->d.line->args[2], in->d.line->args[3], in->d.line->args[4] };
			P_StartScript(PuzzleItemUser, in->d.line, in->d.line->args[1], NULL, args, 3, ACS_ALWAYS);
			in->d.line->special = 0;
			in->d.line->NoteChanged();	// [Doruk-Aksoy] features/gamecopy
			return true;
		}
		// Check thing
		mobj = in->d.thing;
		if (mobj->special != UsePuzzleItem)
		{ // Wrong special
			continue;
		}
		if (PuzzleItemType != mobj->args[0])
		{ // Item type doesn't match
			continue;
		}
		int args[3] = { mobj->args[2], mobj->args[3], mobj->args[4] };
		P_StartScript(PuzzleItemUser, NULL, mobj->args[1], NULL, args, 3, ACS_ALWAYS);
		mobj->special = 0;
		return true;
	}
	return false;
}

//==========================================================================
//
// RADIUS ATTACK
//
//
//==========================================================================


// [RH] Damage scale to apply to thing that shot the missile.
static float selfthrustscale;

CUSTOM_CVAR(Float, splashfactor, 1.f, CVAR_SERVERINFO)
{
	if (self <= 0.f)
		self = 1.f;
	else
		selfthrustscale = 1.f / self;
}

//==========================================================================
//
// P_RadiusAttack
// Source is the creature that caused the explosion at spot.
//
//==========================================================================

static_assert(RADF_NODAMAGE == zx::decorateuzdoom::kRadfNoDamage && RADF_THRUSTZ == zx::decorateuzdoom::kRadfThrustZ
	&& RADF_THRUSTLESS == zx::decorateuzdoom::kRadfThrustless && RADF_NOALLIES == zx::decorateuzdoom::kRadfNoAllies
	&& RADF_CIRCULAR == zx::decorateuzdoom::kRadfCircular && RADF_CIRCULARTHRUST == zx::decorateuzdoom::kRadfCircularThrust,
	"RADF_ mirror out of step with radiusattack_compute");	// [Doruk-Aksoy]

// [MGOOOOOO] features/hitshape: how far a blast's offsets dx and dy put it from an actor's hit shape, the larger of the two for the box.
static fixed_t BlastSpread(const AActor *thing, fixed_t dx, fixed_t dy)
{
	const int hitsides = thing->GetAttackSides();
	if (hitsides > zx::hitshape::kHitSidesBox)
		return fixed_t::FromRaw(zx::hitshape::ComputeHitGauge(dx.Raw(), dy.Raw(), hitsides));
	return dx > dy ? dx : dy;
}

void P_RadiusAttack(AActor *bombspot, AActor *bombsource, int bombdamage, double bombdistance, FName bombmod,
	int flags, double fulldamagedistance, FName species)
{
	// [Doruk-Aksoy] uzdoom: the reach and full-damage distance are fractional.
	if (bombdistance <= 0)
		return;
	fulldamagedistance = zx::decorateuzdoom::ComputeRadiusFullDistance(fulldamagedistance, bombdistance);

	// [MGOOOOOO] Debug hitbox overlay: record the region this blast is about to test. Placed after
	// the clamp above so the drawn region can never disagree with the simulation that produced it.
	// A_Explode / A_RadiusThrust return early in client mode, so a client never reaches here on its
	// own -- the server has to tell it, which also makes what it draws authoritative rather than a
	// prediction. Locally simulated games (single-player, and the listen host's own view) just
	// record it directly.
	if ( NETWORK_GetState( ) == NETSTATE_SERVER )
	{
		if ( zx::hitboxviz::ServerDebugActive( ) )
			SERVERCOMMANDS_DebugExplosion( bombspot->x, bombspot->y, bombspot->z, int(bombdistance), int(fulldamagedistance) );
	}
	else if ( NETWORK_InClientMode( ) == false )
	{
		zx::hitboxviz::PushBlast( bombspot->x, bombspot->y, bombspot->z, int(bombdistance), int(fulldamagedistance) );
	}

	// [Doruk-Aksoy] features/destructible: the geometry around the blast first, as UZDoom's; one test on a level with none.
	zx::destructible::GeometryRadiusAttack(bombspot, (flags & RADF_SOURCEISSPOT) ? bombspot : bombsource, bombdamage, int(bombdistance), int(fulldamagedistance));

	double bombdistancefloat = 1.f / (bombdistance - fulldamagedistance);
	double bombdamagefloat = (double)bombdamage;

	FMultiThingsIterator it(bombspot, FLOAT2FIXED(bombdistance), FLOAT2FIXED(bombdistance));	// [Doruk-Aksoy] features/portals
	AActor *thing;

	if (flags & RADF_SOURCEISSPOT)
	{ // The source is actually the same as the spot, even if that wasn't what we received.
		bombsource = bombspot;
	}

	// [Doruk-Aksoy] uzdoom: the THRUSTZ, THRUSTLESS and CIRCULAR flags, read once per blast (features/decorate-uzdoom).
	const zx::decorateuzdoom::RadiusRules rules = zx::decorateuzdoom::ComputeRadiusRules(flags, (bombspot->flags2 & MF2_NODMGTHRUST) != 0, (i_compatflags2 & COMPATF2_EXPLODE1) != 0);

	while ((thing = it.Next()))
	{
		// Vulnerable actors can be damaged by radius attacks even if not shootable
		// Used to emulate MBF's vulnerability of non-missile bouncers to explosions.
		if (!((thing->flags & MF_SHOOTABLE) || (thing->flags6 & MF6_VULNERABLE)))
			continue;

		// Boss spider and cyborg and Heretic's ep >= 2 bosses
		// take no damage from concussion.
		if (thing->flags3 & MF3_NORADIUSDMG && !(bombspot->flags4 & MF4_FORCERADIUSDMG))
			continue;

		if (!(flags & RADF_HURTSOURCE) && (thing == bombsource || thing == bombspot))
		{ // don't damage the source of the explosion
			continue;
		}

		// [rc4l] MBF21: an explosion doesn't splash-damage actors sharing the exploding thing's
		// splash group. Semantics in features/mbf21/computation/damage_groups_compute.
		if (zx::mbf21::ComputeSplashImmune(thing->Cls().SplashGroup, bombspot->Cls().SplashGroup))
			continue;

		// a much needed option: monsters that fire explosive projectiles cannot 
		// be hurt by projectiles fired by a monster of the same type.
		// Controlled by the DONTHARMCLASS and DONTHARMSPECIES flags.
		if ((bombsource && !thing->player) // code common to both checks
			&& ( // Class check first
			((bombsource->flags4 & MF4_DONTHARMCLASS) && (thing->GetClass() == bombsource->GetClass()))
			|| // Nigh-identical species check second
			((bombsource->flags6 & MF6_DONTHARMSPECIES) && (thing->GetSpecies() == bombsource->GetSpecies()))
			)
			)	continue;

		// [Doruk-Aksoy] uzdoom: A_RadiusThrust's species reaches that species alone, and RADF_NOALLIES spares the source's friends.
		if (species != NAME_None && thing->GetSpecies() != species)
			continue;
		if (zx::decorateuzdoom::ComputeRadiusSparesAlly(flags, bombsource != NULL && bombsource->IsFriend(thing), thing == bombsource || thing == bombspot))
			continue;

		// [AK] Don't push this player if ZADF_DONT_PUSH_ALLIES is enabled and the
		// other player who caused the explosion is their teammate.
		// [RK] We still need to push voodoo dolls though.
		if ( PLAYER_CannotAffectAllyWith( bombsource, thing, bombspot, ZADF_DONT_PUSH_ALLIES ) && !( thing->player == COOP_GetVoodooDollDummyPlayer() ))
			continue;

		// Barrels always use the original code, since this makes
		// them far too "active." BossBrains also use the old code
		// because some user levels require they have a height of 16,
		// which can make them near impossible to hit with the new code.
		if ((flags & RADF_NODAMAGE) || ( !((bombspot->flags5 | thing->flags5) & MF5_OLDRADIUSDMG)
		                       && !( zacompatflags & ZACOMPATF_OLDRADIUSDMG ) ) )
		{
			// [RH] New code. The bounding box only covers the
			// height of the thing and not the height of the map.
			double points;
			double len;
			fixed_t dx, dy;
			double boxradius;

			const fixedvec2 away = bombspot->Vec2To(thing);
			dx = abs(away.x);
			dy = abs(away.y);
			// [MGOOOOOO] Splash damage uses the actor's attack extents (ProjectilePassRadius/Height)
			// so a widened/narrowed attack box also governs its exposure to explosions.
			boxradius = double(thing->GetAttackRadius());
			fixed_t attackheight = thing->GetAttackHeight();
			// [MGOOOOOO] features/reverse-gravity: counted from its feet, a reversed player's top.
			const fixed_t attackz = zx::reversegravity::HitZ(thing, attackheight);
			// [MGOOOOOO] And the blast from the bomb's end on that side.
			const fixed_t blastz = zx::reversegravity::BlastZ(thing, bombspot);

			// The damage pattern is square, not circular.
			len = double(BlastSpread(thing, dx, dy));

			if (rules.circularDistance)
			{
				// [Doruk-Aksoy] uzdoom's RADF_CIRCULAR: the straight distance between the two positions, with no box.
				const double cz = double(zx::reversegravity::FeetOver(thing, bombspot));	// [MGOOOOOO] its feet's
				len = sqrt(double(dx) * double(dx) + double(dy) * double(dy) + cz * cz);
			}
			else if (blastz < attackz || blastz >= attackz + attackheight)
			{
				double dz;

				if (blastz > attackz)
				{
					dz = double(blastz - attackz - attackheight);
				}
				else
				{
					dz = double(attackz - blastz);
				}
				if (len <= boxradius)
				{
					len = dz;
				}
				else
				{
					len -= boxradius;
					len = sqrt(len*len + dz*dz);
				}
			}
			else
			{
				len -= boxradius;
				if (len < 0.f)
					len = 0.f;
			}
			len /= (double)(FRACUNIT);
			len = clamp<double>(len - fulldamagedistance, 0, len);
			points = bombdamagefloat * (1.f - len * bombdistancefloat);
			if (thing == bombsource)
			{
				points = points * splashfactor;
			}
			points *= (double)(double(thing->GetClass()->Meta.GetMetaFixed(AMETA_RDFactor, FRACUNIT)) / (double)FRACUNIT);

			// points and bombdamage should be the same sign
			// [rc4l] uzdoom@62a4945ca: a CAUSEPAIN bomb must reach the victim even when the radius
			// damage works out to zero, or it can never trigger the pain it exists to cause.
			// [rc4l] uzdoom@34aeb428a dropped the CAUSEPAIN test here: the sign check is about
			// whether damage and thrust agree, not about pain, and CAUSEPAIN is honoured inside
			// P_DamageMobj anyway.
			// [Doruk-Aksoy] uzdoom: a +FORCEZERORADIUSDMG bomb passes zero damage on too (features/decorate-uzdoom).
			if (((points * bombdamage) > 0 || ((points * bombdamage) == 0 && (bombspot->flags7 & MF7_FORCEZERORADIUSDMG))) && P_CheckSight(thing, bombspot, SF_IGNOREVISIBILITY | SF_IGNOREWATERBOUNDARY))
			{ // OK to damage; target is in direct path
				double velz;
				double thrust;
				// [BB] We need to store these values for ZACOMPATF_OLD_EXPLOSION_THRUST.
				const fixed_t origvelx = thing->velx;
				const fixed_t origvely = thing->vely;
				int damage = abs((int)points);
				int newdam = damage;

				// [BC] Damage is server side.
				if ( NETWORK_InClientMode() == false )
				{
					if (!(flags & RADF_NODAMAGE))
						newdam = P_DamageMobj(thing, bombspot, bombsource, damage, bombmod, rules.thrustlessDamage ? DMG_THRUSTLESS : 0);
					else if (thing->player == NULL && (rules.blastWhenNoDamage && !(thing->flags7 & MF7_DONTTHRUST)))
					{
						thing->flags2 |= MF2_BLASTED;

						// [BB] If we're the server, tell clients to update the flags of the object.
						if ( NETWORK_GetState( ) == NETSTATE_SERVER )
							SERVERCOMMANDS_SetThingFlags( thing, FLAGSET_FLAGS2 );
					}
				}

				// [BC] If this explosion damaged a player, and the explosion originated from a
				// player, mark the source player as striking a player, to potentially reward an
				// accuracy medal.
				if (( bombsource ) &&
					( bombsource->player ) &&
					( thing != bombsource ) &&
					( thing->player ) &&
					( thing->IsTeammate( bombsource ) == false ))
				{
					bombsource->player->bStruckPlayer = true;
				}

				if (!(thing->flags & MF_ICECORPSE))
				{
					if (!(flags & RADF_NODAMAGE) && !(bombspot->flags3 & MF3_BLOODLESSIMPACT))
						P_TraceBleed(newdam > 0 ? newdam : damage, thing, bombspot);

					if (rules.thrust)
					{
						// [Doruk-Aksoy] uzdoom: a +DONTTHRUST actor takes no blast's push.
						if ((bombsource == NULL || !(bombsource->flags2 & MF2_NODMGTHRUST)) && !(thing->flags7 & MF7_DONTTHRUST))
						{
							thrust = points * 0.5f / (double)thing->Mass;
							if (bombsource == thing)
							{
								thrust *= selfthrustscale;
							}
							velz = (double)(thing->z + (thing->height >> 1) - blastz) * thrust;	// [MGOOOOOO] from the same end
							if (bombsource != thing)
							{
								velz *= 0.5f;
							}
							else
							{
								velz *= 0.8f;
							}

							// [rc4l] COMPATF2_EXPLODE1 (uzdoom p_map.cpp): Doom's radius attack gave no
							// vertical thrust. When set, drop the z-kick but keep the horizontal push.
							// [Doruk-Aksoy] uzdoom: RADF_THRUSTZ lifts anyway, and a thrust-only blast lifts with it alone.
							if ( !rules.zKick )
								velz = 0;

							// [BB] If ZADF_NO_ROCKET_JUMPING is on, don't give players any z-velocity if the attack was made by a player.
							const bool liftAllowed = ( (zadmflags & ZADF_NO_ROCKET_JUMPING) == false ) ||
								( bombsource == NULL ) || ( bombsource->player == NULL ) || ( thing->player == NULL );

							double circular[3];
							const fixedvec2 push = bombspot->Vec2To(thing);
							if ( rules.circularThrust )
							{
								// [Doruk-Aksoy] uzdoom's RADF_CIRCULARTHRUST: one push from the blast's centre to the thing's, lift included.
								if ( zx::decorateuzdoom::ComputeCircularThrust( double(push.x), double(push.y),
									double((thing->z + (thing->height >> 1)) - (bombspot->z + (bombspot->height >> 1))), thrust * (double)FRACUNIT, circular ) )
								{
									thing->velx += fixed_t(circular[0]);
									thing->vely += fixed_t(circular[1]);
									if ( liftAllowed )
										thing->velz += fixed_t(circular[2]);
								}
							}
							// [BB] Potentially use the horizontal thrust of old ZDoom versions.
							else if ( zacompatflags & ZACOMPATF_OLD_EXPLOSION_THRUST )
							{
								thing->velx = origvelx + static_cast<fixed_t>(double(push.x) * double(thrust));
								thing->vely = origvely + static_cast<fixed_t>(double(push.y) * double(thrust));
							}
							else
							{
								angle_t ang = bombspot->AngleTo(thing) >> ANGLETOFINESHIFT;
								thing->velx += fixed_t(double(finecosine[ang]) * double(thrust));
								thing->vely += fixed_t(double(finesine[ang]) * double(thrust));
							}

							if ( liftAllowed && !rules.circularThrust )
								thing->velz += (fixed_t)velz;	// this really doesn't work well
						}

						// [BC] If we're the server, update the thing's velocity.
						// [BB] Use SERVER_UpdateThingVelocity to prevent sync problems.
						if ( NETWORK_GetState( ) == NETSTATE_SERVER )
							SERVER_UpdateThingVelocity( thing, true );
					}
				}
			}
		}
		else
		{
			// [RH] Old code just for barrels
			fixed_t dx, dy, dist;

			const fixedvec2 away = bombspot->Vec2To(thing);
			dx = abs(away.x);
			dy = abs(away.y);

			dist = BlastSpread(thing, dx, dy);
			// [MGOOOOOO] Use the attack radius (ProjectilePassRadius) for splash exposure parity.
			dist = (dist - thing->GetAttackRadius()) >> FRACBITS;

			if (dist < 0)
				dist = 0;

			const int damageInReach = zx::decorateuzdoom::ComputeOldRadiusDamage(bombdamage, double(int(dist)), bombdistance, fulldamagedistance);
			if (damageInReach < 0)
				continue;  // out of range

			if (P_CheckSight(thing, bombspot, SF_IGNOREVISIBILITY | SF_IGNOREWATERBOUNDARY))
			{ // OK to damage; target is in direct path
				int damage = damageInReach;
				damage = (int)((double)damage * splashfactor);

				damage = (int)(Scale(damage, thing->GetClass()->Meta.GetMetaFixed(AMETA_RDFactor, FRACUNIT), FRACUNIT));
				if (damage > 0 || (damage == 0 && (bombspot->flags7 & MF7_FORCEZERORADIUSDMG)))
				{
					// [BC/BB] Damage is server side.
					int newdam = 0;
					if (( NETWORK_GetState( ) != NETSTATE_CLIENT ) && ( CLIENTDEMO_IsPlaying( ) == false ))
						newdam = P_DamageMobj(thing, bombspot, bombsource, damage, bombmod);
					P_TraceBleed(newdam > 0 ? newdam : damage, thing, bombspot);
				}
			}
		}
	}

	// [BB] If the bombsource is a player and hit another player with his attack, potentially give him a medal.
	PLAYER_CheckStruckPlayer( bombsource );
}

//==========================================================================
//
// SECTOR HEIGHT CHANGING
// After modifying a sector's floor or ceiling height,
// call this routine to adjust the positions
// of all things that touch the sector.
//
// If anything doesn't fit anymore, true will be returned.
//
// [RH] If crushchange is non-negative, they will take the
//		specified amount of damage as they are being crushed.
//		If crushchange is negative, you should set the sector
//		height back the way it was and call P_ChangeSector()
//		again to undo the changes.
//		Note that this is very different from the original
//		true/false usage of crushchange! If you want regular
//		DOOM crushing behavior set crushchange to 10 or -1
//		if no crushing is desired.
//
//==========================================================================


struct FChangePosition
{
	sector_t *sector;
	int moveamt;
	int crushchange;
	bool nofit;
	bool movemidtex;
};

TArray<AActor *> intersectors;

EXTERN_CVAR(Int, cl_bloodtype)

//=============================================================================
//
// P_AdjustFloorCeil
//
//=============================================================================

bool P_AdjustFloorCeil(AActor *thing, FChangePosition *cpos)
{
	ActorFlags2 flags2 = thing->flags2 & MF2_PASSMOBJ;
	FCheckPosition tm;

	if ((thing->flags2 & MF2_PASSMOBJ) && (thing->flags3 & MF3_ISMONSTER))
	{
		tm.FromPMove = true;
	}

	if (cpos->movemidtex)
	{
		// From Eternity:
		// ALL things must be treated as PASSMOBJ when moving
		// 3DMidTex lines, otherwise you get stuck in them.
		thing->flags2 |= MF2_PASSMOBJ;
	}

	bool isgood = P_CheckPosition(thing, thing->x, thing->y, tm);
	thing->floorz = tm.floorz;
	thing->ceilingz = tm.ceilingz;
	thing->dropoffz = tm.dropoffz;		// killough 11/98: remember dropoffs
	thing->floorpic = tm.floorpic;
	thing->floorsector = tm.floorsector;
	thing->ceilingpic = tm.ceilingpic;
	thing->ceilingsector = tm.ceilingsector;

	// restore the PASSMOBJ flag but leave the other flags alone.
	thing->flags2 = (thing->flags2 & ~MF2_PASSMOBJ) | flags2;

	return isgood;
}

//=============================================================================
//
// P_OldAdjustFloorCeil
//
//=============================================================================

bool P_OldAdjustFloorCeil (AActor *thing)
{
	FCheckPosition tm;
	bool isgood = P_CheckPosition (thing, thing->x, thing->y, tm);
	thing->floorz = tm.floorz;
	thing->ceilingz = tm.ceilingz;
	thing->dropoffz = tm.dropoffz;		// killough 11/98: remember dropoffs
	thing->floorpic = tm.floorpic;
	thing->floorsector = tm.floorsector;
	thing->ceilingpic = tm.ceilingpic;
	thing->ceilingsector = tm.ceilingsector;
	return isgood;
}

//=============================================================================
//
// P_FindAboveIntersectors
//
//=============================================================================

void P_FindAboveIntersectors(AActor *actor)
{
	if (actor->flags & MF_NOCLIP)
		return;

	if (!(actor->flags & MF_SOLID))
		return;

	AActor *thing;
	FMultiThingsIterator it(actor, actor->radius);
	while ((thing = it.Next()))
	{
		// [Kaori-Chani] features/net-snapshot: a mirror is placed by the snapshot, never pushed.
		if (thing->NetworkFlags & NETFL_MIRROR)
			continue;
		if (!thing->intersects(actor))
		{
			continue;
		}
		if (!(thing->flags & MF_SOLID))
		{ // Can't hit thing
			continue;
		}
		if (thing->flags & (MF_SPECIAL))
		{ // [RH] Corpses and specials don't block moves
			continue;
		}
		if (thing->flags & (MF_CORPSE))
		{ // Corpses need a few more checks
			if (!(actor->flags & MF_ICECORPSE))
				continue;
		}
		if (thing == actor || zx::sticky::OneBody (thing, actor))	// [MGOOOOOO] nor what rides it or carries it
		{ // Don't clip against self
			continue;
		}
		if (!((thing->flags2 | actor->flags2) & MF2_PASSMOBJ) && !((thing->flags3 | actor->flags3) & MF3_ISMONSTER))
		{
			// Don't bother if both things don't have MF2_PASSMOBJ set and aren't monsters.
			// These things would always block each other which in nearly every situation is 
			// not what is wanted here.
			continue;
		}
		if (thing->z >= actor->z &&
			thing->z <= actor->z + actor->height)
		{ // Thing intersects above the base
			intersectors.Push(thing);
		}
	}
}

//=============================================================================
//
// P_FindBelowIntersectors
//
//=============================================================================

void P_FindBelowIntersectors(AActor *actor)
{
	if (actor->flags & MF_NOCLIP)
		return;

	if (!(actor->flags & MF_SOLID))
		return;

	AActor *thing;
	FMultiThingsIterator it(actor, actor->radius);
	while ((thing = it.Next()))
	{
		// [Kaori-Chani] features/net-snapshot: a mirror is placed by the snapshot, never pushed.
		if (thing->NetworkFlags & NETFL_MIRROR)
			continue;
		if (!thing->intersects(actor))
		{
			continue;
		}
		if (!(thing->flags & MF_SOLID))
		{ // Can't hit thing
			continue;
		}
		if (thing->flags & (MF_SPECIAL))
		{ // [RH] Corpses and specials don't block moves
			continue;
		}
		if (thing->flags & (MF_CORPSE))
		{ // Corpses need a few more checks
			if (!(actor->flags & MF_ICECORPSE))
				continue;
		}
		if (thing == actor || zx::sticky::OneBody (thing, actor))	// [MGOOOOOO] nor what rides it or carries it
		{ // Don't clip against self
			continue;
		}
		if (!((thing->flags2 | actor->flags2) & MF2_PASSMOBJ) && !((thing->flags3 | actor->flags3) & MF3_ISMONSTER))
		{
			// Don't bother if both things don't have MF2_PASSMOBJ set and aren't monsters.
			// These things would always block each other which in nearly every situation is 
			// not what is wanted here.
			continue;
		}
		if (thing->z + thing->height <= actor->z + actor->height &&
			thing->z + thing->height > actor->z)
		{ // Thing intersects below the base
			intersectors.Push(thing);
		}
	}
}

//=============================================================================
//
// P_DoCrunch
//
//=============================================================================

void P_DoCrunch(AActor *thing, FChangePosition *cpos)
{
	ULONG	ulIdx;

	// [BC] Don't handle the respawning of crunched items on the client end.
	if ( NETWORK_InClientMode() == false )
	{
		// [BC] If this item is a flag belonging to a team, return it, and/or don't do shit!
		for ( ulIdx = 0; ulIdx < teams.Size( ); ulIdx++ )
		{
			if ( thing->GetClass( ) == TEAM_GetItem( ulIdx ))
			{
				if ( thing->flags & MF_DROPPED )
					TEAM_ExecuteReturnRoutine( ulIdx, NULL );

				return;
			}
		}

		// [BC] Do the same thing, except for the white flag.
		if ( thing->IsKindOf( PClass::FindClass( "WhiteFlag" ) ))
		{
			if ( thing->flags & MF_DROPPED )
				TEAM_ExecuteReturnRoutine( teams.Size( ), NULL );

			return;
		}

		// [BC] If this is the terminator or possession artifact, respawn them on the map.
		if (( terminator ) || ( possession ) || ( teampossession ))
		{
			if ( thing->GetClass( )->IsDescendantOf( RUNTIME_CLASS( APowerupGiver )))
			{
				if ( static_cast<APowerupGiver *>( thing )->PowerupType == RUNTIME_CLASS( APowerTerminatorArtifact ))
					GAME_SpawnTerminatorArtifact( );

				if ( static_cast<APowerupGiver *>( thing )->PowerupType == RUNTIME_CLASS( APowerPossessionArtifact ))
					GAME_SpawnPossessionArtifact( );
			}
		}
	}


	if (!(thing && thing->Grind(true) && cpos)) return;
	cpos->nofit = true;

	if ((cpos->crushchange > 0) && !(level.maptime & 3))
	{
		// [BC] Damage is done server-side.
		int newdam = 0;
		if ( NETWORK_InClientMode() == false )
			newdam = P_DamageMobj(thing, NULL, NULL, cpos->crushchange, NAME_Crush);

		// spray blood in a random direction
		if (!(thing->flags2&(MF2_INVULNERABLE | MF2_DORMANT)))
		{
			if (!(thing->flags&MF_NOBLOOD))
			{
				PalEntry bloodcolor = thing->GetBloodColor();
				const PClass *bloodcls = thing->GetBloodType();

				P_TraceBleed(newdam > 0 ? newdam : cpos->crushchange, thing);

				// [MGOOOOOO] A class without one bleeds nothing on a server too, which stopped the game trying to spawn it.
				if (bloodcls != NULL)
				{
					AActor *mo;

					mo = Spawn(bloodcls, thing->x, thing->y,
						thing->z + thing->height / 2, ALLOW_REPLACE);

					mo->velx = pr_crunch.Random2() << 12;
					mo->vely = pr_crunch.Random2() << 12;
					if (bloodcolor != 0 && !(mo->flags2 & MF2_DONTTRANSLATE))
					{
						mo->Translation = TRANSLATION(TRANSLATION_Blood, bloodcolor.a);
					}

					if (!(P_ShownParticles(cl_bloodtype) <= 1)) mo->renderflags |= RF_INVISIBLE;
					zx::netsnapshot::NoteCrushBlood(mo, thing);
				}

				angle_t an;
				an = (M_Random() - 128) << 24;
				if (cl_bloodtype >= 1)
				{
					P_DrawSplash2(32, thing->x, thing->y, thing->z + thing->height / 2, an, 2, bloodcolor);
				}
			}
			if (thing->Cls().CrushPainSound != 0 && !S_GetSoundPlayingInfo(thing, thing->Cls().CrushPainSound))
			{
				// [MGOOOOOO] CHAN_NOSTOP for a netgame, whose server plays nothing and so finds it never playing.
				S_Sound(thing, CHAN_VOICE | CHAN_NOSTOP, thing->Cls().CrushPainSound, 1.f, ATTN_NORM);
			}
		}
	}

	// keep checking (crush other things)
	return;
}

//=============================================================================
//
// P_PushUp
//
// Returns 0 if thing fits, 1 if ceiling got in the way, or 2 if something
// above it didn't fit.
//=============================================================================

int P_PushUp(AActor *thing, FChangePosition *cpos)
{
	unsigned int firstintersect = intersectors.Size();
	unsigned int lastintersect;
	int mymass = thing->Mass;

	if (thing->z + thing->height > thing->ceilingz)
	{
		return 1;
	}
	// [GZ] Skip thing intersect test for THRUACTORS things.
	if (thing->flags2 & MF2_THRUACTORS)
		return 0;
	P_FindAboveIntersectors(thing);
	lastintersect = intersectors.Size();
	for (; firstintersect < lastintersect; firstintersect++)
	{
		AActor *intersect = intersectors[firstintersect];
		// [GZ] Skip this iteration for THRUSPECIES things
		// Should there be MF2_THRUGHOST / MF3_GHOST checks there too for consistency?
		// Or would that risk breaking established behavior? THRUGHOST, like MTHRUSPECIES,
		// is normally for projectiles which would have exploded by now anyway...
		// [BB] Adapted this for ZADF_UNBLOCK_PLAYERS.
		if (P_CheckUnblock(thing, intersect) || (thing->flags6 & MF6_THRUSPECIES && thing->GetSpecies() == intersect->GetSpecies()))
			continue;
		if (!(intersect->flags2 & MF2_PASSMOBJ) ||
			(!(intersect->flags3 & MF3_ISMONSTER) && intersect->Mass > mymass) ||
			(intersect->flags4 & MF4_ACTLIKEBRIDGE)
			)
		{
			// Can't push bridges or things more massive than ourself
			return 2;
		}
		fixed_t oldz = intersect->z;
		P_AdjustFloorCeil(intersect, cpos);
		intersect->z = thing->z + thing->height + 1;
		if (P_PushUp(intersect, cpos))
		{ // Move blocked
			P_DoCrunch(intersect, cpos);
			intersect->z = oldz;
			return 2;
		}
	}
	return 0;
}

//=============================================================================
//
// P_PushDown
//
// Returns 0 if thing fits, 1 if floor got in the way, or 2 if something
// below it didn't fit.
//=============================================================================

int P_PushDown(AActor *thing, FChangePosition *cpos)
{
	unsigned int firstintersect = intersectors.Size();
	unsigned int lastintersect;
	int mymass = thing->Mass;

	if (thing->z <= thing->floorz)
	{
		return 1;
	}
	P_FindBelowIntersectors(thing);
	lastintersect = intersectors.Size();
	for (; firstintersect < lastintersect; firstintersect++)
	{
		AActor *intersect = intersectors[firstintersect];
		if (!(intersect->flags2 & MF2_PASSMOBJ) ||
			(!(intersect->flags3 & MF3_ISMONSTER) && intersect->Mass > mymass) ||
			(intersect->flags4 & MF4_ACTLIKEBRIDGE)
			)
		{
			// Can't push bridges or things more massive than ourself
			return 2;
		}
		fixed_t oldz = intersect->z;
		P_AdjustFloorCeil(intersect, cpos);
		if (oldz > thing->z - intersect->height)
		{ // Only push things down, not up.
			intersect->z = thing->z - intersect->height;
			if (P_PushDown(intersect, cpos))
			{ // Move blocked
				P_DoCrunch(intersect, cpos);
				intersect->z = oldz;
				return 2;
			}
		}
	}
	return 0;
}

//=============================================================================
//
// PIT_FloorDrop
//
//=============================================================================

void PIT_FloorDrop(AActor *thing, FChangePosition *cpos)
{
	fixed_t oldfloorz = thing->floorz;

	P_AdjustFloorCeil(thing, cpos);

	if (oldfloorz == thing->floorz) return;
	if (thing->flags4 & MF4_ACTLIKEBRIDGE) return; // do not move bridge things

	if (thing->velz == 0 &&
		(!(thing->flags & MF_NOGRAVITY) ||
		(thing->z == oldfloorz && !(thing->flags & MF_NOLIFTDROP))))
	{
		fixed_t oldz = thing->z;

		if ((thing->flags & MF_NOGRAVITY) || (thing->flags5 & MF5_MOVEWITHSECTOR) ||
			(((cpos->sector->Flags & SECF_FLOORDROP) || cpos->moveamt < 9 * FRACUNIT)
			&& thing->z - thing->floorz <= cpos->moveamt))
		{
			thing->z = thing->floorz;
			P_CheckFakeFloorTriggers(thing, oldz);
		}

		// [BC] Mark this thing as having moved.
		thing->STFlags |= STFL_POSITIONCHANGED;
	}
	else if ((thing->z != oldfloorz && !(thing->flags & MF_NOLIFTDROP)))
	{
		fixed_t oldz = thing->z;
		if ((thing->flags & MF_NOGRAVITY) && (thing->flags6 & MF6_RELATIVETOFLOOR))
		{
			thing->z = thing->z - oldfloorz + thing->floorz;
			P_CheckFakeFloorTriggers(thing, oldz);
		}
	}
}

//=============================================================================
//
// PIT_FloorRaise
//
//=============================================================================

void PIT_FloorRaise(AActor *thing, FChangePosition *cpos)
{
	fixed_t oldfloorz = thing->floorz;
	fixed_t oldz = thing->z;

	P_AdjustFloorCeil(thing, cpos);

	if (oldfloorz == thing->floorz) return;

	// Move things intersecting the floor up
	if (thing->z <= thing->floorz)
	{
		if (thing->flags4 & MF4_ACTLIKEBRIDGE)
		{
			cpos->nofit = true;
			return; // do not move bridge things
		}
		intersectors.Clear();
		thing->z = thing->floorz;

		// [BC] Mark this thing as having moved.
		thing->STFlags |= STFL_POSITIONCHANGED;
	}
	else
	{
		if ((thing->flags & MF_NOGRAVITY) && (thing->flags6 & MF6_RELATIVETOFLOOR))
		{
			intersectors.Clear();
			thing->z = thing->z - oldfloorz + thing->floorz;

			// [BC/BB] Mark this thing as having moved.
			thing->STFlags |= STFL_POSITIONCHANGED;
		}
		else return;
	}
	switch (P_PushUp(thing, cpos))
	{
	default:
		P_CheckFakeFloorTriggers(thing, oldz);
		break;
	case 1:
		P_DoCrunch(thing, cpos);
		P_CheckFakeFloorTriggers(thing, oldz);
		break;
	case 2:
		P_DoCrunch(thing, cpos);
		thing->z = oldz;
		break;
	}
}

//=============================================================================
//
// PIT_CeilingLower
//
//=============================================================================

void PIT_CeilingLower(AActor *thing, FChangePosition *cpos)
{
	bool onfloor;

	onfloor = thing->z <= thing->floorz;
	P_AdjustFloorCeil(thing, cpos);

	if (thing->z + thing->height > thing->ceilingz)
	{
		if (thing->flags4 & MF4_ACTLIKEBRIDGE)
		{
			cpos->nofit = true;
			return; // do not move bridge things
		}
		intersectors.Clear();
		fixed_t oldz = thing->z;
		if (thing->ceilingz - thing->height >= thing->floorz)
		{
			thing->z = thing->ceilingz - thing->height;
		}
		else
		{
			thing->z = thing->floorz;
		}

		// [BC] Mark this thing as having moved.
		thing->STFlags |= STFL_POSITIONCHANGED;

		switch (P_PushDown(thing, cpos))
		{
		case 2:
			// intentional fall-through
		case 1:
			if (onfloor)
				thing->z = thing->floorz;
			P_DoCrunch(thing, cpos);
			P_CheckFakeFloorTriggers(thing, oldz);
			break;
		default:
			P_CheckFakeFloorTriggers(thing, oldz);
			break;
		}
	}
}

//=============================================================================
//
// PIT_CeilingRaise
//
//=============================================================================

void PIT_CeilingRaise(AActor *thing, FChangePosition *cpos)
{
	bool isgood = P_AdjustFloorCeil(thing, cpos);

	if (thing->flags4 & MF4_ACTLIKEBRIDGE) return; // do not move bridge things

	// [MGOOOOOO] features/reverse-gravity: a reversed walker rides a rising ceiling as PIT_FloorDrop has a walker ride a dropping floor.
	if (zx::reversegravity::Reversed(thing) && zx::reversegravity::ComputeFollowsGround(thing->velz.Raw(), (thing->flags5 & MF5_MOVEWITHSECTOR) != 0,
		(int64_t)cpos->moveamt, zx::reversegravity::GroundGap(true, thing).Raw()))
	{
		const fixed_t oldz = thing->z;
		thing->z = zx::reversegravity::RestZ(true, thing, thing->floorz, thing->ceilingz);
		P_CheckFakeFloorTriggers(thing, oldz);
		thing->STFlags |= STFL_POSITIONCHANGED;
		return;
	}

	// For DOOM compatibility, only move things that are inside the floor.
	// (or something else?) Things marked as hanging from the ceiling will
	// stay where they are.
	if (thing->z < thing->floorz &&
		thing->z + thing->height >= thing->ceilingz - cpos->moveamt &&
		!(thing->flags & MF_NOLIFTDROP))
	{
		fixed_t oldz = thing->z;
		thing->z = thing->floorz;
		if (thing->z + thing->height > thing->ceilingz)
		{
			thing->z = thing->ceilingz - thing->height;
		}
		P_CheckFakeFloorTriggers(thing, oldz);

		// [BC] Mark this thing as having moved.
		thing->STFlags |= STFL_POSITIONCHANGED;
	}
	else if ((thing->flags2 & MF2_PASSMOBJ) && !isgood && thing->z + thing->height < thing->ceilingz)
	{
		AActor *onmobj;
		if (!P_TestMobjZ(thing, true, &onmobj) && onmobj->z <= thing->z)
		{
			thing->z = MIN(thing->ceilingz - thing->height,
				onmobj->z + onmobj->height);

			// [BC] Mark this thing as having moved.
			thing->STFlags |= STFL_POSITIONCHANGED;
		}
	}
}

//=============================================================================
//
// P_ChangeSector	[RH] Was P_CheckSector in BOOM
//
// jff 3/19/98 added to just check monsters on the periphery
// of a moving sector instead of all in bounding box of the
// sector. Both more accurate and faster.
//
//=============================================================================

bool P_ChangeSector(sector_t *sector, int crunch, int amt, int floorOrCeil, bool isreset)
{
	zx::chasetrim::WorldChanged();	// [Doruk-Aksoy] features/chase-trim: a moving floor or ceiling can open a remembered wall
	zx::smartchase::SectorMoved(sector);	// [Doruk-Aksoy] features/smart-chase
	FChangePosition cpos;
	void(*iterator)(AActor *, FChangePosition *);
	void(*iterator2)(AActor *, FChangePosition *) = NULL;
	msecnode_t *n;

	cpos.nofit = false;
	cpos.crushchange = crunch;
	cpos.moveamt = abs(amt);
	cpos.movemidtex = false;
	cpos.sector = sector;

#ifdef _3DFLOORS
	// Also process all sectors that have 3D floors transferred from the
	// changed sector.
	if (sector->e->XFloor.attached.Size())
	{
		unsigned       i;
		sector_t*      sec;


		// Use different functions for the four different types of sector movement.
		// for 3D-floors the meaning of floor and ceiling is inverted!!!
		if (floorOrCeil == 1)
		{
			iterator = (amt >= 0) ? PIT_FloorRaise : PIT_FloorDrop;
		}
		else
		{
			iterator = (amt >= 0) ? PIT_CeilingRaise : PIT_CeilingLower;
		}

		for (i = 0; i < sector->e->XFloor.attached.Size(); i++)
		{
			sec = sector->e->XFloor.attached[i];
			P_Recalculate3DFloors(sec);	// Must recalculate the 3d floor and light lists

			// no thing checks for attached sectors because of heightsec
			if (sec->heightsec == sector) continue;

			for (n = sec->touching_thinglist; n; n = n->m_snext) n->visited = false;
			do
			{
				for (n = sec->touching_thinglist; n; n = n->m_snext)
				{
					if (!n->visited)
					{
						n->visited = true;
						// [Kaori-Chani] features/net-snapshot: a mirror keeps its sector
						// link and the collide switch clears its MF_NOBLOCKMAP.
						if ((( n->m_thing->NetworkFlags & NETFL_MIRROR ) == 0 ) &&
							(!(n->m_thing->flags & MF_NOBLOCKMAP) ||	//jff 4/7/98 don't do these
							(n->m_thing->flags5 & MF5_MOVEWITHSECTOR)))
						{
							iterator(n->m_thing, &cpos);
						}
						break;
					}
				}
			} while (n);
		}
	}
	P_Recalculate3DFloors(sector);			// Must recalculate the 3d floor and light lists
#endif


	// [RH] Use different functions for the four different types of sector
	// movement.
	switch (floorOrCeil)
	{
	case 0:
		// floor
		iterator = (amt < 0) ? PIT_FloorDrop : PIT_FloorRaise;
		break;

	case 1:
		// ceiling
		iterator = (amt < 0) ? PIT_CeilingLower : PIT_CeilingRaise;
		break;

	case 2:
		// 3dmidtex
		// This must check both floor and ceiling 
		iterator = (amt < 0) ? PIT_FloorDrop : PIT_FloorRaise;
		iterator2 = (amt < 0) ? PIT_CeilingLower : PIT_CeilingRaise;
		cpos.movemidtex = true;
		break;

	default:
		// invalid
		assert(floorOrCeil > 0 && floorOrCeil < 2);
		return false;
	}

	// killough 4/4/98: scan list front-to-back until empty or exhausted,
	// restarting from beginning after each thing is processed. Avoids
	// crashes, and is sure to examine all things in the sector, and only
	// the things which are in the sector, until a steady-state is reached.
	// Things can arbitrarily be inserted and removed and it won't mess up.
	//
	// killough 4/7/98: simplified to avoid using complicated counter

	// Mark all things invalid

	for (n = sector->touching_thinglist; n; n = n->m_snext)
		n->visited = false;

	do
	{
		for (n = sector->touching_thinglist; n; n = n->m_snext)	// go through list
		{
			if (!n->visited)								// unprocessed thing found
			{
				n->visited = true; 							// mark thing as processed
				// [Kaori-Chani] features/net-snapshot: as in the walk above, a mirror is never
				// crushed or pushed by a plane that moves under it.
				if ((( n->m_thing->NetworkFlags & NETFL_MIRROR ) == 0 ) &&
					(!(n->m_thing->flags & MF_NOBLOCKMAP) ||	//jff 4/7/98 don't do these
					(n->m_thing->flags5 & MF5_MOVEWITHSECTOR)))
				{
					iterator(n->m_thing, &cpos);		 			// process it
					if (iterator2 != NULL) iterator2(n->m_thing, &cpos);
				}
				break;										// exit and start over
			}
		}
	} while (n);	// repeat from scratch until all things left are marked valid

	// [Doruk-Aksoy] features/effects: the records it holds, and those in the sectors holding its 3D floors, ride the move as its things did.
	zx::effects::SectorMoved(sector, floorOrCeil, amt, cpos.moveamt);

	// [Kaori-Chani] features/net-snapshot: a client's copy of an obstacle cannot hold its
	// mover back, the server deciding a block and sending SNAPMVF_BLOCKED.
	if ( cpos.nofit && zx::netsnapshot::MoverDiscardsSectorVeto( ))
		cpos.nofit = false;

	if (!cpos.nofit && !isreset /* && sector->MoreFlags & (SECF_UNDERWATERMASK)*/)
	{
		// If this is a control sector for a deep water transfer, all actors in affected
		// sectors need to have their waterlevel information updated and if applicable,
		// execute appropriate sector actions.
		// Only check if the sector move was successful.
		TArray<sector_t *> & secs = sector->e->FakeFloor.Sectors;
		for (unsigned i = 0; i < secs.Size(); i++)
		{
			sector_t * s = secs[i];

			for (n = s->touching_thinglist; n; n = n->m_snext)
				n->visited = false;

			do
			{
				for (n = s->touching_thinglist; n; n = n->m_snext)	// go through list
				{
					if (!n->visited && n->m_thing->Sector == s)		// unprocessed thing found
					{
						n->visited = true; 							// mark thing as processed

						n->m_thing->UpdateWaterLevel(n->m_thing->z, false);
						P_CheckFakeFloorTriggers(n->m_thing, n->m_thing->z - amt);
					}
				}
			} while (n);	// repeat from scratch until all things left are marked valid
		}

	}

	if (portalGroupsActive && floorOrCeil != 2) P_CheckPortalPlane(sector, floorOrCeil);	// [Doruk-Aksoy] features/portals: uzdoom CheckPortalPlane, once the plane stands
	return cpos.nofit;
}

//=============================================================================
// phares 3/21/98
//
// Maintain a freelist of msecnode_t's to reduce memory allocs and frees.
//=============================================================================

msecnode_t *headsecnode = NULL;

//=============================================================================
//
// P_GetSecnode
//
// Retrieve a node from the freelist. The calling routine
// should make sure it sets all fields properly.
//
//=============================================================================

msecnode_t *P_GetSecnode()
{
	msecnode_t *node;

	if (headsecnode)
	{
		node = headsecnode;
		headsecnode = headsecnode->m_snext;
	}
	else
	{
		node = (msecnode_t *)M_Malloc(sizeof(*node));
	}
	return node;
}

//=============================================================================
//
// P_PutSecnode
//
// Returns a node to the freelist.
//
//=============================================================================

void P_PutSecnode(msecnode_t *node)
{
	node->m_snext = headsecnode;
	headsecnode = node;
}

//=============================================================================
// phares 3/16/98
//
// P_AddSecnode
//
// Searches the current list to see if this sector is
// already there. If not, it adds a sector node at the head of the list of
// sectors this object appears in. This is called when creating a list of
// nodes that will get linked in later. Returns a pointer to the new node.
//
//=============================================================================

msecnode_t *P_AddSecnode(sector_t *s, AActor *thing, msecnode_t *nextnode)
{
	msecnode_t *node;

	if (s == 0)
	{
		I_FatalError("AddSecnode of 0 for %s\n", thing->_StaticType.TypeName.GetChars());
	}

	node = nextnode;
	while (node)
	{
		if (node->m_sector == s)	// Already have a node for this sector?
		{
			node->m_thing = thing;	// Yes. Setting m_thing says 'keep it'.
			return nextnode;
		}
		node = node->m_tnext;
	}

	// Couldn't find an existing node for this sector. Add one at the head
	// of the list.

	node = P_GetSecnode();

	// killough 4/4/98, 4/7/98: mark new nodes unvisited.
	node->visited = 0;

	node->m_sector = s; 			// sector
	node->m_thing = thing; 		// mobj
	node->m_tprev = NULL;			// prev node on Thing thread
	node->m_tnext = nextnode;		// next node on Thing thread
	if (nextnode)
		nextnode->m_tprev = node;	// set back link on Thing

	// Add new node at head of sector thread starting at s->touching_thinglist

	node->m_sprev = NULL;			// prev node on sector thread
	node->m_snext = s->touching_thinglist; // next node on sector thread
	if (s->touching_thinglist)
		node->m_snext->m_sprev = node;
	s->touching_thinglist = node;
	return node;
}

//=============================================================================
//
// P_DelSecnode
//
// Deletes a sector node from the list of
// sectors this object appears in. Returns a pointer to the next node
// on the linked list, or NULL.
//
//=============================================================================

msecnode_t *P_DelSecnode(msecnode_t *node)
{
	msecnode_t* tp;  // prev node on thing thread
	msecnode_t* tn;  // next node on thing thread
	msecnode_t* sp;  // prev node on sector thread
	msecnode_t* sn;  // next node on sector thread

	if (node)
	{
		// Unlink from the Thing thread. The Thing thread begins at
		// sector_list and not from AActor->touching_sectorlist.

		tp = node->m_tprev;
		tn = node->m_tnext;
		if (tp)
			tp->m_tnext = tn;
		if (tn)
			tn->m_tprev = tp;

		// Unlink from the sector thread. This thread begins at
		// sector_t->touching_thinglist.

		sp = node->m_sprev;
		sn = node->m_snext;
		if (sp)
			sp->m_snext = sn;
		else
			node->m_sector->touching_thinglist = sn;
		if (sn)
			sn->m_sprev = sp;

		// Return this node to the freelist

		P_PutSecnode(node);
		return tn;
	}
	return NULL;
} 														// phares 3/13/98

//=============================================================================
//
// P_DelSector_List
//
// Deletes the sector_list and NULLs it.
//
//=============================================================================

void P_DelSector_List()
{
	if (sector_list != NULL)
	{
		P_DelSeclist(sector_list);
		sector_list = NULL;
	}
}

//=============================================================================
//
// P_DelSeclist
//
// Delete an entire sector list
//
//=============================================================================

void P_DelSeclist(msecnode_t *node)
{
	while (node)
		node = P_DelSecnode(node);
}

//=============================================================================
// phares 3/14/98
//
// P_CreateSecNodeList
//
// Alters/creates the sector_list that shows what sectors the object resides in
//
//=============================================================================

void P_CreateSecNodeList(AActor *thing, fixed_t x, fixed_t y)
{
	msecnode_t *node;

	// First, clear out the existing m_thing fields. As each node is
	// added or verified as needed, m_thing will be set properly. When
	// finished, delete all nodes where m_thing is still NULL. These
	// represent the sectors the Thing has vacated.

	node = sector_list;
	while (node)
	{
		node->m_thing = NULL;
		node = node->m_tnext;
	}

	FBoundingBox box(thing->x, thing->y, thing->radius);

	// [rc4l] Secnode replay (see the statics near spechit): when the immediately
	// preceding P_CheckPosition enumerated this exact (thing, x, y) box, replay its
	// recorded line list in identical order instead of sweeping the blockmap again.
	// Any P_CreateSecNodeList call consumes or discards the recording.
	const bool replay = SecnodeReplayValid && SecnodeReplayThing == thing &&
		SecnodeReplayX == thing->x && SecnodeReplayY == thing->y && SecnodeReplayRadius == thing->radius;
	SecnodeReplayValid = false;

	// [Doruk-Aksoy] features/relink-in-place: a radius-0 box has one corner, so no line straddles it and the walk would add nothing.
	FBlockLinesIterator it(box);
	line_t *ld;
	unsigned int ri = 0;

	for (; ComputeLinesCanStraddle(thing->radius.Raw());)
	{
		if (replay)
		{
			if (ri >= SecnodeReplayLines.Size())
				break;
			ld = SecnodeReplayLines[ri++];
		}
		else if ((ld = it.Next()) == NULL)
		{
			break;
		}

		if (box.Right() <= ld->bbox[BOXLEFT] ||
			box.Left() >= ld->bbox[BOXRIGHT] ||
			box.Top() <= ld->bbox[BOXBOTTOM] ||
			box.Bottom() >= ld->bbox[BOXTOP])
			continue;

		if (box.BoxOnLineSide(ld) != -1)
			continue;

		// This line crosses through the object.

		// Collect the sector(s) from the line and add to the
		// sector_list you're examining. If the Thing ends up being
		// allowed to move to this position, then the sector_list
		// will be attached to the Thing's AActor at touching_sectorlist.

		sector_list = P_AddSecnode(ld->frontsector, thing, sector_list);

		// Don't assume all lines are 2-sided, since some Things
		// like MT_TFOG are allowed regardless of whether their radius takes
		// them beyond an impassable linedef.

		// killough 3/27/98, 4/4/98:
		// Use sidedefs instead of 2s flag to determine two-sidedness.

		if (ld->backsector)
			sector_list = P_AddSecnode(ld->backsector, thing, sector_list);
	}

	// Add the sector of the (x,y) point to sector_list.

	sector_list = P_AddSecnode(thing->Sector, thing, sector_list);

	// Now delete any nodes that won't be used. These are the ones where
	// m_thing is still NULL.

	node = sector_list;
	while (node)
	{
		if (node->m_thing == NULL)
		{
			if (node == sector_list)
				sector_list = node->m_tnext;
			node = P_DelSecnode(node);
		}
		else
		{
			node = node->m_tnext;
		}
	}
}

//==========================================================================
//
//
//
//==========================================================================

static void SpawnDeepSplash(AActor *t1, const FTraceResults &trace, AActor *puff)
{
	fixedvec3 at;
	if (P_TraceWaterSpot(trace, at))
		P_HitWater(puff != NULL ? puff : t1, P_PointInSector(at.x, at.y), at.x, at.y, at.z);
}

//=============================================================================
//
// P_ActivateThingSpecial
//
// Handles the code for things activated by death, USESPECIAL or BUMPSPECIAL
//
//=============================================================================

bool P_ActivateThingSpecial(AActor * thing, AActor * trigger, bool death)
{
	bool res = false;

	// Target switching mechanism
	if (thing->activationtype & THINGSPEC_ThingTargets)		thing->target = trigger;
	if (thing->activationtype & THINGSPEC_TriggerTargets)	trigger->target = thing;

	// State change mechanism. The thing needs to be not dead and to have at least one of the relevant flags
	if (!death && (thing->activationtype & (THINGSPEC_Activate | THINGSPEC_Deactivate | THINGSPEC_Switch)))
	{
		// If a switchable thing does not know whether it should be activated
		// or deactivated, the default is to activate it.
		if ((thing->activationtype & THINGSPEC_Switch)
			&& !(thing->activationtype & (THINGSPEC_Activate | THINGSPEC_Deactivate)))
		{
			thing->activationtype |= THINGSPEC_Activate;
		}
		// Can it be activated?
		if (thing->activationtype & THINGSPEC_Activate)
		{
			thing->activationtype &= ~THINGSPEC_Activate; // Clear flag
			if (thing->activationtype & THINGSPEC_Switch) // Set other flag if switching
				thing->activationtype |= THINGSPEC_Deactivate;
			thing->Activate(trigger);
			res = true;
		}
		// If not, can it be deactivated?
		else if (thing->activationtype & THINGSPEC_Deactivate)
		{
			thing->activationtype &= ~THINGSPEC_Deactivate; // Clear flag
			if (thing->activationtype & THINGSPEC_Switch)	// Set other flag if switching
				thing->activationtype |= THINGSPEC_Activate;
			thing->Deactivate(trigger);
			res = true;
		}
	}

	// Run the special, if any
	if (thing->special)
	{
		res = !!P_ExecuteSpecial(thing->special, NULL,
			// TriggerActs overrides the level flag, which only concerns thing activated by death
			(((death && level.flags & LEVEL_ACTOWNSPECIAL && !(thing->activationtype & THINGSPEC_TriggerActs))
			|| (thing->activationtype & THINGSPEC_ThingActs)) // Who triggers?
			? thing : trigger),
			false, thing->args[0], thing->args[1], thing->args[2], thing->args[3], thing->args[4]);

		// Clears the special if it was run on thing's death or if flag is set.
		if (death || (thing->activationtype & THINGSPEC_ClearSpecial && res))
		{
			thing->special = 0;
			// [Kaori-Chani] features/net-snapshot: a clear no legacy command sends, for the props.
			zx::netsnapshot::NoteMemberCleared(thing, SNAP_PROPSM_SPECIAL);
		}
	}

	// Returns the result
	return res;
}
