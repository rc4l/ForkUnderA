// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_LEVELEDIT_H
#define ZX_LEVELEDIT_H

#include <cstdint>

#include "r_defs.h"
#include "features/level-edit/computation/leveledit_compute.h"
#include "features/level-patch/removedline.h"
#include "features/level-patch/spareslots.h"

class FArchive;

// [Doruk-Aksoy] The map's geometry changed by ACS: each call is checked and kept at once, and the map takes them all over at the end of the tic; coordinates are ACS fixed point.
namespace zx { namespace leveledit {

// [Doruk-Aksoy] Each is false, changing nothing, when a wall would cross, touch or pass another, or get shorter than a unit.
bool MoveVertex(int vertex, int32_t x, int32_t y);
bool MoveLine(int line, int32_t dx, int32_t dy);

// [Doruk-Aksoy] A sector's walls moved or turned together, with its flats' pictures and whatever stands on its floor.
bool MoveSector(int sector, int32_t dx, int32_t dy);
bool RotateSector(int sector, int32_t angle, bool hasCentre, int32_t x, int32_t y, int32_t dx, int32_t dy);

// [Doruk-Aksoy] Back where the map had it, or every vertex with -1.
bool ResetVertex(int vertex);

// [Doruk-Aksoy] A vertex put on a line at a fraction of its length, or -1.
int SplitLine(int line, int32_t fraction);

// [Doruk-Aksoy] A regular polygon of `corners` sides made a sector of its own, as the sector it is in with the 3D floors there, or in the void as the nearest wall's; or -1.
int AddSector(int32_t x, int32_t y, int32_t radius, int corners, int tag, int32_t angle);

// [Doruk-Aksoy] Ground blown out in a polygon as AddSector's, `depth` deep and together never deeper than `most` unless that is 0, joined with what was dug there before by its DigFlags; the sector under its middle after, or -1.
int DigSector(int32_t x, int32_t y, int32_t radius, int corners, int tag, int32_t depth, int flags, int32_t most, int32_t angle);
// [Doruk-Aksoy] The same uneven, `flags` with the RoughFlags too; one seed makes one hole, and a seed of 0 is the game's own pick.
int DigRough(int32_t x, int32_t y, int32_t radius, int corners, int tag, int32_t depth, int32_t jagged, int32_t uneven, int lumps, int seed, int flags, int32_t most, int32_t angle);

// [Doruk-Aksoy] Takes away a vertex a split put on a line, or a sector scripts added with its walls; false for any other, one whose line wouldn't fit straight and one another sector lies in.
bool RemoveVertex(int vertex);
bool RemoveSector(int sector);

// [Doruk-Aksoy] What `control` has between its floor and ceiling shown in `sector` as a 3D floor, its kind and flags as Sector_Set3DFloor's and its opacity up to 255, and one taken away, whether the map or a script made it.
bool Add3DFloor(int sector, int control, int kind, int flags, int alpha);
bool Remove3DFloor(int sector, int control);

// [Doruk-Aksoy] The i-th line that ends at a vertex, -1 past the last.
int VertexLine(int vertex, int i);

// [Doruk-Aksoy] Between tics: the map takes over what the last one's scripts changed.
void Commit();

// [Doruk-Aksoy] Spare nodes for a level whose scripts may change its geometry, outside netgames, where a server and its clients must read the map alike, once its nodes are final, and what a change starts from read once it has loaded.
void PrepareLevel();
void LevelLoaded();

// [Doruk-Aksoy] A level's saved changes, made again as it loads.
void Serialize(FArchive &arc);
void ForgetLevel();

}} // namespace zx::leveledit

#endif
