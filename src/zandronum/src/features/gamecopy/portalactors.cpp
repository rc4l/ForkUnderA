// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Doruk-Aksoy
//
// [Doruk-Aksoy] Adapted from UZDoom's AActor::UpdateRenderSectorList and HWDrawInfo::ProcessActorsInPortal, worked out once a fill instead of at every move.

#include "features/gamecopy/portalactors.h"

#include "features/gamecopy/actors.h"
#include "features/gamecopy/computation/serial_compute.h"	// [Doruk-Aksoy] kNoId
#include "features/portals/computation/portalgroups_compute.h"
#include "features/portals/linkedgroups.h"
#include "features/portals/portalcross.h"
#include "features/portals/portalpairs.h"
#include "features/portals/portals.h"

#include "m_bbox.h"
#include "p_local.h"
#include "r_state.h"
#include "templates.h"

#include <cstddef>
#include <map>
#include <utility>
#include <vector>

using namespace zx::portaltable;

namespace zx { namespace gamecopy {

static std::vector<ActorRecord> g_across;

// [Doruk-Aksoy] Each far-side record's render id, by its actor's and the portal slot or group it is past, kept while it stands there since the renderer's caches key on ids.
struct AcrossId { unsigned id; bool kept; };
static std::map<std::pair<unsigned, int>, AcrossId> g_acrossIds;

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
	if (known.id == kNoId) known.id = NextSerial();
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
	const FBoundingBox box(a.x, a.y, MIN(radius, kPairedReach));
	for (const unsigned slot : P_PairedPortals())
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

bool MayCrossPlane(const ActorRecord &r)
{
	// [Doruk-Aksoy] ComputeSpriteReachesPlane's 64 units, and one more so a sprite that just reaches counts.
	const fixed_t reach = 65 * FRACUNIT;
	return g_linkedPlanes && r.Sector != NULL && P_HasOpenPlane(r.Sector) && !P_ClearOfLinkedPlanes(r.Sector->PortalGroup, r.z - reach, r.z + r.height + reach);
}

const std::vector<ActorRecord> &ActorsAcrossPortals(const std::vector<int> &nearPlanes)
{
	g_across.clear();
	const bool pairs = !P_PairedPortals().empty();
	if (nearPlanes.empty() && !pairs && g_acrossIds.empty()) return g_across;
	int count;
	const ActorRecord *const actors = Actors(count);
	if (pairs)
	{
		for (int i = 0; i < count; i++)
		{
			const ActorRecord &a = actors[i];
			if (a.Sector != NULL && P_NearPairedPortal(a.x, a.y)) portals_AcrossLines(a);
		}
	}
	for (const int i : nearPlanes)
	{
		portals_AcrossPlanes(actors[i], sector_t::ceiling);
		portals_AcrossPlanes(actors[i], sector_t::floor);
	}
	for (auto it = g_acrossIds.begin(); it != g_acrossIds.end(); )
	{
		if (!it->second.kept) it = g_acrossIds.erase(it);
		else (it++)->second.kept = false;
	}
	return g_across;
}

} }
