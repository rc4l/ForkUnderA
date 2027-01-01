// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] features/destructible's engine half: UZDoom's destructible geometry, its health groups, what damages it and the scripting that reads and sets it.

#ifndef ZX_DESTRUCTIBLE_H
#define ZX_DESTRUCTIBLE_H

#include "features/destructible/computation/destructible_compute.h"

class AActor;
struct line_t;
struct sector_t;
struct FTraceResults;
class FArchive;

namespace zx { namespace destructible {

// [Doruk-Aksoy] The map's health groups from its lines' and sectors' own (UZDoom's P_InitHealthGroups), and whether anything on it can be damaged.
void InitHealthGroups();

// [Doruk-Aksoy] Whether any part of the level has ever had health: without, every hook below returns at once, so an explosion pays one test.
bool Active();

// [Doruk-Aksoy] A health set from outside the damage code (a special, a script, a save, a server), which turns the level's hooks on.
void NoteHealthSet(int health);

// [Doruk-Aksoy] Line_SetHealth and Sector_SetHealth (150, 151), a group's members with them; a negative health is 0.
void SetLineHealth(int lineid, int health);
void SetSectorHealth(int tag, int part, int health);

// [Doruk-Aksoy] A server's health for a line or for a sector's parts, on a client: each group follows its member, since every member of a damaged group ends at its health.
void ApplyLineHealth(line_t *line, int health);
void ApplySectorHealth(sector_t *sector, int floor, int ceiling, int part3d);

// [Doruk-Aksoy] ACS GetLineHealth and GetSectorHealth (212, 213): the first match's own health, or its group's.
int GetLineHealth(int lineid);
int GetSectorHealth(int tag, int part);

// [Doruk-Aksoy] Damage to one line or sector part, its damage and death specials or sector actions run, and its group's other members damaged with it.
void DamageLinedef(line_t *line, AActor *source, int damage, int side, bool dogroups);
void DamageSector(sector_t *sector, AActor *source, int damage, int part, bool dogroups);

// [Doruk-Aksoy] Each health group's health in a save, matched by id on loading (UZDoom's P_SerializeHealthGroups); a load turns the hooks on where anything has health.
void SerializeGroups(FArchive &arc);

// [Doruk-Aksoy] Every line's, sector part's and group's health back to what the map started with, as a game mode's round reset does to the rest of the map.
void ResetHealth();

// [Doruk-Aksoy] features/level-edit: which blockmap cells hold destructible lines, once the blockmap was made again.
void GeometryChanged();

// [Doruk-Aksoy] A hitscan's or rail's trace ending on geometry (UZDoom's P_GeometryLineAttack).
void GeometryLineAttack(const FTraceResults &trace, AActor *thing, int damage);

// [Doruk-Aksoy] An explosion's damage to the geometry around it (UZDoom's P_GeometryRadiusAttack).
void GeometryRadiusAttack(AActor *bombspot, AActor *bombsource, int bombdamage, int bombdistance, int fulldamagedistance);

// [Doruk-Aksoy] A missile hitting a line or a plane (part, or -1 for a missile that exploded on no line) with its own damage; whether it damaged anything.
bool ProjectileHitLinedef(AActor *mo, line_t *line);
bool ProjectileHitPlane(AActor *mo, int part);

}} // namespace zx::destructible

#endif
