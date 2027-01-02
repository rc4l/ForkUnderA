// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] How a polyobject's segs are sorted along the level's BSP, one by one or by the box round them, for linking a polyobject where a frame draws it.

#ifndef ZX_POLYSPLIT_COMPUTE_H
#define ZX_POLYSPLIT_COMPUTE_H

namespace zx { namespace gamecopy {

// [Doruk-Aksoy] A seg sorted wholly to a partition's front or back side, or split by it.
enum { kPolySegFront = 0, kPolySegBack = 1, kPolySegSplit = 2 };

// [Doruk-Aksoy] Where linking sorts a polyobject seg against a partition, given which ends lie on it and the sides of its ends and of the polyobject's center.
int ComputePolySegSide(bool v1On, bool v2On, int side1, int side2, int centerSide);

// [Doruk-Aksoy] The box round some polyobject segs, in fixed-point units.
struct PolyBox
{
	double minX, minY, maxX, maxY;
	// [Doruk-Aksoy] Holds nothing until the first Take.
	PolyBox();
	void Take(double x, double y);
};

// [Doruk-Aksoy] The side of a partition (its start, delta and length) every seg in `box` sorts to, or kPolySegSplit when they must be sorted one by one: the box must clear the partition by `epsilon`, within which ends count as on it, and by what R_PointOnSide rounds off.
int ComputeBoxPartitionSide(const PolyBox &box, double nx, double ny, double ndx, double ndy, double nlen, double epsilon);

}} // namespace zx::gamecopy

#endif // ZX_POLYSPLIT_COMPUTE_H
