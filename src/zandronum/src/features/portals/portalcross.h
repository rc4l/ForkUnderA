// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Crossing line portals: what a move, a use and the camera do at a line that leads elsewhere.

#ifndef ZX_PORTALCROSS_H
#define ZX_PORTALCROSS_H

#include "actor.h"
#include "doomtype.h"
#include "m_fixed.h"
#include "tables.h"
#include "tarray.h"
#include "features/portals/portals.h"
#include "features/portals/computation/portaleye_compute.h"

struct line_t;
struct FCheckPosition;

// [Doruk-Aksoy] Where a use or its user stands once a trace has gone through a portal.
struct FPortalPos
{
	fixed_t x, y, z;
	angle_t angle;
};

// [Doruk-Aksoy] The passable portal lines the last P_CheckPosition touched, as spechit holds its special ones.
extern TArray<line_t *> portalhit;

// [Doruk-Aksoy] A position and facing carried through a portal.
FPortalPos P_ThroughPortal(const zx::portaltable::PortalMove &move, const FPortalPos &pos);

// [Doruk-Aksoy] Whether a box lies on both sides of a line, as the movement code asks of every line it meets.
bool P_BoxStraddles(const class FBoundingBox &box, const line_t *ld);

// [Doruk-Aksoy] Notes a portal line a box straddles, for the spectators whose move checks no line.
void P_NoteStraddledPortal(line_t *ld, const class FBoundingBox &box);

// [Doruk-Aksoy] The floors and ceilings past every noted portal, narrowing the move's own, as uzdoom PIT_CheckPortal.
void P_CheckPastPortals(FCheckPosition &tm);

enum class PortalCrossing { kNone, kCrossed, kBlocked };

// [Doruk-Aksoy] A checked move to (x, y) taken through the nearest portal it goes into: linked on the far side and turned, or put back where a thing there blocks it.
PortalCrossing P_CrossLinePortal(AActor *thing, fixed_t x, fixed_t y, FCheckPosition &tm);

// [Doruk-Aksoy] A direction turned as a portal turns it.
void P_TurnByPortal(const zx::portaltable::PortalMove &move, fixed_t &x, fixed_t &y);

// [Doruk-Aksoy] uzdoom GetPortalOffsetPosition: a place beside another one, moved to where it stands if an interactive portal is between them, false if none is.
bool portals_Offset(fixed_t fromx, fixed_t fromy, fixed_t &x, fixed_t &y);
inline bool P_PortalOffset(fixed_t fromx, fixed_t fromy, fixed_t &x, fixed_t &y) { return interactivePortals.Size() != 0 && portals_Offset(fromx, fromy, x, y); }

// [Doruk-Aksoy] Spawn for a place worked out from another actor's, as upstream's Vec3Offset and Vec3Angle give it.
template<class Type>
AActor *P_SpawnBeside(const AActor *source, Type type, fixed_t x, fixed_t y, fixed_t z, replace_t allowreplacement)
{
	P_PortalOffset(source->x, source->y, x, y);
	return Spawn(type, x, y, z, allowreplacement);
}

// [Doruk-Aksoy] What is left of a move after its last P_TryMove, turned if that crossed a portal.
void P_TurnPastPortal(const FCheckPosition &tm, fixed_t &movex, fixed_t &movey);

#endif
