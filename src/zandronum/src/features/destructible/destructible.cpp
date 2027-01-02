// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] UZDoom's destructible geometry (ZZYZX, uzdoom@62afe5f0a9's src/playsim/p_destructible.cpp), its maths in computation/.

#include "features/destructible/destructible.h"
#include "features/net-replication/mapstate.h"
#include "features/net-session/netrole.h"
#include "features/telemetry/telemetry.h"

#include "actor.h"
#include "c_console.h"
#include "doomstat.h"
#include "farchive.h"
#include "g_game.h"
#include "g_shared/a_sharedglobal.h"
#include "m_bbox.h"
#include "p_3dfloors.h"
#include "p_lnspec.h"
#include "p_local.h"
#include "p_spec.h"
#include "p_tags.h"
#include "p_trace.h"
#include "r_defs.h"
#include "r_sky.h"
#include "r_state.h"
#include "gamemode.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

EXTERN_CVAR(Float, splashfactor)

namespace zx { namespace destructible {

namespace {

struct HealthGroup
{
	int id;
	int health;
	std::vector<line_t *> lines;
	std::vector<sector_t *> sectors;
};

std::vector<HealthGroup> g_groups;
bool g_active = false;
// [Doruk-Aksoy] The map's starting health, for a round reset: each line's, each sector's three parts and each group's.
std::vector<int> g_lineStart, g_sectorStart, g_groupStart;

HealthGroup *FindGroup(int id)
{
	for (HealthGroup &g : g_groups)
		if (g.id == id)
			return &g;
	return NULL;
}

int *PartHealth(sector_t *sector, int part)
{
	return part == kPartCeiling ? &sector->healthceiling : part == kPartFloor ? &sector->healthfloor : &sector->health3d;
}

int PartGroup(const sector_t *sector, int part)
{
	return part == kPartCeiling ? sector->healthceilinggroup : part == kPartFloor ? sector->healthfloorgroup : sector->health3dgroup;
}

void MarkLineCells(const line_t *line);
void MarkSectorPartCells(const sector_t *sector, int part);

// [Doruk-Aksoy] P_SetHealthGroupHealth: the group's health, and every member's part in it.
void SetGroupHealth(int id, int health)
{
	HealthGroup *g = FindGroup(id);
	if (g == NULL)
		return;
	g->health = health;
	for (line_t *l : g->lines)
	{
		l->health = health;
		zx::netreplication::TouchLine(int(l - lines));
		if (health > 0)
			MarkLineCells(l);
	}
	for (sector_t *s : g->sectors)
	{
		for (int part = kPartFloor; part <= kPart3D; part++)
			if (PartGroup(s, part) == id)
			{
				*PartHealth(s, part) = health;
				if (health > 0)
					MarkSectorPartCells(s, part);
			}
		zx::netreplication::TouchSector(int(s - sectors));
	}
}

// [Doruk-Aksoy] P_DamageHealthGroup: every other member takes the same damage from the group's health before it, running its own specials.
void DamageGroup(HealthGroup *g, const void *object, int part, AActor *source, int damage, int side)
{
	if (g == NULL)
		return;
	for (line_t *l : g->lines)
	{
		if (l == object)
			continue;
		l->health = g->health + damage;
		DamageLinedef(l, source, damage, side, false);
	}
	for (sector_t *s : g->sectors)
	{
		for (int p = kPartFloor; p <= kPart3D; p++)
		{
			if (PartGroup(s, p) != g->id || (s == object && p == part))
				continue;
			*PartHealth(s, p) = g->health + damage;
			DamageSector(s, source, damage, p, false);
		}
	}
}

bool Has3DHealth(const sector_t *sector)
{
	for (unsigned i = 0; i < sector->e->XFloor.ffloors.Size(); i++)
	{
		const F3DFloor *f = sector->e->XFloor.ffloors[i];
		if (f->model != NULL && f->model->health3d > 0)
			return true;
	}
	return false;
}

// [Doruk-Aksoy] Whether a sector's planes or 3D floors could take an explosion's damage, which the radius attack tests before any geometry.
bool CouldTakeDamage(const sector_t *sector)
{
	return sector != NULL && (sector->healthfloor > 0 || sector->healthceiling > 0 || Has3DHealth(sector));
}

// [Doruk-Aksoy] The radius attack's cell gate: a flag a blockmap cell where a line could take damage, only ever added to during a level; all of them when a polyobject's line could, since it moves.
std::vector<unsigned char> g_cells;
bool g_cellsAll = false;

bool LineCouldMatter(const line_t *line)
{
	return line->health > 0 || CouldTakeDamage(line->frontsector) || CouldTakeDamage(line->backsector);
}

void MarkLineCells(const line_t *line)
{
	for (int side = 0; side < 2; side++)
		if (line->sidedef[side] != NULL && (line->sidedef[side]->Flags & WALLF_POLYOBJ))
		{
			g_cellsAll = true;
			return;
		}
	ComputeMarkCells(g_cells, bmapwidth, bmapheight, GetSafeBlockX(line->bbox[BOXLEFT] - bmaporgx), GetSafeBlockX(line->bbox[BOXRIGHT] - bmaporgx),
		GetSafeBlockY(line->bbox[BOXBOTTOM] - bmaporgy), GetSafeBlockY(line->bbox[BOXTOP] - bmaporgy));
}

void MarkSectorCells(const sector_t *sector)
{
	for (int i = 0; i < sector->linecount; i++)
		MarkLineCells(sector->lines[i]);
}

// [Doruk-Aksoy] A control sector's 3D health reaches the sectors holding its 3D floors, so their lines are marked.
void Mark3DCells(const sector_t *model)
{
	for (int i = 0; i < numsectors; i++)
		for (unsigned j = 0; j < sectors[i].e->XFloor.ffloors.Size(); j++)
			if (sectors[i].e->XFloor.ffloors[j]->model == model)
			{
				MarkSectorCells(&sectors[i]);
				break;
			}
}

void MarkSectorPartCells(const sector_t *sector, int part)
{
	if (part == kPart3D)
		Mark3DCells(sector);
	else
		MarkSectorCells(sector);
}

void RebuildCells()
{
	g_cells.assign((size_t)bmapwidth * bmapheight, 0);
	g_cellsAll = false;
	for (int i = 0; i < numlines; i++)
		if (LineCouldMatter(&lines[i]))
			MarkLineCells(&lines[i]);
}

const fixed_t kEqualEpsilon = fixed_t::FromRaw(1);

// [Doruk-Aksoy] Map units into a whole fixed_t, rounded, where FLOAT2FIXED's 32 bits would wrap past 32768 units.
fixed_t ToFixed(double units)
{
	return fixed_t::FromRaw((int64_t)std::llround(units * 65536.0));
}

int MissileDamage(AActor *mo)
{
	return mo->GetMissileDamage((mo->flags4 & MF4_STRIFEDAMAGE) ? 3 : 7, 1);
}

Vec3 PosOf(const AActor *mo)
{
	return { FIXED2DBL(mo->x), FIXED2DBL(mo->y), FIXED2DBL(mo->z) };
}

double PlaneZ(const secplane_t &plane, double x, double y)
{
	return FIXED2DBL(plane.ZatPoint(ToFixed(x), ToFixed(y)));
}

// [Doruk-Aksoy] p projected onto a plane along its normal, as UZDoom finds the nearest point of a sector's floor or ceiling.
Vec3 OntoPlane(const secplane_t &plane, Vec3 p)
{
	const double nx = FIXED2DBL(plane.a), ny = FIXED2DBL(plane.b), nz = FIXED2DBL(plane.c), d = FIXED2DBL(plane.d);
	const double dst = nx * (p.x + nx * d) + ny * (p.y + ny * d) + nz * (p.z + nz * d);
	return { p.x - nx * dst, p.y - ny * dst, p.z - nz * dst };
}

// [Doruk-Aksoy] PGRA_CheckExplosionBlocked: a solid wall between the blast and the point it would damage.
bool ExplosionBlocked(Vec3 pt, Vec3 check, sector_t *checksector)
{
	check.z += 1.0 / 65536;
	Vec3 v = { pt.x - check.x, pt.y - check.y, pt.z - check.z };
	const double len = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
	const double dst = len - 0.5;
	if (len != 0)
	{
		v.x /= len; v.y /= len; v.z /= len;
	}
	FTraceResults res;
	return Trace(ToFixed(check.x), ToFixed(check.y), ToFixed(check.z), checksector, ToFixed(v.x), ToFixed(v.y),
		ToFixed(v.z), ToFixed(dst), 0, ML_BLOCKEVERYTHING, NULL, res, TRACE_PortalRestrict);	// [Doruk-Aksoy] features/portals: both points are on this side
}

// [Doruk-Aksoy] A point at or past the blast's reach takes no damage whatever happens next, so it is dropped before its sight trace; the nearest point within reach is kept the same.
void InsertIfCloser(std::vector<Nearest> &table, const Nearest &found, Vec3 blast, sector_t *checksector, double reach)
{
	if (!(ComputeDistance(found.pos, blast) < reach) || ExplosionBlocked(found.pos, blast, checksector))
		return;
	ComputeKeepNearest(table, found, blast);
}

// [Doruk-Aksoy] The 3D floor a missile blocked on a plane stopped against (UZDoom's Blocking3DFloor from P_CheckFor3DFloorHit), whatever its sector actions.
sector_t *Blocking3DFloorOnPlane(const AActor *mo, int part)
{
	const extsector_t::xfloor &xf = mo->Sector->e->XFloor;
	for (unsigned i = 0; i < xf.ffloors.Size(); i++)
	{
		const F3DFloor *rover = xf.ffloors[i];
		if (!(rover->flags & FF_EXISTS) || !(rover->flags & FF_SOLID) || rover->model == NULL)
			continue;
		if (part == kPartFloor && rover->top.plane->ZatPoint(mo->x, mo->y) == mo->floorz)
			return rover->model;
		if (part == kPartCeiling && rover->bottom.plane->ZatPoint(mo->x, mo->y) == mo->ceilingz)
			return rover->model;
	}
	return NULL;
}

// [Doruk-Aksoy] The 3D floor bounding a line's opening that stopped a missile (UZDoom's Blocking3DFloor from PIT_CheckLine).
sector_t *Blocking3DFloorAtLine(AActor *mo, line_t *line)
{
	if (line->backsector == NULL)
		return NULL;
	FLineOpening open;
	P_LineOpening(open, mo, line, mo->x, mo->y);
	if (open.topffloor != NULL && mo->z + mo->height > open.top)
		return open.topffloor->model;
	if (open.bottomffloor != NULL && mo->z < open.bottom)
		return open.bottomffloor->model;
	return NULL;
}

} // namespace

void InitHealthGroups()
{
	g_groups.clear();
	g_active = false;
	std::vector<GroupMember> members;
	for (int i = 0; i < numlines; i++)
	{
		if (lines[i].healthgroup > 0)
			members.push_back({ lines[i].healthgroup, lines[i].health });
		g_active = g_active || lines[i].health > 0;
	}
	for (int i = 0; i < numsectors; i++)
	{
		const sector_t &s = sectors[i];
		// [Doruk-Aksoy] UZDoom's order, ceiling then floor; its 3D floors' groups too, which UZDoom's init leaves out so they never share.
		for (int part : { int(kPartCeiling), int(kPartFloor), int(kPart3D) })
			if (PartGroup(&s, part) > 0)
				members.push_back({ PartGroup(&s, part), *PartHealth(const_cast<sector_t *>(&s), part) });
		g_active = g_active || s.healthfloor > 0 || s.healthceiling > 0 || s.health3d > 0;
	}
	for (const GroupStart &start : ComputeGroupStarts(members))
	{
		g_groups.push_back({ start.id, start.health, {}, {} });
		if (start.mismatched)
			Printf(TEXTCOLOR_GOLD "Health group %d is using the highest found health value of %d\n", start.id, start.health);
	}
	for (int i = 0; i < numlines; i++)
		if (HealthGroup *g = lines[i].healthgroup > 0 ? FindGroup(lines[i].healthgroup) : NULL)
			g->lines.push_back(&lines[i]);
	for (int i = 0; i < numsectors; i++)
	{
		sector_t *s = &sectors[i];
		for (int part = kPartFloor; part <= kPart3D; part++)
		{
			const int id = PartGroup(s, part);
			HealthGroup *g = id > 0 ? FindGroup(id) : NULL;
			if (g != NULL && (g->sectors.empty() || g->sectors.back() != s))
				g->sectors.push_back(s);
		}
	}
	g_active = g_active || !g_groups.empty();
	g_lineStart.assign(numlines, 0);
	for (int i = 0; i < numlines; i++)
		g_lineStart[i] = lines[i].health;
	g_sectorStart.assign(numsectors * 3, 0);
	for (int i = 0; i < numsectors; i++)
		for (int part = kPartFloor; part <= kPart3D; part++)
			g_sectorStart[i * 3 + part] = *PartHealth(&sectors[i], part);
	g_groupStart.clear();
	for (const HealthGroup &g : g_groups)
		g_groupStart.push_back(g.health);
	RebuildCells();
}

void ResetHealth()
{
	if (!g_active || g_lineStart.size() != (size_t)numlines || g_sectorStart.size() != (size_t)numsectors * 3)
		return;
	for (int i = 0; i < numlines; i++)
		if (lines[i].health != g_lineStart[i])
		{
			lines[i].health = g_lineStart[i];
			zx::netreplication::TouchLine(i);
		}
	for (int i = 0; i < numsectors; i++)
		for (int part = kPartFloor; part <= kPart3D; part++)
			if (*PartHealth(&sectors[i], part) != g_sectorStart[i * 3 + part])
			{
				*PartHealth(&sectors[i], part) = g_sectorStart[i * 3 + part];
				zx::netreplication::TouchSector(i);
			}
	for (size_t k = 0; k < g_groups.size() && k < g_groupStart.size(); k++)
		g_groups[k].health = g_groupStart[k];
}

void SerializeGroups(FArchive &arc)
{
	DWORD count = (DWORD)g_groups.size();
	arc << count;
	for (DWORD i = 0; i < count; i++)
	{
		int id = 0, health = 0;
		if (arc.IsStoring())
		{
			id = g_groups[i].id;
			health = g_groups[i].health;
		}
		arc << id << health;
		if (arc.IsLoading())
			if (HealthGroup *g = FindGroup(id))
				g->health = health;
	}
	if (arc.IsLoading())
	{
		for (int i = 0; i < numlines && !g_active; i++)
			NoteHealthSet(lines[i].health);
		for (int i = 0; i < numsectors && !g_active; i++)
			NoteHealthSet(sectors[i].healthfloor | sectors[i].healthceiling | sectors[i].health3d);
		g_active = g_active || !g_groups.empty();
		RebuildCells();
	}
}

bool Active()
{
	return g_active;
}

void NoteHealthSet(int health)
{
	if (health > 0)
		g_active = true;
}

void SetLineHealth(int lineid, int health)
{
	if (health < 0)
		health = 0;
	NoteHealthSet(health);
	FLineIdIterator it(lineid);
	int l;
	while ((l = it.Next()) >= 0)
	{
		lines[l].health = health;
		zx::netreplication::TouchLine(l);
		if (health > 0)
			MarkLineCells(&lines[l]);
		if (lines[l].healthgroup)
			SetGroupHealth(lines[l].healthgroup, health);
	}
}

void SetSectorHealth(int tag, int part, int health)
{
	if (part < kPartFloor || part > kPart3D)
		return;
	if (health < 0)
		health = 0;
	NoteHealthSet(health);
	FSectorTagIterator it(tag);
	int s;
	while ((s = it.Next()) >= 0)
	{
		*PartHealth(&sectors[s], part) = health;
		zx::netreplication::TouchSector(s);
		if (health > 0)
			MarkSectorPartCells(&sectors[s], part);
		if (PartGroup(&sectors[s], part))
			SetGroupHealth(PartGroup(&sectors[s], part), health);
	}
}

void ApplyLineHealth(line_t *line, int health)
{
	line->health = health;
	NoteHealthSet(health);
	if (health > 0)
		MarkLineCells(line);
	if (line->healthgroup)
		if (HealthGroup *g = FindGroup(line->healthgroup))
			g->health = health;
}

void ApplySectorHealth(sector_t *sector, int floor, int ceiling, int part3d)
{
	const int healths[] = { floor, ceiling, part3d };
	for (int part = kPartFloor; part <= kPart3D; part++)
	{
		*PartHealth(sector, part) = healths[part];
		NoteHealthSet(healths[part]);
		if (healths[part] > 0)
			MarkSectorPartCells(sector, part);
		if (PartGroup(sector, part))
			if (HealthGroup *g = FindGroup(PartGroup(sector, part)))
				g->health = healths[part];
	}
}

int GetLineHealth(int lineid)
{
	FLineIdIterator it(lineid);
	const int l = it.Next();
	if (l < 0)
		return 0;
	if (lines[l].healthgroup > 0)
		if (const HealthGroup *g = FindGroup(lines[l].healthgroup))
			return g->health;
	return lines[l].health;
}

int GetSectorHealth(int tag, int part)
{
	if (part < kPartFloor || part > kPart3D)
		return 0;
	FSectorTagIterator it(tag);
	const int s = it.Next();
	if (s < 0)
		return 0;
	const int id = PartGroup(&sectors[s], part);
	if (id)
		if (const HealthGroup *g = FindGroup(id))
			return g->health;
	return *PartHealth(&sectors[s], part);
}

void DamageLinedef(line_t *line, AActor *source, int damage, int side, bool dogroups)
{
	const DamageStep step = ComputeDamage(line->health, damage);
	if (!step.landed)
		return;
	line->health = step.health;
	zx::netreplication::TouchLine(int(line - lines));
	const int on = ComputeLineActivation(line->activation, step.died, SPAC_Damage, SPAC_Death);
	if (on)
		P_ActivateLine(line, source, side, on);
	if (dogroups && line->healthgroup)
	{
		HealthGroup *g = FindGroup(line->healthgroup);
		if (g != NULL)
			g->health = line->health;
		DamageGroup(g, line, -1, source, damage, side);
	}
}

void DamageSector(sector_t *sector, AActor *source, int damage, int part, bool dogroups)
{
	if (part < kPartFloor || part > kPart3D)
		return;
	int *health = PartHealth(sector, part);
	const DamageStep step = ComputeDamage(*health, damage);
	if (!step.landed)
		return;
	*health = step.health;
	zx::netreplication::TouchSector(int(sector - sectors));
	if (sector->SecActTarget != NULL)
	{
		static const int kDamage[] = { SECSPAC_DamageFloor, SECSPAC_DamageCeiling, SECSPAC_Damage3D };
		static const int kDeath[] = { SECSPAC_DeathFloor, SECSPAC_DeathCeiling, SECSPAC_Death3D };
		sector->SecActTarget->TriggerAction(source, kDamage[part]);
		if (step.died && sector->SecActTarget != NULL)
			sector->SecActTarget->TriggerAction(source, kDeath[part]);
	}
	const int id = PartGroup(sector, part);
	if (dogroups && id)
	{
		HealthGroup *g = FindGroup(id);
		if (g != NULL)
			g->health = step.health;
		DamageGroup(g, sector, part, source, damage, 0);
	}
}

void GeometryLineAttack(const FTraceResults &trace, AActor *thing, int damage)
{
	if (!g_active || zx::net::InClientMode())
		return;
	// [Doruk-Aksoy] A 3D floor's side takes its control sector's 3D damage, and the wall its own besides.
	if (trace.HitType == TRACE_HitWall && trace.Tier == TIER_FFloor && trace.ffloor != NULL && trace.ffloor->model != NULL && trace.ffloor->model->health3d)
		DamageSector(trace.ffloor->model, thing, damage, kPart3D, true);

	if (trace.HitType == TRACE_HitWall && ComputeLineVulnerable(trace.Line->special == Line_Horizon, trace.Line->sidedef[trace.Side] != NULL))
	{
		const int part = ComputeTierPart(trace.Tier == TIER_Lower, trace.Tier == TIER_Upper);
		side_t *other = trace.Line->sidedef[!trace.Side];
		sector_t *back = other != NULL ? other->sector : NULL;
		if (part >= 0 && back != NULL && *PartHealth(back, part) > 0)
			DamageSector(back, thing, damage, part, true);
		if (trace.Line->health > 0)
			DamageLinedef(trace.Line, thing, damage, trace.Side, true);
	}
	else if (trace.HitType == TRACE_HitFloor || trace.HitType == TRACE_HitCeiling)
	{
		// [Doruk-Aksoy] A 3D floor at the hit blocks the sector's own plane there.
		bool hit3d = false;
		const extsector_t::xfloor &xf = trace.Sector->e->XFloor;
		for (unsigned i = 0; i < xf.ffloors.Size(); i++)
		{
			const F3DFloor *f = xf.ffloors[i];
			if (!(f->flags & FF_EXISTS) || !(f->flags & FF_SOLID) || (f->flags & FF_SHOOTTHROUGH) || f->model == NULL)
				continue;
			const secplane_t *plane = trace.HitType == TRACE_HitFloor ? f->top.plane : f->bottom.plane;
			if (abs(plane->ZatPoint(trace.X, trace.Y) - trace.Z) <= kEqualEpsilon)
			{
				if (f->model->health3d)
					DamageSector(f->model, thing, damage, kPart3D, true);
				hit3d = true;
			}
		}
		if (hit3d)
			return;
		const int part = trace.HitType == TRACE_HitCeiling ? kPartCeiling : kPartFloor;
		const bool sky = trace.Sector->GetTexture(part == kPartCeiling ? sector_t::ceiling : sector_t::floor) == skyflatnum;
		if (*PartHealth(trace.Sector, part) > 0 && ComputeSectorVulnerable(part, sky))
			DamageSector(trace.Sector, thing, damage, part, true);
	}
}

void GeometryRadiusAttack(AActor *bombspot, AActor *bombsource, int bombdamage, int bombdistance, int fulldamagedistance)
{
	// [Doruk-Aksoy] Nothing on the level can take damage, so an explosion pays this one test (the plan's level gate).
	if (!g_active || bombspot == NULL || zx::net::InClientMode())
		return;
	if (bombsource == NULL)
		bombsource = bombspot;
	ZX_ZONE("sim/destructible_radius");	// [Doruk-Aksoy] past the gate, so a level with no destructible part never enters it

	// [Doruk-Aksoy] Kept for the level, so an explosion allocates nothing.
	static std::vector<Nearest> table;
	static std::vector<line_t *> near;
	table.clear();
	near.clear();

	const Vec3 blast = PosOf(bombspot);
	sector_t *src = bombspot->Sector;

	// [Doruk-Aksoy] The blast's own sector's planes, the only sector tested by its planes; every other by its lines.
	if (src->healthceiling > 0)
		InsertIfCloser(table, { ComputePartKey(src->healthceilinggroup, kPartCeiling, int(src - sectors)), OntoPlane(src->ceilingplane, blast), NULL, src, kPartCeiling }, blast, src, bombdistance);
	if (src->healthfloor > 0)
		InsertIfCloser(table, { ComputePartKey(src->healthfloorgroup, kPartFloor, int(src - sectors)), OntoPlane(src->floorplane, blast), NULL, src, kPartFloor }, blast, src, bombdistance);
	for (unsigned i = 0; i < src->e->XFloor.ffloors.Size(); i++)
	{
		F3DFloor *f = src->e->XFloor.ffloors[i];
		if (!(f->flags & FF_EXISTS) || !(f->flags & FF_SOLID) || f->model == NULL || !f->model->health3d)
			continue;
		const double top = PlaneZ(*f->top.plane, blast.x, blast.y), bottom = PlaneZ(*f->bottom.plane, blast.x, blast.y);
		if (top < bottom)
			continue;
		const Vec3 spot = blast.z < bottom ? OntoPlane(*f->bottom.plane, blast) : blast.z > top ? OntoPlane(*f->top.plane, blast) : blast;
		InsertIfCloser(table, { ComputePartKey(f->model->health3dgroup, kPart3D, int(f->model - sectors)), spot, NULL, f->model, kPart3D }, blast, src, bombdistance);
	}

	// [Doruk-Aksoy] Gathered before any trace, which shares validcount with the blockmap walk.
	// [Doruk-Aksoy] Walked only where a cell in the blast's box holds a line that could take damage (the plan's cell gate); elsewhere every line would be passed by.
	FBoundingBox box(bombspot->x, bombspot->y, bombdistance * FRACUNIT);
	if (g_cellsAll || ComputeAnyCellSet(g_cells, bmapwidth, bmapheight, GetSafeBlockX(box.Left() - bmaporgx), GetSafeBlockX(box.Right() - bmaporgx),
		GetSafeBlockY(box.Bottom() - bmaporgy), GetSafeBlockY(box.Top() - bmaporgy)))
	{
		FBlockLinesIterator it(box);
		line_t *ln;
		while ((ln = it.Next()) != NULL)
			near.push_back(ln);
	}

	const float splash = splashfactor;
	for (line_t *line : near)
	{
		// [Doruk-Aksoy] A line with no health between sectors that can take none can't be damaged; skipped on these reads alone.
		if (!line->health && !CouldTakeDamage(line->frontsector) && !CouldTakeDamage(line->backsector))
			continue;
		const int sd = P_PointOnLineSide(bombspot->x, bombspot->y, line);
		side_t *side = line->sidedef[sd];
		if (side == NULL)
			continue;
		sector_t *sector = side->sector;
		side_t *otherside = line->sidedef[!sd];
		sector_t *othersector = otherside != NULL ? otherside->sector : NULL;
		if (!line->health && (othersector == NULL || (!othersector->healthfloor && !othersector->healthceiling && !othersector->e->XFloor.ffloors.Size())))
			continue;

		const vertex_t *v1 = sd == 0 ? line->v1 : line->v2, *v2 = sd == 0 ? line->v2 : line->v1;
		const Vec2 to2d = ComputeClosestPointOnLine2D({ blast.x, blast.y }, { FIXED2DBL(v1->x), FIXED2DBL(v1->y) }, { FIXED2DBL(v2->x), FIXED2DBL(v2->y) });
		const double top1 = PlaneZ(sector->ceilingplane, to2d.x, to2d.y);
		double top2 = othersector != NULL ? PlaneZ(othersector->ceilingplane, to2d.x, to2d.y) : top1;
		const double bottom1 = std::fmin(PlaneZ(sector->floorplane, to2d.x, to2d.y), top1);
		double bottom2 = othersector != NULL ? std::fmin(PlaneZ(othersector->floorplane, to2d.x, to2d.y), top2) : bottom1;

		if (line->health && ComputeLineVulnerable(line->special == Line_Horizon, true))
		{
			double z = 0;
			const bool fullHeight = othersector == NULL || (line->flags & ML_BLOCKEVERYTHING) != 0;
			const bool hits = ComputeLineImpactZ(blast.z, top1, bottom1, top2, bottom2, fullHeight, z);
			// [Doruk-Aksoy] UZDoom clamps the other side's opening to its own here, in place, which its 3D floor test below then reads.
			if (!fullHeight)
			{
				top2 = std::fmin(top2, top1);
				bottom2 = std::fmax(bottom2, bottom1);
			}
			if (hits)
			{
				const Vec3 at = { to2d.x, to2d.y, z };
				if (line->healthgroup)
					InsertIfCloser(table, { line->healthgroup, at, line, NULL, -1 }, blast, src, bombdistance);
				else if (ComputeDistance(at, blast) < bombdistance && !ExplosionBlocked(at, blast, src))
					DamageLinedef(line, bombsource, ComputeRadiusDamage(ComputeDistance(at, blast), bombdamage, bombdistance, fulldamagedistance,
						bombsource == bombspot, splash), sd, true);
			}
		}
		if (othersector == NULL)
			continue;
		if (othersector->healthceiling && top2 < top1)
			InsertIfCloser(table, { ComputePartKey(othersector->healthceilinggroup, kPartCeiling, int(othersector - sectors)),
				{ to2d.x, to2d.y, std::fmin(std::fmax(blast.z, top2), top1) }, NULL, othersector, kPartCeiling }, blast, src, bombdistance);
		if (othersector->healthfloor && bottom2 > bottom1)
			InsertIfCloser(table, { ComputePartKey(othersector->healthfloorgroup, kPartFloor, int(othersector - sectors)),
				{ to2d.x, to2d.y, std::fmin(std::fmax(blast.z, bottom1), bottom2) }, NULL, othersector, kPartFloor }, blast, src, bombdistance);
		for (unsigned i = 0; i < othersector->e->XFloor.ffloors.Size(); i++)
		{
			F3DFloor *f = othersector->e->XFloor.ffloors[i];
			if (!(f->flags & FF_EXISTS) || !(f->flags & FF_SOLID) || f->model == NULL || !f->model->health3d)
				continue;
			// [Doruk-Aksoy] Held to the other side's opening, so one above its ceiling or under its floor is passed by.
			const double ftop = std::fmin(std::fmax(PlaneZ(*f->top.plane, to2d.x, to2d.y), bottom2), top2);
			const double fbottom = std::fmin(std::fmax(PlaneZ(*f->bottom.plane, to2d.x, to2d.y), bottom2), top2);
			if (ftop < fbottom)
				continue;
			InsertIfCloser(table, { ComputePartKey(f->model->health3dgroup, kPart3D, int(f->model - sectors)),
				{ to2d.x, to2d.y, std::fmin(std::fmax(blast.z, fbottom), ftop) }, NULL, f->model, kPart3D }, blast, src, bombdistance);
		}
	}

	// [Doruk-Aksoy] Each kept target's damage, in the order found, where UZDoom's map gives its own hash order.
	for (const Nearest &n : table)
	{
		const int damage = ComputeRadiusDamage(ComputeDistance(n.pos, blast), bombdamage, bombdistance, fulldamagedistance, bombsource == bombspot, splash);
		line_t *line = const_cast<line_t *>(static_cast<const line_t *>(n.line));
		if (line != NULL)
			DamageLinedef(line, bombsource, damage, P_PointOnLineSide(ToFixed(n.pos.x), ToFixed(n.pos.y), line), true);
		else
			DamageSector(const_cast<sector_t *>(static_cast<const sector_t *>(n.sector)), bombsource, damage, n.part, true);
	}
}

bool ProjectileHitLinedef(AActor *mo, line_t *line)
{
	if (!g_active || zx::net::InClientMode())
		return false;
	bool hit = false;
	sector_t *blocking3d = Blocking3DFloorAtLine(mo, line);
	if (blocking3d != NULL && blocking3d->health3d > 0)
	{
		DamageSector(blocking3d, mo, MissileDamage(mo), kPart3D, true);
		hit = true;
	}
	const int wside = P_PointOnLineSide(mo->x, mo->y, line);
	side_t *otherside = line->sidedef[!wside];
	if (otherside != NULL)
	{
		sector_t *other = otherside->sector;
		// [Doruk-Aksoy] The planes' heights at the line rather than under the missile, so steep slopes read right.
		const double dx = FIXED2DBL(line->dx), dy = FIXED2DBL(line->dy);
		const double len = std::sqrt(dx * dx + dy * dy);
		const double nx = len != 0 ? dy / len : 0, ny = len != 0 ? -dx / len : 0;
		const Vec3 at = PosOf(mo);
		const double rel = nx * (FIXED2DBL(line->v1->x) - at.x) + ny * (FIXED2DBL(line->v1->y) - at.y);
		const double px = at.x - nx * std::fabs(rel), py = at.y - ny * std::fabs(rel);
		const double floorz = PlaneZ(other->floorplane, px, py), ceilingz = PlaneZ(other->ceilingplane, px, py);
		const double eps = 1.0 / 65536;
		const bool vulnerable = ComputeLineVulnerable(line->special == Line_Horizon, line->sidedef[wside] != NULL);
		if (at.z < floorz + eps && other->healthfloor > 0 && vulnerable)
		{
			DamageSector(other, mo, MissileDamage(mo), kPartFloor, true);
			hit = true;
		}
		if (at.z + FIXED2DBL(mo->height) > ceilingz - eps && other->healthceiling > 0 && vulnerable)
		{
			DamageSector(other, mo, MissileDamage(mo), kPartCeiling, true);
			hit = true;
		}
	}
	if (line->health > 0 && ComputeLineVulnerable(line->special == Line_Horizon, line->sidedef[wside] != NULL))
	{
		DamageLinedef(line, mo, MissileDamage(mo), wside, true);
		hit = true;
	}
	return hit;
}

bool ProjectileHitPlane(AActor *mo, int part)
{
	if (!g_active || zx::net::InClientMode() || part < 0)
		return false;
	sector_t *blocking3d = Blocking3DFloorOnPlane(mo, part);
	if (blocking3d != NULL)
	{
		if (blocking3d->health3d > 0)
		{
			DamageSector(blocking3d, mo, MissileDamage(mo), kPart3D, true);
			return true;
		}
		return false;
	}
	const bool sky = mo->Sector->GetTexture(part == kPartCeiling ? sector_t::ceiling : sector_t::floor) == skyflatnum;
	if (*PartHealth(mo->Sector, part) > 0 && ComputeSectorVulnerable(part, sky))
	{
		DamageSector(mo->Sector, mo, MissileDamage(mo), part, true);
		return true;
	}
	return false;
}

}} // namespace zx::destructible

// [Doruk-Aksoy] UZDoom's SecActDamage/Death Floor/Ceiling/3D (9600-9605): damage is unconditional, so any source runs the special, as their CanTrigger.
#define ZX_DESTRUCTIBLE_ACTION(name, flag) \
	class name : public ASectorAction \
	{ \
		DECLARE_CLASS (name, ASectorAction) \
	public: \
		bool DoTriggerAction (AActor *triggerer, int activationType) \
		{ \
			bool didit = false; \
			if ((activationType & flag) && special && GAMEMODE_IsHandledSpecial (triggerer, special)) \
				didit = !!P_ExecuteSpecial (special, NULL, triggerer, false, args[0], args[1], args[2], args[3], args[4]); \
			return didit | Super::DoTriggerAction (triggerer, activationType); \
		} \
	}; \
	IMPLEMENT_CLASS (name)

ZX_DESTRUCTIBLE_ACTION (ASecActDamageFloor, SECSPAC_DamageFloor)
ZX_DESTRUCTIBLE_ACTION (ASecActDamageCeiling, SECSPAC_DamageCeiling)
ZX_DESTRUCTIBLE_ACTION (ASecActDeathFloor, SECSPAC_DeathFloor)
ZX_DESTRUCTIBLE_ACTION (ASecActDeathCeiling, SECSPAC_DeathCeiling)
ZX_DESTRUCTIBLE_ACTION (ASecActDamage3D, SECSPAC_Damage3D)
ZX_DESTRUCTIBLE_ACTION (ASecActDeath3D, SECSPAC_Death3D)
