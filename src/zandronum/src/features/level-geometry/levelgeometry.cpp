// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/level-geometry/levelgeometry.h"

#include <cstddef>
#include <memory>
#include <vector>

#include "actor.h"
#include "deathmatch.h"
#include "doomdata.h"
#include "doomstat.h"
#include "g_level.h"
#include "info.h"
#include "m_bbox.h"
#include "m_random.h"
#include "p_lnspec.h"
#include "p_local.h"
#include "p_tags.h"
#include "po_man.h"
#include "r_defs.h"
#include "p_3dfloors.h"
#include "r_state.h"
#include "tarray.h"
#include "team.h"
#include "teaminfo.h"
#include "features/acs-traces/computation/traces_compute.h"
#include "features/level-patch/removedline.h"

bool P_IsBlockedByLine (AActor *actor, line_t *line);

namespace zx { namespace levelgeometry {

static_assert(kTeleport == int(::Teleport) && kTeleportNoFog == int(::Teleport_NoFog) && kTeleportNoStop == int(::Teleport_NoStop)
	&& kTeleportLine == int(::Teleport_Line), "teleport specials keep their numbers");

namespace {

// [Doruk-Aksoy] Where a map thing a teleporter may name stands.
struct TeleportThing
{
	int tid, sector;
	bool isDest;
};

// [Doruk-Aksoy] What was worked out for this level: each sector's shape when first asked for, and the play area whole.
struct LevelCache
{
	std::vector<std::unique_ptr<Shape>> shapes;
	std::vector<PlayArea> play;
	std::vector<Found> found;
	Point spot = {};
	double spotZ = 0;
	std::vector<TeleportThing> things;
	bool hasScripts = false;
};
LevelCache g_level;
VertexPlaces g_places = { NULL, NULL };

// [Doruk-Aksoy] How many random places fua_FindSpot tries.
const int kSpotTries = 128;

// [Doruk-Aksoy] Spots' own stream, so asking for one never changes what the game rolls.
FRandom pr_spot("FuaSpot");

double Units(fixed_t v)
{
	return double(zx::raw(v)) / 65536;
}

double Units(int32_t acs)
{
	return double(acs) / 65536;
}

fixed_t Fixed(int32_t acs)
{
	return fixed_t::FromRaw(acs);
}

fixed_t FixedUnits(double units)
{
	return fixed_t::FromRaw(int64_t(units * 65536));
}

Point PointOf(const vertex_t *v)
{
	return Point{ Units(v->x), Units(v->y) };
}

Segment SegmentOf(const line_t &l)
{
	return Segment{ PointOf(l.v1), PointOf(l.v2) };
}

int SectorOf(const sector_t *sector)
{
	return sector != NULL ? sector->sectornum : -1;
}

bool ValidSector(int sector)
{
	return sector >= 0 && sector < numsectors;
}

bool ValidLine(int line)
{
	return line >= 0 && line < numlines && !leveledit::IsRemoved(lines[line]);
}

// [Doruk-Aksoy] A polyobject's lines move, so they bound no sector.
bool OfPolyobj(const line_t &l)
{
	return l.sidedef[0] != NULL && (l.sidedef[0]->Flags & WALLF_POLYOBJ) != 0;
}

// [Doruk-Aksoy] Whether a point is inside the map: a ray east through the blockmap, up to the first line it meets.
bool InsideMap(fixed_t x, fixed_t y)
{
	const int row = GetSafeBlockY(y - bmaporgy);
	const int column = GetSafeBlockX(x - bmaporgx);
	if (row < 0 || row >= bmapheight || column < 0)
		return false;
	EastRay ray(Point{ Units(x), Units(y) });
	const double origin = Units(bmaporgx);
	validcount++;
	for (int at = column; at < bmapwidth && !ray.DecidedBefore(origin + double(at) * MAPBLOCKUNITS); at++)
	{
		FBlockLinesIterator it(at, row, at, row, true);
		while (const line_t *l = it.Next())
		{
			if (l->frontsector != l->backsector && !OfPolyobj(*l))
				ray.Add(SegmentOf(*l), l->frontsector != NULL, l->backsector != NULL);
		}
	}
	return ray.Inside();
}

bool InsidePolyobj(fixed_t x, fixed_t y)
{
	for (int i = 0; i < po_NumPolyobjs; i++)
	{
		const FPolyObj &po = polyobjs[i];
		if (x < po.Bounds.Left() || x > po.Bounds.Right() || y < po.Bounds.Bottom() || y > po.Bounds.Top())
			continue;
		std::vector<Segment> walls;
		for (unsigned int l = 0; l < po.Linedefs.Size(); l++)
			walls.push_back(SegmentOf(*po.Linedefs[l]));
		if (ComputeInsideLoops(walls, Point{ Units(x), Units(y) }))
			return true;
	}
	return false;
}

std::vector<Span> SolidFloors(const sector_t &s, fixed_t x, fixed_t y)
{
	std::vector<Span> solids;
	for (unsigned int i = 0; i < s.e->XFloor.ffloors.Size(); i++)
	{
		const F3DFloor *f = s.e->XFloor.ffloors[i];
		if ((f->flags & (FF_EXISTS | FF_SOLID)) == (FF_EXISTS | FF_SOLID))
			solids.push_back(Span{ Units(f->bottom.plane->ZatPoint(x, y)), Units(f->top.plane->ZatPoint(x, y)) });
	}
	return solids;
}

const Shape &ShapeOf(int sector)
{
	if (g_level.shapes.empty())
		g_level.shapes.resize(numsectors);
	std::unique_ptr<Shape> &shape = g_level.shapes[sector];
	if (shape)
		return *shape;
	const sector_t &s = sectors[sector];
	std::vector<Edge> edges;
	for (int i = 0; i < s.linecount; i++)
	{
		const line_t &l = *s.lines[i];
		// [Doruk-Aksoy] A front side has its sector on the right of the line's way, a back side on the right of the way back.
		const vertex_t *from = l.frontsector == &s ? l.v1 : l.v2;
		const vertex_t *to = l.frontsector == &s ? l.v2 : l.v1;
		edges.push_back(Edge{ int(from - vertexes), int(to - vertexes), Segment{ PointOf(from), PointOf(to) },
			SectorOf(l.frontsector == &s ? l.backsector : l.frontsector) });
	}
	shape.reset(new Shape(ComputeShape(sector, edges)));
	return *shape;
}

// [Doruk-Aksoy] A two-sided line's sectors one way as the map started, before any script or player moved them.
CrossingFacts CrossingOf(const line_t &l, const std::vector<bool> &moves, bool idsOpen, bool toBack)
{
	const sector_t &from = toBack ? *l.frontsector : *l.backsector;
	const sector_t &to = toBack ? *l.backsector : *l.frontsector;
	CrossingFacts facts;
	facts.blocks = (l.SavedFlags & (ML_BLOCKING | ML_BLOCK_PLAYERS | ML_BLOCKEVERYTHING)) != 0;
	facts.canUnblock = (idsOpen && tagManager.GetFirstLineID(&l) != 0) || l.health > 0;
	facts.moves = moves[from.sectornum] || moves[to.sectornum];
	const fixed_t xs[] = { l.v1->x, l.v1->x + l.dx / 2, l.v2->x }, ys[] = { l.v1->y, l.v1->y + l.dy / 2, l.v2->y };
	for (int i = 0; i < 3; i++)
	{
		facts.at.push_back(Heights{ Units(from.SavedFloorPlane.ZatPoint(xs[i], ys[i])), Units(from.SavedCeilingPlane.ZatPoint(xs[i], ys[i])),
			Units(to.SavedFloorPlane.ZatPoint(xs[i], ys[i])), Units(to.SavedCeilingPlane.ZatPoint(xs[i], ys[i])) });
	}
	return facts;
}

// [Doruk-Aksoy] The sectors a teleporter's destinations are in, by the map's own things, which every machine has.
std::vector<int> TeleportSectors(const Teleport &t)
{
	std::vector<int> found, untagged;
	if (t.lineId != 0)
	{
		const int line = P_FindFirstLineFromID(t.lineId);
		if (line >= 0)
			found.push_back(lines[line].frontsector->sectornum);
		return found;
	}
	for (const TeleportThing &thing : g_level.things)
	{
		const bool tagged = tagManager.SectorHasTag(thing.sector, t.tag);
		if (t.tid != 0 ? thing.tid == t.tid && (t.tag == 0 || tagged) : thing.isDest && tagged)
			found.push_back(thing.sector);
		else if (thing.tid == 0 && !tagManager.SectorHasTags(&sectors[thing.sector]))
			untagged.push_back(thing.sector);
	}
	// [Doruk-Aksoy] P_TranslateTeleportThings gives a Doom map's destinations in untagged sectors tid 1, which their map things don't have.
	return found.empty() && t.tid == 1 ? untagged : found;
}

void AddStarts(std::vector<int> &sectorsOf, const TArray<FPlayerStart> &starts)
{
	for (unsigned int i = 0; i < starts.Size(); i++)
		sectorsOf.push_back(P_PointInSector(starts[i].x, starts[i].y)->sectornum);
}

// [Doruk-Aksoy] Where this mode's players start, or every start the map has when it has none for the mode.
std::vector<int> StartSectors()
{
	std::vector<int> coop, versus;
	for (int i = 0; i < MAXPLAYERS; i++)
	{
		if (playerstarts[i].type != 0)
			coop.push_back(P_PointInSector(playerstarts[i].x, playerstarts[i].y)->sectornum);
	}
	AddStarts(versus, deathmatchstarts);
	for (unsigned int i = 0; i < teams.Size(); i++)
		AddStarts(versus, teams[i].TeamStarts);
	std::vector<int> &mode = deathmatch || teamgame ? versus : coop;
	return !mode.empty() ? mode : deathmatch || teamgame ? coop : versus;
}

void MarkTag(std::vector<bool> &moves, int tag)
{
	FSectorTagIterator it(tag);
	for (int s = it.Next(); s >= 0; s = it.Next())
		moves[s] = true;
}

// [Doruk-Aksoy] The sectors that may move: those a mover special names, or stands in front of, and any tagged one where the map's own scripts may do it.
std::vector<bool> MovingSectors()
{
	std::vector<bool> moves(numsectors);
	for (int i = 0; i < numsectors; i++)
		moves[i] = (g_level.hasScripts && tagManager.SectorHasTags(&sectors[i])) || sectors[i].e->XFloor.ffloors.Size() > 0;
	for (int i = 0; i < numlines; i++)
	{
		const line_t &l = lines[i];
		if (l.backsector != NULL && ComputeMovesBack(l.SavedSpecial, l.SavedArgs[0], (l.activation & SPAC_PlayerActivate) != 0))
			moves[l.backsector->sectornum] = true;
		if (l.SavedArgs[0] != 0 && ComputeIsMover(l.SavedSpecial))
			MarkTag(moves, l.SavedArgs[0]);
	}
	// [Doruk-Aksoy] Boss deaths move 666 and 667, and MAPINFO's special actions name their own.
	MarkTag(moves, 666);
	MarkTag(moves, 667);
	for (unsigned int i = 0; i < level.info->specialactions.Size(); i++)
	{
		const FSpecialAction &action = level.info->specialactions[i];
		if (action.Args[0] != 0 && ComputeIsMover(action.Action))
			MarkTag(moves, action.Args[0]);
	}
	return moves;
}

// [Doruk-Aksoy] Whether something on this map may open a blocking line by its ID.
bool LineIdsOpen()
{
	bool open = g_level.hasScripts;
	for (int i = 0; i < numlines && !open; i++)
		open = lines[i].SavedSpecial == Line_SetBlocking;
	return open;
}

const std::vector<PlayArea> &PlayAreas()
{
	if (!g_level.play.empty())
		return g_level.play;
	const std::vector<bool> moves = MovingSectors();
	const bool idsOpen = LineIdsOpen();
	std::vector<PlayEdge> edges;
	for (int i = 0; i < numlines; i++)
	{
		const line_t &l = lines[i];
		if (OfPolyobj(l) || l.frontsector == NULL)
			continue;
		const int front = l.frontsector->sectornum;
		if (l.backsector != NULL && l.backsector != l.frontsector)
		{
			edges.push_back(PlayEdge{ front, l.backsector->sectornum, ComputeStep(CrossingOf(l, moves, idsOpen, true)) });
			edges.push_back(PlayEdge{ l.backsector->sectornum, front, ComputeStep(CrossingOf(l, moves, idsOpen, false)) });
		}
		const Teleport t = ComputeTeleport(l.SavedSpecial, l.SavedArgs);
		if (!t.teleports || (l.activation & SPAC_PlayerActivate) == 0)
			continue;
		for (int to : TeleportSectors(t))
			edges.push_back(PlayEdge{ front, to, Step{ true, 0 } });
	}
	g_level.play = ComputePlayArea(numsectors, edges, StartSectors());
	return g_level.play;
}

// [Doruk-Aksoy] A line as a wall for something with no actor of its own; with `room`, its opening at (x, y) must take needBottom to needTop.
WallFacts FactsOf(const line_t *l, fixed_t x, fixed_t y, bool room, double needBottom, double needTop)
{
	WallFacts facts = {};
	facts.twoSided = l->backsector != NULL;
	facts.blocks = (l->flags & (ML_BLOCKING | ML_BLOCKEVERYTHING)) != 0;
	if (facts.twoSided && room)
	{
		FLineOpening open;
		P_LineOpening(open, NULL, l, x, y);
		facts.checkOpening = true;
		facts.openTop = Units(open.top);
		facts.openBottom = Units(open.bottom);
		facts.needBottom = needBottom;
		facts.needTop = needTop;
	}
	return facts;
}

// [Doruk-Aksoy] A line as a wall for an actor, at the line's point (x, y).
WallFacts FactsFor(AActor *actor, line_t *l, fixed_t x, fixed_t y)
{
	const bool missile = (actor->flags & MF_MISSILE) != 0;
	WallFacts facts = {};
	facts.twoSided = l->backsector != NULL;
	facts.blocks = missile ? (l->flags & (ML_BLOCKEVERYTHING | ML_BLOCKPROJECTILE)) != 0 : P_IsBlockedByLine(actor, l);
	if (facts.twoSided)
	{
		FLineOpening open;
		P_LineOpening(open, actor, l, x, y, actor->x, actor->y);
		facts.checkOpening = true;
		facts.openTop = Units(open.top);
		facts.openBottom = Units(open.bottom);
		facts.needBottom = Units(actor->z);
		facts.needTop = Units(actor->z) + Units(actor->height);
		// [Doruk-Aksoy] A walker steps up onto it, and then needs its height above the step.
		if (!missile && facts.openBottom > facts.needBottom && facts.openBottom <= facts.needBottom + Units(actor->MaxStepHeight))
		{
			facts.needTop += facts.openBottom - facts.needBottom;
			facts.needBottom = facts.openBottom;
		}
	}
	return facts;
}

// [Doruk-Aksoy] The nearest line `isWall` takes, searching ever wider boxes so a wall close by costs little; the lower index wins a tie.
template <class IsWall> int FindNearest(fixed_t x, fixed_t y, int32_t acsLongest, IsWall isWall)
{
	const Point from = { Units(x), Units(y) };
	const double longest = Units(acsLongest);
	if (longest <= 0)
		return -1;
	double radius = longest < 64 ? longest : 64;
	while (true)
	{
		int best = -1;
		double bestDistance = radius;
		FBlockLinesIterator it(FBoundingBox(x, y, FixedUnits(radius)));
		while (line_t *l = it.Next())
		{
			const Nearest near = ComputeNearestOnLine(SegmentOf(*l), from);
			const int index = int(l - lines);
			if (near.distance > bestDistance || (near.distance == bestDistance && best >= 0 && index > best))
				continue;
			if (!isWall(l, FixedUnits(near.at.x), FixedUnits(near.at.y)))
				continue;
			best = index;
			bestDistance = near.distance;
		}
		if (best >= 0 || radius >= longest)
			return best;
		radius = ComputeNextRadius(radius, longest);
	}
}

} // namespace

int ActorSector(const AActor *actor)
{
	return actor != NULL && actor->Sector != NULL ? actor->Sector->sectornum : -1;
}

int PointSector(int32_t x, int32_t y)
{
	return InsideMap(Fixed(x), Fixed(y)) ? P_PointInSector(Fixed(x), Fixed(y))->sectornum : -1;
}

int PointLocation(int32_t acsX, int32_t acsY, int32_t z)
{
	const fixed_t x = Fixed(acsX), y = Fixed(acsY);
	if (!InsideMap(x, y))
		return kPointVoid;
	const sector_t &s = *P_PointInSector(x, y);
	return ComputePointLocation(true, InsidePolyobj(x, y), Units(z), Units(s.floorplane.ZatPoint(x, y)), Units(s.ceilingplane.ZatPoint(x, y)),
		SolidFloors(s, x, y));
}

int32_t SectorPlaneZ(int sector, int plane, int32_t x, int32_t y)
{
	if (!ValidSector(sector) || plane < 0 || plane > 1)
		return 0;
	const secplane_t &p = plane == 0 ? sectors[sector].floorplane : sectors[sector].ceilingplane;
	return ComputeUnitsToAcs(Units(p.ZatPoint(Fixed(x), Fixed(y))));
}

int SectorLine(int sector, int i)
{
	return ValidSector(sector) && i >= 0 && i < sectors[sector].linecount ? int(sectors[sector].lines[i] - lines) : -1;
}

int SectorVertex(int sector, int i)
{
	if (!ValidSector(sector) || i < 0)
		return -1;
	const std::vector<int> &vertices = ShapeOf(sector).vertices;
	return size_t(i) < vertices.size() ? vertices[i] : -1;
}

int32_t VertexCoordinate(int vertex, bool y)
{
	Point wanted;
	if (g_places.at != NULL && g_places.at(vertex, wanted))
		return ComputeUnitsToAcs(y ? wanted.y : wanted.x);
	if (vertex < 0 || vertex >= numvertexes)
		return 0;
	return ComputeUnitsToAcs(Units(y ? vertexes[vertex].y : vertexes[vertex].x));
}

int NearestLine(int32_t x, int32_t y, int32_t longest, int kind, bool room, int32_t z, int32_t height)
{
	return FindNearest(Fixed(x), Fixed(y), longest, [&](const line_t *l, fixed_t nx, fixed_t ny) {
		return ComputeIsWall(kind, FactsOf(l, nx, ny, room, Units(z), Units(z) + Units(height)));
	});
}

int ActorNearestLine(AActor *actor, int32_t longest, int kind)
{
	if (actor == NULL)
		return -1;
	return FindNearest(actor->x, actor->y, longest, [&](line_t *l, fixed_t nx, fixed_t ny) { return ComputeIsWall(kind, FactsFor(actor, l, nx, ny)); });
}

bool LineStops(AActor *actor, int line)
{
	if (!ValidLine(line))
		return false;
	const Nearest near = ComputeNearestOnLine(SegmentOf(lines[line]), Point{ Units(actor->x), Units(actor->y) });
	return ComputeIsWall(kWallBlocking, FactsFor(actor, &lines[line], FixedUnits(near.at.x), FixedUnits(near.at.y)));
}

int32_t LineFromPoint(int line, int32_t x, int32_t y, int prop)
{
	if (!ValidLine(line))
		return 0;
	const Segment l = SegmentOf(lines[line]);
	const Point from = { Units(x), Units(y) };
	const Nearest near = ComputeNearestOnLine(l, from);
	const int32_t values[kNearPropCount] = { ComputeUnitsToAcs(near.distance), ComputeUnitsToAcs(near.at.x), ComputeUnitsToAcs(near.at.y),
		ComputeLineSide(l, from) };
	return acstraces::ComputeInfoProp(values, kNearPropCount, prop);
}

bool SectorInPlay(int sector, int32_t climb)
{
	return ValidSector(sector) && ComputeInPlay(PlayAreas()[sector], Units(climb));
}

int LevelCount(int kind)
{
	const int placed = g_places.count != NULL ? g_places.count() : -1;
	const int32_t counts[kCountKinds] = { numsectors, numlines, placed < 0 ? numvertexes : placed };
	return acstraces::ComputeInfoProp(counts, kCountKinds, kind);
}

int TaggedSector(int tag, int i)
{
	FSectorTagIterator it(tag);
	int sector = i < 0 ? -1 : it.Next();
	for (; i > 0 && sector >= 0; i--)
		sector = it.Next();
	return sector;
}

int LineWithId(int id, int i)
{
	FLineIdIterator it(id);
	int line = i < 0 ? -1 : it.Next();
	for (; i > 0 && line >= 0; i--)
		line = it.Next();
	return line;
}

bool PointFits(int32_t acsX, int32_t acsY, int32_t acsZ, int32_t acsRadius, int32_t acsHeight)
{
	const fixed_t x = Fixed(acsX), y = Fixed(acsY);
	const double z = Units(acsZ), height = Units(acsHeight), radius = Units(acsRadius);
	if (radius < 0 || height < 0 || !InsideMap(x, y) || InsidePolyobj(x, y))
		return false;
	const sector_t &s = *P_PointInSector(x, y);
	if (!ComputeRoomFits(z, height, Units(s.floorplane.ZatPoint(x, y)), Units(s.ceilingplane.ZatPoint(x, y)), SolidFloors(s, x, y)))
		return false;
	const Point middle = { Units(x), Units(y) };
	FBlockLinesIterator it(FBoundingBox(x, y, Fixed(acsRadius)));
	while (const line_t *l = it.Next())
	{
		if (!ComputeCrossesBox(SegmentOf(*l), middle, radius))
			continue;
		const Nearest near = ComputeNearestOnLine(SegmentOf(*l), middle);
		const fixed_t nx = FixedUnits(near.at.x), ny = FixedUnits(near.at.y);
		if (ComputeIsWall(kWallBlocking, FactsOf(l, nx, ny, true, z, z + height)))
			return false;
		for (const sector_t *side : { l->frontsector, l->backsector })
		{
			if (!ComputeRoomFits(z, height, Units(side->floorplane.ZatPoint(nx, ny)), Units(side->ceilingplane.ZatPoint(nx, ny)), SolidFloors(*side, nx, ny)))
				return false;
		}
	}
	return true;
}

bool FindSpot(int sector, int32_t radius, int32_t height)
{
	if (!ValidSector(sector))
		return false;
	for (int i = 0; i < kSpotTries; i++)
	{
		const double u = pr_spot.GenRand_Real1(), v = pr_spot.GenRand_Real1();
		const Point at = ComputePickedPoint(ShapeOf(sector), u, v);
		const int32_t x = ComputeUnitsToAcs(at.x), y = ComputeUnitsToAcs(at.y);
		if (P_PointInSector(Fixed(x), Fixed(y))->sectornum != sector)
			continue;
		const int32_t z = SectorPlaneZ(sector, 0, x, y);
		if (!PointFits(x, y, z, radius, height))
			continue;
		g_level.spot = Point{ Units(x), Units(y) };
		g_level.spotZ = Units(z);
		return true;
	}
	return false;
}

int32_t SpotCoordinate(int axis)
{
	return ComputeUnitsToAcs(axis == 0 ? g_level.spot.x : axis == 1 ? g_level.spot.y : g_level.spotZ);
}

int SectorNeighbour(int sector, int i)
{
	if (!ValidSector(sector) || i < 0)
		return -1;
	const std::vector<int> &next = ShapeOf(sector).neighbours;
	return size_t(i) < next.size() ? next[i] : -1;
}

int FindLines(int32_t acsX, int32_t acsY, int32_t radius, int kind)
{
	g_level.found.clear();
	if (radius <= 0)
		return 0;
	const fixed_t x = Fixed(acsX), y = Fixed(acsY);
	const Point from = { Units(x), Units(y) };
	FBlockLinesIterator it(FBoundingBox(x, y, Fixed(radius)));
	while (const line_t *l = it.Next())
	{
		const Nearest near = ComputeNearestOnLine(SegmentOf(*l), from);
		if (near.distance <= Units(radius) && ComputeIsWall(kind, FactsOf(l, x, y, false, 0, 0)))
			g_level.found.push_back(Found{ int(l - lines), near.distance });
	}
	ComputeSortFound(g_level.found);
	return int(g_level.found.size());
}

int FoundLine(int i)
{
	return i >= 0 && size_t(i) < g_level.found.size() ? g_level.found[i].line : -1;
}

int32_t SectorProp(int sector, int prop)
{
	const sector_t &s = sectors[sector];
	switch (prop)
	{
	case acstraces::kSiLineCount:	return s.linecount;
	case acstraces::kSiVertexCount:	return int32_t(ShapeOf(sector).vertices.size());
	case acstraces::kSiCentreX:		return ComputeUnitsToAcs(Units(s.soundorg[0]));
	case acstraces::kSiCentreY:		return ComputeUnitsToAcs(Units(s.soundorg[1]));
	case acstraces::kSiMinX:		return ComputeUnitsToAcs(ShapeOf(sector).minX);
	case acstraces::kSiMinY:		return ComputeUnitsToAcs(ShapeOf(sector).minY);
	case acstraces::kSiMaxX:		return ComputeUnitsToAcs(ShapeOf(sector).maxX);
	case acstraces::kSiMaxY:		return ComputeUnitsToAcs(ShapeOf(sector).maxY);
	case acstraces::kSiArea:		return ComputeWholeToAcs(ShapeOf(sector).area);
	case acstraces::kSiInPlay:		return PlayAreas()[sector].state;
	case acstraces::kSiClimb:		return PlayAreas()[sector].state == kPlayReached ? ComputeUnitsToAcs(PlayAreas()[sector].climb) : -65536;
	default:						return 0;
	}
}

int32_t LineProp(int line, int prop)
{
	const line_t &l = lines[line];
	const Segment s = SegmentOf(l);
	switch (prop)
	{
	case acstraces::kLiV1:		return int32_t(l.v1 - vertexes);
	case acstraces::kLiV2:		return int32_t(l.v2 - vertexes);
	case acstraces::kLiLength:	return ComputeUnitsToAcs(ComputeNearestOnLine(Segment{ s.a, s.a }, s.b).distance);
	case acstraces::kLiAngle:	return ComputeHeading(s);
	default:					return 0;
	}
}

void RememberLevel(const TArray<FMapThing> &things, bool hasScripts)
{
	const PClass *dest = PClass::FindClass(NAME_TeleportDest);
	g_level.hasScripts = hasScripts;
	for (unsigned int i = 0; i < things.Size(); i++)
	{
		const FMapThing &thing = things[i];
		const bool isDest = thing.info != NULL && thing.info->Type != NULL && thing.info->Type->IsDescendantOf(dest);
		if (isDest || thing.thingid != 0)
			g_level.things.push_back(TeleportThing{ thing.thingid, int(P_PointInSector(thing.x, thing.y)->sectornum), isDest });
	}
}

void ForgetLevel()
{
	g_level = LevelCache();
}

void TakeVerticesFrom(const VertexPlaces &places)
{
	g_places = places;
}

void SectorsChanged(const std::vector<int> &changed)
{
	for (int s : changed)
	{
		if (s < int(g_level.shapes.size()))
			g_level.shapes[s].reset();
	}
}

void GeometryChanged()
{
	g_level.shapes.clear();
	g_level.play.clear();
}

}} // namespace zx::levelgeometry
