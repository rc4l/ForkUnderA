// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_LEVELEDIT_COMPUTE_H
#define ZX_LEVELEDIT_COMPUTE_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <vector>

#include "features/level-edit/computation/digdepth_compute.h"
#include "features/level-edit/computation/linegrid_compute.h"
#include "features/level-geometry/computation/geometry_compute.h"

namespace zx { namespace leveledit {

using levelgeometry::Point;
using levelgeometry::Segment;

// [Doruk-Aksoy] The ACS functions' numbers, compiled into mods, so they never move.
enum Function
{
	kMoveVertex = 24193,
	kMoveLine,
	kMoveSector,
	kRotateSector,
	kSplitLine,
	kAddSector,
	kResetVertex,
	kVertexLine,
	kRemoveVertex,
	kRemoveSector,
	kAddFloor,
	kRemoveFloor,
	kDigSector,
	kDigRough,
};

// [Doruk-Aksoy] How near two lines count as touching, and the shortest a line may get, in map units.
const double kTouch = 1.0 / 32;
const double kShortestLine = 1;

// [Doruk-Aksoy] How far out a sector may be added, inside what the game's coordinates hold.
const double kFarthest = 32000;

// [Doruk-Aksoy] A line of the model by its vertices and sectors, -1 for no sector; a polyobject's is `loose`, bounds nothing and never moves here.
struct ModelLine
{
	int v1, v2;
	int front, back;
	bool loose;
	int like = -1;       // [Doruk-Aksoy] the map's own line an added one was split from, -1 for that itself and for a new sector's walls
	bool rest = false;   // [Doruk-Aksoy] whether it is what a split left past its first vertex, which can go again
	bool gone = false;   // [Doruk-Aksoy] whether it was removed, so its place is one for the next line added
};

// [Doruk-Aksoy] A sector scripts added: the map's own sector it lies in, through any other added ones.
struct ModelSector
{
	int like;              // [Doruk-Aksoy] or, for one in the void, the sector of the nearest wall
	int tag;
	bool gone;
	bool outside = false;  // [Doruk-Aksoy] whether it lies in the void, its walls one-sided
};

// [Doruk-Aksoy] A 3D floor: what `control` has between its floor and ceiling, shown in `sector`.
struct ModelFloor
{
	int sector, control;
	int flags, alpha;
	int master;            // [Doruk-Aksoy] the line whose front its sides look like
	bool loaded = false;   // [Doruk-Aksoy] whether the map came with it
	bool gone = false;     // [Doruk-Aksoy] only of one the map came with, which a save has to name
};

// [Doruk-Aksoy] A 3D floor that goes with the sectors that moved, and whether nothing else shows its control sector.
struct FollowingFloor
{
	int sector, control;
	bool sole;
};

// [Doruk-Aksoy] Where one vertex goes.
struct Placed
{
	int vertex;
	Point to;
};

// [Doruk-Aksoy] A move and a turn round a point, in map units and radians, counterclockwise.
struct Motion
{
	double dx, dy, angle;
	Point centre;
};
Point ComputeMoved(const Point &at, const Motion &m);

// [Doruk-Aksoy] One motion after another as a single one round the map's origin, and the one that undoes a motion.
Motion ComputeJoined(const Motion &first, const Motion &then);
Motion ComputeUndone(const Motion &m);

// [Doruk-Aksoy] Map units rounded to what a fixed_t holds, so the model and the map never part.
double ComputeSnapped(double units);
Point ComputeSnapped(const Point &at);

// [Doruk-Aksoy] Whether two lines cross, touch or lie on each other anywhere but at an end they share.
bool ComputeLinesClash(const Segment &a, const Segment &b);

// [Doruk-Aksoy] Whether a point lies strictly inside a convex outline given counterclockwise.
bool ComputeInConvex(const Point &at, const std::vector<Point> &outline);

// [Doruk-Aksoy] Whether a point lies in what a line swept on its way, its two places left out.
bool ComputeSwept(const Point &at, const Segment &was, const Segment &now);

// [Doruk-Aksoy] A sector that was dug: the one whose ground it went into, its place in the order pits were begun, and its digs.
struct Pit
{
	int ground, order;
	DigRecord digs;
};

// [Doruk-Aksoy] One change to the map's structure, for the engine's own arrays to take over.
struct Change
{
	enum Kind { kSplit, kSector, kJoin, kRemove, kFloor, kDropFloor, kDig };
	int kind;
	int line;                    // [Doruk-Aksoy] the line split or whole again, or the parent sector's line whose textures the new walls take
	int parent;                  // [Doruk-Aksoy] the sector a new one lies in, -1 for the void
	int sector;                  // [Doruk-Aksoy] the new or removed sector
	int tag;
	double before, after;        // [Doruk-Aksoy] a split line's length each side of the split
	std::vector<int> lines;      // [Doruk-Aksoy] the lines that came or went
	std::vector<int> vertices;   // [Doruk-Aksoy] and the vertices
	ModelFloor floor;            // [Doruk-Aksoy] the 3D floor that came or went

	// [Doruk-Aksoy] A dig's: what each of `lines` has on its sides now, whether it is new, and whether it went; the sectors made as another is, those that went, and how far under `parent` the floor of each is.
	struct Sides
	{
		int line, front, back;
		bool made, gone;
	};
	struct Made
	{
		int sector, look, tag;
	};
	struct Depth
	{
		int sector;
		double depth;
	};
	std::vector<Sides> sides;
	std::vector<Made> made;
	std::vector<int> dropped;
	std::vector<Depth> depths;
};

// [Doruk-Aksoy] The vertices the changes from one on put on the map.
std::vector<int> ComputeMadeVertices(const std::vector<Change> &changes, size_t from);

struct Blast;
struct DigPlan;

// [Doruk-Aksoy] The map as scripts want it: every edit is checked against this and made here first, and the engine takes it over between tics.
class MapModel
{
public:
	std::vector<Point> vertices;
	std::vector<ModelLine> lines;
	int sectorCount = 0;
	std::vector<ModelSector> added;   // [Doruk-Aksoy] the sectors past the map's own
	std::vector<ModelFloor> floors;   // [Doruk-Aksoy] the map's own first, in no order the engine keeps
	std::map<int, Pit> pits;          // [Doruk-Aksoy] the sectors that were dug, by their index
	int digs = 0;                     // [Doruk-Aksoy] how many digs there were, each pit's place in their order
	std::vector<Change> changes;      // [Doruk-Aksoy] those since the last Settle, in the order made

	// [Doruk-Aksoy] Everything there is now is the map's own.
	void Loaded();
	int LoadedVertices() const { return m_loadedVertices; }
	int LoadedLines() const { return m_loadedLines; }
	int LoadedSectors() const { return m_loadedSectors; }

	// [Doruk-Aksoy] Whether the slots kept free can take this many more lines, each with a vertex, and sectors.
	bool HasRoom(int moreLines, int moreSectors) const;

	// [Doruk-Aksoy] Whether there is such a line, one that bounds sectors.
	bool Live(int line) const;

	Segment SegmentOf(int line) const;

	// [Doruk-Aksoy] Whether some line that bounds a sector ends at the vertex.
	bool Movable(int vertex) const;

	// [Doruk-Aksoy] The i-th line that ends at a vertex, -1 past the last.
	int VertexLine(int vertex, int i) const;

	// [Doruk-Aksoy] Every vertex of a sector's walls, each once.
	std::vector<int> SectorVertices(int sector) const;

	// [Doruk-Aksoy] The sector and every one that lies inside it, however deep, by the lines between them.
	std::vector<int> SectorsWithin(int sector) const;

	// [Doruk-Aksoy] The sectors across the walls of these that are not among them, each once.
	std::vector<int> SectorsRound(const std::vector<int> &group) const;

	// [Doruk-Aksoy] The 3D floors that go with these sectors: one that carries on past them, as water they stand in does, stays where it is.
	std::vector<FollowingFloor> FloorsFollowing(const std::vector<int> &group) const;

	// [Doruk-Aksoy] A sector across one of this one's lines that shows the same 3D floor, or -1.
	int FloorBeside(int sector, int control) const;

	// [Doruk-Aksoy] Whether the vertices may go there: no line gets too short, newly crosses or touches another, or sweeps past a vertex or line that stays.
	bool Fits(const std::vector<Placed> &moves) const;
	bool Move(const std::vector<Placed> &moves);

	// [Doruk-Aksoy] Moves sectors with all inside them as one, given in order; how they stand to each other is kept however often they move, so only their outer walls are checked. The vertices moved, none where they don't fit.
	std::vector<int> MoveWhole(const std::vector<int> &sectors, const Motion &motion);

	// [Doruk-Aksoy] Puts a vertex on a line at a fraction of its length, the rest becoming a new line; the vertex, or -1 when either part would be too short.
	int Split(int line, double fraction);
	int SplitAt(int line, const Point &at);

	// [Doruk-Aksoy] The sector at a point by the nearest line east of it, -1 in the void, and that line.
	int SectorAt(const Point &at, int *line = nullptr) const;
	// [Doruk-Aksoy] The wall least far from a point of those wanted, -1 for none.
	int NearestLine(const Point &at, const std::function<bool(int)> &wanted = nullptr) const;

	// [Doruk-Aksoy] A new sector with these corners, counterclockwise, inside the one sector round them, whose 3D floors it has too, or in the void; -1 when they meet a line or hold a vertex.
	int AddSector(const std::vector<Point> &corners, int tag);

	// [Doruk-Aksoy] Digs a blast into the ground by its flags, `depth` deep and at most `most` unless that is 0; the sector under its middle after, or -1 when something is in the way.
	int Dig(const Blast &blast, double depth, double most);
	// [Doruk-Aksoy] The same with the lumps its roughness names.
	int DigRough(const Blast &blast, double depth, double most);

	// [Doruk-Aksoy] Takes away a vertex a split made, its two lines becoming one straight one again; false when it is not one or that line wouldn't fit.
	bool RemoveVertex(int vertex);

	// [Doruk-Aksoy] Takes away an added sector and its walls, what it covered becoming the sector's round it; false while another lies in it.
	bool RemoveSector(int sector);

	// [Doruk-Aksoy] Shows what one sector has between its floor and ceiling as a 3D floor in another; false when either is not there, they are one, or it shows there already.
	bool AddFloor(int sector, int control, int flags, int alpha);
	bool RemoveFloor(int sector, int control);

	// [Doruk-Aksoy] The map took over every change, so what is gone from it leaves its place to what comes next.
	void Settle();

	// [Doruk-Aksoy] Every line of a vertex or a sector, polyobjects' left out.
	const std::vector<int> &LinesAtVertex(int vertex) const;
	const std::vector<int> &LinesOfSector(int sector) const;

	// [Doruk-Aksoy] Every line bounding a sector that may meet a box.
	std::vector<int> LinesNear(const Box &box) const;

	// [Doruk-Aksoy] Files every line anew, for whoever wrote the arrays itself; the first question after they grew does it too.
	void Refile() const;

private:
	template <class Moved, class After>
	bool LineFits(int line, const Moved &moved, const After &after, double farthest) const;
	bool Fits(const std::vector<Placed> &moves, const std::vector<int> &movers) const;
	std::vector<int> LinesOf(const std::vector<Placed> &moves) const;
	void Put(const std::vector<Placed> &moves, const std::vector<int> &movers);
	void File(int line) const;
	void Unfile(int line) const;
	void FileOnce() const;
	bool HasSector(int sector) const;
	int FloorAt(int sector, int control) const;
	void DropFloor(int at);
	int TakeVertex(const Point &at);
	int TakeLine(const ModelLine &line);
	int TakeSector(const ModelSector &sector);
	void CopyFloors(int from, int to);
	void DropFloors(int sector);
	void Fill(int pit, const std::vector<int> &walls);
	std::map<int, int> Reshape(const DigPlan &plan, int tag);

	mutable LineGrid m_grid;
	mutable std::vector<std::vector<int>> m_vertexLines, m_sectorLines;
	mutable size_t m_filedLines = 0;
	std::vector<Point> m_exact;   // [Doruk-Aksoy] where a whole move really took each vertex, which what it is at is rounded from
	int m_loadedVertices = 0, m_loadedLines = 0, m_loadedSectors = 0;
	std::vector<int> m_freeVertices, m_freeLines, m_freeSectors;   // [Doruk-Aksoy] the lowest last
	mutable std::vector<int> m_slot;   // [Doruk-Aksoy] each vertex's place among the moves being checked, -1 between checks
};

// [Doruk-Aksoy] Whether an index is one of `count` things.
bool ComputeIndexes(int index, int count);
// [Doruk-Aksoy] Whether every number in a model read from a save names something it has, so nothing made from it writes outside the map's arrays.
bool ComputeSavedSound(const MapModel &m);

// [Doruk-Aksoy] The corners of a regular polygon, counterclockwise from `angle` radians.
std::vector<Point> ComputePolygon(const Point &centre, double radius, int corners, double angle);

// [Doruk-Aksoy] A flat's offsets in texels and its angle in radians, as the renderers place it.
struct FlatPlace
{
	double x, y, angle;
};
// [Doruk-Aksoy] The placement that keeps a flat's picture still on a sector that moved.
FlatPlace ComputeFollowedFlat(const FlatPlace &flat, const Motion &m);

// [Doruk-Aksoy] All that makes a flat look as it does but for its light, in the engine's own units: its picture, plane, offsets, angle and scale.
typedef std::array<int64_t, 10> FlatLook;
// [Doruk-Aksoy] Whether a flat only goes on with those round it, so it stays when the sector moves, as the ground under a 3D floor does.
bool ComputeGoesOn(const FlatLook &flat, const std::vector<FlatLook> &around);

// [Doruk-Aksoy] What of a plane a*x + b*y + c*z + d = 0 a move and a turn of the map under it change.
struct Slope
{
	double a, b, d;
};
// [Doruk-Aksoy] In what a fixed_t holds, and to that exactly as high at `at`, a point now, as where that came from.
Slope ComputeFollowedSlope(const Slope &slope, const Motion &m, const Point &at);

// [Doruk-Aksoy] Where an actor a wall moved into may be put, best first: on along the push, then ever further round it.
std::vector<Point> ComputePushSpots(const Point &at, const Point &push, double radius);

// [Doruk-Aksoy] Places all round one, ever further from it, up to half an actor's width off.
std::vector<Point> ComputeNudges(const Point &at);

// [Doruk-Aksoy] Whether a compiled script calls one of the built-in functions from first to last by `pcode`, in either form ACS is compiled to; now and then it says so of one that doesn't.
bool ComputeCallsAny(const unsigned char *data, size_t size, int pcode, int first, int last);

// [Doruk-Aksoy] For each vertex the node builder made, the map's own it stands for or -1 for one that splits a wall, from its table of old to new.
std::vector<int> ComputeOwnVertices(const int *oldToNew, int oldCount, int newCount);

}} // namespace zx::leveledit

#endif
