// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] What a moved sector takes along besides its walls: its flats' pictures, its slopes and the 3D floors shown in it.

#ifndef ZX_LEVELFOLLOW_H
#define ZX_LEVELFOLLOW_H

#include <array>
#include <map>
#include <vector>

#include "r_defs.h"
#include "features/level-edit/computation/leveledit_compute.h"

struct F3DFloor;

namespace zx { namespace leveledit {

// [Doruk-Aksoy] Each sector that was moved or turned, with how far its floor and its ceiling went along in all.
typedef std::map<int, std::array<Motion, 2>> FlatCarries;

// [Doruk-Aksoy] A sector and all in it moved or turned by one call, or some of any that are home again.
struct MovedGroup
{
	std::vector<int> sectors;
	Motion motion;
	bool home;
};
void Follow(const std::vector<MovedGroup> &moved, const MapModel &model, FlatCarries &carried);

// [Doruk-Aksoy] How far the sector a 3D floor is in has carried it, and the same for every part `control` has there.
Motion CarryOf(const F3DFloor &floor);
Motion CarryIn(int sector, int control);
void SetCarry(int sector, int control, const Motion &carry);

// [Doruk-Aksoy] Where a 3D floor's picture lies, given where `model`'s plane has it: it goes with the sector it is in though its control sector stays.
void PlaceOnFloor(const F3DFloor &floor, const sector_t *model, fixed_t &x, fixed_t &y, angle_t &angle);

}} // namespace zx::leveledit

#endif
