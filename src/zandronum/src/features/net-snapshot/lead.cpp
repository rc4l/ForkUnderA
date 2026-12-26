// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: lead.cpp
//
// Description: The guess of where a player stands a tic on from their newest record
// (lead.h). Everything it goes by but the map is the record's or the class's,
// so a server and its clients come to one place.
//
//-----------------------------------------------------------------------------

#include <math.h>
#include <stdint.h>

#include "actor.h"
#include "d_player.h"
#include "doomdata.h"
#include "g_level.h"
#include "m_bbox.h"
#include "p_local.h"
#include "r_defs.h"
#include "r_state.h"
#include "tarray.h"
#include "features/reverse-gravity/reversegravity.h"
#include "features/net-snapshot/computation/lead_compute.h"
#include "features/net-snapshot/computation/stand_compute.h"	// ComputeStandTurn
#include "features/net-snapshot/lead.h"

namespace zx { namespace netsnapshot {

// [Kaori-Chani] A body put elsewhere to ask the map about, unlinked nowhere, and back as it goes.
struct LeadBodyPut
{
	AActor * const		pActor;
	const fixed_t		x, y, z, radius, height, floorz, ceilingz, dropoffz;
	const FTextureID	floorpic, ceilingpic;
	sector_t * const	floorsector;
	sector_t * const	ceilingsector;

	explicit LeadBodyPut(AActor * p) : pActor(p), x(p->x), y(p->y), z(p->z), radius(p->radius),
		height(p->height), floorz(p->floorz), ceilingz(p->ceilingz), dropoffz(p->dropoffz),
		floorpic(p->floorpic), ceilingpic(p->ceilingpic), floorsector(p->floorsector),
		ceilingsector(p->ceilingsector) {}
	~LeadBodyPut()
	{
		pActor->x = x;
		pActor->y = y;
		pActor->z = z;
		pActor->radius = radius;
		pActor->height = height;
		pActor->floorz = floorz;
		pActor->ceilingz = ceilingz;
		pActor->dropoffz = dropoffz;
		pActor->floorpic = floorpic;
		pActor->ceilingpic = ceilingpic;
		pActor->floorsector = floorsector;
		pActor->ceilingsector = ceilingsector;
	}
};

void FindBoxPlanes(AActor * pActor, fixed_t x, fixed_t y, fixed_t z, fixed_t inset,
	int64_t & floorZ, int64_t & ceilZ, const secplane_t *& pFloor, const secplane_t *& pCeil)
{
	const LeadBodyPut was(pActor);
	pActor->x = x;
	pActor->y = y;
	pActor->z = z;
	pActor->radius = (was.radius > inset) ? was.radius - inset : was.radius;
	P_FindFloorCeiling(pActor);
	floorZ = pActor->floorz.Raw();
	ceilZ = pActor->ceilingz.Raw();
	// [Kaori-Chani] The plane struck, as plane-impact's StruckPlane names it: the sector's that set
	// the height, where it lies at that height under the centre.
	const sector_t * const fs = pActor->floorsector;
	const sector_t * const cs = pActor->ceilingsector;
	pFloor = ((fs != NULL) && (fs->floorplane.ZatPoint(x, y) == pActor->floorz))
		? &fs->floorplane : NULL;
	pCeil = ((cs != NULL) && (cs->ceilingplane.ZatPoint(x, y) == pActor->ceilingz))
		? &cs->ceilingplane : NULL;
}

// [Kaori-Chani] Whether a box touches a line, as PIT_CheckLine tests it.
static bool lead_Touches(const FBoundingBox & box, const line_t * ld)
{
	return (box.Right() > ld->bbox[BOXLEFT]) && (box.Left() < ld->bbox[BOXRIGHT])
		&& (box.Top() > ld->bbox[BOXBOTTOM]) && (box.Bottom() < ld->bbox[BOXTOP])
		&& (box.BoxOnLineSide(ld) == -1);
}

// [Kaori-Chani] The lines a body's way may meet: those its box sweeps but doesn't touch as it sets
// off, as a rounded place can graze a wall the player only stands at.
static void lead_ListLines(const SnapLeadTold & told, fixed_t radius, TArray<line_t *> & lines)
{
	const FBoundingBox from(told.at[0], told.at[1], radius);
	const FBoundingBox to(told.at[0] + told.vel[0], told.at[1] + told.vel[1], radius);
	const FBoundingBox swept = from | to;
	lines.Clear();
	FBlockLinesIterator it(swept);
	line_t * ld;
	while ((ld = it.Next()) != NULL)
	{
		if (lead_Touches(swept, ld) && (lead_Touches(from, ld) == false))
			lines.Push(ld);
	}
}

// [Kaori-Chani] Whether a body goes over a line, `z` its height, raised to a step it takes: the
// tests PIT_CheckLine and P_TryMove make of a player, at the line's nearest point.
static bool lead_LineOpen(AActor * pBody, line_t * ld, fixed_t maxStep, fixed_t & z)
{
	const bool bRail = (ld->flags & ML_RAILING) != 0;
	if ((ld->backsector == NULL) || ((bRail == false) && P_IsBlockedByLine(pBody, ld)))
		return false;
	const double dx = (double)ld->dx, dy = (double)ld->dy;
	const double len2 = dx * dx + dy * dy;
	double f = (len2 > 0.0) ? (((double)pBody->x - (double)ld->v1->x) * dx
		+ ((double)pBody->y - (double)ld->v1->y) * dy) / len2 : 0.0;
	f = (f < 0.0) ? 0.0 : ((f > 1.0) ? 1.0 : f);
	const fixed_t x = ld->v1->x + (fixed_t)(dx * f), y = ld->v1->y + (fixed_t)(dy * f);
	FLineOpening open;
	P_LineOpening(open, pBody, ld, x, y, pBody->x, pBody->y);
	const sector_t * const front = ld->frontsector;
	const sector_t * const back = ld->backsector;
	// [Kaori-Chani] One slope on both sides is no step, however far off its point is.
	const bool bOneSlope = (front->floorplane == back->floorplane)
		&& ((front->floorplane.a | front->floorplane.b) != 0) && (open.abovemidtex == false)
		&& (front->e->XFloor.ffloors.Size() == 0) && (back->e->XFloor.ffloors.Size() == 0);
	fixed_t bottom = (bOneSlope && (open.bottom > z)) ? z : open.bottom;
	if (bRail && (((level.flags2 & LEVEL2_RAILINGHACK) == 0)
		|| (open.bottom == P_PointInSector(pBody->x, pBody->y)->floorplane.ZatPoint(x, y))))
		bottom += 32 * FRACUNIT;
	return ComputeLeadPasses(open.top, bottom, pBody->height, maxStep,
		zx::reversegravity::Reversed(pBody), z);
}

// [Kaori-Chani] The place's height and whether they stand there, from the floor their box finds, or
// the ceiling, turned over, for one who hangs.
static void lead_Land(AActor * pBody, const SnapLeadTold & told, SnapLeadPlace & out)
{
	int64_t floorZ = 0, ceilZ = 0;
	const secplane_t * pFloor = NULL;
	const secplane_t * pCeil = NULL;
	const fixed_t z = pBody->z;
	FindBoxPlanes(pBody, out.at[0], out.at[1], z, 0, floorZ, ceilZ, pFloor, pCeil);
	const bool bHangs = (told.hang != 0);
	SnapLeadGround ground = { fixed_t::FromRaw(bHangs ? -ceilZ : floorZ),
		fixed_t::FromRaw(bHangs ? -floorZ : ceilZ), pBody->height, false };
	const secplane_t * const pGround = bHangs ? pCeil : pFloor;
	if ((pGround != NULL) && (pGround->c != 0))
	{
		const double tilt = (fabs((double)pGround->a) + fabs((double)pGround->b))
			/ fabs((double)pGround->c);
		const fixed_t there = pGround->ZatPoint(told.at[0], told.at[1]);
		ground.bSlope = ComputeLeadOnSlope(told, bHangs ? -there : there, tilt);
	}
	ComputeLeadLands(told, ComputeStandTurn(z, told.hang), ground, out);
}

// [Kaori-Chani] A body of the player's size moved a tic over the map.
static SnapLeadPlace lead_Go(APlayerPawn * pBody, const SnapLeadTold & told)
{
	SnapLeadPlace out = ComputeLeadFree(told);
	pBody->z = ComputeStandTurn(told.z, told.hang);
	const fixed_t maxStep = pBody->GetDefault()->MaxStepHeight;
	static TArray<line_t *> lines;
	lead_ListLines(told, pBody->radius, lines);
	if (lines.Size() > 0)
	{
		const auto open = [pBody, maxStep](fixed_t x, fixed_t y)
		{
			const FBoundingBox box(x, y, pBody->radius);
			fixed_t z = pBody->z;
			pBody->x = x;
			pBody->y = y;
			for (unsigned int k = 0; k < lines.Size(); ++k)
			{
				if (lead_Touches(box, lines[k]) && (lead_LineOpen(pBody, lines[k], maxStep, z)
					== false))
					return false;
			}
			pBody->z = z;
			return true;
		};
		ComputeLeadWalk(told, open, out.at[0], out.at[1]);
	}
	lead_Land(pBody, told, out);
	return out;
}

fixed_t LeadHang(const APlayerPawn * pBody, WORD misc)
{
	return ((pBody != NULL) && zx::reversegravity::Reversed(pBody))
		? ComputeLeadHeight(pBody->FullHeight, misc) : (fixed_t)0;
}

SnapLeadPlace LeadPlayer(SnapLeadStill & still, APlayerPawn * pBody, const SnapLeadTold & told)
{
	if (ComputeLeadRests(still, told))
		return ComputeLeadStays(told);
	// [Kaori-Chani] By the cheats, which every client is told of, not by a flag no record carries.
	if ((pBody == NULL) || ((pBody->player != NULL)
		&& (pBody->player->cheats & (CF_NOCLIP | CF_NOCLIP2))))
	{
		SnapLeadPlace free = ComputeLeadFree(told);
		ComputeLeadAhead(still, told, free, ComputeLeadFree);
		return free;
	}
	const LeadBodyPut was(pBody);
	// [Kaori-Chani] A rounded place is up to half a unit nearer a wall than the player was.
	const fixed_t inset = (was.radius > FRACUNIT) ? FRACUNIT : fixed_t(0);
	pBody->radius = was.radius - inset;
	pBody->height = ComputeLeadHeight(pBody->FullHeight, told.misc);
	SnapLeadPlace out = lead_Go(pBody, told);
	ComputeLeadAhead(still, told, out,
		[pBody](const SnapLeadTold & next) { return lead_Go(pBody, next); });
	out.inset = inset;
	return out;
}

} } // namespace zx::netsnapshot
