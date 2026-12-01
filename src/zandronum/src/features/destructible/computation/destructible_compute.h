// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] UZDoom's destructible geometry (ZZYZX's p_destructible.cpp) as pure computations: health groups, damage, vulnerability and the radius attack's geometry.

#ifndef ZX_DESTRUCTIBLE_COMPUTE_H
#define ZX_DESTRUCTIBLE_COMPUTE_H

#include <vector>

namespace zx { namespace destructible {

// [Doruk-Aksoy] UZDoom's SECPART_: which part of a sector a hit lands on.
enum Part { kPartFloor = 0, kPartCeiling = 1, kPart3D = 2 };

// [Doruk-Aksoy] One member of the map's health groups, in the order UZDoom's P_InitHealthGroups walks them.
struct GroupMember
{
	int group;
	int health;
};

struct GroupStart
{
	int id;
	int health;
	bool mismatched;	// [Doruk-Aksoy] its members started at different health, which UZDoom warns of
};

// [Doruk-Aksoy] Each group's starting health in first-seen order: its first member's, raised to the highest a later member has.
std::vector<GroupStart> ComputeGroupStarts(const std::vector<GroupMember> &members);

// [Doruk-Aksoy] One part taking damage: its health after (never below 0), whether any damage landed and whether that killed it.
struct DamageStep
{
	int health;
	bool landed;
	bool died;
};
DamageStep ComputeDamage(int health, int damage);

// [Doruk-Aksoy] The activations a damaged line runs: its damage one on every hit, its death one once it reached 0, 0 for none.
int ComputeLineActivation(int activation, bool died, int spacDamage, int spacDeath);

// [Doruk-Aksoy] UZDoom's P_CheckLinedefVulnerable: a horizon line or a missing side is not hit.
bool ComputeLineVulnerable(bool horizon, bool sideExists);

// [Doruk-Aksoy] UZDoom's P_CheckSectorVulnerable: a sky floor or ceiling is not hit, a 3D floor always is.
bool ComputeSectorVulnerable(int part, bool skyFlat);

// [Doruk-Aksoy] The sector part a hitscan's wall tier reaches through a two-sided line: a lower tier the back floor, an upper the back ceiling, else -1.
int ComputeTierPart(bool lowerTier, bool upperTier);

// [Doruk-Aksoy] The radius attack's key for a part: its group, else the part's own key from its sector (UZDoom's high bits).
int ComputePartKey(int group, int part, int sectornum);

struct Vec2 { double x, y; };
struct Vec3 { double x, y, z; };

// [Doruk-Aksoy] UZDoom's PGRA_ClosestPointOnLine2D: the point of the segment p1-p2 closest to x.
Vec2 ComputeClosestPointOnLine2D(Vec2 x, Vec2 p1, Vec2 p2);

double ComputeDistance(Vec3 a, Vec3 b);

// [Doruk-Aksoy] An explosion's damage at a distance, as UZDoom's geometry radius attack works it out, its splash factor where the source is the spot.
// [Doruk-Aksoy] Where the full-damage distance reaches the radius UZDoom divides by zero; this gives full damage inside the radius instead.
int ComputeRadiusDamage(double dist, int bombdamage, double bombdistance, double fulldamagedistance, bool sourceIsSpot, float splashfactor);

// [Doruk-Aksoy] Where on a line's height an explosion at bombz lands: the full height of a one-sided or blocking line, else the closest of
// the upper and lower parts its own side shows past the other side's opening; false where the explosion faces only the opening.
bool ComputeLineImpactZ(double bombz, double zTop1, double zBottom1, double zTop2, double zBottom2, bool fullHeight, double &z);

// [Doruk-Aksoy] The radius attack's cell gate: a flag a blockmap cell, set where a line in it could take damage; cells outside the grid are passed by.
void ComputeMarkCells(std::vector<unsigned char> &cells, int width, int height, int x0, int x1, int y0, int y1);
bool ComputeAnyCellSet(const std::vector<unsigned char> &cells, int width, int height, int x0, int x1, int y0, int y1);

// [Doruk-Aksoy] One damage target the radius attack keeps per key: the nearest point found, with what it lands on.
struct Nearest
{
	int key;
	Vec3 pos;
	const void *line;
	const void *sector;
	int part;
};

// [Doruk-Aksoy] UZDoom's PGRA_InsertIfCloser after its sight check: a new key is kept, a known one only when this point is strictly closer to the blast.
void ComputeKeepNearest(std::vector<Nearest> &table, const Nearest &found, Vec3 blast);

}} // namespace zx::destructible

#endif
