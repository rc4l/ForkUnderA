/*
** p_trace.h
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

#ifndef __P_TRACE_H__
#define __P_TRACE_H__

#include <stddef.h>
#include "textures/textures.h"
#include "actor.h"	// [Doruk-Aksoy] fixedvec3

struct sector_t;
struct line_t;
class AActor;
struct F3DFloor;

enum ETraceResult
{
	TRACE_HitNone,
	TRACE_HitFloor,
	TRACE_HitCeiling,
	TRACE_HitWall,
	TRACE_HitActor,
	TRACE_CrossingPortal	// [Doruk-Aksoy] features/portals: told to the callback of a TRACE_ReportPortals trace alone, never a result
};

enum
{
	TIER_Middle,
	TIER_Upper,
	TIER_Lower,
	TIER_FFloor,
};

struct FTraceResults
{
	sector_t *Sector;
	FTextureID HitTexture;
	fixed_t X, Y, Z;
	fixed_t Distance;
	fixed_t Fraction;
	
	AActor *Actor;		// valid if hit an actor

	line_t *Line;		// valid if hit a line
	BYTE Side;
	BYTE Tier;
	ETraceResult HitType;
	sector_t *CrossedWater;		// For Boom-style, Transfer_Heights-based deep water
	F3DFloor *Crossed3DWater;	// For 3D floor-based deep water
	F3DFloor *ffloor;

	// [BB] If Actor was reconciled while hit, we store the reconciliation offset here.
	TVector3<fixed_t> unlaggedHitOffset;

	// [Doruk-Aksoy] features/acs-traces: how far an actor a thick trace met was from its centre line across the ground and up or down, 0 when the line enters it.
	fixed_t HitOffset, HitOffsetZ;

	// [Doruk-Aksoy] features/portals: the trace's ray as the hit's side of the portals it went through sees it, the one asked for when it met none.
	fixed_t SrcX, SrcY, SrcZ;
	fixed_t Vx, Vy, Vz;
	angle_t PortalTurn;	// how far those portals turned it
	bool relocated;		// it went through a portal, a linked one too, so SrcX to SrcZ need not be where it was asked from
	bool unlinked;		// one of them was not linked, so nothing else joins its two sides
	const line_t *Portal;	// the last one it went through
	bool WaterNoted;	// the water it crossed was on a near side of one, at WaterSpot
	fixedvec3 WaterSpot;
};

enum
{
	TRACE_NoSky			= 1,	// Hitting the sky returns TRACE_HitNone
	TRACE_PCross		= 2,	// Trigger SPAC_PCROSS lines
	TRACE_Impact		= 4,	// Trigger SPAC_IMPACT lines
	TRACE_NoPassWidth	= 8,	// [MGOOOOOO] Opt out of attack-extent testing: use the actors' physical movement extents instead of their HitRadius/HitHeight
	TRACE_PortalRestrict	= 16,	// [Doruk-Aksoy] features/portals: line portals are ordinary lines, unless linked
	TRACE_ReportPortals		= 32,	// [Doruk-Aksoy] tells the callback of each portal: X, Y, Z where it went in, the ray already turned
};

// return values from callback
enum ETraceStatus
{
	TRACE_Stop,			// stop the trace, returning this hit
	TRACE_Continue,		// continue the trace, returning this hit if there are none further along
	TRACE_Skip,			// continue the trace; do not return this hit
	TRACE_Abort,		// stop the trace, returning no hits
};

bool Trace (fixed_t x, fixed_t y, fixed_t z, sector_t *sector,
			fixed_t vx, fixed_t vy, fixed_t vz, fixed_t maxDist,
			DWORD ActorMask, DWORD WallMask, AActor *ignore,
			FTraceResults &res,
			DWORD traceFlags=0,
			ETraceStatus (*callback)(FTraceResults &res, void *)=NULL, void *callbackdata=NULL,
			fixed_t padRadius=0, fixed_t padHeight=0);	// [Doruk-Aksoy] features/acs-traces: a thick trace's pad across the ground and up and down

// [Doruk-Aksoy] Where the trace crossed the surface of the water it noted, false if it noted none or never met that plane.
bool P_TraceWaterSpot (const FTraceResults &res, fixedvec3 &spot);

#endif //__P_TRACE_H__
