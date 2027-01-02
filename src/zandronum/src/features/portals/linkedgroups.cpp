// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Doruk-Aksoy
//
// [Doruk-Aksoy] Adapted from UZDoom's playsim/portal.cpp (CreateLinkedPortals, CollectConnectedGroups), p_maputl.cpp (the multi-block iterators) and p_sectors.cpp, in fixed point.

#include "features/portals/linkedgroups.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "dthinker.h"
#include "doomstat.h"
#include "p_3dfloors.h"
#include "po_man.h"
#include "r_state.h"
#include "v_text.h"
#include "features/bigmaps/computation/floodfill_compute.h"
#include "features/portals/computation/portalgroups_compute.h"
#include "features/portals/portalcross.h"
#include "features/portals/portals.h"

using namespace zx::portaltable;

bool portalGroupsActive = false;

static GroupTable g_groups;
// [Doruk-Aksoy] The links as the eye sees them, taken again by the next fill once they change, since a tic may move them while a frame draws.
static GroupTable g_eyeGroups;
static bool g_groupsChanged = true;
static std::vector<int> g_linkedLines;		// the slots in linePortals of the linked ones
static std::vector<uint8_t> g_linkedCells;	// what each blockmap cell holds, so a box in none of them is done
enum { CELL_LINKEDLINE = 1, CELL_LINKEDPLANE = 2 };	// a linked line, a line beside a linked plane
std::vector<uint8_t> g_nearPortalCells;
static std::vector<GroupSpan> g_groupSpans;	// each group's heights between its linked planes
static std::vector<int> g_lineSums, g_portalSums;	// ComputeMarkedSums of the cells with a linked line, and of those with either
bool g_linkedPlanes;
static bool g_linkedPolys = false;			// a polyobject carries a linked line, which leaves its cells

static GroupOffset portals_Raw(fixed_t x, fixed_t y)
{
	return { x.Raw(), y.Raw() };
}

void P_ClearPortalGroups()
{
	portalGroupsActive = false;
	g_groups.Create(1);
	g_groupsChanged = true;
	g_linkedLines.clear();
	g_linkedCells.clear();
	g_lineSums.clear();
	g_nearPortalCells.clear();
	g_groupSpans.clear();
	g_portalSums.clear();
	g_linkedPlanes = false;
	g_linkedPolys = false;
}

static fixedvec2 portals_Offset(const GroupTable &table, int from, int to)
{
	const GroupOffset o = table.Offset(from, to);
	return { fixed_t::FromRaw(o.x), fixed_t::FromRaw(o.y) };
}

fixedvec2 P_GroupOffset(int from, int to)
{
	const fixedvec2 none = { 0, 0 };
	return from == to ? none : portals_Offset(g_groups, from, to);
}

bool P_GroupsJoined(int a, int b)
{
	return a == b || g_groups.IsSet(a, b);
}

fixedvec3 portals_PosInGroup(const AActor *actor, int group)
{
	const int own = actor->Sector->PortalGroup;
	if (own == group) return { actor->x, actor->y, actor->z };
	const fixedvec2 o = P_GroupOffset(own, group);
	return { actor->x + o.x, actor->y + o.y, actor->z };
}

fixedvec3 portals_PosRelative(const AActor *actor, const AActor *other)
{
	if (actor->Sector->PortalGroup == other->Sector->PortalGroup) return { actor->x, actor->y, actor->z };
	return portals_PosInGroup(actor, other->Sector->PortalGroup);
}

fixedvec3 portals_PosRelative(const AActor *actor, const sector_t *sec)
{
	return portals_PosInGroup(actor, sec->PortalGroup);
}

fixedvec3 portals_PosRelative(const AActor *actor, const line_t *line)
{
	return portals_PosInGroup(actor, line->frontsector->PortalGroup);
}

bool portals_Intersects(const AActor *actor, const AActor *other)
{
	const fixedvec3 at = portals_PosRelative(other, actor);
	const fixed_t blockdist = actor->radius + other->radius;
	return abs(actor->x - at.x) < blockdist && abs(actor->y - at.y) < blockdist;
}

FUA_NOINLINE bool portals_LinkedNear(const sector_t *sec, fixed_t x, fixed_t y, fixed_t radius)
{
	return P_HasOpenPlane(sec) || P_PortalsRound(x, y, radius, true);
}

FUA_NOINLINE void portals_ToSeen(const sector_t *sec, const line_t *line, fixed_t &x, fixed_t &y)
{
	const fixedvec2 at = P_SeenFrom(sec, line, x, y);
	x = at.x;
	y = at.y;
}

void portals_Displace(AActor *actor, fixed_t dx, fixed_t dy)
{
	actor->x += dx;
	actor->y += dy;
	actor->PrevX += dx;
	actor->PrevY += dy;
}

void AActor::ThroughLinkedPlane(bool linked)
{
	bool moved = false;
	auto go = [&](int plane) {
		if (linked && !moved) UnlinkFromWorld();
		const fixedvec3 to = portals_PosInGroup(this, P_GroupPastPlane(Sector, plane));
		portals_Displace(this, to.x - x, to.y - y);
		Sector = P_PointInSector(x, y);
		moved = true;
	};
	while (!Sector->PortalBlocksMovement(sector_t::ceiling) && z >= P_PortalPlaneZ(Sector, sector_t::ceiling)) go(sector_t::ceiling);
	if (!moved)
	{
		while (!Sector->PortalBlocksMovement(sector_t::floor) && z < P_PortalPlaneZ(Sector, sector_t::floor) && floorz < P_PortalPlaneZ(Sector, sector_t::floor)) go(sector_t::floor);
	}
	if (linked && moved) LinkToWorld(Sector);
}

std::string P_PortalGroupsJson()
{
	return ComputeGroupTableJson(g_groups);
}

static const FSectorPortal &portals_PlanePortal(const sector_t *sec, int plane)
{
	return sectorPortals[sec->Portals[plane]];
}

fixed_t P_PortalPlaneZ(const sector_t *sec, int plane)
{
	return portals_PlanePortal(sec, plane).mPlaneZ;
}

int P_GroupPastPlane(const sector_t *sec, int plane)
{
	return portals_PlanePortal(sec, plane).mDestination->PortalGroup;
}

fixedvec2 P_PlaneDisplacement(const sector_t *sec, int plane)
{
	const FSectorPortal &p = portals_PlanePortal(sec, plane);
	return { p.mXDisplacement, p.mYDisplacement };
}

// ---- Setup ------------------------------------------------------------------

// [Doruk-Aksoy] uzdoom CollectSectors: every sector two-sided lines join to `origin` takes the group, false if it has one.
static bool portals_CollectSectors(int group, sector_t *origin)
{
	if (origin->PortalGroup != 0) return false;
	zx::bigmaps::ComputeFloodFill(origin, [group](sector_t *sec) {
		if (sec->PortalGroup == group) return false;
		sec->PortalGroup = group;
		return true;
	}, [](sector_t *sec, std::vector<sector_t *> &out) {
		for (int i = 0; i < sec->linecount; i++)
		{
			const line_t *line = sec->lines[i];
			sector_t *other = line->frontsector == sec ? line->backsector : line->frontsector;
			if (other != NULL && other != sec) out.push_back(other);
		}
	});
	return true;
}

// [Doruk-Aksoy] Why a portal between two groups does not hold, NULL when it does.
static const char *portals_AddLink(const sector_t *from, const sector_t *to, fixed_t dx, fixed_t dy)
{
	switch (g_groups.Add(from->PortalGroup, to->PortalGroup, portals_Raw(dx, dy)))
	{
	case GroupLink::kSameGroup: return "both sides in same group";
	case GroupLink::kInvalidGroup: return "invalid group";
	case GroupLink::kMismatch: return "displacement mismatch";
	case GroupLink::kAdded: break;
	}
	return NULL;
}

static void portals_ClearPlane(sector_t &sec, int plane)
{
	sec.SetPortal(plane, kDefaultSkyboxSlot);
	sec.portals[plane] = NULL;
}

void portals_CheckPlane(sector_t *sec, int plane)
{
	const int was = sec->planes[plane].Flags;
	const bool obstructed = ComputePlaneObstructed(plane == sector_t::ceiling, sec->GetPlaneTexZ(plane).Raw(), P_PortalPlaneZ(sec, plane).Raw());
	sec->planes[plane].Flags = (was & ~PLANEF_OBSTRUCTED) | (obstructed ? PLANEF_OBSTRUCTED : 0);
	if (sec->planes[plane].Flags != was) sec->NoteChanged();
}

// [Doruk-Aksoy] The linked planes that hold, flagged open, and the lines around them marked for the openings to look through.
static void portals_OpenPlanes()
{
	g_groupSpans.assign(size_t(g_groups.Size()), GroupSpan());
	for (int i = 0; i < numsectors; i++)
	{
		sector_t &sec = sectors[i];
		const bool floor = sec.GetPortalType(sector_t::floor) == kPortsLinkedPortal, ceiling = sec.GetPortalType(sector_t::ceiling) == kPortsLinkedPortal;
		if (!floor && !ceiling) continue;
		if (floor) portals_CheckPlane(&sec, sector_t::floor);
		if (ceiling) portals_CheckPlane(&sec, sector_t::ceiling);
		for (int l = 0; l < sec.linecount; l++) sec.lines[l]->flags |= ML_PORTALCONNECT;
		if (floor && ceiling && P_PortalPlaneZ(&sec, sector_t::ceiling) < P_PortalPlaneZ(&sec, sector_t::floor))
		{
			Printf("Error in sector %d: Ceiling portal at z=%f is below floor portal at z=%f\n", i,
				FIXED2DBL(P_PortalPlaneZ(&sec, sector_t::ceiling)), FIXED2DBL(P_PortalPlaneZ(&sec, sector_t::floor)));
			portals_ClearPlane(sec, ComputeDropsCeilingPortal(sec.ceilingplane.Zat0().Raw(), sec.floorplane.Zat0().Raw(),
				P_PortalPlaneZ(&sec, sector_t::floor).Raw()) ? sector_t::ceiling : sector_t::floor);
		}
		for (int plane = 0; plane < 2; plane++)
		{
			if (sec.GetPortalType(plane) != kPortsLinkedPortal) continue;
			sec.planes[plane].Flags |= PLANEF_LINKED;
			g_groupSpans[size_t(sec.PortalGroup)].Narrow(plane == sector_t::ceiling, P_PortalPlaneZ(&sec, plane).Raw());
			g_linkedPlanes = true;
			sec.NoteChanged();
		}
	}
}

// [Doruk-Aksoy] uzdoom BuildBlockmap: the cells linked lines and linked planes' lines pass, which a polyobject's line may leave.
static void portals_MarkCells()
{
	g_linkedCells.assign(size_t(bmapwidth) * size_t(bmapheight), 0);
	for (size_t cell = 0; cell < g_linkedCells.size(); cell++)
	{
		for (const int *list = blockmaplump + blockmap[cell] + 1; *list != -1; list++)
		{
			const FLinePortal *p = P_GetLinePortal(&lines[*list]);
			if (p != NULL && p->mType == kPorttLinked) g_linkedCells[cell] |= CELL_LINKEDLINE;
			if (lines[*list].flags & ML_PORTALCONNECT) g_linkedCells[cell] |= CELL_LINKEDPLANE;
		}
	}
	g_lineSums = ComputeMarkedSums(g_linkedCells, bmapwidth, bmapheight, CELL_LINKEDLINE);
	g_portalSums = ComputeMarkedSums(g_linkedCells, bmapwidth, bmapheight, CELL_LINKEDLINE | CELL_LINKEDPLANE);
	for (int slot : g_linkedLines)
	{
		const line_t *line = linePortals[slot].mOrigin;
		if (line->sidedef[0]->Flags & WALLF_POLYOBJ) g_linkedPolys = true;
	}
	if (g_linkedPolys) g_nearPortalCells.assign(g_linkedCells.size(), CELL_LINKEDLINE);
	else g_nearPortalCells = ComputeSpreadMarks(g_linkedCells, bmapwidth, bmapheight);
}

// [Doruk-Aksoy] A netgame links no planes, so the stack views of those its map shuts off go here.
static void portals_HidePlanes()
{
	for (int i = 0; i < numsectors; i++)
	{
		for (int plane = 0; plane < 2; plane++)
		{
			if (sectors[i].GetPortalType(plane) == kPortsLinkedPortal && ComputePlaneHidesPortal(sectors[i].planes[plane].Flags | kPlanefLinked))
				sectors[i].portals[plane] = NULL;
		}
	}
}

void P_LinkPortalGroups(bool supported)
{
	P_ClearPortalGroups();
	for (int i = 0; i < numsectors; i++)
	{
		sectors[i].PortalGroup = 0;
		for (int plane = 0; plane < 2; plane++) sectors[i].planes[plane].Flags &= ~(PLANEF_LINKED | PLANEF_OBSTRUCTED);
	}
	if (!supported)
	{
		portals_HidePlanes();
		return;
	}

	// [Doruk-Aksoy] The planes' anchors first, as upstream numbers the groups.
	std::vector<unsigned> planes;
	for (unsigned i = 0; i < sectorPortals.Size(); i++)
	{
		if (sectorPortals[i].mType == kPortsLinkedPortal) planes.push_back(i);
	}
	for (int i = 0; i < numsectors && !planes.empty(); i++)
	{
		for (int plane = 0; plane < 2; plane++)
		{
			const secplane_t &p = plane == sector_t::floor ? sectors[i].floorplane : sectors[i].ceilingplane;
			if (sectors[i].GetPortalType(plane) != kPortsLinkedPortal || (p.a | p.b) == 0) continue;
			portals_ClearPlane(sectors[i], plane);
			Printf("Portal on %s of sector %d is sloped and will be disabled\n", plane == sector_t::floor ? "floor" : "ceiling", i);
		}
	}
	int next = 1;
	auto collect = [&next](sector_t *sec) { if (portals_CollectSectors(next, sec)) next++; };
	for (unsigned slot : planes)
	{
		collect(sectorPortals[slot].mOrigin);
		collect(sectorPortals[slot].mDestination);
	}
	for (unsigned i = 0; i < linePortals.Size(); i++)
	{
		if (linePortals[i].mType != kPorttLinked) continue;
		collect(linePortals[i].mOrigin->frontsector);
		collect(linePortals[i].mDestination->frontsector);
	}
	if (next == 1) return;

	g_groups.Create(next);
	g_groupsChanged = true;
	// [Doruk-Aksoy] Sectors a copied portal reaches that no line joins to its anchor.
	for (int i = 0; i < numsectors; i++)
	{
		for (int plane = 0; plane < 2; plane++)
		{
			if (sectors[i].PortalGroup == 0 && sectors[i].GetPortalType(plane) == kPortsLinkedPortal)
				portals_CollectSectors(portals_PlanePortal(&sectors[i], plane).mOrigin->PortalGroup, &sectors[i]);
		}
	}
	for (unsigned slot : planes)
	{
		FSectorPortal &p = sectorPortals[slot];
		const char *const why = portals_AddLink(p.mOrigin, p.mDestination, p.mXDisplacement, p.mYDisplacement);
		if (why == NULL) continue;
		Printf("Portal between sectors %d and %d has %s and will be disabled\n", int(p.mOrigin - sectors), int(p.mDestination - sectors), why);
		p.mType = kPortsPortal;
	}
	for (unsigned i = 0; i < linePortals.Size(); i++)
	{
		FLinePortal &p = linePortals[i];
		if (p.mType != kPorttLinked) continue;
		const char *const why = portals_AddLink(p.mOrigin->frontsector, p.mDestination->frontsector, p.mXDisplacement, p.mYDisplacement);
		if (why == NULL) continue;
		Printf("Portal between lines %d and %d has %s\n", int(p.mOrigin - lines), int(p.mDestination - lines), why);
		p.mType = kPorttTeleport;
		if (FLinePortal *const back = P_GetLinePortal(p.mDestination)) back->mType = kPorttTeleport;
	}
	for (int a = 1; a < g_groups.Size(); a++)
	{
		for (int b = a + 1; b < g_groups.Size(); b++)
		{
			if (g_groups.Mismatched(a, b)) Printf("Link offset mismatch between portal groups %d and %d\n", a, b);
		}
	}
	g_groups.Connect();

	for (unsigned i = 0; i < linePortals.Size(); i++)
	{
		if (linePortals[i].mType == kPorttLinked) g_linkedLines.push_back(int(i));
	}
	portals_OpenPlanes();
	portals_MarkCells();
	portalGroupsActive = true;
	// [Doruk-Aksoy] uzdoom: REJECT knows nothing of the ways through a portal.
	delete[] rejectmatrix;
	rejectmatrix = NULL;
}

static FLinePortal *portals_Linked(const line_t *line)
{
	FLinePortal *const p = P_GetLinePortal(line);
	return p != NULL && p->mType == kPorttLinked ? p : NULL;
}

bool P_CarriesLinkedPortal(const FPolyObj &poly)
{
	if (!portalGroupsActive) return false;
	for (unsigned i = 0; i < poly.Linedefs.Size(); i++)
	{
		if (portals_Linked(poly.Linedefs[i]) != NULL) return true;
	}
	return false;
}

void P_LinkedPortalsMoved(const FPolyObj &poly)
{
	std::vector<int> moved;
	for (unsigned i = 0; i < poly.Linedefs.Size(); i++)
	{
		FLinePortal *const p = portals_Linked(poly.Linedefs[i]);
		if (p == NULL) continue;
		const fixed_t x = p->mDestination->v2->x - p->mOrigin->v1->x, y = p->mDestination->v2->y - p->mOrigin->v1->y;
		const GroupOffset delta = portals_Raw(x - p->mXDisplacement, y - p->mYDisplacement);
		p->mXDisplacement = x;
		p->mYDisplacement = y;
		if (FLinePortal *const back = P_GetLinePortal(p->mDestination))
		{
			back->mXDisplacement = -x;
			back->mYDisplacement = -y;
		}
		const int group = p->mDestination->frontsector->PortalGroup;
		if (std::find(moved.begin(), moved.end(), group) != moved.end()) continue;
		moved.push_back(group);
		g_groups.MoveGroup(group, delta);
		g_groupsChanged = true;
	}
}

void P_RelinkAcrossGroups()
{
	if (g_linkedLines.empty()) return;
	TThinkerIterator<AActor> it;
	while (AActor *const actor = it.Next())
	{
		if (actor->flags & MF_NOBLOCKMAP) continue;
		FPortalGroupArray reached;
		P_CollectGroups(reached, actor->Sector, actor->x, actor->y, actor->z, actor->z + actor->height, actor->radius, false);
		if (reached.Size() == 0) continue;
		actor->UnlinkFromWorld();
		actor->LinkToWorld(actor->Sector);
	}
}

// ---- What a box reaches -------------------------------------------------------

bool P_CellHasPortal(int cell)
{
	return g_linkedPolys || (!g_linkedCells.empty() && g_linkedCells[size_t(cell)]);
}

bool P_BetweenLinkedPlanes(const AActor *a, const AActor *b)
{
	const int group = a->Sector->PortalGroup;
	return P_ClearOfLinkedPlanes(group, a->z, a->z + a->height) && P_ClearOfLinkedPlanes(group, b->z, b->z + b->height);
}

bool P_ClearOfLinkedPlanes(int group, fixed_t bottom, fixed_t top)
{
	return g_groupSpans[size_t(group)].Holds(bottom.Raw(), top.Raw());
}

bool P_PortalsInBox(const FBoundingBox &box, bool planes)
{
	return g_linkedPolys || ComputeAnyMarked(planes ? g_portalSums : g_lineSums, bmapwidth, bmapheight,
		GetSafeBlockX(box.Left() - bmaporgx), GetSafeBlockY(box.Bottom() - bmaporgy), GetSafeBlockX(box.Right() - bmaporgx), GetSafeBlockY(box.Top() - bmaporgy));
}

static void portals_CollectThroughLines(FPortalGroupArray &out, int start, fixed_t x, fixed_t y, fixed_t radius)
{
	if (g_linkedLines.empty() || !P_PortalsRound(x, y, radius, false)) return;
	std::vector<GroupDoor> doors;
	for (int slot : g_linkedLines)
	{
		const FLinePortal &p = linePortals[slot];
		const int from = p.mOrigin->frontsector->PortalGroup;
		if (from != start && !g_groups.IsSet(start, from)) continue;
		const fixedvec2 o = P_GroupOffset(start, from);
		const FBoundingBox box(x + o.x, y + o.y, radius);
		if (P_BoxStraddles(box, p.mOrigin)) doors.push_back({ slot, from, p.mDestination->frontsector->PortalGroup });
	}
	if (doors.empty()) return;
	for (int group : ComputeReachedGroups(start, doors)) out.Add(group, 0);
}

// [Doruk-Aksoy] The groups past the linked planes a height passes, from the point's sector up or down.
static void portals_CollectThroughPlanes(FPortalGroupArray &out, const sector_t *sec, fixed_t x, fixed_t y, fixed_t edge, int plane)
{
	const int start = sec->PortalGroup;
	const bool up = plane == sector_t::ceiling;
	while (!sec->PortalBlocksMovement(plane) && (up ? edge > P_PortalPlaneZ(sec, plane) : edge < P_PortalPlaneZ(sec, plane)))
	{
		const int group = P_GroupPastPlane(sec, plane);
		bool seen = group == start;
		for (size_t i = 0; i < out.Size() && !seen; i++) seen = out.Group(i) == group;
		if (seen) break;
		out.Add(group, up ? FPortalGroupArray::UPPER : FPortalGroupArray::LOWER);
		const fixedvec2 o = P_GroupOffset(start, group);
		sec = P_PointInSector(x + o.x, y + o.y);
	}
}

void P_CollectGroups(FPortalGroupArray &out, const sector_t *sec, fixed_t x, fixed_t y, fixed_t z, fixed_t top, fixed_t radius, bool planes)
{
	portals_CollectThroughLines(out, sec->PortalGroup, x, y, radius);
	if (!planes) return;
	portals_CollectThroughPlanes(out, sec, x, y, top, sector_t::ceiling);
	portals_CollectThroughPlanes(out, sec, x, y, z, sector_t::floor);
}

// ---- Planes through planes ------------------------------------------------------

// [Doruk-Aksoy] The last sector up or down through linked planes, each further on than the last.
static const sector_t *portals_LastThroughPlanes(const sector_t *sec, fixed_t &x, fixed_t &y, int plane)
{
	const bool up = plane == sector_t::ceiling;
	fixed_t last = up ? FIXED_MIN : FIXED_MAX;
	while (!sec->PortalBlocksMovement(plane) && (up ? last < P_PortalPlaneZ(sec, plane) : last > P_PortalPlaneZ(sec, plane)))
	{
		const fixedvec2 o = P_PlaneDisplacement(sec, plane);
		x += o.x;
		y += o.y;
		last = P_PortalPlaneZ(sec, plane);
		sec = P_PointInSector(x, y);
	}
	return sec;
}

fixed_t P_HighestCeilingAt(const sector_t *sec, fixed_t x, fixed_t y, const sector_t **found)
{
	sec = portals_LastThroughPlanes(sec, x, y, sector_t::ceiling);
	if (found != NULL) *found = sec;
	return sec->ceilingplane.ZatPoint(x, y);
}

fixed_t P_LowestFloorAt(const sector_t *sec, fixed_t x, fixed_t y, const sector_t **found)
{
	sec = portals_LastThroughPlanes(sec, x, y, sector_t::floor);
	if (found != NULL) *found = sec;
	return sec->floorplane.ZatPoint(x, y);
}

// [Doruk-Aksoy] A point and its sector taken to the space past the sector's linked plane.
static void portals_GoThroughPlane(sector_t *&sec, fixed_t &x, fixed_t &y, int plane)
{
	const fixedvec2 o = P_PlaneDisplacement(sec, plane);
	x += o.x;
	y += o.y;
	sec = P_PointInSector(x, y);
}

// [Doruk-Aksoy] `open` tells whether a plane lets the point by, in the game or in the render copy.
template <typename Open>
static void portals_ThroughPlanes(fixed_t &x, fixed_t &y, fixed_t z, sector_t *&sec, bool onplane, Open open)
{
	bool moved = false;
	auto above = [&](int plane) { return onplane ? z >= P_PortalPlaneZ(sec, plane) : z > P_PortalPlaneZ(sec, plane); };
	auto go = [&](int plane) {
		portals_GoThroughPlane(sec, x, y, plane);
		moved = true;
	};
	while (open(sec, sector_t::ceiling) && above(sector_t::ceiling)) go(sector_t::ceiling);
	if (moved) return;
	while (open(sec, sector_t::floor) && !above(sector_t::floor)) go(sector_t::floor);
}

void P_ThroughLinkedPlanes(fixed_t &x, fixed_t &y, fixed_t z, sector_t *&sec, bool onplane)
{
	portals_ThroughPlanes(x, y, z, sec, onplane, [](const sector_t *at, int plane) { return !at->PortalBlocksMovement(plane); });
}

void R_ThroughLinkedPlanes(fixed_t &x, fixed_t &y, fixed_t z, sector_t *&sec)
{
	portals_ThroughPlanes(x, y, z, sec, true, [](const sector_t *at, int plane) { return at->EyeGoesThrough(plane); });
}

void R_TakePortalGroups()
{
	if (!g_groupsChanged) return;
	g_groupsChanged = false;
	g_eyeGroups = g_groups;
}

fixedvec2 R_GroupOffset(int from, int to)
{
	return portals_Offset(g_eyeGroups, from, to);
}

void P_ThroughLinkedPlanesAt(fixed_t &x, fixed_t &y, fixed_t z)
{
	if (!g_linkedPlanes) return;
	sector_t *sec = P_PointInSector(x, y);
	P_ThroughLinkedPlanes(x, y, z, sec, true);
}

LinkedSurface P_NextHighestCeilingAt(sector_t *sec, fixed_t x, fixed_t y, fixed_t bottomz, fixed_t topz)
{
	for (fixed_t last = FIXED_MIN; ; )
	{
		const fixed_t ceiling = sec->ceilingplane.ZatPoint(x, y);
		for (int i = int(sec->e->XFloor.ffloors.Size()) - 1; i >= 0; --i)
		{
			F3DFloor *const rover = sec->e->XFloor.ffloors[i];
			if (!(rover->flags & FF_SOLID) || !(rover->flags & FF_EXISTS)) continue;
			const fixed_t bottom = rover->bottom.plane->ZatPoint(x, y), middle = bottom + (rover->top.plane->ZatPoint(x, y) - bottom) / 2;
			if (bottom < ceiling && abs(bottomz - middle) > abs(topz - middle)) return { bottom, sec, rover };
		}
		if (sec->PortalBlocksMovement(sector_t::ceiling) || last >= P_PortalPlaneZ(sec, sector_t::ceiling)) return { ceiling, sec, NULL };
		last = P_PortalPlaneZ(sec, sector_t::ceiling);
		portals_GoThroughPlane(sec, x, y, sector_t::ceiling);
	}
}

LinkedSurface P_NextLowestFloorAt(sector_t *sec, fixed_t x, fixed_t y, fixed_t z, int flags, fixed_t steph)
{
	for (fixed_t last = FIXED_MAX; ; )
	{
		const fixed_t floor = sec->floorplane.ZatPoint(x, y);
		for (unsigned i = 0; i < sec->e->XFloor.ffloors.Size(); ++i)
		{
			F3DFloor *const rover = sec->e->XFloor.ffloors[i];
			if (!(rover->flags & FF_SOLID) || !(rover->flags & FF_EXISTS)) continue;
			const fixed_t top = rover->top.plane->ZatPoint(x, y), bottom = rover->bottom.plane->ZatPoint(x, y);
			// either with feet above the 3D floor or feet with less than 'stepheight' map units inside
			if (top > floor && (z >= top || (!(flags & FFCF_3DRESTRICT) && bottom < z && top < z + steph))) return { top, sec, rover };
		}
		if (sec->PortalBlocksMovement(sector_t::floor) || last <= P_PortalPlaneZ(sec, sector_t::floor)) return { floor, sec, NULL };
		last = P_PortalPlaneZ(sec, sector_t::floor);
		portals_GoThroughPlane(sec, x, y, sector_t::floor);
	}
}

void P_GetLinkedFloorCeilingZ(FCheckPosition &tm, sector_t *sec, int flags)
{
	const LinkedSurface top = P_NextHighestCeilingAt(sec, tm.x, tm.y, tm.z, tm.z + tm.thing->height);
	const LinkedSurface bottom = P_NextLowestFloorAt(sec, tm.x, tm.y, tm.z, flags, tm.thing->MaxStepHeight);
	tm.ceilingz = top.z;
	tm.ceilingsector = top.sector;
	tm.ceilingpic = top.ffloor != NULL ? *top.ffloor->bottom.texture : top.sector->GetTexture(sector_t::ceiling);
	tm.floorz = tm.dropoffz = bottom.z;
	tm.floorsector = bottom.sector;
	tm.floorpic = bottom.ffloor != NULL ? *bottom.ffloor->top.texture : bottom.sector->GetTexture(sector_t::floor);
	tm.dropoffisportal = bottom.sector != sec;
}

// [Doruk-Aksoy] A floor just under a linked one's height, so a surface right on it is not met again.
static fixed_t portals_FloorPast(sector_t *sec, fixed_t x, fixed_t y)
{
	return P_NextLowestFloorAt(sec, x, y, P_PortalPlaneZ(sec, sector_t::floor) - 1).z;
}

void P_OpenLinkedPlanes(FLineOpening &open, const line_t *line, fixed_t x, fixed_t y, int flags, fixed_t &frontCeiling, fixed_t &backCeiling, fixed_t &frontFloor, fixed_t &backFloor)
{
	sector_t *const sides[2] = { line->frontsector, line->backsector };
	fixed_t *const ceilings[2] = { &frontCeiling, &backCeiling }, *const floors[2] = { &frontFloor, &backFloor };
	for (int i = 0; i < 2; i++)
	{
		open.SideFloor(i) = *floors[i];
		if (flags & FFCF_NOPORTALS) continue;
		if (!sides[i]->PortalBlocksMovement(sector_t::ceiling)) *ceilings[i] = LINEOPEN_MAX;
		if (sides[i]->PortalBlocksMovement(sector_t::floor)) continue;
		*floors[i] = LINEOPEN_MIN;
		// [Doruk-Aksoy] UZDoom means this but tests for the wrong number, so its monsters never step beside a linked floor.
		open.SideFloor(i) = (flags & FFCF_NODROPOFF) ? LINEOPEN_MIN : portals_FloorPast(sides[i], x, y);
	}
}

// ---- The walks ----------------------------------------------------------------

FGroupLinesIterator::FGroupLinesIterator(const FPortalGroupArray &groups_, sector_t *sec, fixed_t x_, fixed_t y_, fixed_t radius_)
	: groups(groups_), startsector(sec), cursector(sec), startx(x_), starty(y_), radius(radius_), x(x_), y(y_), basegroup(sec->PortalGroup),
	box(x_, y_, radius_), lines(-1, -1, -2, -2, true)
{
}

sector_t *FGroupLinesIterator::SectorIn(int group) const
{
	if (group == basegroup) return startsector;
	for (sector_t *sec : known)
	{
		if (sec != NULL && sec->PortalGroup == group) return sec;
	}
	return P_PointInSector(x, y);
}

// [Doruk-Aksoy] False when the point leaves the group past the portal, which ends the way there.
bool FGroupLinesIterator::StartGroup(int group)
{
	const fixedvec2 o = P_GroupOffset(basegroup, group);
	x = startx + o.x;
	y = starty + o.y;
	cursector = SectorIn(group);
	walking = cursector->PortalGroup == group;
	if (!walking) return false;
	box = FBoundingBox(x, y, radius);
	lines = FBlockLinesIterator(box);
	return true;
}

bool FGroupLinesIterator::GoPast(int plane, bool &goon, int flags)
{
	if (!goon) return false;
	if (!cursector->PortalBlocksMovement(plane) && StartGroup(P_GroupPastPlane(cursector, plane)))
	{
		portalflags = flags;
		return true;
	}
	goon = false;
	return false;
}

bool FGroupLinesIterator::Next(CheckResult &item)
{
	for (;;)
	{
		if (walking)
		{
			if (line_t *const line = lines.Next())
			{
				item.line = line;
				item.x = x;
				item.y = y;
				item.portalflags = portalflags;
				return true;
			}
			walking = false;
		}
		const bool last = size_t(index + 1) >= groups.Size();
		const int nextside = last ? 0 : groups.Side(size_t(index + 1));
		// [Doruk-Aksoy] Past the last group up or down the way goes on, to find the real ceiling or floor.
		if (portalflags == FFCF_NOFLOOR && nextside != FPortalGroupArray::UPPER && GoPast(sector_t::ceiling, continueup, FFCF_NOFLOOR)) continue;
		if (portalflags == FFCF_NOCEILING && nextside != FPortalGroupArray::LOWER && GoPast(sector_t::floor, continuedown, FFCF_NOCEILING)) continue;
		if (last)
		{
			cursector = startsector;
			if (GoPast(sector_t::ceiling, continueup, FFCF_NOFLOOR) || GoPast(sector_t::floor, continuedown, FFCF_NOCEILING)) continue;
			return false;
		}
		index++;
		StartGroup(groups.Group(size_t(index)));
		portalflags = nextside == FPortalGroupArray::UPPER ? FFCF_NOFLOOR : nextside == FPortalGroupArray::LOWER ? FFCF_NOCEILING : 0;
	}
}

fixedvec2 FMultiThingsIterator::InGroup(int group) const
{
	const fixedvec2 o = P_GroupOffset(sec->PortalGroup, group);
	return { x + o.x, y + o.y };
}

AActor *FMultiThingsIterator::NextGroup()
{
	if (groups == NULL)
	{
		P_CollectGroups(own, sec, x, y, z, top, radius);
		groups = &own;
	}
	while (index < groups->Size())
	{
		const fixedvec2 at = InGroup(groups->Group(index++));
		things.Restart(FBoundingBox(at.x, at.y, radius));
		if (AActor *const thing = things.Next()) return thing;
	}
	return NULL;
}

// ---- Movement -------------------------------------------------------------------

void P_StartLinkedPosition(FCheckPosition &tm)
{
	sector_t *const sec = tm.sector;
	if (!tm.thing->IsNoClip2())
	{
		P_GetLinkedFloorCeilingZ(tm, sec, 0);
		return;
	}
	const sector_t *floor, *ceiling;
	tm.floorz = tm.dropoffz = P_LowestFloorAt(sec, tm.x, tm.y, &floor);
	tm.ceilingz = P_HighestCeilingAt(sec, tm.x, tm.y, &ceiling);
	tm.floorsector = const_cast<sector_t *>(floor);
	tm.ceilingsector = const_cast<sector_t *>(ceiling);
	tm.floorpic = floor->GetTexture(sector_t::floor);
	tm.ceilingpic = ceiling->GetTexture(sector_t::ceiling);
}

void P_NarrowByOpening(const FLineOpening &open, FCheckPosition &tm, int flags, FGroupLinesIterator &walk)
{
	if (!(flags & FFCF_NOCEILING) && open.top < tm.ceilingz)
	{
		tm.ceilingz = open.top;
		if (open.topsec != NULL) tm.ceilingsector = open.topsec;
		walk.StopUp();
	}
	if (flags & FFCF_NOFLOOR) return;
	if (open.bottom > tm.floorz)
	{
		tm.floorz = open.bottom;
		if (open.bottomsec != NULL) tm.floorsector = open.bottomsec;
		tm.touchmidtex = open.touchmidtex;
		tm.abovemidtex = open.abovemidtex;
	}
	else if (open.bottom == tm.floorz)
	{
		tm.touchmidtex |= open.touchmidtex;
		tm.abovemidtex |= open.abovemidtex;
	}
	if (open.lowfloor < tm.dropoffz && open.lowfloor > LINEOPEN_MIN) tm.dropoffz = open.lowfloor;
	if (tm.floorz > tm.dropoffz + tm.thing->MaxDropOffHeight) walk.StopDown();
}

// [Doruk-Aksoy] uzdoom LineIsAbove and LineIsBelow: how a line past a linked plane lies to a mover.
enum class LineLayer { kNoPlane, kClear, kMeets };

static LineLayer portals_LineLayer(const line_t *ld, const AActor *thing, int portalflags)
{
	const bool above = (portalflags & FFCF_NOFLOOR) != 0;
	const int plane = above ? sector_t::floor : sector_t::ceiling;
	if (ld->frontsector->PortalBlocksMovement(plane)) return LineLayer::kNoPlane;
	const fixed_t at = P_PortalPlaneZ(ld->frontsector, plane);
	return (above ? at >= thing->z + thing->height : at <= thing->z) ? LineLayer::kClear : LineLayer::kMeets;
}

// [Doruk-Aksoy] Whether a mover's step takes it up through a sector's linked ceiling, by the rules of any step.
static bool portals_StepReaches(const sector_t *sec, const FCheckPosition &tm)
{
	const AActor *const thing = tm.thing;
	const bool missile = (thing->flags & MF_MISSILE) && !(thing->flags6 & MF6_STEPMISSILE) && !(thing->flags3 & MF3_FLOORHUGGER);
	if (missile || sec->PortalBlocksMovement(sector_t::ceiling)) return false;
	const fixed_t at = P_PortalPlaneZ(sec, sector_t::ceiling);
	return thing->z < at && thing->z + thing->MaxStepHeight >= at && tm.floorz < at;
}

static void portals_NoteStep(const sector_t *sec, FCheckPosition &tm)
{
	tm.portalstep = true;
	tm.portalgroup = P_GroupPastPlane(sec, sector_t::ceiling);
}

bool P_PassesOneSidedLine(const line_t *ld, FCheckPosition &tm, int portalflags)
{
	if (portalflags != 0 && portals_LineLayer(ld, tm.thing, portalflags) != LineLayer::kMeets) return true;
	if (!portals_StepReaches(ld->frontsector, tm)) return false;
	tm.floorz = P_PortalPlaneZ(ld->frontsector, sector_t::ceiling);
	tm.floorsector = ld->frontsector;
	tm.floorpic = ld->sidedef[0]->GetTexture(side_t::mid);
	portals_NoteStep(ld->frontsector, tm);
	return true;
}

bool P_PassesBlockingLine(const line_t *ld, FCheckPosition &tm, int portalflags)
{
	const LineLayer layer = portals_LineLayer(ld, tm.thing, portalflags);
	if (layer != LineLayer::kClear) return layer == LineLayer::kNoPlane;
	if (portalflags & FFCF_NOFLOOR)
	{
		const fixed_t at = P_PortalPlaneZ(ld->frontsector, sector_t::floor);
		if (at < tm.ceilingz)
		{
			tm.ceilingz = at;
			tm.ceilingsector = ld->frontsector;
		}
		return true;
	}
	const fixed_t at = P_PortalPlaneZ(ld->frontsector, sector_t::ceiling);
	if (at > tm.floorz)
	{
		tm.floorz = at;
		tm.floorsector = ld->frontsector;
	}
	return true;
}

bool P_StepsThroughCeiling(const line_t *ld, FCheckPosition &tm)
{
	const sector_t *const sec = tm.thing->Sector;
	const sector_t *const other = ld->frontsector == sec ? ld->backsector : ld->frontsector;
	if (!other->PortalBlocksMovement(sector_t::ceiling) || !portals_StepReaches(sec, tm)) return false;
	portals_NoteStep(sec, tm);
	return true;
}

void P_FinishPortalStep(AActor *thing, FCheckPosition &tm)
{
	const fixedvec3 to = portals_PosInGroup(thing, tm.portalgroup);
	const fixed_t dx = to.x - thing->x, dy = to.y - thing->y;
	thing->UnlinkFromWorld();
	portals_Displace(thing, dx, dy);
	thing->LinkToWorld();
	P_FindFloorCeiling(thing);
	tm.portalstep = false;
	tm.portalcrossed = true;
	tm.portalmove = { 0, 0, FIXED2DBL(dx), FIXED2DBL(dy), 1, 0, 0, 0 };
}
