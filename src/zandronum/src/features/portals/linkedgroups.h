// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Doruk-Aksoy
//
// [Doruk-Aksoy] Linked portals: the groups of sectors they join, what stands where seen from another group, and the walks that go on into the groups a thing reaches, after UZDoom's playsim/portal.cpp and p_maputl.cpp.

#ifndef ZX_LINKEDGROUPS_H
#define ZX_LINKEDGROUPS_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "actor.h"
#include "m_bbox.h"
#include "m_fixed.h"
#include "p_local.h"
#include "r_defs.h"

// [Doruk-Aksoy] Puts every sector in its group and links the line portals and sector planes that hold up, once the line portals are final or a save is loaded; `supported` false leaves every one closed.
void P_LinkPortalGroups(bool supported);

// [Doruk-Aksoy] Forgets the last level's groups.
void P_ClearPortalGroups();

// [Doruk-Aksoy] What takes a point of one group to where it stands seen from another's.
fixedvec2 P_GroupOffset(int from, int to);

// [Doruk-Aksoy] Whether linked portals lead from one group to the other at all, or they are the same.
bool P_GroupsJoined(int a, int b);

// [Doruk-Aksoy] A point of one sector's group as another sector, which may be NULL, or a line sees it.
inline fixedvec2 P_SeenFrom(const sector_t *sec, const sector_t *by, fixed_t x, fixed_t y)
{
	const fixedvec2 here = { x, y };
	if (!portalGroupsActive || by == NULL) return here;
	const fixedvec2 o = P_GroupOffset(sec->PortalGroup, by->PortalGroup);
	return { x + o.x, y + o.y };
}
inline fixedvec2 P_SeenFrom(const sector_t *sec, const line_t *line, fixed_t x, fixed_t y) { return P_SeenFrom(sec, line->frontsector, x, y); }
// [Doruk-Aksoy] P_SeenFrom in place, for moves (AActor::PlaceSeen says why).
FUA_NOINLINE void portals_ToSeen(const sector_t *sec, const line_t *line, fixed_t &x, fixed_t &y);
inline void P_ToSeen(const sector_t *sec, const line_t *line, fixed_t &x, fixed_t &y) { if (portalGroupsActive) portals_ToSeen(sec, line, x, y); }

// [Doruk-Aksoy] An actor and where it was last tic moved by a linked portal's displacement, so frames run on across the seam.
void portals_Displace(AActor *actor, fixed_t dx, fixed_t dy);

// [Doruk-Aksoy] Whether a polyobject has a linked line, and uzdoom FPolyObj::UpdateLinks: the groups past its linked lines moved as far as it did.
bool P_CarriesLinkedPortal(const struct FPolyObj &poly);
void P_LinkedPortalsMoved(const FPolyObj &poly);

// [Doruk-Aksoy] The actors already in the level that touch a linked line, linked again so the groups past it hold them too.
void P_RelinkAcrossGroups();

// [Doruk-Aksoy] The link table as world.portals gives it.
std::string P_PortalGroupsJson();

// [Doruk-Aksoy] A linked plane's height, the group past it, and its displacement there.
fixed_t P_PortalPlaneZ(const sector_t *sec, int plane);
int P_GroupPastPlane(const sector_t *sec, int plane);
fixedvec2 P_PlaneDisplacement(const sector_t *sec, int plane);

// [Doruk-Aksoy] uzdoom CheckPortalPlane: a plane that moved, its portal closed while the plane stands in front of it.
void portals_CheckPlane(sector_t *sec, int plane);
inline void P_CheckPortalPlane(sector_t *sec, int plane)
{
	if (sec->GetFlags(plane) & PLANEF_LINKED) portals_CheckPlane(sec, plane);
}

// [Doruk-Aksoy] uzdoom HighestCeilingAt and LowestFloorAt: the last plane up or down at a point, through every linked plane, and its sector.
fixed_t P_HighestCeilingAt(const sector_t *sec, fixed_t x, fixed_t y, const sector_t **found = NULL);
fixed_t P_LowestFloorAt(const sector_t *sec, fixed_t x, fixed_t y, const sector_t **found = NULL);

// [Doruk-Aksoy] uzdoom P_LineOpening's linked planes: a side open there has no ceiling or floor, and its floor is looked for past it.
void P_OpenLinkedPlanes(FLineOpening &open, const line_t *line, fixed_t x, fixed_t y, int flags, fixed_t &frontCeiling, fixed_t &backCeiling, fixed_t &frontFloor, fixed_t &backFloor);

// [Doruk-Aksoy] uzdoom NextHighestCeilingAt and NextLowestFloorAt: the plane a body at a point rests under or on, 3D floors and every linked plane on the way counted.
struct LinkedSurface
{
	fixed_t z;
	sector_t *sector;
	F3DFloor *ffloor;	// NULL for the sector's own plane
};
LinkedSurface P_NextHighestCeilingAt(sector_t *sec, fixed_t x, fixed_t y, fixed_t bottomz, fixed_t topz);
LinkedSurface P_NextLowestFloorAt(sector_t *sec, fixed_t x, fixed_t y, fixed_t z, int flags = 0, fixed_t steph = 0);

// [Doruk-Aksoy] uzdoom P_GetFloorCeilingZ for a point in a sector with an open linked plane.
void P_GetLinkedFloorCeilingZ(FCheckPosition &tm, sector_t *sec, int flags);

// [Doruk-Aksoy] Whether a sector has a linked plane things pass.
inline bool P_HasOpenPlane(const sector_t *sec)
{
	return !sec->PortalBlocksMovement(sector_t::floor) || !sec->PortalBlocksMovement(sector_t::ceiling);
}

// [Doruk-Aksoy] Whether a linked line passes a blockmap cell, or a polyobject may carry one there.
bool P_CellHasPortal(int cell);

// [Doruk-Aksoy] What may pass the blockmap cells a box touches: a linked line, or `planes` a line beside a linked plane too.
bool P_PortalsInBox(const FBoundingBox &box, bool planes);

// [Doruk-Aksoy] Whether two things of one group both stand between all of its linked planes, so no look from one to the other goes through any.
bool P_BetweenLinkedPlanes(const AActor *a, const AActor *b);
// [Doruk-Aksoy] Whether heights from `bottom` to `top` in a group's sectors stay between all of its linked planes.
bool P_ClearOfLinkedPlanes(int group, fixed_t bottom, fixed_t top);

// [Doruk-Aksoy] By blockmap cell, whether it or one beside it holds a linked line or a line beside a linked plane; every cell where a polyobject carries a linked line.
extern std::vector<uint8_t> g_nearPortalCells;

// [Doruk-Aksoy] P_PortalsInBox round a point, answered by one read where no portal is near.
inline bool P_PortalsRound(fixed_t x, fixed_t y, fixed_t radius, bool planes)
{
	const unsigned cellx = unsigned(GetSafeBlockX(x - bmaporgx)), celly = unsigned(GetSafeBlockY(y - bmaporgy));
	if (radius <= MAPBLOCKSIZE && cellx < unsigned(bmapwidth) && celly < unsigned(bmapheight) && g_nearPortalCells[size_t(celly) * size_t(bmapwidth) + cellx] == 0) return false;
	return P_PortalsInBox(FBoundingBox(x, y, radius), planes);
}

// [Doruk-Aksoy] Whether a thing this wide at a spot in this sector can meet anything of a linked portal, so that all the rest of a level with some goes by the plain checks.
FUA_NOINLINE bool portals_LinkedNear(const sector_t *sec, fixed_t x, fixed_t y, fixed_t radius);
inline bool P_LinkedNear(const sector_t *sec, fixed_t x, fixed_t y, fixed_t radius) { return portalGroupsActive && portals_LinkedNear(sec, x, y, radius); }

// [Doruk-Aksoy] uzdoom AActor::GetPortalTransition and p_trace.cpp's: a point that high carried through the linked planes it is past, its sector moved along; a point right on a plane is above it with `onplane`, as an actor's is, and below for a trace.
void P_ThroughLinkedPlanes(fixed_t &x, fixed_t &y, fixed_t z, sector_t *&sec, bool onplane);

// [Doruk-Aksoy] P_GroupOffset and P_ThroughLinkedPlanes for the eye, off the links and plane flags the render copy's last fill took (R_TakePortalGroups).
void R_TakePortalGroups();
fixedvec2 R_GroupOffset(int from, int to);
void R_ThroughLinkedPlanes(fixed_t &x, fixed_t &y, fixed_t z, sector_t *&sec);

// [Doruk-Aksoy] The same for a point of no known sector, as a particle's, which is looked up only on a level with linked planes.
void P_ThroughLinkedPlanesAt(fixed_t &x, fixed_t &y, fixed_t z);

// [Doruk-Aksoy] uzdoom GetPortalTransition at half its height: where an actor's middle is, which it uses things and lines from.
inline fixedvec2 P_MiddleOf(const AActor *actor)
{
	fixedvec2 p = { actor->x, actor->y };
	if (g_linkedPlanes)
	{
		sector_t *sec = actor->Sector;
		P_ThroughLinkedPlanes(p.x, p.y, actor->z + (actor->height >> 1), sec, true);
	}
	return p;
}

// [Doruk-Aksoy] The groups a thing at a point reaches beside its own, UZDoom's FPortalGroupArray; Full3d adds nothing there, so it has no mode here.
struct FPortalGroupArray
{
	enum
	{
		LOWER = 0x4000,
		UPPER = 0x8000,
		FLAT = 0xc000,
	};

	void Add(int group, int side) { groups.push_back(group | side); }
	size_t Size() const { return groups.size(); }
	int Group(size_t i) const { return groups[i] & ~FLAT; }
	int Side(size_t i) const { return groups[i] & FLAT; }

private:
	std::vector<int> groups;
};

// [Doruk-Aksoy] uzdoom CollectConnectedGroups: the groups a box at a point in `sec` reaches through linked lines, and with planes through the linked planes its height passes.
void P_CollectGroups(FPortalGroupArray &out, const sector_t *sec, fixed_t x, fixed_t y, fixed_t z, fixed_t top, fixed_t radius, bool planes = true);

// [Doruk-Aksoy] The lines a box meets in the groups past its own, UZDoom's FMultiBlockLinesIterator after its first group, which callers walk as they always did.
class FGroupLinesIterator
{
public:
	struct CheckResult
	{
		line_t *line;
		fixed_t x, y;		// the point checked as the line's group sees it
		int portalflags;	// FFCF_NOFLOOR above a linked ceiling, FFCF_NOCEILING below a linked floor
	};

	FGroupLinesIterator(const FPortalGroupArray &groups, sector_t *sec, fixed_t x, fixed_t y, fixed_t radius);
	bool Next(CheckResult &item);
	// [Doruk-Aksoy] Sectors the spot is already known to stand in, past its ceiling and floor, which spares finding them in the BSP again.
	void Know(sector_t *above, sector_t *below) { known[0] = above; known[1] = below; }
	void StopUp() { continueup = false; }
	void StopDown() { continuedown = false; }
	const FBoundingBox &Box() const { return box; }

private:
	sector_t *SectorIn(int group) const;
	bool StartGroup(int group);
	bool GoPast(int plane, bool &goon, int flags);

	const FPortalGroupArray &groups;
	sector_t *startsector, *cursector, *known[2] = { NULL, NULL };
	fixed_t startx, starty, radius;
	fixed_t x, y;
	int basegroup, portalflags = 0, index = -1;
	bool continueup = true, continuedown = true, walking = false;
	FBoundingBox box;
	FBlockLinesIterator lines;
};

// [Doruk-Aksoy] The things a box meets in every group it reaches, UZDoom's FMultiBlockThingsIterator: the plain walk on a level without groups, which looks for none until that is done.
class FMultiThingsIterator
{
public:
	// [Doruk-Aksoy] `found` holds the groups if the caller has looked for them.
	FMultiThingsIterator(const sector_t *sec_, fixed_t x_, fixed_t y_, fixed_t z_, fixed_t top_, fixed_t radius_, const FPortalGroupArray *found = NULL)
		: sec(sec_), x(x_), y(y_), z(z_), top(top_), radius(radius_), groups(found), things(FBoundingBox(x_, y_, radius_))
	{
	}

	// [Doruk-Aksoy] Round an actor, `up` above and below it too.
	FMultiThingsIterator(const AActor *origin, fixed_t radius_, fixed_t up = 0)
		: FMultiThingsIterator(origin->Sector, origin->x, origin->y, origin->z - up, origin->z + origin->height + up, radius_)
	{
	}

	AActor *Next()
	{
		AActor *const thing = things.Next();
		return thing != NULL || !portalGroupsActive ? thing : NextGroup();
	}

	// [Doruk-Aksoy] The box's middle as a thing sees it.
	fixedvec2 At(const AActor *thing) const
	{
		const fixedvec2 here = { x, y };
		return portalGroupsActive ? InGroup(thing->Sector->PortalGroup) : here;
	}

	void CompactFor(const AActor *mover) { things.FuaCompactFor(mover, x, y); }

private:
	AActor *NextGroup();
	fixedvec2 InGroup(int group) const;

	const sector_t *sec;
	fixed_t x, y, z, top, radius;
	const FPortalGroupArray *groups;
	FPortalGroupArray own;
	size_t index = 0;
	FBlockThingsIterator things;
};

// ---- What a move does at linked lines and planes, for p_map.cpp ----

// [Doruk-Aksoy] uzdoom P_CheckPosition's start: the floor and ceiling past the planes the move's sector has open.
void P_StartLinkedPosition(FCheckPosition &tm);

// [Doruk-Aksoy] uzdoom PIT_FindFloorCeiling's end: one line's opening taken in, the walk stopped up or down where it closes the way.
void P_NarrowByOpening(const FLineOpening &open, FCheckPosition &tm, int flags, FGroupLinesIterator &walk);

// [Doruk-Aksoy] uzdoom PIT_CheckLine: whether a one-sided line lets a mover be, being in another layer or under a linked ceiling the mover steps up through.
bool P_PassesOneSidedLine(const line_t *ld, FCheckPosition &tm, int portalflags);

// [Doruk-Aksoy] uzdoom PIT_CheckLine: whether a blocking line past a linked plane is wholly out of a mover's way, which still keeps it from going through the plane.
bool P_PassesBlockingLine(const line_t *ld, FCheckPosition &tm, int portalflags);

// [Doruk-Aksoy] uzdoom PIT_CheckLine: a mover at the edge of its linked ceiling stepping up onto what is past it.
bool P_StepsThroughCeiling(const line_t *ld, FCheckPosition &tm);

// [Doruk-Aksoy] uzdoom P_TryMove's end: a mover that stepped through a linked ceiling put past it.
void P_FinishPortalStep(AActor *thing, FCheckPosition &tm);

#endif
