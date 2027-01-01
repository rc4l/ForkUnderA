// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/level-edit/levelpush.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

#include "actor.h"
#include "m_bbox.h"
#include "p_local.h"
#include "r_defs.h"
#include "r_state.h"
#include "p_3dfloors.h"
#include "features/level-edit/levelunits.h"
#include "features/level-geometry/levelgeometry.h"

namespace zx { namespace leveledit {

namespace {

std::unordered_map<unsigned int, Ride> g_rides;

bool FitsAt(const AActor *a, const Point &at, fixed_t z)
{
	using levelgeometry::ComputeUnitsToAcs;
	return levelgeometry::PointFits(ComputeUnitsToAcs(at.x), ComputeUnitsToAcs(at.y), ComputeUnitsToAcs(Units(z)), ComputeUnitsToAcs(Units(a->radius)), ComputeUnitsToAcs(Units(a->height)));
}

// [Doruk-Aksoy] The highest thing to stand on in a sector that is no higher than z, a solid 3D floor or else its own floor.
fixed_t Footing(const sector_t *sector, fixed_t x, fixed_t y, fixed_t z)
{
	fixed_t best = sector->floorplane.ZatPoint(x, y);
	for (unsigned int i = 0; i < sector->e->XFloor.ffloors.Size(); i++)
	{
		const F3DFloor *const f = sector->e->XFloor.ffloors[i];
		if ((f->flags & (FF_EXISTS | FF_SOLID)) != (FF_EXISTS | FF_SOLID))
			continue;
		const fixed_t top = f->top.plane->ZatPoint(x, y);
		if (top > best && top <= z)
			best = top;
	}
	return best;
}

// [Doruk-Aksoy] The height an actor has at a point: the floor's when it is a step up or it stood on one.
fixed_t HeightAt(const AActor *a, const Point &at, bool stood)
{
	const fixed_t x = Fixed(at.x), y = Fixed(at.y);
	if (stood)
		return Footing(P_PointInSector(x, y), x, y, a->z + a->MaxStepHeight);
	const fixed_t floor = P_PointInSector(x, y)->floorplane.ZatPoint(x, y);
	return (floor > a->z && floor <= a->z + a->MaxStepHeight) ? floor : a->z;
}

// [Doruk-Aksoy] An actor with its edge over a step it could climb fits there too, and stands on that step then.
bool FitsThere(const AActor *a, const Point &at, bool stood)
{
	const fixed_t z = HeightAt(a, at, stood);
	return FitsAt(a, at, z) || FitsAt(a, at, z + a->MaxStepHeight);
}

void PutAt(AActor *a, const Point &at, bool stood)
{
	a->SetOrigin(Fixed(at.x), Fixed(at.y), HeightAt(a, at, stood));
	P_FindFloorCeiling(a);
	if (a->z < a->floorz && a->floorz <= a->z + a->MaxStepHeight)
		a->z = a->floorz;
}

bool Overlap(const AActor *a, const Point &at, const AActor *b)
{
	const double reach = Units(a->radius) + Units(b->radius);
	return std::fabs(Units(b->x) - at.x) < reach && std::fabs(Units(b->y) - at.y) < reach && a->z < b->z + b->height && b->z < a->z + a->height;
}

bool Solid(const AActor *a)
{
	return (a->flags & MF_SOLID) != 0 && !(a->flags & (MF_NOCLIP | MF_NOBLOCKMAP | MF_NOSECTOR)) && !(a->flags2 & MF2_THRUACTORS);
}

// [Doruk-Aksoy] Whether something moved into it makes way.
bool Yields(const AActor *a)
{
	return a->player != NULL || (a->flags3 & MF3_ISMONSTER) || (a->flags2 & MF2_PUSHABLE);
}

class ActorWorld : public PushWorld
{
public:
	int Number(AActor *a)
	{
		const std::vector<AActor *>::iterator at = std::find(m_actors.begin(), m_actors.end(), a);
		if (at != m_actors.end())
			return int(at - m_actors.begin());
		m_actors.push_back(a);
		return int(m_actors.size()) - 1;
	}
	Body At(int body) const override
	{
		const AActor *const a = m_actors[body];
		return Body{ Point{ Units(a->x), Units(a->y) }, Units(a->radius) };
	}
	bool Fits(int body, const Point &at) const override
	{
		AActor *const a = m_actors[body];
		if (!FitsThere(a, at, false))
			return false;
		// [Doruk-Aksoy] One it already stood in is no more in the way than it was.
		const Point from = At(body).at;
		for (AActor *other : Others(a, at))
		{
			if (!Yields(other) && !Overlap(a, from, other))
				return false;
		}
		return true;
	}
	std::vector<int> InWay(int body, const Point &at) const override
	{
		std::vector<int> found;
		for (AActor *other : Others(m_actors[body], at))
		{
			if (Yields(other))
				found.push_back(const_cast<ActorWorld *>(this)->Number(other));
		}
		return found;
	}
	void Put(int body, const Point &at) override { PutAt(m_actors[body], at, false); }

private:
	static std::vector<AActor *> Others(AActor *a, const Point &at)
	{
		std::vector<AActor *> found;
		if (!Solid(a))
			return found;
		FBlockThingsIterator it(FBoundingBox(Fixed(at.x), Fixed(at.y), a->radius + MAXRADIUS));
		while (AActor *other = it.Next())
		{
			if (other != a && Solid(other) && Overlap(a, at, other))
				found.push_back(other);
		}
		return found;
	}

	std::vector<AActor *> m_actors;
};

bool Meets(const AActor *a, const Box &box)
{
	const double x = Units(a->x), y = Units(a->y), r = Units(a->radius);
	return x + r > box.left && x - r < box.right && y + r > box.low && y - r < box.high;
}

} // namespace

namespace {

// [Doruk-Aksoy] Whether what moves has its floor level with the ground all round it, which then stays where it is.
bool IsLevel(const std::vector<int> &group)
{
	const auto moves = [&group](const sector_t *s) { return s != NULL && std::find(group.begin(), group.end(), int(s - sectors)) != group.end(); };
	for (int i : group)
	{
		for (int k = 0; k < sectors[i].linecount; k++)
		{
			const line_t &l = *sectors[i].lines[k];
			const sector_t *const other = l.frontsector == &sectors[i] ? l.backsector : l.frontsector;
			if (!moves(other) && (other == NULL || other->floorplane.ZatPoint(l.v1) != sectors[i].floorplane.ZatPoint(l.v1)))
				return false;
		}
	}
	return true;
}

// [Doruk-Aksoy] Whether a sector is only its solid 3D floors, its own floor level with the ground all round it, so what stands on that ground stays there.
bool IsSlab(const sector_t &sector)
{
	const TArray<F3DFloor *> &floors = sector.e->XFloor.ffloors;
	bool solid = false;
	for (unsigned int i = 0; i < floors.Size(); i++)
		solid = solid || (floors[i]->flags & (FF_EXISTS | FF_SOLID)) == (FF_EXISTS | FF_SOLID);
	for (int i = 0; i < sector.linecount && solid; i++)
	{
		const line_t &l = *sector.lines[i];
		const sector_t *const other = l.frontsector == &sector ? l.backsector : l.frontsector;
		solid = other != NULL && other->floorplane.ZatPoint(l.v1) == sector.floorplane.ZatPoint(l.v1);
	}
	return solid;
}

} // namespace

std::vector<Rider> FindRiders(const std::vector<MovedGroup> &moved)
{
	std::vector<Rider> riders;
	for (size_t g = 0; g < moved.size(); g++)
	{
		std::vector<int> there;
		for (int i : moved[g].sectors)
		{
			if (i < numsectors && !moved[g].home)
				there.push_back(i);
		}
		const bool level = IsLevel(there);
		for (int i : there)
		{
			const sector_t &sector = sectors[i];
			const bool slab = level && IsSlab(sector);
			for (AActor *a = sector.thinglist; a != NULL; a = a->snext)
			{
				const bool grounded = slab && a->z <= sector.floorplane.ZatPoint(a->x, a->y);
				if (!grounded && a->z <= Footing(&sector, a->x, a->y, a->z) && !(a->flags & MF_NOBLOCKMAP))
					riders.push_back(Rider{ a, int(g), false });
			}
		}
	}
	return riders;
}

void Carry(std::vector<Rider> &riders, const std::vector<MovedGroup> &moved)
{
	for (Rider &r : riders)
	{
		const Motion &m = moved[r.group].motion;
		Point to = ComputeMoved(Point{ Units(r.actor->x), Units(r.actor->y) }, m);
		if (!FitsThere(r.actor, to, true))
		{
			// [Doruk-Aksoy] Its square doesn't turn with it, so by a wall that does its corner needs a little room.
			const std::vector<Point> near = ComputeNudges(to);
			const auto spot = std::find_if(near.begin(), near.end(), [&r](const Point &p) { return FitsThere(r.actor, p, true); });
			if (spot == near.end())
				continue;
			to = *spot;
		}
		const fixed_t x = r.actor->x, y = r.actor->y;
		const angle_t turn = angle_t(int64_t(m.angle / 3.14159265358979323846 * 2147483648.0));
		PutAt(r.actor, to, true);
		r.carried = true;
		r.actor->angle += turn;
		r.actor->PrevX += r.actor->x - x;
		r.actor->PrevY += r.actor->y - y;
		r.actor->PrevAngle += turn;
		Ride &ride = g_rides[r.actor->rcSerial];
		ride.x += r.actor->x - x;
		ride.y += r.actor->y - y;
		ride.angle += turn;
	}
}

Ride RideOf(unsigned int id)
{
	const auto found = g_rides.find(id);
	return found != g_rides.end() ? found->second : Ride{ 0, 0, 0 };
}

void ForgetRides()
{
	g_rides.clear();
}

std::vector<SweptWall> FindSweptWalls(const MapModel &model, const std::vector<Point> &taken, const std::vector<TreeMove> &moves)
{
	std::vector<SweptWall> walls;
	for (const TreeMove &m : moves)
	{
		const ModelLine &l = model.lines[m.line];
		const Segment was = m.made ? Segment{ taken[l.v1], taken[l.v2] } : m.was, now = m.gone ? m.was : model.SegmentOf(m.line);
		Box box = ComputeBoxOf(was);
		ComputeWiden(box, now.a);
		ComputeWiden(box, now.b);
		if (!m.over.empty())
		{
			// [Doruk-Aksoy] The corner all the sector's walls reach for, so between them the boxes cover its ground.
			Box ground = box;
			for (const Point &p : m.over)
				ComputeWiden(ground, p);
			walls.push_back(SweptWall{ ground, -1, MovedWall{ was, now } });
		}
		const bool still = was.a.x == now.a.x && was.a.y == now.a.y && was.b.x == now.b.x && was.b.y == now.b.y;
		if (!m.gone && (m.made || !still))
			walls.push_back(SweptWall{ box, m.line, MovedWall{ was, now } });
	}
	return walls;
}

bool MeetsAny(const AActor *actor, const std::vector<SweptWall> &walls)
{
	return std::any_of(walls.begin(), walls.end(), [actor](const SweptWall &w) { return Meets(actor, w.box); });
}

void PushClear(const std::vector<AActor *> &actors, const std::vector<SweptWall> &walls, const std::vector<Rider> &riders, const std::vector<MovedGroup> &moved)
{
	ActorWorld world;
	// [Doruk-Aksoy] The walls of the sectors that carried an actor went with it, so they never came at it.
	const auto cameAlong = [&riders, &moved](const AActor *a, int line) {
		return std::any_of(riders.begin(), riders.end(), [a, line, &moved](const Rider &r) {
			const std::vector<int> &group = moved[r.group].sectors;
			return r.carried && r.actor == a && std::any_of(group.begin(), group.end(), [line](int s) { return lines[line].frontsector == &sectors[s] || lines[line].backsector == &sectors[s]; });
		});
	};
	struct Pushed
	{
		AActor *actor;
		std::vector<MovedWall> walls;
		double way;
	};
	std::vector<Pushed> pushed;
	for (AActor *a : actors)
	{
		if ((a->flags & (MF_NOSECTOR | MF_NOBLOCKMAP)) || !MeetsAny(a, walls))
			continue;
		P_FindFloorCeiling(a);
		if (!(a->flags & (MF_SOLID | MF_SHOOTABLE | MF_SPECIAL | MF_CORPSE)) || (a->flags & MF_NOCLIP))
			continue;
		std::vector<MovedWall> pushing;
		for (const SweptWall &w : walls)
		{
			if (w.line >= 0 && Meets(a, w.box) && !cameAlong(a, w.line) && levelgeometry::LineStops(a, w.line))
				pushing.push_back(w.wall);
		}
		const Body from = { Point{ Units(a->x), Units(a->y) }, Units(a->radius) };
		const Point to = ComputeClearOf(from, pushing);
		if (to.x != from.at.x || to.y != from.at.y)
			pushed.push_back(Pushed{ a, pushing, std::hypot(to.x - from.at.x, to.y - from.at.y) });
	}
	// [Doruk-Aksoy] The one the wall went furthest into goes first, taking those ahead of it along.
	std::stable_sort(pushed.begin(), pushed.end(), [](const Pushed &a, const Pushed &b) { return a.way > b.way; });
	for (const Pushed &p : pushed)
	{
		AActor *const a = p.actor;
		// [Doruk-Aksoy] From where it is now, as one before it may have pushed it on already.
		const int body = world.Number(a);
		const Body from = world.At(body);
		const Point to = ComputeClearOf(from, p.walls);
		if ((to.x == from.at.x && to.y == from.at.y) || ComputePush(world, body, to))
			continue;
		// [Doruk-Aksoy] With no way for what is behind it to make room it stands among them, and with a wall there too it takes the nearest free spot.
		if (FitsThere(a, to, false))
		{
			PutAt(a, to, false);
			continue;
		}
		for (const Point &spot : ComputePushSpots(from.at, Point{ to.x - from.at.x, to.y - from.at.y }, from.radius))
		{
			if (FitsThere(a, spot, false))
			{
				PutAt(a, spot, false);
				break;
			}
		}
	}
}

}} // namespace zx::leveledit
