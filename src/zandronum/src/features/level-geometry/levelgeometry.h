// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_LEVELGEOMETRY_H
#define ZX_LEVELGEOMETRY_H

#include <cstdint>
#include <vector>

#include "tarray.h"
#include "features/level-geometry/computation/geometry_compute.h"
#include "features/level-geometry/computation/playarea_compute.h"

class AActor;
struct FMapThing;

// [Doruk-Aksoy] The map's sectors, lines and vertices by index for ACS; coordinates and heights are ACS fixed point and -1 is no sector, line or vertex.
namespace zx { namespace levelgeometry {

// [Doruk-Aksoy] The sector an actor's middle is in.
int ActorSector(const AActor *actor);

// [Doruk-Aksoy] The sector at a point, -1 in the void, where P_PointInSector gives some sector nearby.
int PointSector(int32_t x, int32_t y);

// [Doruk-Aksoy] Whether a point is in the open, in the void, under a floor, over a ceiling or inside a solid 3D floor or polyobject.
int PointLocation(int32_t x, int32_t y, int32_t z);

// [Doruk-Aksoy] A sector's floor (0) or ceiling (1) at a point.
int32_t SectorPlaneZ(int sector, int plane, int32_t x, int32_t y);

// [Doruk-Aksoy] A sector's i-th line, and its i-th vertex in the order of a walk along its walls.
int SectorLine(int sector, int i);
int SectorVertex(int sector, int i);
int32_t VertexCoordinate(int vertex, bool y);

// [Doruk-Aksoy] The nearest wall to a point within `longest`; with `room`, a line whose opening doesn't take z to z + height is one too.
int NearestLine(int32_t x, int32_t y, int32_t longest, int kind, bool room, int32_t z, int32_t height);

// [Doruk-Aksoy] The nearest wall to an actor's middle: what stops that actor, by its flags, height and step.
int ActorNearestLine(AActor *actor, int32_t longest, int kind);

// [Doruk-Aksoy] Whether that actor can't get past a line where it is nearest.
bool LineStops(AActor *actor, int line);

// [Doruk-Aksoy] How far a point is from a line, the line's point nearest to it, or the side it is on.
int32_t LineFromPoint(int line, int32_t x, int32_t y, int prop);

// [Doruk-Aksoy] Whether a player gets to a sector from a start, climbing at most `climb` at once.
bool SectorInPlay(int sector, int32_t climb);

int LevelCount(int kind);
int TaggedSector(int tag, int i);
int LineWithId(int id, int i);

// [Doruk-Aksoy] Whether a box fits at a point without meeting a wall, a plane or a 3D floor; actors don't count.
bool PointFits(int32_t x, int32_t y, int32_t z, int32_t radius, int32_t height);

// [Doruk-Aksoy] Picks a random spot on a sector's floor where the box fits; SpotCoordinate reads the last one's x, y or z (0 to 2).
bool FindSpot(int sector, int32_t radius, int32_t height);
int32_t SpotCoordinate(int axis);

int SectorNeighbour(int sector, int i);

// [Doruk-Aksoy] Every wall within a radius, nearest first; FoundLine reads the last search's i-th.
int FindLines(int32_t x, int32_t y, int32_t radius, int kind);
int FoundLine(int i);

// [Doruk-Aksoy] fua_SectorInfo's and fua_LineInfo's properties that this feature works out, for an index already checked.
int32_t SectorProp(int sector, int prop);
int32_t LineProp(int line, int prop);

// [Doruk-Aksoy] Keeps what the play area needs of a loading map's things, which the engine drops at the load's end, and whether it has scripts of its own.
void RememberLevel(const TArray<FMapThing> &things, bool hasScripts);

// [Doruk-Aksoy] The level is about to be freed, so what was worked out for it goes.
void ForgetLevel();

// [Doruk-Aksoy] Who else may place vertices: `at` gives one it wants elsewhere than the map has it yet, `count` how many there are for scripts, below 0 for the map's own; features/level-edit installs itself.
struct VertexPlaces
{
	bool (*at)(int vertex, Point &to);
	int (*count)();
};
void TakeVerticesFrom(const VertexPlaces &places);

// [Doruk-Aksoy] The map's lines changed, so sectors' shapes and the play area are worked out again when next asked for.
void GeometryChanged();

// [Doruk-Aksoy] The same when only these sectors' lines moved and none is new, which leaves the play area as it was.
void SectorsChanged(const std::vector<int> &changed);

}} // namespace zx::levelgeometry

#endif
