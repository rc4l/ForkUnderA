// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_TRACESIZE_COMPUTE_H
#define ZX_TRACESIZE_COMPUTE_H

#include <cstdint>
#include <vector>

namespace zx { namespace acstraces {

// [Doruk-Aksoy] The part enter..exit of the line o + t*d inside a shape; `hit` false when the line misses it.
struct PadSpan
{
	bool hit;
	double enter, exit;
};

// [Doruk-Aksoy] Where the line z0 + t*dz is within [lo, hi]: everywhere or nowhere when it is level.
PadSpan ComputeSlabSpan(double z0, double dz, double lo, double hi);

// [Doruk-Aksoy] The line's span inside a hit shape (its flat sides `radius` from the origin, 4 sides the box) grown by a disc of `pad`, rounded corners and all.
PadSpan ComputePaddedSpan(double ox, double oy, double dx, double dy, double radius, int sides, double pad);

// [Doruk-Aksoy] How far the segment o..o+d is from the hit shape across the ground, 0 when it crosses it.
double ComputeSegmentShapeGap(double ox, double oy, double dx, double dy, double radius, int sides);

// [Doruk-Aksoy] How far the segment z0..z0+dz is from [lo, hi] up or down, 0 when it reaches it.
double ComputeSegmentSlabGap(double z0, double dz, double lo, double hi);

// [Doruk-Aksoy] A thick trace from o along d over t in [0, 1], o across the ground taken from the actor's centre, sweeping an upright cylinder of `pad` and half-height `padZ`.
struct PadTrace
{
	double ox, oy, oz;
	double dx, dy, dz;
	double pad, padZ;
};

// [Doruk-Aksoy] The box a trace meets: its hit shape across the ground and its bottom and top.
struct PadBox
{
	double radius;
	int sides;
	double bottom, top;
};

// [Doruk-Aksoy] Where the swept cylinder first touches the box, whether the centre line itself enters it, and how far the box was from the centre line across the ground and up or down where they touch.
struct PadMeet
{
	bool hit;
	double frac;
	bool direct;
	double gap;
	double gapZ;
};
PadMeet ComputePaddedMeet(const PadTrace &trace, const PadBox &box);

// [Doruk-Aksoy] One blockmap column's run of blocks by0..by1.
struct BlockRun
{
	int bx, by0, by1;
};

// [Doruk-Aksoy] The blocks a segment's `pad` can reach, column by column, inside a blockmap of width x height blocks of `block` from (orgx, orgy).
std::vector<BlockRun> ComputePaddedBlockRuns(double x1, double y1, double dx, double dy, double pad, double orgx, double orgy, double block, int width, int height);

// [Doruk-Aksoy] Whether fua_TracerSize takes a radius and a half-height in ACS fixed point: neither negative nor past 256.0.
bool ComputeTraceSizeValid(int32_t radius, int32_t height);

}} // namespace zx::acstraces

#endif
