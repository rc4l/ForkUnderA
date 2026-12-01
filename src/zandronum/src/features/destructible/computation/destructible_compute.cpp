// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/destructible/computation/destructible_compute.h"

#include <cmath>

namespace zx { namespace destructible {

static double Clamp(double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }

std::vector<GroupStart> ComputeGroupStarts(const std::vector<GroupMember> &members)
{
	std::vector<GroupStart> out;
	for (const GroupMember &m : members)
	{
		if (m.group <= 0)
			continue;
		GroupStart *found = nullptr;
		for (GroupStart &g : out)
			if (g.id == m.group) { found = &g; break; }
		if (found == nullptr)
		{
			out.push_back({ m.group, m.health, false });
			continue;
		}
		if (found->health != m.health)
		{
			found->mismatched = true;
			if (m.health > found->health)
				found->health = m.health;
		}
	}
	return out;
}

DamageStep ComputeDamage(int health, int damage)
{
	if (damage <= 0)
		return { health, false, false };
	int after = health - damage;
	if (after < 0)
		after = 0;
	return { after, true, after == 0 };
}

int ComputeLineActivation(int activation, bool died, int spacDamage, int spacDeath)
{
	if (!((activation & spacDamage) || ((activation & spacDeath) && died)))
		return 0;
	int on = spacDamage;
	if (died)
		on |= spacDeath;
	return on & activation;
}

bool ComputeLineVulnerable(bool horizon, bool sideExists)
{
	return !horizon && sideExists;
}

bool ComputeSectorVulnerable(int part, bool skyFlat)
{
	return part == kPart3D || !skyFlat;
}

int ComputeTierPart(bool lowerTier, bool upperTier)
{
	if (upperTier)
		return kPartCeiling;
	if (lowerTier)
		return kPartFloor;
	return -1;
}

int ComputePartKey(int group, int part, int sectornum)
{
	if (group > 0)
		return group;
	const unsigned own = (unsigned)sectornum & 0x0FFFFFFFu;
	const unsigned bit = part == kPartCeiling ? 0x80000000u : part == kPartFloor ? 0x40000000u : 0x20000000u;
	return (int)(bit | own);
}

Vec2 ComputeClosestPointOnLine2D(Vec2 x, Vec2 p1, Vec2 p2)
{
	const Vec2 p2p1 = { p2.x - p1.x, p2.y - p1.y };
	const Vec2 xp1 = { x.x - p1.x, x.y - p1.y };
	double r = p2p1.x * xp1.x + p2p1.y * xp1.y;
	const double len = std::sqrt(p2p1.x * p2p1.x + p2p1.y * p2p1.y);
	r /= len;
	if (r < 0)
		return p1;
	if (r > len)
		return p2;
	// [Doruk-Aksoy] p2p1.Unit() as UZDoom's TVector2: scaled by the reciprocal of its length.
	const double inv = 1.0 / len;
	return { p1.x + p2p1.x * inv * r, p1.y + p2p1.y * inv * r };
}

double ComputeDistance(Vec3 a, Vec3 b)
{
	const double dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
	return std::sqrt(dx * dx + dy * dy + dz * dz);
}

int ComputeRadiusDamage(double dist, int bombdamage, double bombdistance, double fulldamagedistance, bool sourceIsSpot, float splashfactor)
{
	if (!(dist < bombdistance))
		return 0;
	const double span = bombdistance - fulldamagedistance;
	int damage;
	if (span > 0)
	{
		const double inv = 1.0 / span;
		const double d = Clamp(dist - fulldamagedistance, 0.0, dist);
		damage = (int)((double)bombdamage * (1.0 - d * inv));
	}
	else
		damage = bombdamage;
	if (sourceIsSpot)
		damage = (int)(damage * splashfactor);
	return damage;
}

bool ComputeLineImpactZ(double bombz, double zTop1, double zBottom1, double zTop2, double zBottom2, bool fullHeight, double &z)
{
	z = Clamp(bombz, zBottom1, zTop1);
	if (fullHeight)
		return true;
	if (zTop2 > zTop1)
		zTop2 = zTop1;
	if (zBottom2 < zBottom1)
		zBottom2 = zBottom1;
	if (bombz <= zTop2 && bombz >= zBottom2)
		z = (zTop2 - bombz < bombz - zBottom2) ? zTop2 : zBottom2;
	else if (bombz < zBottom2 && bombz >= zBottom1)
		z = Clamp(bombz, zBottom1, zBottom2);
	else if (bombz > zTop2 && bombz <= zTop1)
		z = Clamp(bombz, zTop2, zTop1);
	else
		return false;
	return true;
}

void ComputeMarkCells(std::vector<unsigned char> &cells, int width, int height, int x0, int x1, int y0, int y1)
{
	if ((int)cells.size() != width * height)
		return;
	for (int y = y0 < 0 ? 0 : y0; y <= y1 && y < height; y++)
		for (int x = x0 < 0 ? 0 : x0; x <= x1 && x < width; x++)
			cells[y * width + x] = 1;
}

bool ComputeAnyCellSet(const std::vector<unsigned char> &cells, int width, int height, int x0, int x1, int y0, int y1)
{
	if ((int)cells.size() != width * height)
		return true;
	for (int y = y0 < 0 ? 0 : y0; y <= y1 && y < height; y++)
		for (int x = x0 < 0 ? 0 : x0; x <= x1 && x < width; x++)
			if (cells[y * width + x])
				return true;
	return false;
}

void ComputeKeepNearest(std::vector<Nearest> &table, const Nearest &found, Vec3 blast)
{
	for (Nearest &n : table)
	{
		if (n.key != found.key)
			continue;
		if (ComputeDistance(n.pos, blast) > ComputeDistance(found.pos, blast))
			n = found;
		return;
	}
	table.push_back(found);
}

}} // namespace zx::destructible
