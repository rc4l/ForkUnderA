// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/level-edit/levelfollow.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "actor.h"
#include "p_3dfloors.h"
#include "p_local.h"
#include "r_defs.h"
#include "r_state.h"
#include "r_data/r_interpolate.h"
#include "features/level-edit/levelunits.h"

namespace zx { namespace leveledit {

namespace {

const double kRadians = 3.14159265358979323846 / 2147483648.0;

FlatPlace PlaceOf(fixed_t x, fixed_t y, angle_t angle)
{
	return FlatPlace{ Units(x), Units(y), double(angle) * kRadians };
}

angle_t AngleOf(double radians)
{
	return angle_t(int64_t(std::floor(radians / kRadians + 0.5)));
}

// [Doruk-Aksoy] What eases between two tics starts from here, or the picture would slide over the sector on its way.
void StartEasingHere(sector_t &s, int which)
{
	if (s.interpolations[which] != NULL)
		s.interpolations[which]->UpdateInterpolation();
}

void FollowPicture(sector_t &s, int plane, const Motion &m)
{
	const FlatPlace was = PlaceOf(s.GetXOffset(plane), s.GetYOffset(plane), s.GetAngle(plane)), now = ComputeFollowedFlat(was, m);
	s.AddXOffset(plane, Fixed(now.x - was.x));
	s.AddYOffset(plane, Fixed(now.y - was.y));
	if (m.angle != 0)
		s.SetAngle(plane, s.GetAngle(plane, false) + AngleOf(now.angle - was.angle));
	StartEasingHere(s, plane == sector_t::floor ? sector_t::FloorScroll : sector_t::CeilingScroll);
}

// [Doruk-Aksoy] Tilts a sector's slope the way the ground at `at` went; whether it has one there.
bool FollowSlope(sector_t &s, int which, const Motion &m, const Point &at)
{
	auto &plane = s.GetSecPlane(which);
	if (plane.a == 0 && plane.b == 0)
		return false;
	const Slope now = ComputeFollowedSlope(Slope{ Units(plane.a), Units(plane.b), Units(plane.d) }, m, at);
	plane.a = Fixed(now.a);
	plane.b = Fixed(now.b);
	plane.d = Fixed(now.d);
	StartEasingHere(s, which == sector_t::floor ? sector_t::FloorMove : sector_t::CeilingMove);
	s.NoteChanged();
	return true;
}

FlatLook LookOf(sector_t &s, int which)
{
	const auto &plane = s.GetSecPlane(which);
	return FlatLook{ { s.GetTexture(which).GetIndex(), zx::raw(plane.a), zx::raw(plane.b), zx::raw(plane.c), zx::raw(plane.d),
		zx::raw(s.GetXOffset(which)), zx::raw(s.GetYOffset(which)), int64_t(s.GetAngle(which)), zx::raw(s.GetXScale(which)), zx::raw(s.GetYScale(which)) } };
}

// [Doruk-Aksoy] Takes a sector's floor and ceiling along but for one that only goes on with the ground round the group; whether a slope tilted.
bool FollowFlats(int sector, const MovedGroup &g, const std::vector<int> &round, const Point &at, FlatCarries &carried)
{
	bool tilted = false;
	const auto own = carried.find(sector);
	for (int which = sector_t::floor; which <= sector_t::ceiling; which++)
	{
		Motion m = g.motion;
		if (g.home)
		{
			// [Doruk-Aksoy] Only what went along goes back.
			if (own == carried.end())
				continue;
			m = ComputeUndone(own->second[which]);
		}
		else
		{
			std::vector<FlatLook> looks;
			for (int other : round)
				looks.push_back(LookOf(sectors[other], which));
			if (ComputeGoesOn(LookOf(sectors[sector], which), looks))
				continue;
			if (own != carried.end())
				own->second[which] = ComputeJoined(own->second[which], m);
		}
		if (m.dx == 0 && m.dy == 0 && m.angle == 0)
			continue;
		FollowPicture(sectors[sector], which, m);
		tilted = FollowSlope(sectors[sector], which, m, at) || tilted;
	}
	if (g.home)
		carried.erase(sector);
	return tilted;
}

const F3DFloor *FloorOf(int sector, int control)
{
	const TArray<F3DFloor *> &floors = sectors[sector].e->XFloor.ffloors;
	for (unsigned int i = 0; i < floors.Size(); i++)
	{
		if (floors[i]->model == &sectors[control])
			return floors[i];
	}
	return NULL;
}

void FollowGroup(const MovedGroup &g, const MapModel &model, FlatCarries &carried)
{
	std::vector<int> tilted;
	// [Doruk-Aksoy] A corner of each sector, where its slopes keep their height to the last bit however often they turn.
	const auto corner = [&model](int sector) {
		const std::vector<int> &walls = model.LinesOfSector(sector);
		return walls.empty() ? Point{ 0, 0 } : model.SegmentOf(walls[0]).a;
	};
	const std::vector<int> round = model.SectorsRound(g.sectors);
	for (int sector : g.sectors)
	{
		if (FollowFlats(sector, g, round, corner(sector), carried))
			tilted.push_back(sector);
	}
	std::vector<int> controls;
	for (const FollowingFloor &f : model.FloorsFollowing(g.sectors))
	{
		const F3DFloor *const floor = FloorOf(f.sector, f.control);
		if (floor == NULL)
			continue;
		const Motion was = CarryOf(*floor), m = g.home ? ComputeUndone(was) : g.motion;
		SetCarry(f.sector, f.control, g.home ? Motion{ 0, 0, 0, Point{ 0, 0 } } : ComputeJoined(was, m));
		if (!f.sole)
			continue;
		// [Doruk-Aksoy] Nothing else shows this slope, so it can go along whole; one shown elsewhere too stays, being the one plane of both.
		const bool first = std::find(controls.begin(), controls.end(), f.control) == controls.end();
		controls.push_back(f.control);
		const secplane_t &floorplane = sectors[f.control].floorplane, &ceilingplane = sectors[f.control].ceilingplane;
		const bool sloped = floorplane.a != 0 || floorplane.b != 0 || ceilingplane.a != 0 || ceilingplane.b != 0;
		if (first && sloped)
		{
			for (int which = sector_t::floor; which <= sector_t::ceiling; which++)
				FollowSlope(sectors[f.control], which, m, corner(f.sector));
		}
		if (sloped)
			tilted.push_back(f.sector);
	}
	// [Doruk-Aksoy] The bands of light between 3D floors keep copies of the planes.
	for (int sector : tilted)
		P_Recalculate3DFloors(&sectors[sector]);
}

} // namespace

void Follow(const std::vector<MovedGroup> &moved, const MapModel &model, FlatCarries &carried)
{
	for (const MovedGroup &g : moved)
		FollowGroup(g, model, carried);
}

Motion CarryOf(const F3DFloor &floor)
{
	return Motion{ floor.carriedX, floor.carriedY, floor.carriedAngle, Point{ 0, 0 } };
}

Motion CarryIn(int sector, int control)
{
	const F3DFloor *const floor = FloorOf(sector, control);
	return floor != NULL ? CarryOf(*floor) : Motion{ 0, 0, 0, Point{ 0, 0 } };
}

void SetCarry(int sector, int control, const Motion &carry)
{
	TArray<F3DFloor *> &floors = sectors[sector].e->XFloor.ffloors;
	for (unsigned int i = 0; i < floors.Size(); i++)
	{
		if (floors[i]->model != &sectors[control])
			continue;
		floors[i]->carriedX = carry.dx;
		floors[i]->carriedY = carry.dy;
		floors[i]->carriedAngle = carry.angle;
	}
	// [Doruk-Aksoy] features/gamecopy: nothing else about the sector says its 3D floors are to be copied again.
	sectors[sector].floorCarries++;
	sectors[sector].NoteChanged();
}

void PlaceOnFloor(const F3DFloor &floor, const sector_t *model, fixed_t &x, fixed_t &y, angle_t &angle)
{
	// [Doruk-Aksoy] A face that shows its own sector's plane went along with that already.
	if (model != floor.model || (floor.carriedX == 0 && floor.carriedY == 0 && floor.carriedAngle == 0))
		return;
	const FlatPlace now = ComputeFollowedFlat(PlaceOf(x, y, angle), CarryOf(floor));
	x = Fixed(now.x);
	y = Fixed(now.y);
	angle = AngleOf(now.angle);
}

}} // namespace zx::leveledit
