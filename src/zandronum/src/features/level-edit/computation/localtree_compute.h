// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The level's BSP tree by index, which rebuilds only the parts of itself that lines which moved touch.

#ifndef ZX_LOCALTREE_COMPUTE_H
#define ZX_LOCALTREE_COMPUTE_H

#include <cstddef>
#include <map>
#include <unordered_map>
#include <utility>
#include <vector>

#include "features/level-edit/computation/leveledit_compute.h"
#include "features/level-edit/computation/linegrid_compute.h"
#include "features/level-patch/levelpatch.h"

namespace zx { namespace leveledit {

// [Doruk-Aksoy] A subtree of at most this many segs is rebuilt whole, so the splits an edit leaves behind never pile up.
const int kCellSegs = 96;

// [Doruk-Aksoy] How far off a partition a point still counts as on it, and how near two points are one vertex, in map units; a sliver between the two folds away (Fold).
const double kOnPartition = 1.0 / 1024;
const double kOneVertex = 1.0 / 256;

struct TreeVertex
{
	Point at;
	int uses;     // [Doruk-Aksoy] segs that start here
	bool own;     // [Doruk-Aksoy] the map's own rather than one a partition made, so never given away
};

// [Doruk-Aksoy] A subsector's edge with the subsector on its right: a side of a line, or a miniseg with line -1.
struct TreeSeg
{
	int v1, v2;
	int line, side;
	int partner;
	int leaf;
};

struct TreeLeaf
{
	int first, count;
	int room;     // [Doruk-Aksoy] segs its run can hold
	int sector;
	int up;       // [Doruk-Aksoy] the node above it times two, plus which child it is; -1 while spare
};

struct TreeNode
{
	double x, y, dx, dy;
	int child[2]; // [Doruk-Aksoy] a node, or ~ a leaf; the first is on the partition's right
	int up;       // [Doruk-Aksoy] as a leaf's, -1 for the root or a spare one
	int segs;     // [Doruk-Aksoy] how many are under it
	Box box[2];   // [Doruk-Aksoy] left past right while a child has no segs
	int line = -1; // [Doruk-Aksoy] whose line the partition is, -1 when none is known
};

// [Doruk-Aksoy] A line that moved or was made, and where it was before.
struct TreeMove
{
	int line;
	Segment was;
	bool made = false;           // [Doruk-Aksoy] whether it is new, so it enclosed nothing before
	bool gone = false;           // [Doruk-Aksoy] whether it was removed, so it encloses nothing now
	std::vector<Point> over = {};     // [Doruk-Aksoy] what else changed its sector beside it, such as a corner of a new one the line is a wall of
	int front = -1, back = -1;   // [Doruk-Aksoy] the sectors it bounded before
};

// [Doruk-Aksoy] A line's vertices and sectors as the map last took it over, `live` when it bounded sectors then.
struct TakenLine
{
	int v1, v2;
	bool live;
	int front, back;
};
std::vector<TakenLine> ComputeTakenLines(const MapModel &model);

// [Doruk-Aksoy] Each line that the model's changes and the vertices touched since made other than the map has it; `taken` is where that has each vertex, or where a new one was put.
std::vector<TreeMove> ComputeTreeMoves(const MapModel &model, const std::vector<Point> &taken, const std::vector<TakenLine> &takenLines, const std::vector<int> &touched);

// [Doruk-Aksoy] What a rebuild changed, each index once, what it left spare among them; the parts in the order they were made.
struct TreeChange
{
	std::vector<int> nodes, leaves, segs, vertices;
	std::vector<TreePart> parts;
	std::vector<TreeCore> cores;
	int cells = 0;
	int tries = 0;
	int unpaired = 0;        // [Doruk-Aksoy] edges left with nothing across them that should have something
	int misplaced = 0;       // [Doruk-Aksoy] sectors whose leaves grew by something other than what their lines did
	bool Sound() const { return unpaired == 0 && misplaced == 0; }
};

class LocalTree
{
public:
	std::vector<TreeVertex> vertices;
	std::vector<TreeSeg> segs;
	std::vector<TreeLeaf> leaves;
	std::vector<TreeNode> nodes;
	int root = -1;

	// [Doruk-Aksoy] Works out from the tree which entries are spare, what is under each node and which vertices are used; the root is a node.
	void Adopt();

	// [Doruk-Aksoy] Names the line each partition of a tree somebody else made lies along, while every line is where it was then: the one with a seg from where it starts.
	void NamePartitions();

	// [Doruk-Aksoy] Rebuilds what the moves touch from the lines as they stand; false when no room is left, and the tree is lost then, as it is when the change is not sound.
	// [Doruk-Aksoy] Each of `groups` is all the sectors something moved whole, whose insides are parted once and then only put where they went.
	bool Rebuild(const MapModel &model, const std::vector<TreeMove> &moves, TreeChange &change, const std::vector<std::vector<int>> &groups = {});

	// [Doruk-Aksoy] The leaf a point walks to.
	int LeafAt(const Point &at) const;

	int SpareSegs() const;

private:
	// [Doruk-Aksoy] A corner of a convex outline that runs clockwise, and the partition the edge from it lies on, -1 for none.
	struct Corner { Point at; int tag; };
	typedef std::vector<Corner> Outline;
	struct Piece { Point a, b; int line, side; };
	struct Edge { int a, b; int line, side; int tag; int old, oldPartner; bool open; int mateWork, mateEdge; };
	struct Work { int leaf; int sector; int up; bool made; std::vector<Edge> edges; };
	struct Cell { int up, child, segs; Outline outline; std::vector<int> nodes, leaves, cores; };
	struct Ray;
	// [Doruk-Aksoy] How the plane is parted for a group of sectors as they stood when that was worked out: a leaf holds its lines, or is outside the group.
	struct Ways { Segment ray; int line; int child[2]; int core; };
	struct Held { bool inside; std::vector<int> lines; };
	// [Doruk-Aksoy] A part of a shape with nothing outside it in it, whose subtree is kept from one rebuild to the next and only put where the shape went.
	struct Core
	{
		int way;
		std::vector<Point> corners;           // [Doruk-Aksoy] where the ways to it cut it out, as the shape stood then
		int serial = 0;                       // [Doruk-Aksoy] names its entries in m_coreNode, m_coreLeaf and m_homeCore, 0 while it has no subtree
		std::vector<int> nodes = {}, ways = {}, leaves = {};   // [Doruk-Aksoy] parents first, and which way each node is
	};
	// [Doruk-Aksoy] A core that this rebuild may put back: the segs with something else across them, and what came of it.
	struct Kept { int shape, core, cell; std::vector<int> open; bool placed; };
	// [Doruk-Aksoy] Where a motion takes a point, and back.
	struct Placing
	{
		Motion at;
		double cosine, sine;
		explicit Placing(const Motion &motion);
		Point operator()(const Point &p) const;
		Point Back(const Point &p) const;
	};
	struct Shape
	{
		std::vector<int> sectors, lines, corners;
		std::vector<Point> home;      // [Doruk-Aksoy] where each corner was then
		std::vector<Ways> nodes;
		std::vector<Held> leaves;
		std::vector<Core> cores;
		int root;
		int far[2];                   // [Doruk-Aksoy] two corners far from each other, which say how it moved
		Motion at;
		bool turned;                  // [Doruk-Aksoy] whether it turned this time
		std::vector<Point> hull;      // [Doruk-Aksoy] round all it was and is this time
		std::vector<Point> now;       // [Doruk-Aksoy] round all it is
	};
	typedef std::vector<int> ShapeList;

	void FindShapes(const std::vector<TreeMove> &moves, const std::vector<std::vector<int>> &groups);
	bool Follows(Shape &shape) const;
	Shape MakeShape(const std::vector<int> &sectors) const;
	int PartShape(Shape &shape, const std::vector<Piece> &pieces, int depth) const;
	static bool AllInside(const Shape &shape, int way);
	static void FindCores(Shape &shape, int way, const Outline &outline);
	int BuildApart(const Outline &outline, const std::vector<Piece> &pieces, const ShapeList &list, int up, int depth);
	int BuildShapes(const Outline &outline, const std::vector<Piece> &pieces, const ShapeList &list, size_t which, int way, int up, int depth);
	int BuildNext(const Outline &outline, const std::vector<Piece> &pieces, const ShapeList &list, size_t which, int up, int depth);
	bool Stands(const Core &core) const;
	static bool Fits(const Core &core, const Placing &placing, const Outline &outline);
	void MoveCores();
	int PlaceCore(Kept &kept, const Outline &outline, int up);
	void DropCore(Kept &kept);
	static bool Beside(const Outline &outline, const std::vector<Point> &points);
	void KeepCores();
	void TakeCores();
	static Outline WholeWorld();
	void TakeCore(const Shape &shape, Core &core, int first);
	void TakeHomes(const Core &core, const Motion &at, int leaf);
	Work &WorkFor(int leaf);
	void OpenEdge(Edge &edge, const Outline &outline) const;
	int NewNode(const Point &from, const Point &to, int line, int up);
	static void PartPieces(const std::vector<Piece> &pieces, const Ray &ray, int line, std::vector<Piece> (&sides)[2]);
	bool IsMoving(const TreeNode &node) const;
	static Point MiddleOf(const Outline &outline);

	bool RebuildOnce(const std::vector<TreeMove> &moves);
	static void SplitOutline(const Outline &outline, const Ray &ray, int tag, Outline (&parts)[2]);
	static Ray RayAlong(const Point &a, const Point &b);
	static Ray RayOf(const TreeNode &node);
	void NoteNeedle(const Outline &outline);
	void Descend(int child, int up, const Outline &outline, const std::vector<std::vector<Point>> &swept);
	bool CutsShape(int node) const;
	void Gather(int child, Cell &cell);
	void OpenNeighbours();
	void JoinOpen(Work &work);
	void CollectLines(const std::vector<TreeMove> &moves, std::vector<std::vector<int>> &lines);
	void Release();
	void ReleaseParts(const std::vector<int> &nodeList, const std::vector<int> &leafList);
	std::vector<Piece> PiecesIn(const Outline &outline, const std::vector<int> &lines) const;
	int Build(const Outline &outline, const std::vector<Piece> &pieces, int up, int depth);
	int MakeLeaf(Outline outline, const std::vector<Piece> &pieces, int up);
	int PickPartition(const std::vector<Piece> &pieces) const;
	Ray PieceRay(const Piece &piece) const;
	std::unordered_map<int, int> JoinedPartitions() const;
	void Stitch();
	void Fold();
	void Pair();
	void NameSectors();
	void Emit();
	void Settle();
	void Widen(int up, const Box &box, int segs);
	void CountLines(const std::vector<TreeMove> &moves);
	void CountLeaf(int leaf, double sign);
	int Misplaced() const;
	Box LeafBox(int leaf) const;
	int SnapVertex(const Point &at);
	void OfferVertex(int vertex);
	int TakeRun(int count);
	void GiveRun(int first, int count);
	static void Touch(std::vector<int> &list, std::vector<char> &marks, int i);

	std::vector<int> m_freeNodes, m_freeLeaves, m_freeVertices;
	std::map<int, int> m_freeRuns;

	// [Doruk-Aksoy] One rebuild's own, empty between them.
	const MapModel *m_model = nullptr;
	TreeChange *m_change = nullptr;
	bool m_full = false;
	int m_cellSegs = kCellSegs;
	std::vector<Cell> m_cells;
	std::vector<Work> m_work;
	std::unordered_map<int, int> m_workOf;            // [Doruk-Aksoy] a neighbour leaf's place in m_work
	std::vector<int> m_places;                        // [Doruk-Aksoy] by hashed place, the first vertex on offer there
	std::vector<std::pair<int, int>> m_offered;       // [Doruk-Aksoy] by vertex, its place and the next there, -1 for none
	std::vector<int> m_offers;
	std::vector<int> m_leaving;                       // [Doruk-Aksoy] by vertex, the last open edge that leaves it
	std::vector<char> m_inCell;                       // [Doruk-Aksoy] by leaf
	std::vector<char> m_nodeMark, m_leafMark, m_segMark, m_vertexMark;
	std::vector<int> m_newNodes, m_loose;
	std::vector<std::pair<int, int>> m_along;         // [Doruk-Aksoy] partitions along the two sides of a needle
	std::vector<Shape> m_shapes;                      // [Doruk-Aksoy] kept from one rebuild to the next while its group moves on
	std::vector<Shape> m_still;                       // [Doruk-Aksoy] those of groups that stand
	std::vector<Kept> m_kept;
	std::unordered_map<int, int> m_keptAt;            // [Doruk-Aksoy] by a core's topmost node, its place in m_kept
	int m_building = -1;                              // [Doruk-Aksoy] the cell being made anew
	std::vector<std::pair<int, std::pair<int, int>>> m_made;   // [Doruk-Aksoy] topmost nodes of cores made anew whole, and which shape's which core each is
	std::vector<int> m_coreNode, m_coreLeaf;          // [Doruk-Aksoy] the serial of the core each is of, or 0
	std::vector<int> m_homeCore;                      // [Doruk-Aksoy] by vertex a partition made, the core that m_home says its place in
	std::vector<Point> m_home;
	int m_serial = 0;
	std::vector<char> m_moving;                       // [Doruk-Aksoy] by line, 1 for one that moves and 2 for one of a shape
	std::vector<char> m_sided;   // [Doruk-Aksoy] which lines are new, gone or have another sector on a side
	std::vector<Segment> m_movedFrom;                 // [Doruk-Aksoy] where those were
	std::vector<int> m_movedUnder;                    // [Doruk-Aksoy] by node, how many segs of theirs are under it
	struct Balance { double off = 0, walls = 0; };
	std::map<int, Balance> m_balance;                 // [Doruk-Aksoy] by sector, how much more its leaves grew than its lines did
};

// [Doruk-Aksoy] What is wrong with a tree, all zero when nothing is.
struct TreeFaults
{
	int open = 0;        // [Doruk-Aksoy] leaves whose edges don't join up
	int bent = 0;        // [Doruk-Aksoy] leaves that are not convex
	int partners = 0;    // [Doruk-Aksoy] segs whose partner does not name them back or runs elsewhere
	int alone = 0;       // [Doruk-Aksoy] minisegs, and segs of two-sided lines, without one
	int links = 0;       // [Doruk-Aksoy] nodes and leaves not below what they say, or outside its box
	int areas = 0;       // [Doruk-Aksoy] sectors whose leaves don't cover just what their lines enclose
	double worst = 0;    // [Doruk-Aksoy] the largest such difference, in square map units
	int leaves = 0, segs = 0;
	bool Any() const { return open || bent || partners || alone || links || areas; }
};
TreeFaults ComputeTreeFaults(const LocalTree &tree, const MapModel &model);

// [Doruk-Aksoy] How many of each thing a tree's arrays hold; the first `own` vertices are the map's.
struct TreeRoom
{
	int own, vertices, segs, leaves, nodes;
};

// [Doruk-Aksoy] A tree of one partition through the map's middle with nothing on either side, which a Rebuild of every line then fills.
LocalTree ComputeEmptyTree(const MapModel &model, const TreeRoom &room);
std::vector<TreeMove> ComputeEveryLine(const MapModel &model);

}} // namespace zx::leveledit

#endif
