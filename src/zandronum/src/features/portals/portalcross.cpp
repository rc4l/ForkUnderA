// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Adapted from UZDoom's playsim/p_map.cpp (PIT_CheckPortal and P_TryMove's portal crossing), in fixed point.

#include "features/portals/portalcross.h"

#include "actor.h"
#include "d_player.h"
#include "doomstat.h"
#include "m_bbox.h"
#include "p_local.h"
#include "r_defs.h"
#include "r_utility.h"
#include "features/handoff/effects.h"
#include "features/portals/linkedgroups.h"
#include "features/portals/portals.h"
#include "features/portals/computation/portalcross_compute.h"
#include "features/portals/computation/portalshot_compute.h"
#include "features/portals/computation/portalviewpath_compute.h"

using namespace zx::portaltable;

TArray<line_t *> portalhit;

// [Doruk-Aksoy] How far off its line, in map units, a crossing that lands on it is put, so the way back is a crossing too.
constexpr double kExitNudge = 1.0 / 256;

static fixed_t portals_Fixed(double units)
{
	return fixed_t::FromRaw(ComputeUnitsToRaw(units));
}

FPortalPos P_ThroughPortal(const PortalMove &move, const FPortalPos &pos)
{
	const PortalPose from = { FIXED2DBL(pos.x), FIXED2DBL(pos.y), FIXED2DBL(pos.z), pos.angle };
	const PortalPose to = ComputePortalEye(move, from);
	const FPortalPos out = { portals_Fixed(to.x), portals_Fixed(to.y), portals_Fixed(to.z), to.angle };
	return out;
}

bool P_BoxStraddles(const FBoundingBox &box, const line_t *ld)
{
	return box.Right() > ld->bbox[BOXLEFT] && box.Left() < ld->bbox[BOXRIGHT] && box.Top() > ld->bbox[BOXBOTTOM] && box.Bottom() < ld->bbox[BOXTOP] &&
		box.BoxOnLineSide(ld) == -1;
}

void P_NoteStraddledPortal(line_t *ld, const FBoundingBox &box)
{
	if (P_LinePortalPassable(ld) && P_BoxStraddles(box, ld)) portalhit.Push(ld);
}

// [Doruk-Aksoy] One portal's far side, true if it narrowed the move's opening.
static bool portals_CheckPast(FCheckPosition &tm, const line_t *origin)
{
	const FLinePortal &p = *P_GetLinePortal(origin);
	// [Doruk-Aksoy] The walk over the groups went through the linked ones itself.
	if (p.mType == kPorttLinked) return false;
	const PortalMove move = P_LinePortalMove(p);
	const fixedvec2 seen = P_GroupOffset(tm.sector->PortalGroup, origin->frontsector->PortalGroup);
	const FPortalPos at = P_ThroughPortal(move, { tm.x + seen.x, tm.y + seen.y, tm.thing->z, tm.thing->angle });
	const fixed_t dz = at.z - tm.thing->z;
	const FBoundingBox box(at.x, at.y, tm.thing->radius);
	bool narrowed = false;
	tm.thing->z += dz;
	validcount++;
	FBlockLinesIterator it(box);
	while (const line_t *ld = it.Next())
	{
		if (!P_BoxStraddles(box, ld)) continue;
		line_t opened;
		if (ld->backsector == NULL)
		{
			if (ld != p.mDestination) continue;
			// [Doruk-Aksoy] A one-sided destination opens onto its own front, a copy since the renderer may be reading the line.
			opened = *ld;
			opened.backsector = opened.frontsector;
			opened.sidedef[1] = opened.sidedef[0];
			ld = &opened;
		}
		const PortalVec ref = ComputeClosestOnLine(P_LineEnds(ld), FIXED2DBL(at.x), FIXED2DBL(at.y));
		FLineOpening open;
		P_LineOpening(open, tm.thing, ld, portals_Fixed(ref.x), portals_Fixed(ref.y), at.x, at.y);
		if (open.top - dz < tm.ceilingz)
		{
			tm.ceilingz = open.top - dz;
			tm.ceilingpic = open.ceilingpic;
			narrowed = true;
		}
		if (open.bottom - dz > tm.floorz)
		{
			tm.floorz = open.bottom - dz;
			tm.floorpic = open.floorpic;
			narrowed = true;
		}
		if (open.lowfloor - dz < tm.dropoffz) tm.dropoffz = open.lowfloor - dz;
	}
	tm.thing->z -= dz;
	return narrowed;
}

void P_CheckPastPortals(FCheckPosition &tm)
{
	for (unsigned i = 0; i < portalhit.Size(); i++)
	{
		if (portals_CheckPast(tm, portalhit[i])) tm.thing->BlockingLine = portalhit[i];
	}
}

// [Doruk-Aksoy] The console player's camera went through a portal: where it left and came out, for the frames between this tic and the last.
static void portals_NoteCameraCrossing(const AActor *thing, const PortalMove &move, double inX, double inY)
{
	if (players[consoleplayer].camera != thing) return;
	const PortalPose out = ComputePortalEye(move, { inX, inY, 0, 0 });
	const PortalViewCrossing crossing = { inX, inY, out.x, out.y, move.dz, move.angleDiff };
	const unsigned int id = thing->rcSerial;
	zx::handoff::RunOrQueueFor([id, crossing]() { R_AddViewCrossing(id, crossing); });
}

// [Doruk-Aksoy] The noted portal a move through its thing's group enters first, -1 for none, and how far along that is.
static int portals_FirstEntered(const AActor *thing, fixed_t x, fixed_t y, double &nearest)
{
	int into = -1;
	for (unsigned i = 0; i < portalhit.Size(); i++)
	{
		const line_t *ld = portalhit[i];
		if (ld->frontsector->PortalGroup != thing->Sector->PortalGroup) continue;
		if (!ComputeEntersPortal(P_PointOnLineSide(thing->x, thing->y, ld), P_PointOnLineSide(x, y, ld))) continue;
		const double frac = ComputeCrossingFraction(P_LineEnds(ld), FIXED2DBL(thing->x), FIXED2DBL(thing->y), FIXED2DBL(x), FIXED2DBL(y));
		if (into >= 0 && frac >= nearest) continue;
		into = int(i);
		nearest = frac;
	}
	return into;
}

// [Doruk-Aksoy] uzdoom P_TryMove: a move taken through a linked line, into the same space told from elsewhere, so nothing turns and its lines stay noted.
static void portals_CrossLinked(AActor *thing, fixed_t &x, fixed_t &y, double at, const FLinePortal &p, FCheckPosition &tm)
{
	const PortalMove move = P_LinePortalMove(p);
	portals_NoteCameraCrossing(thing, move, FIXED2DBL(thing->x) + at * FIXED2DBL(x - thing->x), FIXED2DBL(thing->y) + at * FIXED2DBL(y - thing->y));
	thing->UnlinkFromWorld();
	x += p.mXDisplacement;
	y += p.mYDisplacement;
	portals_Displace(thing, p.mXDisplacement, p.mYDisplacement);
	thing->x = x;
	thing->y = y;
	thing->LinkToWorld();
	P_FindFloorCeiling(thing);
	tm.portalstep = false;
	tm.portalcrossed = true;
	tm.portalmove = move;
}

PortalCrossing P_CrossLinePortal(AActor *thing, fixed_t x, fixed_t y, FCheckPosition &tm)
{
	double nearest = 0;
	int hit = portals_FirstEntered(thing, x, y, nearest);
	if (hit < 0) return PortalCrossing::kNone;
	const line_t *into = portalhit[hit];
	if (P_GetLinePortal(into)->mType == kPorttLinked)
	{
		// [Doruk-Aksoy] Each linked portal is taken from where the move came in, then whatever linked ones the rest of it enters.
		fixed_t fromx = thing->x, fromy = thing->y;
		do
		{
			const FLinePortal &p = *P_GetLinePortal(into);
			portalhit.Delete(hit);
			portals_CrossLinked(thing, x, y, nearest, p, tm);
			fromx += p.mXDisplacement;
			fromy += p.mYDisplacement;
			thing->x = fromx;
			thing->y = fromy;
			hit = portals_FirstEntered(thing, x, y, nearest);
			thing->x = x;
			thing->y = y;
			into = hit < 0 ? NULL : portalhit[hit];
		} while (into != NULL && P_GetLinePortal(into)->mType == kPorttLinked);
		return PortalCrossing::kCrossed;
	}

	const FLinePortal &p = *P_GetLinePortal(into);
	const PortalMove move = P_LinePortalMove(p);
	const FPortalPos old = { thing->x, thing->y, thing->z, thing->angle };
	FPortalPos to = P_ThroughPortal(move, { x, y, old.z, old.angle });
	if (P_PointOnLineSide(to.x, to.y, p.mDestination) == 1)
	{
		const PortalVec off = ComputeStepOffLine(P_LineEnds(p.mDestination), kExitNudge);
		to.x += portals_Fixed(off.x);
		to.y += portals_Fixed(off.y);
	}

	// [Doruk-Aksoy] Things only: its lines were measured from this side.
	const FPortalPos from = P_ThroughPortal(move, old);
	thing->x = from.x;
	thing->y = from.y;
	thing->z = to.z;
	const bool clear = P_CheckPosition(thing, to.x, to.y, true);
	thing->x = old.x;
	thing->y = old.y;
	thing->z = old.z;
	if (!clear) return PortalCrossing::kBlocked;

	thing->UnlinkFromWorld();
	thing->x = to.x;
	thing->y = to.y;
	thing->z = to.z;
	thing->angle = to.angle;
	P_TurnByPortal(move, thing->velx, thing->vely);
	thing->LinkToWorld();
	P_FindFloorCeiling(thing);
	thing->PrevX = thing->x;
	thing->PrevY = thing->y;
	thing->PrevZ = thing->z;
	thing->PrevAngle = thing->angle;
	if (thing->player != NULL && thing->player->mo == thing) thing->player->viewz += to.z - old.z;
	tm.portalcrossed = true;
	tm.portalmove = move;
	portals_NoteCameraCrossing(thing, move, FIXED2DBL(old.x) + nearest * FIXED2DBL(x - old.x), FIXED2DBL(old.y) + nearest * FIXED2DBL(y - old.y));
	return PortalCrossing::kCrossed;
}

void P_TurnByPortal(const PortalMove &move, fixed_t &x, fixed_t &y)
{
	const PortalVec v = ComputePortalTurned(move, FIXED2DBL(x), FIXED2DBL(y));
	x = portals_Fixed(v.x);
	y = portals_Fixed(v.y);
}

void P_TurnPastPortal(const FCheckPosition &tm, fixed_t &movex, fixed_t &movey)
{
	if (tm.portalcrossed) P_TurnByPortal(tm.portalmove, movex, movey);
}

// [Doruk-Aksoy] The most portals one offset is carried through, so two that face each other end it.
constexpr int kMaxOffsetPortals = 16;

// [Doruk-Aksoy] Whether a step's box and a line's meet, which most steps and lines fail before any division.
static bool portals_NearLine(const line_t *ld, const FPortalPos &from, const FPortalPos &to)
{
	return MIN(from.x, to.x) <= ld->bbox[BOXRIGHT] && MAX(from.x, to.x) >= ld->bbox[BOXLEFT] &&
		MIN(from.y, to.y) <= ld->bbox[BOXTOP] && MAX(from.y, to.y) >= ld->bbox[BOXBOTTOM];
}

bool portals_Offset(fixed_t fromx, fixed_t fromy, fixed_t &x, fixed_t &y)
{
	FPortalPos from = { fromx, fromy, 0, 0 }, to = { x, y, 0, 0 };
	bool moved = false;
	for (int crossed = 0; crossed < kMaxOffsetPortals; crossed++)
	{
		const FLinePortal *into = NULL;
		double nearest = 0;
		for (unsigned i = 0; i < interactivePortals.Size(); i++)
		{
			const FLinePortal &p = linePortals[interactivePortals[i]];
			if (!portals_NearLine(p.mOrigin, from, to)) continue;
			const double frac = ComputeOffsetEnters(P_LineEnds(p.mOrigin), FIXED2DBL(from.x), FIXED2DBL(from.y), FIXED2DBL(to.x), FIXED2DBL(to.y));
			if (frac < 0 || (into != NULL && frac >= nearest)) continue;
			into = &p;
			nearest = frac;
		}
		if (into == NULL) break;
		const PortalMove move = P_LinePortalMove(*into);
		from.x += portals_Fixed(nearest * FIXED2DBL(to.x - from.x));
		from.y += portals_Fixed(nearest * FIXED2DBL(to.y - from.y));
		from = P_ThroughPortal(move, from);
		to = P_ThroughPortal(move, to);
		moved = true;
	}
	x = to.x;
	y = to.y;
	return moved;
}
