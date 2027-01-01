// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_GEOMETRY_COMPUTE_H
#define ZX_GEOMETRY_COMPUTE_H

#include <cstddef>
#include <cstdint>
#include <vector>

namespace zx { namespace levelgeometry {

// [Doruk-Aksoy] The ACS functions' numbers, compiled into mods, so they never move.
enum Function
{
	kActorSector = 24170,
	kPointSector,
	kPointLocation,
	kSectorPlaneZ,
	kSectorLine,
	kSectorVertex,
	kVertexX,
	kVertexY,
	kNearestLine,
	kActorNearestLine,
	kLineFromPoint,
	kSectorInPlay,
	kLevelCount,
	kTaggedSector,
	kLineWithId,
	kPointFits,
	kFindSpot,
	kSpotX,
	kSpotY,
	kSpotZ,
	kSectorNeighbour,
	kFindLines,
	kFoundLine,
};

// [Doruk-Aksoy] What fua_PointLocation answers, FUA_POINT_ in ACS.
enum Location
{
	kPointVoid,
	kPointOpen,
	kPointBelowFloor,
	kPointAboveCeiling,
	kPointIn3DFloor,
	kPointInPolyobj,
};

// [Doruk-Aksoy] The lines fua_NearestLine takes for walls, FUA_WALL_ in ACS.
enum WallKind
{
	kWallBlocking,
	kWallOneSided,
	kWallAny,
};

// [Doruk-Aksoy] What fua_LineFromPoint reads, FUA_NEAR_ in ACS.
enum NearProp
{
	kNearDistance,
	kNearX,
	kNearY,
	kNearSide,
	kNearPropCount,
};

// [Doruk-Aksoy] What fua_LevelCount counts, FUA_COUNT_ in ACS.
enum CountKind
{
	kCountSectors,
	kCountLines,
	kCountVertices,
	kCountKinds,
};

// [Doruk-Aksoy] A map point or line in map units; a fixed_t's 16.16 bits fit a double exactly.
struct Point
{
	double x, y;
};

struct Segment
{
	Point a, b;
};

// [Doruk-Aksoy] Whether a point has a sector round it: the nearest line due east of it, and whether that line's side facing the point belongs to a sector.
class EastRay
{
public:
	explicit EastRay(const Point &from);

	// [Doruk-Aksoy] One line of the map and whether its front and back have a sector; a line both of whose sides are the same sector is left out by the caller.
	void Add(const Segment &line, bool frontOpen, bool backOpen);

	// [Doruk-Aksoy] Whether lines starting east of `x` can no longer change the answer.
	bool DecidedBefore(double x) const;
	bool Inside() const;

private:
	Point from;
	bool onLine, onOpen;
	bool crossed, open;
	double crossX, crossSlope;
};

// [Doruk-Aksoy] Whether a point is within closed loops of lines, by how many of them a ray east crosses.
bool ComputeInsideLoops(const std::vector<Segment> &lines, const Point &at);

// [Doruk-Aksoy] The point of a line nearest to a point, and how far it is.
struct Nearest
{
	Point at;
	double distance;
};
Nearest ComputeNearestOnLine(const Segment &line, const Point &to);

// [Doruk-Aksoy] 0 for the line's front or on it, 1 for its back, as every line side in ACS.
int ComputeLineSide(const Segment &line, const Point &at);

// [Doruk-Aksoy] What decides whether a line is a wall: its opening is read only when the asker gave the room it needs.
struct WallFacts
{
	bool twoSided;
	bool blocks;
	bool checkOpening;
	double openTop, openBottom;
	double needBottom, needTop;
};
bool ComputeIsWall(int kind, const WallFacts &facts);

// [Doruk-Aksoy] The next radius a nearest-line search tries: four times the last, up to the longest asked for.
double ComputeNextRadius(double radius, double longest);

// [Doruk-Aksoy] A solid 3D floor's bottom and top at a point.
struct Span
{
	double bottom, top;
};
int ComputePointLocation(bool inside, bool inPolyobj, double z, double floor, double ceiling, const std::vector<Span> &solids);

// [Doruk-Aksoy] One of a sector's lines by its vertices, walked with the sector on its right; `other` the sector across it, -1 for none and its own when the line has it on both sides.
struct Edge
{
	int from, to;
	Segment line;
	int other;
};

// [Doruk-Aksoy] A sector's vertices, each once in the order a walk along its walls meets them, the sectors next to it each once, its bounds and its area in square map units.
struct Shape
{
	std::vector<int> vertices;
	std::vector<int> neighbours;
	double minX, minY, maxX, maxY;
	double area;
};
Shape ComputeShape(int sector, const std::vector<Edge> &edges);

// [Doruk-Aksoy] Whether a line passes through the inside of an actor's box, where touching an edge or a corner is not passing.
bool ComputeCrossesBox(const Segment &line, const Point &middle, double radius);

// [Doruk-Aksoy] Whether z to z + height is clear of the floor, the ceiling and every solid 3D floor.
bool ComputeRoomFits(double z, double height, double floor, double ceiling, const std::vector<Span> &solids);

// [Doruk-Aksoy] A line a search found, and those in the order fua_FoundLine gives them: nearest first, the lower index on a tie.
struct Found
{
	int line;
	double distance;
};
void ComputeSortFound(std::vector<Found> &found);

// [Doruk-Aksoy] The place in a sector's bounds two numbers from 0 to 1 pick.
Point ComputePickedPoint(const Shape &shape, double u, double v);

// [Doruk-Aksoy] Map units as ACS fixed point, held at its ends.
int32_t ComputeUnitsToAcs(double units);

// [Doruk-Aksoy] A whole number as an ACS int, held at its ends.
int32_t ComputeWholeToAcs(double value);

// [Doruk-Aksoy] A line's heading as ACS holds angles, 0 east and 0.25 north.
int32_t ComputeHeading(const Segment &line);

}} // namespace zx::levelgeometry

#endif
