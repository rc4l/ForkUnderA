// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_MODELREACH_COMPUTE_H
#define ZX_MODELREACH_COMPUTE_H

#include <map>
#include <utility>
#include <vector>

namespace zx { namespace modelreach {

// [Doruk-Aksoy] How far a model's vertices lie from its origin in its own space (x, up, y): in all three axes, and across the two flat ones.
struct VertexReach
{
	float full;
	float flat;
};

// [Doruk-Aksoy] The farthest of count vertices, each `stride` floats apart starting with x, up, y.
VertexReach ComputeVertexReach(const float *xyz, int count, int stride);

// [Doruk-Aksoy] Where a MODELDEF frame puts its model, as ModelPose takes it in (x, up, y): what can only grow the model and never shrink it.
struct FramePlacement
{
	float scale[3];        // [Doruk-Aksoy] MODELDEF's scales
	float offset[3];       // [Doruk-Aksoy] MODELDEF's offsets in map units, which the actor's scale scales
	float stretch;         // [Doruk-Aksoy] the stretch of up, a voxel's aspect factor
	bool rotating;         // [Doruk-Aksoy] ROTATING, spun about spinCenter (map units the actor's scale leaves alone) and spinAxis
	float spinCenter[3];
	float spinAxis[3];
	bool tilts;            // [Doruk-Aksoy] a pitch or roll can turn the model's up toward the flat
};

// [Doruk-Aksoy] How far an actor class's models reach from its origin: the part its scale multiplies and the part it leaves alone, across the flat axes and in all three, at least `floor`, and nothing at all when `off`.
struct ModelReach
{
	float flatScaled, flatFixed;
	float fullScaled, fullFixed;
	float floor;
	bool off;
};

// [Doruk-Aksoy] Grows a class's reach to hold one frame's model placed as `p`.
void ComputeAddFrameReach(const VertexReach &v, const FramePlacement &p, ModelReach &into);

// [Doruk-Aksoy] Grows a reach to hold another's, as an actor drawn by a class's model or its sprite's voxel needs of both.
void ComputeAddReach(const ModelReach &r, ModelReach &into);

// [Doruk-Aksoy] Each class's model reach on each sprite it has models for, so a model on a sprite others share (Ar Luminae's tower on the player's PLAY) widens its own class alone.
class ReachTable
{
public:
	void Clear() { m_reach.clear(); }
	ModelReach &At(const void *owner, int sprite) { return m_reach[std::make_pair(owner, sprite)]; }
	// [Doruk-Aksoy] NULL for a class with no model on the sprite.
	const ModelReach *ComputeFind(const void *owner, int sprite) const
	{
		const std::map<std::pair<const void *, int>, ModelReach>::const_iterator at = m_reach.find(std::make_pair(owner, sprite));
		return at != m_reach.end() ? &at->second : nullptr;
	}

private:
	std::map<std::pair<const void *, int>, ModelReach> m_reach;
};

// [Doruk-Aksoy] DECORATE's RenderRadius on a class: below 0 the actor is drawn from its centre alone, above 0 its reach is at least that.
void ComputeApplyRenderRadius(double renderRadius, ModelReach &r);

// [Doruk-Aksoy] One actor's reach at its scale: across the flat axes (the footprint sectors are found in) and in all three (the frustum's pad).
void ComputeActorReach(const ModelReach &r, float scaleX, float scaleY, float &footprint, float &full);

// [Doruk-Aksoy] Whether an actor reaches past its radius, so the sectors its centre is in no longer say where it is seen from.
bool ComputeReachIsWide(float footprint, float radius);

// [Doruk-Aksoy] Whether an actor's full reach is anything at all (a model or a RenderRadius), which a wide model's light list asks first.
bool ComputeReachIsSome(float full);

// [Doruk-Aksoy] A footprint's actor id and its place among a fill's footprints.
struct FootprintId
{
	unsigned id;
	int index;
};

// [Doruk-Aksoy] A fill's footprint ids, ids[k] at place k, sorted by id for ComputeLastFootprintOf.
void ComputeSortFootprintIds(const unsigned *ids, int count, std::vector<FootprintId> &out);

// [Doruk-Aksoy] Where id's footprint stood among the last fill's, -1 for nowhere: the cursor's place when its id is the one (records keep their order between fills), else found among the sorted ids.
int ComputeLastFootprintOf(const FootprintId *sorted, int count, int cursor, unsigned cursorId, unsigned id);

// [Doruk-Aksoy] An axis-aligned box on the map, in map units.
struct Box
{
	double left, bottom, right, top;
};

// [Doruk-Aksoy] A box holding nothing, which any point or box grows, and one grown to hold another, an empty one adding nothing.
Box ComputeEmptyBox();
void ComputeGrowBox(Box &b, const Box &other);

// [Doruk-Aksoy] Each sector's box from its lines' ends as the copy (rc) holds them, never the live ones, which a tic on the game thread may be moving.
template <class Sector> void ComputeSectorBoxes(const Sector *sectors, int count, std::vector<Box> &out)
{
	out.assign(count, ComputeEmptyBox());
	const auto grow = [](Box &b, const auto &end)
	{
		const double x = double(end.x) / 65536., y = double(end.y) / 65536.;
		ComputeGrowBox(b, { x, y, x, y });
	};
	for (int i = 0; i < count; i++)
		for (int l = 0; l < int(sectors[i].linecount); l++)
		{
			grow(out[i], sectors[i].lines[l]->v1->rc);
			grow(out[i], sectors[i].lines[l]->v2->rc);
		}
}

// [Doruk-Aksoy] Whether the square `radius` around a point meets a box, never an empty one.
bool ComputeBoxNear(const Box &b, double x, double y, double radius);

// [Doruk-Aksoy] The square `reach` around an actor wherever it stands between its last tic's spot and this one's.
Box ComputeFootprintBox(double prevX, double prevY, double x, double y, double reach);

// [Doruk-Aksoy] How far past its reach a wide actor's sectors are found, so one that moves asks again only once it has gone that far.
double ComputeReachSlack(double reach);

// [Doruk-Aksoy] A box widened by `by` on every side.
Box ComputeWidenedBox(const Box &b, double by);

// [Doruk-Aksoy] Whether the sectors found under `found` still serve an actor now at `box`: it lies inside, and `found` is not left far wider than it by an actor that shrank.
bool ComputeFootprintServes(const Box &found, const Box &box, double slack);

// [Doruk-Aksoy] Whether a line passes into a box, as P_CreateSecNodeList takes a line into a thing's sectors: its bounds overlap the box's and the box's corners are not all on one side of it.
bool ComputeBoxCrossesLine(const Box &b, double x1, double y1, double x2, double y2);

// [Doruk-Aksoy] The blockmap's lines in the cells a box covers, each once in ascending order; blockmap holds each cell's offset into lump, whose list for a cell starts after a 0 and ends at -1.
void ComputeBlockmapLines(const int *blockmap, const int *lump, int width, int height, double orgX, double orgY, double blockSize, const Box &b,
	std::vector<int> &out);

// [Doruk-Aksoy] A line as the footprint reads it: its ends and the sectors on either side, -1 for none.
struct FootLine
{
	double x1, y1, x2, y2;
	int front, back;
};

// [Doruk-Aksoy] The sectors an actor's box touches: its centre's, and both sides of every line that passes into the box, each once in ascending order.
void ComputeFootprintSectors(const FootLine *lines, int count, const Box &b, int centreSector, std::vector<int> &out);

// [Doruk-Aksoy] Whether reachedAt(x, y) holds at a corner of the square `radius` around an actor, whose body then stands partly in a place a walk reached though its centre does not.
template <class T, class At> bool ComputeCornerReached(T x, T y, T radius, At reachedAt)
{
	return radius > T(0) && (reachedAt(x - radius, y - radius) || reachedAt(x + radius, y - radius) || reachedAt(x - radius, y + radius) || reachedAt(x + radius, y + radius));
}

}} // namespace zx::modelreach

#endif // ZX_MODELREACH_COMPUTE_H
