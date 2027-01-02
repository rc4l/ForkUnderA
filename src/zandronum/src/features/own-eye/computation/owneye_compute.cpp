// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/own-eye/computation/owneye_compute.h"

#include "features/warp/computation/warp_compute.h"

#include <cmath>
#include <cstdlib>

namespace zx { namespace owneye {

Track ComputeTrackStep(const Track &shown, const Place &next, bool jumped)
{
	return { jumped ? next : shown.to, next };
}

Track ComputeTrackHeld(const Track &shown, uint32_t angle, int32_t pitch)
{
	Place still = shown.to;
	still.angle = angle;
	still.pitch = pitch;
	return { still, still };
}

Carried ComputeWarpCarried(int flags, bool ontoBody, Carried reference)
{
	if (flags & (warp::kAbsolutePosition | warp::kTestOnly)) return kNotCarried;
	if (!ontoBody) return reference;
	const bool ownDirections = (flags & (warp::kAbsoluteOffset | warp::kAbsoluteAngle | warp::kUseCallerAngle)) != 0;
	return ownDirections ? kCarried : kCarriedTurning;
}

uint32_t ComputeCarriedNote(int maptime, Carried kind)
{
	return kind == kNotCarried ? 0u : (uint32_t(maptime) << 2) | uint32_t(kind);
}

Carried ComputeCarriedAt(uint32_t note, int maptime, int slack)
{
	if (note == 0) return kNotCarried;
	const uint32_t age = ((uint32_t(maptime) << 2) - (note & ~3u)) >> 2;
	return age <= uint32_t(slack) ? Carried(note & 3u) : kNotCarried;
}

Place ComputeCarriedEnd(const Place &item, const Place &body, const Place &eye, uint32_t turn)
{
	Place out = item;
	const int64_t dx = item.x - body.x, dy = item.y - body.y;
	int64_t tx = dx, ty = dy;
	if (turn != 0)
	{
		const double a = double(int32_t(turn)) * (3.14159265358979323846 / 2147483648.0), c = std::cos(a), s = std::sin(a);
		tx = std::llround(double(dx) * c - double(dy) * s);
		ty = std::llround(double(dx) * s + double(dy) * c);
	}
	out.x = eye.x + tx;
	out.y = eye.y + ty;
	out.z = eye.z + (item.z - body.z);
	out.angle = item.angle + turn;
	return out;
}

uint32_t ComputeStartFacing(const Place &from, const Place &to, const Place &bodyFrom, const Place &bodyTo, uint32_t last, uint32_t now)
{
	// [Doruk-Aksoy] A thousandth of a unit, past the rounding a stick's start goes through.
	const int64_t near = 64;
	const int64_t dx = (to.x - from.x) - (bodyTo.x - bodyFrom.x), dy = (to.y - from.y) - (bodyTo.y - bodyFrom.y);
	return std::llabs(dx) <= near && std::llabs(dy) <= near ? now : last;
}

uint32_t ComputeCarriedTurn(Carried kind, uint32_t facing, uint32_t view, uint32_t portalTurn)
{
	return kind == kCarriedTurning ? view - facing : portalTurn;
}

double ComputeReleaseShare(int tics)
{
	return tics <= 0 ? 1.0 : tics >= kReleaseTics ? 0.0 : 1.0 - double(tics) / kReleaseTics;
}

void ComputePlaced(Placements &p, int maptime)
{
	const int since = maptime - p.last;
	if (since == 0) return;
	if (since > 0 && since <= kPlacedAgainTics) p.until = maptime + kPlacedHoldTics;
	p.last = maptime;
}

bool ComputeHeldOff(const Placements &p, int maptime)
{
	// [Doruk-Aksoy] A new level counts its tics from the start again, where an old hold means nothing.
	return maptime < p.until && p.until - maptime <= kPlacedHoldTics;
}

double ComputeEyeWaitMs(bool lastCame)
{
	return lastCame ? kMostEyeWaitMs : 0.0;
}

}} // namespace zx::owneye
