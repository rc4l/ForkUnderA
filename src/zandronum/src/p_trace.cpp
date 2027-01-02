/*
** p_trace.cpp
** Generalized trace function, like most 3D games have
**
**---------------------------------------------------------------------------
** Copyright 1998-2006 Randy Heit
** All rights reserved.
**
** Redistribution and use in source and binary forms, with or without
** modification, are permitted provided that the following conditions
** are met:
**
** 1. Redistributions of source code must retain the above copyright
**    notice, this list of conditions and the following disclaimer.
** 2. Redistributions in binary form must reproduce the above copyright
**    notice, this list of conditions and the following disclaimer in the
**    documentation and/or other materials provided with the distribution.
** 3. The name of the author may not be used to endorse or promote products
**    derived from this software without specific prior written permission.
**
** THIS SOFTWARE IS PROVIDED BY THE AUTHOR ``AS IS'' AND ANY EXPRESS OR
** IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
** OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
** IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY DIRECT, INDIRECT,
** INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT
** NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
** DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
** THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
** (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
** THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
**---------------------------------------------------------------------------
**
*/

#include <cstring>

#include "p_trace.h"
#include "p_local.h"
#include "i_system.h"
#include "r_sky.h"
#include "doomstat.h"
// [BB] New #includes.
#include "unlagged.h"
#include "features/sticky/sticky.h"	// [MGOOOOOO] an actor and what rides it are one body
#include "features/reverse-gravity/reversegravity.h"	// [MGOOOOOO] HitZ
#include "features/acs-traces/computation/tracesize_compute.h"	// [Doruk-Aksoy] thick traces
#include "features/portals/portalcross.h"	// [Doruk-Aksoy] traces through line portals
#include "features/portals/linkedgroups.h"	// [Doruk-Aksoy] and through linked planes
#include "features/portals/computation/portalshot_compute.h"
#include <cmath>
#include <cstdint>

struct FTraceInfo
{
	fixed_t StartX, StartY, StartZ;
	fixed_t Vx, Vy, Vz;
	DWORD ActorMask, WallMask;
	AActor *IgnoreThis;
	FTraceResults *Results;
	sector_t *CurSector;
	fixed_t MaxDist;
	fixed_t EnterDist;
	fixed_t LimitZ;	// [Doruk-Aksoy] uzdoom: the last linked plane it went through, so planes set too close never catch it twice
	ETraceStatus (*TraceCallback)(FTraceResults &res, void *data);
	void *TraceCallbackData;
	DWORD TraceFlags;
	int inshootthrough;
	// [Doruk-Aksoy] features/acs-traces: a thick trace's pad across the ground and up and down, both 0 for a line.
	fixed_t PadRadius, PadHeight;

	// These are required for 3D-floor checking
	// to create a fake sector with a floor 
	// or ceiling plane coming from a 3D-floor
	sector_t DummySector[2];	
	int sectorsel;		

	bool TraceTraverse (int ptflags);
	void Setup3DFloors(fixed_t x, fixed_t y, fixed_t z);
	void NoteRay();
	bool OpensIntoPortal(const line_t *line, fixed_t x, fixed_t y, fixed_t z) const;
	bool EnterLinePortal(FPathTraverse &it, const intercept_t *in, int ptflags, fixed_t x, fixed_t y, fixed_t z, fixed_t dist);
	bool EnterPlanePortal(FPathTraverse &it, int ptflags, fixed_t dist);
	void LeaveSide(fixed_t dist);
	void EnterSide(const FPortalPos &start, sector_t *sec, fixed_t dist, const fixedvec3 &left);
	bool CheckPlane(const secplane_t &plane);
	bool CheckSectorPlane (const sector_t *sector, bool checkFloor);
	bool Check3DFloorPlane(const F3DFloor *ffloor, bool checkBottom);
	bool PaddedActor(intercept_t *in, fixed_t thingradius, int thingsides, fixed_t thingz, fixed_t thingtopz, fixed_t &frac,
		fixed_t &hitx, fixed_t &hity, fixed_t &hitz, fixed_t &dist, fixed_t &offset, fixed_t &offsetZ);
	bool PadReaches(fixed_t x, fixed_t y, fixed_t z, const AActor *thing, fixed_t thingz, fixed_t thingtopz);
};

static bool EditTraceResult (DWORD flags, FTraceResults &res);


bool Trace (fixed_t x, fixed_t y, fixed_t z, sector_t *sector,
			fixed_t vx, fixed_t vy, fixed_t vz, fixed_t maxDist,
			DWORD actorMask, DWORD wallMask, AActor *ignore,
			FTraceResults &res,
			DWORD flags, ETraceStatus (*callback)(FTraceResults &res, void *), void *callbackdata,
			fixed_t padRadius, fixed_t padHeight)
{
	int ptflags;
	FTraceInfo inf;

	ptflags = actorMask ? PT_ADDLINES|PT_ADDTHINGS|PT_COMPATIBLE : PT_ADDLINES;

	inf.StartX = x;
	inf.StartY = y;
	inf.StartZ = z;
	inf.Vx = vx;
	inf.Vy = vy;
	inf.Vz = vz;
	inf.ActorMask = actorMask;
	inf.WallMask = wallMask;
	inf.IgnoreThis = ignore;
	inf.CurSector = sector;
	inf.MaxDist = maxDist;
	inf.EnterDist = 0;
	inf.TraceCallback = callback;
	inf.TraceCallbackData = callbackdata;
	inf.TraceFlags = flags;
	inf.Results = &res;
	inf.inshootthrough = true;
	inf.sectorsel=0;
	inf.PadRadius = padRadius;
	inf.PadHeight = padHeight;
	memset(&res, 0, sizeof(res));
	/* // Redundant with the memset
	res.HitType = TRACE_HitNone;
	res.CrossedWater = NULL;
	res.Crossed3DWater = NULL;
	*/

	// [Doruk-Aksoy] uzdoom: it may start past a linked plane of the sector it was asked from.
	if (portalGroupsActive)
	{
		P_ThroughLinkedPlanes(inf.StartX, inf.StartY, z, inf.CurSector, false);
		inf.LimitZ = vz < 0 ? FIXED_MAX : FIXED_MIN;
		res.relocated = inf.StartX != x || inf.StartY != y;
		x = inf.StartX;
		y = inf.StartY;
	}
	inf.NoteRay();
	inf.Setup3DFloors(x, y, z);

	// check for overflows and clip if necessary
	SQWORD xd = (SQWORD)x + ( ( SQWORD(vx) * SQWORD(maxDist) )>>16);

	if (xd>SQWORD(32767)*FRACUNIT)
	{
		maxDist = inf.MaxDist = FixedDiv(FIXED_MAX - x, vx);
	}
	else if (xd<-SQWORD(32767)*FRACUNIT)
	{
		maxDist = inf.MaxDist = FixedDiv(FIXED_MIN - x, vx);
	}


	SQWORD yd = (SQWORD)y + ( ( SQWORD(vy) * SQWORD(maxDist) )>>16);

	if (yd>SQWORD(32767)*FRACUNIT)
	{
		maxDist = inf.MaxDist=FixedDiv(FIXED_MAX-y,vy);
	}
	else if (yd<-SQWORD(32767)*FRACUNIT)
	{
		maxDist = inf.MaxDist=FixedDiv(FIXED_MIN-y,vy);
	}

	// recalculate the trace's end points for robustness
	if (inf.TraceTraverse (ptflags))
	{ // check for intersection with floor/ceiling
		res.Sector = &sectors[inf.CurSector->sectornum];

		if (inf.CurSector->PortalBlocksMovement (sector_t::floor) && inf.CheckSectorPlane (inf.CurSector, true))
		{
			res.HitType = TRACE_HitFloor;
			res.HitTexture = inf.CurSector->GetTexture(sector_t::floor);
			if (res.CrossedWater == NULL &&
				inf.CurSector->heightsec != NULL &&
				inf.CurSector->heightsec->floorplane.ZatPoint (res.X, res.Y) >= res.Z)
			{
				res.CrossedWater = &sectors[inf.CurSector->sectornum];
			}
		}
		else if (inf.CurSector->PortalBlocksMovement (sector_t::ceiling) && inf.CheckSectorPlane (inf.CurSector, false))
		{
			res.HitType = TRACE_HitCeiling;
			res.HitTexture = inf.CurSector->GetTexture(sector_t::ceiling);
		}
	}

	// [BB] Keep track of a potential offset caused by the reconciliation (assuming that 'ignore' is the attacker).
	UNLAGGED_GetHitOffset ( ignore, res, res.unlaggedHitOffset );

	if (res.HitType != TRACE_HitNone)
	{
		if (flags)
		{
			return EditTraceResult (flags, res);
		}
		else
		{
			return true;
		}
	}
	else
	{
		res.HitType = TRACE_HitNone;
		res.X = inf.StartX + FixedMul (inf.Vx, maxDist);
		res.Y = inf.StartY + FixedMul (inf.Vy, maxDist);
		res.Z = inf.StartZ + FixedMul (inf.Vz, maxDist);
		res.Distance = maxDist;
		res.Fraction = FRACUNIT;
		return false;
	}
}

#ifdef _3DFLOORS
// [Doruk-Aksoy] A 3D floor's plane stands in for the clipped sector's own, and for the linked portal that one had.
static void ClipToPlane(sector_t *sector, int pos, const secplane_t &plane, FTextureID texture)
{
	(pos == sector_t::floor ? sector->floorplane : sector->ceilingplane) = plane;
	sector->SetTexture(pos, texture, false);
	sector->planes[pos].Flags &= ~PLANEF_LINKED;
}
#endif

// [Doruk-Aksoy] Clips the sector the trace is in to the part between its 3D floors a point stands in, at the start and past each portal.
void FTraceInfo::Setup3DFloors(fixed_t x, fixed_t y, fixed_t z)
{
#ifdef _3DFLOORS
	TDeletingArray<F3DFloor*> &ff = CurSector->e->XFloor.ffloors;
	if (ff.Size() == 0) return;

	sector_t *const sector = &DummySector[sectorsel];
	memcpy(sector, CurSector, sizeof(sector_t));
	CurSector = sector;
	sectorsel ^= 1;
	fixed_t bf = sector->floorplane.ZatPoint (x, y);
	fixed_t bc = sector->ceilingplane.ZatPoint (x, y);

	for (unsigned int i = 0; i < ff.Size(); i++)
	{
		F3DFloor *rover = ff[i];
		if (!(rover->flags&FF_EXISTS))
			continue;

		if (rover->flags&FF_SWIMMABLE && Results->Crossed3DWater == NULL)
		{
			if (Check3DFloorPlane(rover, false))
				Results->Crossed3DWater = rover;
		}

		if (!(rover->flags&FF_SHOOTTHROUGH))
		{
			fixed_t ff_bottom=rover->bottom.plane->ZatPoint(x, y);
			fixed_t ff_top=rover->top.plane->ZatPoint(x, y);
			// clip to the part of the sector we are in
			if (z>ff_top)
			{
				// above
				if (bf<ff_top)
				{
					ClipToPlane(sector, sector_t::floor, *rover->top.plane, *rover->top.texture);
					bf=ff_top;
				}
			}
			else if (z<ff_bottom)
			{
				//below
				if (bc>ff_bottom)
				{
					ClipToPlane(sector, sector_t::ceiling, *rover->bottom.plane, *rover->bottom.texture);
					bc=ff_bottom;
				}
			}
			else
			{
				// inside
				if (bf<ff_bottom)
				{
					ClipToPlane(sector, sector_t::floor, *rover->bottom.plane, *rover->bottom.texture);
					bf=ff_bottom;
				}

				if (bc>ff_top)
				{
					ClipToPlane(sector, sector_t::ceiling, *rover->top.plane, *rover->top.texture);
					bc=ff_top;
				}
				inshootthrough = false;
			}
		}
	}
#endif
}

void FTraceInfo::NoteRay()
{
	Results->SrcX = StartX;
	Results->SrcY = StartY;
	Results->SrcZ = StartZ;
	Results->Vx = Vx;
	Results->Vy = Vy;
	Results->Vz = Vz;
}

// [Doruk-Aksoy] Whether the trace meets a line at its portal: from the front, over no floor or ceiling of this side, and between those of the sector behind.
bool FTraceInfo::OpensIntoPortal(const line_t *line, fixed_t x, fixed_t y, fixed_t z) const
{
	if (!P_LinePortalPassable(line) || P_PointOnLineSide(StartX, StartY, line) == 1) return false;
	if ((TraceFlags & TRACE_PortalRestrict) && P_GetLinePortal(line)->mType != zx::portaltable::kPorttLinked) return false;
	const sector_t *back = line->backsector;
	return zx::portaltable::ComputeShotOpensPortal(z.Raw(), CurSector->floorplane.ZatPoint(x, y).Raw(), CurSector->ceilingplane.ZatPoint(x, y).Raw(),
		back != NULL, back != NULL ? back->floorplane.ZatPoint(x, y).Raw() : 0, back != NULL ? back->ceilingplane.ZatPoint(x, y).Raw() : 0);
}

// [Doruk-Aksoy] Water crossed on this side of a portal is on this side's ray, so its splash is found as the trace leaves.
void FTraceInfo::LeaveSide(fixed_t dist)
{
	Results->Distance = dist;
	if (!Results->WaterNoted) Results->WaterNoted = P_TraceWaterSpot(*Results, Results->WaterSpot);
}

// [Doruk-Aksoy] Goes on past a portal it met at `left`, the whole trace as if it had begun at `start` on that side.
void FTraceInfo::EnterSide(const FPortalPos &start, sector_t *sec, fixed_t dist, const fixedvec3 &left)
{
	StartX = start.x;
	StartY = start.y;
	StartZ = start.z;
	EnterDist = dist;
	CurSector = sec;
	inshootthrough = true;
	NoteRay();
	Results->PortalTurn = start.angle;
	Results->relocated = true;
	if ((TraceFlags & TRACE_ReportPortals) && TraceCallback != NULL)
	{
		Results->HitType = TRACE_CrossingPortal;
		Results->X = left.x;
		Results->Y = left.y;
		Results->Z = left.z;
		TraceCallback(*Results, TraceCallbackData);
		Results->HitType = TRACE_HitNone;
	}
	Setup3DFloors(StartX + FixedMul(Vx, dist), StartY + FixedMul(Vy, dist), StartZ + FixedMul(Vz, dist));
}

// [Doruk-Aksoy] Through a line portal, false if the path walk meets the line from behind.
bool FTraceInfo::EnterLinePortal(FPathTraverse &it, const intercept_t *in, int ptflags, fixed_t x, fixed_t y, fixed_t z, fixed_t dist)
{
	// [Doruk-Aksoy] Kept, since the walk past the portal refills the intercepts.
	const line_t *const entered = in->d.line;
	const FLinePortal &portal = *P_GetLinePortal(entered);
	FPortalPos start = { StartX, StartY, StartZ, Results->PortalTurn };
	if (!it.PortalRelocate(in, ptflags, start)) return false;
	LeaveSide(dist);
	P_TurnByPortal(P_LinePortalMove(portal), Vx, Vy);
	if (portalGroupsActive) LimitZ += start.z - StartZ;
	if (portal.mType != zx::portaltable::kPorttLinked) Results->unlinked = true;
	Results->Portal = entered;
	const fixedvec3 left = { x, y, z };
	EnterSide(start, portal.mDestination->frontsector, dist, left);
	return true;
}

// [Doruk-Aksoy] uzdoom EnterSectorPortal: through the linked plane the trace is past by `dist`, if any; here also past the last line it meets, where upstream's ends.
bool FTraceInfo::EnterPlanePortal(FPathTraverse &it, int ptflags, fixed_t dist)
{
	const int plane = Vz < 0 ? sector_t::floor : sector_t::ceiling;
	if (Vz == 0 || CurSector->PortalBlocksMovement(plane)) return false;
	const fixed_t portz = P_PortalPlaneZ(CurSector, plane);
	if (!zx::portaltable::ComputeTracePastPlane(Vz < 0, (StartZ + FixedMul(Vz, dist)).Raw(), portz.Raw(), LimitZ.Raw())) return false;
	const fixed_t at = clamp(FixedDiv(portz - StartZ, Vz), EnterDist, dist);
	const fixedvec2 move = P_PlaneDisplacement(CurSector, plane);
	const fixedvec3 left = { StartX + FixedMul(Vx, at), StartY + FixedMul(Vy, at), portz };
	LimitZ = portz;
	LeaveSide(at);
	it.PortalRelocate(move, ptflags, FixedDiv(at, MaxDist));
	const FPortalPos start = { StartX + move.x, StartY + move.y, StartZ, Results->PortalTurn };
	EnterSide(start, P_PointInSector(left.x + move.x, left.y + move.y), at, left);
	return true;
}

bool FTraceInfo::TraceTraverse (int ptflags)
{
	// [MGOOOOOO] By default every trace selects and validates actors using their attack extents
	// (HitRadius/HitHeight), so all Trace() consumers -- hitscan, railgun, line-of-fire, target
	// picking, bot/HUD targeting -- stay consistent with what can actually be shot. A consumer that
	// specifically needs the physical movement extents opts out with TRACE_NoPassWidth.
	const bool usePassWidth = (TraceFlags & TRACE_NoPassWidth) == 0;
	FPathTraverse it(StartX, StartY, FixedMul (Vx, MaxDist), FixedMul (Vy, MaxDist), ptflags | PT_DELTA, usePassWidth, PadRadius);
	const bool padded = PadRadius > 0 || PadHeight > 0;
	intercept_t *in;

	for (;;)
	{
		fixed_t hitx, hity, hitz;
		fixed_t dist;

		in = it.Next();
		if (portalGroupsActive && EnterPlanePortal(it, ptflags, in != NULL ? FixedMul (MaxDist, in->frac) : MaxDist)) continue;
		if (in == NULL) break;

		// Deal with splashes in 3D floors
#ifdef _3DFLOORS
		if (CurSector->e->XFloor.ffloors.Size())
		{
			for(unsigned int i=0;i<CurSector->e->XFloor.ffloors.Size();i++)
			{
				F3DFloor * rover=CurSector->e->XFloor.ffloors[i];
				if (!(rover->flags&FF_EXISTS))
					continue;

				// Deal with splashy stuff
				if (rover->flags&FF_SWIMMABLE && Results->Crossed3DWater == NULL)
				{
					if (Check3DFloorPlane(rover, false))
						Results->Crossed3DWater = rover;
				}
			}
		}
#endif

		if (in->isaline)
		{
			int lineside;
			sector_t *entersector;

			dist = FixedMul (MaxDist, in->frac);
			hitx = StartX + FixedMul (Vx, dist);
			hity = StartY + FixedMul (Vy, dist);
			hitz = StartZ + FixedMul (Vz, dist);

			fixed_t ff, fc, bf = 0, bc = 0;

			// CurSector may be a copy so we must compare the sector number, not the index!
			if (in->d.line->frontsector->sectornum == CurSector->sectornum)
			{
				lineside = 0;
			}
			else if (in->d.line->backsector && in->d.line->backsector->sectornum == CurSector->sectornum)
			{
				lineside = 1;
			}
			else
			{ // Dammit. Why does Doom have to allow non-closed sectors?
				if (in->d.line->backsector == NULL)
				{
					lineside = 0;
					CurSector = in->d.line->frontsector;
				}
				else
				{
					lineside = P_PointOnLineSide (StartX, StartY, in->d.line);
					CurSector = lineside ? in->d.line->backsector : in->d.line->frontsector;
				}
			}

			if (OpensIntoPortal(in->d.line, hitx, hity, hitz) && EnterLinePortal(it, in, ptflags, hitx, hity, hitz, dist))
				continue;

			if (!(in->d.line->flags & ML_TWOSIDED))
			{
				entersector = NULL;
			}
			else
			{
				entersector = (lineside == 0) ? in->d.line->backsector : in->d.line->frontsector;
				
				// For backwards compatibility: Ignore lines with the same sector on both sides.
				// This is the way Doom.exe did it and some WADs (e.g. Alien Vendetta MAP15) need it.
				if (i_compatflags & COMPATF_TRACE && in->d.line->backsector == in->d.line->frontsector)
				{
					// We must check special activation here because the code below is never reached.
					if (TraceFlags & TRACE_PCross)
					{
						P_ActivateLine (in->d.line, IgnoreThis, lineside, SPAC_PCross);
					}
					if (TraceFlags & TRACE_Impact)
					{
						P_ActivateLine (in->d.line, IgnoreThis, lineside, SPAC_Impact);
					}
					continue;
				}
			}

			ff = CurSector->floorplane.ZatPoint (hitx, hity);
			fc = CurSector->ceilingplane.ZatPoint (hitx, hity);

			if (entersector != NULL)
			{
				bf = entersector->floorplane.ZatPoint (hitx, hity);
				bc = entersector->ceilingplane.ZatPoint (hitx, hity);
			}

			sector_t *hsec = CurSector->GetHeightSec();
			if (Results->CrossedWater == NULL &&
				hsec != NULL && 
				//CurSector->heightsec->waterzone &&
				hitz <= hsec->floorplane.ZatPoint (hitx, hity))
			{
				// hit crossed a water plane
				Results->CrossedWater = &sectors[CurSector->sectornum];
			}

			if (hitz <= ff)
			{ // hit floor in front of wall
				Results->HitType = TRACE_HitFloor;
				Results->HitTexture = CurSector->GetTexture(sector_t::floor);
			}
			else if (hitz >= fc)
			{ // hit ceiling in front of wall
				Results->HitType = TRACE_HitCeiling;
				Results->HitTexture = CurSector->GetTexture(sector_t::ceiling);
			}
			else if (entersector == NULL ||
				// [rc4l] uzdoom@0d3908a4f: exactly at the boundary still crosses.
				hitz < bf || hitz > bc ||
				in->d.line->flags & WallMask)
			{ // hit the wall
				Results->HitType = TRACE_HitWall;
				Results->Tier =
					entersector == NULL ? TIER_Middle :
					hitz <= bf ? TIER_Lower :
					hitz >= bc ? TIER_Upper : TIER_Middle;
				if (TraceFlags & TRACE_Impact)
				{
					P_ActivateLine (in->d.line, IgnoreThis, lineside, SPAC_Impact);
				}
			}
			else
			{ 	// made it past the wall
#ifdef _3DFLOORS
				// check for 3D floors first
				if (entersector->e->XFloor.ffloors.Size())
				{
					memcpy(&DummySector[sectorsel],entersector,sizeof(sector_t));
					entersector=&DummySector[sectorsel];
					sectorsel^=1;

					for(unsigned int i=0;i<entersector->e->XFloor.ffloors.Size();i++)
					{
						F3DFloor * rover=entersector->e->XFloor.ffloors[i];
						int entershootthrough = !!(rover->flags&FF_SHOOTTHROUGH);

						if (entershootthrough != inshootthrough && rover->flags&FF_EXISTS)
						{
							fixed_t ff_bottom=rover->bottom.plane->ZatPoint(hitx, hity);
							fixed_t ff_top=rover->top.plane->ZatPoint(hitx, hity);

							// clip to the part of the sector we are in
							if (hitz>ff_top)
							{
								// above
								if (bf<ff_top)
								{
									ClipToPlane(entersector, sector_t::floor, *rover->top.plane, *rover->top.texture);
									bf=ff_top;
								}
							}
							else if (hitz<ff_bottom)
							{
								//below
								if (bc>ff_bottom)
								{
									ClipToPlane(entersector, sector_t::ceiling, *rover->bottom.plane, *rover->bottom.texture);
									bc=ff_bottom;
								}
							}
							else
							{
								//hit the edge - equivalent to hitting the wall
								Results->HitType = TRACE_HitWall;
								Results->Tier = TIER_FFloor;
								Results->ffloor = rover;
								if ((TraceFlags & TRACE_Impact) && in->d.line->special)
								{
									P_ActivateLine (in->d.line, IgnoreThis, lineside, SPAC_Impact);
								}
								goto cont;
							}
						}
					}
				}
#endif



				Results->HitType = TRACE_HitNone;
				if (TraceFlags & TRACE_PCross)
				{
					P_ActivateLine (in->d.line, IgnoreThis, lineside, SPAC_PCross);
				}
				if (TraceFlags & TRACE_Impact)
				{ // This is incorrect for "impact", but Hexen did this, so
				  // we need to as well, for compatibility
					P_ActivateLine (in->d.line, IgnoreThis, lineside, SPAC_Impact);
				}
			}
#ifdef _3DFLOORS
cont:
#endif

			if (Results->HitType != TRACE_HitNone)
			{
				// We hit something, so figure out where exactly
				Results->Sector = &sectors[CurSector->sectornum];

				if (Results->HitType != TRACE_HitWall &&
					!CheckSectorPlane (CurSector, Results->HitType == TRACE_HitFloor))
				{ // trace is parallel to the plane (or right on it)
					if (entersector == NULL)
					{
						Results->HitType = TRACE_HitWall;
						Results->Tier = TIER_Middle;
					}
					else
					{
						if (hitz <= bf || hitz >= bc)
						{
							Results->HitType = TRACE_HitWall;
							Results->Tier =
								hitz <= bf ? TIER_Lower :
								hitz >= bc ? TIER_Upper : TIER_Middle;
						}
						else
						{
							Results->HitType = TRACE_HitNone;
						}
					}
					if (Results->HitType == TRACE_HitWall && TraceFlags & TRACE_Impact)
					{
						P_ActivateLine (in->d.line, IgnoreThis, lineside, SPAC_Impact);
					}
				}

				if (Results->HitType == TRACE_HitWall)
				{
					Results->X = hitx;
					Results->Y = hity;
					Results->Z = hitz;
					Results->Distance = dist;
					Results->Fraction = in->frac;
					Results->Line = in->d.line;
					Results->Side = lineside;
				}
			}

			if (Results->HitType == TRACE_HitNone)
			{
				CurSector = entersector;
				EnterDist = dist;
				continue;
			}

			if (TraceCallback != NULL)
			{
				switch (TraceCallback(*Results, TraceCallbackData))
				{
				case TRACE_Stop:	return false;
				case TRACE_Abort:	Results->HitType = TRACE_HitNone; return false;
				case TRACE_Skip:	Results->HitType = TRACE_HitNone; break;
				default:			break;
				}
			}
			else
			{
				return false;
			}
		}

		// Encountered an actor
		// [MGOOOOOO] features/sticky: the trace passes what rides the actor it ignores, and what that actor rides.
		if (!(in->d.thing->flags & ActorMask) || in->d.thing == IgnoreThis || zx::sticky::OneBody(in->d.thing, IgnoreThis))
		{
			continue;
		}
		// [Doruk-Aksoy] features/acs-traces: read before a thick trace's sight check, whose own trace may move the intercepts.
		AActor *const thing = in->d.thing;
		fixed_t frac = in->frac;
		fixed_t offset = 0, offsetZ = 0;

		dist = FixedMul (MaxDist, in->frac);
		hitx = StartX + FixedMul (Vx, dist);
		hity = StartY + FixedMul (Vy, dist);
		hitz = StartZ + FixedMul (Vz, dist);

		// [MGOOOOOO] For attack traces, use the actor's attack extents so it can be shot at a
		// wider/taller extent than its movement box. Non-attack traces keep the physical box.
		// [MGOOOOOO] features/reverse-gravity: the attack height is counted from its feet, a reversed player's top.
		const fixed_t thingheight = usePassWidth ? in->d.thing->GetAttackHeight() : in->d.thing->height;
		const fixed_t thingz = zx::reversegravity::HitZ(in->d.thing, thingheight);
		const fixed_t thingtopz = thingz + thingheight;
		fixed_t thingradius = usePassWidth ? in->d.thing->GetAttackRadius() : in->d.thing->radius;
		// [MGOOOOOO] features/hitshape: an attack trace entering through the top or bottom also misses a polygon hit shape's trimmed corners.
		const int thingsides = usePassWidth ? in->d.thing->GetAttackSides() : zx::hitshape::kHitSidesBox;

		if (padded)
		{
			if (!PaddedActor(in, thingradius, thingsides, thingz, thingtopz, frac, hitx, hity, hitz, dist, offset, offsetZ))
				continue;
		}
		else if (hitz > thingtopz)
		{ // trace enters above actor
			if (Vz >= 0) continue;      // Going up: can't hit

			// Does it hit the top of the actor?
			dist = FixedDiv(thingtopz - StartZ, Vz);

			if (dist > MaxDist) continue;
			frac = in->frac = FixedDiv(dist, MaxDist);

			hitx = StartX + FixedMul (Vx, dist);
			hity = StartY + FixedMul (Vy, dist);
			hitz = StartZ + FixedMul (Vz, dist);

			// calculated coordinate is outside the actor's bounding box
			if (abs(hitx - in->d.thing->x) > thingradius ||
				abs(hity - in->d.thing->y) > thingradius) continue;
			if (thingsides > zx::hitshape::kHitSidesBox &&
				zx::hitshape::ComputeHitGauge((hitx - in->d.thing->x).Raw(), (hity - in->d.thing->y).Raw(), thingsides) > thingradius.Raw()) continue;
		}
		else if (hitz < thingz)
		{ // trace enters below actor
			if (Vz <= 0) continue;      // Going down: can't hit
			
			// Does it hit the bottom of the actor?
			dist = FixedDiv(thingz - StartZ, Vz);
			if (dist > MaxDist) continue;
			frac = in->frac = FixedDiv(dist, MaxDist);

			hitx = StartX + FixedMul (Vx, dist);
			hity = StartY + FixedMul (Vy, dist);
			hitz = StartZ + FixedMul (Vz, dist);

			// calculated coordinate is outside the actor's bounding box
			if (abs(hitx - in->d.thing->x) > thingradius ||
				abs(hity - in->d.thing->y) > thingradius) continue;
			if (thingsides > zx::hitshape::kHitSidesBox &&
				zx::hitshape::ComputeHitGauge((hitx - in->d.thing->x).Raw(), (hity - in->d.thing->y).Raw(), thingsides) > thingradius.Raw()) continue;
		}

		// [MGOOOOOO] Anti-bleed: a widened attack box (usePassWidth) can poke through thin geometry,
		// so when this actor's hitbox is larger than its physical box, require line of sight from the
		// shooter (IgnoreThis) to the body -- otherwise the trace would hit a phantom part of the box
		// sticking past a wall/window. Physical-size (or smaller) boxes cannot bleed and skip this.
		// [Doruk-Aksoy] features/portals: past a portal the shooter has no sight of it, so the line from where the trace meets it stands in.
		if (usePassWidth && IgnoreThis != NULL && thing->AttackHitboxEnlarged() &&
			!(Results->relocated ? PadReaches(hitx, hity, hitz, thing, thingz, thingtopz) :
				P_CheckSight(thing, IgnoreThis, SF_IGNOREVISIBILITY | SF_IGNOREWATERBOUNDARY)))
		{
			continue;
		}

		// check for extrafloors first
		if (CurSector->e->XFloor.ffloors.Size())
		{
			fixed_t ff_floor=CurSector->floorplane.ZatPoint(hitx, hity);
			fixed_t ff_ceiling=CurSector->ceilingplane.ZatPoint(hitx, hity);

			if (hitz>ff_ceiling && CurSector->PortalBlocksMovement(sector_t::ceiling))	// actor is hit above the current ceiling
			{
				Results->HitType=TRACE_HitCeiling;
				Results->HitTexture = CurSector->GetTexture(sector_t::ceiling);
			}
			else if (hitz<ff_floor && CurSector->PortalBlocksMovement(sector_t::floor))	// actor is hit below the current floor
			{
				Results->HitType=TRACE_HitFloor;
				Results->HitTexture = CurSector->GetTexture(sector_t::floor);
			}
			else goto cont1;

			// the trace hit a 3D-floor before the thing.
			// Calculate an intersection and abort.
			Results->Sector = &sectors[CurSector->sectornum];
			if (!CheckSectorPlane(CurSector, Results->HitType == TRACE_HitFloor))
			{
				Results->HitType = TRACE_HitNone;
			}
			if (TraceCallback != NULL)
			{
				switch (TraceCallback(*Results, TraceCallbackData))
				{
				case TRACE_Continue: return true;
				case TRACE_Stop:	 return false;
				case TRACE_Abort:	 Results->HitType = TRACE_HitNone; return false;
				case TRACE_Skip:	 Results->HitType = TRACE_HitNone; return true;
				}
			}
			else
			{
				return false;
			}
		}
cont1:

		Results->HitType = TRACE_HitActor;
		Results->X = hitx;
		Results->Y = hity;
		Results->Z = hitz;
		Results->Distance = dist;
		Results->Fraction = frac;
		Results->Actor = thing;
		Results->HitOffset = offset;
		Results->HitOffsetZ = offsetZ;

		if (TraceCallback != NULL)
		{
			switch (TraceCallback(*Results, TraceCallbackData))
			{
			case TRACE_Stop:	return false;
			case TRACE_Abort:	Results->HitType = TRACE_HitNone; return false;
			case TRACE_Skip:	Results->HitType = TRACE_HitNone; break;
			default:			break;
			}
		}
		else
		{
			return false;
		}
	}
	return true;
}

// [Doruk-Aksoy] features/acs-traces: where a thick trace first touches an actor, false when it misses or is put back to be met further on, the centre line's z having not yet reached it.
bool FTraceInfo::PaddedActor(intercept_t *in, fixed_t thingradius, int thingsides, fixed_t thingz, fixed_t thingtopz, fixed_t &frac,
	fixed_t &hitx, fixed_t &hity, fixed_t &hitz, fixed_t &dist, fixed_t &offset, fixed_t &offsetZ)
{
	AActor *const thing = in->d.thing;
	const zx::acstraces::PadTrace trace = {
		double((StartX - thing->x).Raw()), double((StartY - thing->y).Raw()), double(StartZ.Raw()),
		double(FixedMul(Vx, MaxDist).Raw()), double(FixedMul(Vy, MaxDist).Raw()), double(FixedMul(Vz, MaxDist).Raw()),
		double(PadRadius.Raw()), double(PadHeight.Raw()),
	};
	const zx::acstraces::PadBox box = { double(thingradius.Raw()), thingsides, double(thingz.Raw()), double(thingtopz.Raw()) };
	const zx::acstraces::PadMeet meet = zx::acstraces::ComputePaddedMeet(trace, box);
	if (!meet.hit)
		return false;
	const fixed_t at = FLOAT2FIXED(meet.frac);
	if (at > in->frac)
	{
		in->frac = at;
		in->done = false;
		return false;
	}
	frac = at;
	dist = FixedMul(MaxDist, at);
	hitx = StartX + FixedMul(Vx, dist);
	hity = StartY + FixedMul(Vy, dist);
	hitz = StartZ + FixedMul(Vz, dist);
	offset = fixed_t::FromRaw(int64_t(meet.gap + 0.5));
	offsetZ = fixed_t::FromRaw(int64_t(meet.gapZ + 0.5));
	// [Doruk-Aksoy] Only the pad reaches it, so the beam must see it from the centre line: no hits round a corner or through a ledge.
	return meet.direct || PadReaches(hitx, hity, hitz, thing, thingz, thingtopz);
}

// [Doruk-Aksoy] features/acs-traces: whether a line from a point of the centre line reaches the middle of an actor's box, blocked as the trace itself is.
bool FTraceInfo::PadReaches(fixed_t x, fixed_t y, fixed_t z, const AActor *thing, fixed_t thingz, fixed_t thingtopz)
{
	const fixed_t midz = thingz + (thingtopz - thingz) / 2;
	const double dx = double((thing->x - x).Raw()), dy = double((thing->y - y).Raw()), dz = double((midz - z).Raw());
	const double len = std::sqrt(dx * dx + dy * dy + dz * dz);
	if (len == 0) return true;
	FTraceResults sight;
	::Trace(x, y, z, P_PointInSector(x, y), fixed_t::FromRaw(int64_t(dx / len * FRACUNIT.Raw())), fixed_t::FromRaw(int64_t(dy / len * FRACUNIT.Raw())),
		fixed_t::FromRaw(int64_t(dz / len * FRACUNIT.Raw())), fixed_t::FromRaw(int64_t(len)), 0, WallMask, NULL, sight, TRACE_PortalRestrict);
	return sight.HitType == TRACE_HitNone;
}

bool FTraceInfo::CheckPlane (const secplane_t &plane)
{
	fixed_t den = TMulScale16 (plane.a, Vx, plane.b, Vy, plane.c, Vz);

	if (den != 0)
	{
		fixed_t num = TMulScale16 (plane.a, StartX,
								   plane.b, StartY,
								   plane.c, StartZ) + plane.d;

		fixed_t hitdist = FixedDiv (-num, den);

		if (hitdist > EnterDist && hitdist < MaxDist)
		{
			Results->X = StartX + FixedMul (Vx, hitdist);
			Results->Y = StartY + FixedMul (Vy, hitdist);
			Results->Z = StartZ + FixedMul (Vz, hitdist);
			Results->Distance = hitdist;
			Results->Fraction = FixedDiv (hitdist, MaxDist);
			return true;
		}
	}
	return false;
}

bool FTraceInfo::CheckSectorPlane (const sector_t *sector, bool checkFloor)
{
	secplane_t plane;

	if (checkFloor)
	{
		plane = sector->floorplane;
	}
	else
	{
		plane = sector->ceilingplane;
	}

	return CheckPlane(plane);
}

bool FTraceInfo::Check3DFloorPlane (const F3DFloor *ffloor, bool checkBottom)
{
	secplane_t plane;

	if (checkBottom)
	{
		plane = *(ffloor->bottom.plane);
	}
	else
	{
		plane = *(ffloor->top.plane);
	}

	return CheckPlane(plane);
}

bool P_TraceWaterSpot (const FTraceResults &res, fixedvec3 &spot)
{
	if (res.WaterNoted)
	{
		spot = res.WaterSpot;
		return true;
	}
	const secplane_t *plane;
	if (res.Crossed3DWater != NULL)
		plane = res.Crossed3DWater->top.plane;
	else if (res.CrossedWater != NULL && res.CrossedWater->heightsec != NULL)
		plane = &res.CrossedWater->heightsec->floorplane;
	else return false;

	// [BB] Gross hack to prevent the crashes in thunpeak.zip most likely caused
	// by the rewrite of the interpolation code in GZDoom revision 117.
	if ( plane < reinterpret_cast<const secplane_t *>(static_cast<size_t>(0x0001000)) )
	{
		Printf ( "Warning, invalid pointer in P_TraceWaterSpot!\n" );
		return false;
	}
	const fixed_t den = TMulScale16(plane->a, res.Vx, plane->b, res.Vy, plane->c, res.Vz);
	if (den == 0) return false;
	const fixed_t num = TMulScale16(plane->a, res.SrcX, plane->b, res.SrcY, plane->c, res.SrcZ) + plane->d;
	const fixed_t hitdist = FixedDiv(-num, den);
	if (hitdist < 0 || hitdist > res.Distance) return false;
	spot.x = res.SrcX + FixedMul(res.Vx, hitdist);
	spot.y = res.SrcY + FixedMul(res.Vy, hitdist);
	spot.z = res.SrcZ + FixedMul(res.Vz, hitdist);
	return true;
}

static bool EditTraceResult (DWORD flags, FTraceResults &res)
{
	if (flags & TRACE_NoSky)
	{ // Throw away sky hits
		if (res.HitType == TRACE_HitFloor || res.HitType == TRACE_HitCeiling)
		{
			if (res.HitTexture == skyflatnum)
			{
				res.HitType = TRACE_HitNone;
				return false;
			}
		}
		else if (res.HitType == TRACE_HitWall)
		{
			if (res.Tier == TIER_Upper &&
				res.Line->frontsector->GetTexture(sector_t::ceiling) == skyflatnum &&
				res.Line->backsector->GetTexture(sector_t::ceiling) == skyflatnum)
			{
				res.HitType = TRACE_HitNone;
				return false;
			}
		}
	}
	return true;
}
