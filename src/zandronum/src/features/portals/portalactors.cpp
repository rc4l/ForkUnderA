// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Doruk-Aksoy
//
// [Doruk-Aksoy] Adapted from UZDoom's AActor::UpdateRenderSectorList and HWDrawInfo::ProcessActorsInPortal, worked out once a fill instead of at every move.

#include "features/portals/portalactors.h"

#include "features/gamecopy/actors.h"
#include "features/gamecopy/computation/serial_compute.h"	// [Doruk-Aksoy] kNoId
#include "features/portals/computation/portalgroups_compute.h"
#include "features/portals/linkedgroups.h"
#include "features/portals/portalcross.h"
#include "features/portals/portals.h"

#include "m_bbox.h"
#include "p_local.h"
#include "r_state.h"
#include "templates.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

using namespace zx::portaltable;
using zx::gamecopy::ActorRecord;

static std::vector<unsigned> g_pairs;		// the slots in linePortals
static std::vector<uint8_t> g_nearPair;		// by blockmap cell
static bool g_pairMoves;					// a polyobject carries one, so no cell says it is far
static std::vector<ActorRecord> g_across;

// [Doruk-Aksoy] Each far-side record's render id, by its actor's and the portal slot or group it is past, kept while it stands there since the renderer's caches key on ids.
struct AcrossId { unsigned id; bool kept; };
static std::map<std::pair<unsigned, int>, AcrossId> g_acrossIds;

static const fixed_t kSpriteReach = 128 * FRACUNIT;	// upstream goes no further, however wide the actor

void P_ListPairedPortals()
{
	g_pairs.clear();
	g_nearPair.clear();
	g_pairMoves = false;
	for (unsigned i = 0; i < linePortals.Size(); i++)
	{
		const FLinePortal &p = linePortals[i];
		const FLinePortal *const back = P_GetLinePortal(p.mDestination);
		if (p.mType == kPorttVisual || back == NULL || back->mDestination != p.mOrigin) continue;
		g_pairs.push_back(i);
		g_pairMoves |= (p.mFlags & kPortfPolyobj) != 0 || (p.mOrigin->sidedef[0]->Flags & WALLF_POLYOBJ) != 0;
	}
	if (g_pairs.empty() || g_pairMoves) return;
	g_nearPair.assign(size_t(bmapwidth) * size_t(bmapheight), 0);
	for (const unsigned slot : g_pairs)
	{
		const fixed_t *const box = linePortals[slot].mOrigin->bbox;
		const int x1 = MAX(0, GetSafeBlockX(box[BOXLEFT] - kSpriteReach - bmaporgx)), x2 = MIN(bmapwidth - 1, GetSafeBlockX(box[BOXRIGHT] + kSpriteReach - bmaporgx));
		const int y1 = MAX(0, GetSafeBlockY(box[BOXBOTTOM] - kSpriteReach - bmaporgy)), y2 = MIN(bmapheight - 1, GetSafeBlockY(box[BOXTOP] + kSpriteReach - bmaporgy));
		for (int y = y1; y <= y2; y++)
			for (int x = x1; x <= x2; x++) g_nearPair[size_t(y) * size_t(bmapwidth) + size_t(x)] = 1;
	}
}

// [Doruk-Aksoy] A record moved to a place past a portal, `where` naming the portal slot or, negative, the group.
static void portals_AddAcross(const ActorRecord &from, int where, fixed_t x, fixed_t y)
{
	g_across.push_back(from);
	ActorRecord &r = g_across.back();
	r.x = x;
	r.y = y;
	r.subsector = R_PointInSubsector(x, y);
	r.Sector = r.subsector->sector;
	AcrossId &known = g_acrossIds[std::make_pair(from.id, where)];
	if (known.id == zx::gamecopy::kNoId) known.id = zx::gamecopy::NextSerial();
	known.kept = true;
	r.id = known.id;
}

// [Doruk-Aksoy] An actor seen on through the open planes its sprite reaches, as far as it reaches.
static void portals_AcrossPlanes(const ActorRecord &a, int plane)
{
	const bool up = plane == sector_t::ceiling;
	const sector_t *sec = a.Sector;
	fixed_t x = a.x, y = a.y;
	for (fixed_t last = up ? FIXED_MIN : FIXED_MAX; !sec->PortalBlocksMovement(plane); )
	{
		const fixed_t planez = P_PortalPlaneZ(sec, plane);
		if (up ? planez <= last : planez >= last) return;	// a broken setup, which would go round for ever
		if (!ComputeSpriteReachesPlane(up, a.z.Raw(), (a.z + a.height).Raw(), planez.Raw())) return;
		last = planez;
		const fixedvec2 o = P_PlaneDisplacement(sec, plane);
		x += o.x;
		y += o.y;
		portals_AddAcross(a, -1 - P_GroupPastPlane(sec, plane), x, y);
		ActorRecord &r = g_across.back();
		r.PrevX += x - a.x;
		r.PrevY += y - a.y;
		sec = r.Sector;
	}
}

// [Doruk-Aksoy] An actor seen again past each paired line portal it stands across.
static void portals_AcrossLines(const ActorRecord &a)
{
	const fixed_t radius = a.radius + (a.radius >> 1);
	const FBoundingBox box(a.x, a.y, MIN(radius, kSpriteReach));
	for (const unsigned slot : g_pairs)
	{
		const FLinePortal &p = linePortals[slot];
		if (!P_BoxStraddles(box, p.mOrigin)) continue;
		const PortalMove move = P_LinePortalMove(p);
		const FPortalPos now = P_ThroughPortal(move, { a.x, a.y, a.z, a.angle });
		const FPortalPos then = P_ThroughPortal(move, { a.PrevX, a.PrevY, a.PrevZ, a.PrevAngle });
		portals_AddAcross(a, int(slot), now.x, now.y);
		ActorRecord &r = g_across.back();
		r.z = now.z;
		r.floorz += now.z - a.z;
		r.ceilingz += now.z - a.z;
		r.angle = now.angle;
		r.PrevX = then.x;
		r.PrevY = then.y;
		r.PrevZ = then.z;
		r.PrevAngle = then.angle;
		P_TurnByPortal(move, r.velx, r.vely);
	}
}

const std::vector<ActorRecord> &P_ActorsAcrossPortals()
{
	g_across.clear();
	if (!g_linkedPlanes && g_pairs.empty()) return g_across;
	int count;
	const ActorRecord *const actors = zx::gamecopy::Actors(count);
	if (!g_pairs.empty())
	{
		for (int i = 0; i < count; i++)
		{
			const ActorRecord &a = actors[i];
			if (!g_pairMoves)
			{
				const int bx = GetSafeBlockX(a.x - bmaporgx), by = GetSafeBlockY(a.y - bmaporgy);
				if (unsigned(bx) >= unsigned(bmapwidth) || unsigned(by) >= unsigned(bmapheight) || !g_nearPair[size_t(by) * size_t(bmapwidth) + size_t(bx)]) continue;
			}
			if (a.Sector != NULL) portals_AcrossLines(a);
		}
	}
	// [Doruk-Aksoy] Only the actors in sectors with an open plane are looked at, so a level's others cost nothing.
	for (const int s : P_LinkedPlaneSectors())
	{
		for (int i = P_HasOpenPlane(&sectors[s]) ? zx::gamecopy::FirstActorIn(&sectors[s]) : -1; i >= 0; i = actors[i].nextInSector)
		{
			portals_AcrossPlanes(actors[i], sector_t::ceiling);
			portals_AcrossPlanes(actors[i], sector_t::floor);
		}
	}
	for (auto it = g_acrossIds.begin(); it != g_acrossIds.end(); )
	{
		if (!it->second.kept) it = g_acrossIds.erase(it);
		else (it++)->second.kept = false;
	}
	return g_across;
}
