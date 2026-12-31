// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] How a flyer of A_fua_Chase rises, sinks and dives in smooth curves, and how one leans into its turns.
#ifndef ZX_FINECHASE_FLY_COMPUTE_H
#define ZX_FINECHASE_FLY_COMPUTE_H

#include <cstdint>

namespace zx { namespace finechase {

// [Doruk-Aksoy] Its climb a tic after one that brings it nearer to a height this far up, never faster than most: it gathers speed over some tics and slows before it is there, all raw 16.16.
int64_t ComputeClimb(int64_t climb, int64_t gap, int64_t most);

// [Doruk-Aksoy] The fastest it rises or sinks for a height this far off to be reached in so many tics, between a least and a most.
int64_t ComputeClimbMost(int64_t gap, int tics, int64_t least, int64_t most);
// [Doruk-Aksoy] The tics it has to reach its height when what asks for it is so far ahead at this pace a tic, some of them kept in hand to slow down in.
const int kMostClimbTics = 1050;
int ComputeClimbTics(int64_t ahead, int64_t pace);

// [Doruk-Aksoy] The height to fly at for one it wants, with the highest floor and the lowest ceiling on its way: over the floor first where not both fit.
int64_t ComputeFlyHeight(int64_t wanted, int64_t floor, int64_t ceiling, int64_t height, int64_t margin);

// [Doruk-Aksoy] Whether one that cruises this high over its target starts its dive, from so far off and seeing it: not from too near to come down in time.
bool ComputeDives(int64_t distance, int64_t cruise, bool sees);
// [Doruk-Aksoy] Whether one that is not diving flies off from its target, as it could not dive from so near: further while it still climbs back from a dive.
bool ComputePeels(int64_t distance, int64_t cruise, bool climbsBack);
const int kPeelWays = 8;
// [Doruk-Aksoy] Its ways to fly off by, straight on first and then further and further to both sides, as angle_t.
uint32_t ComputePeelWay(int way);
// [Doruk-Aksoy] The first of them with enough room, else the one with the most.
int ComputePeelPick(const int64_t (&room)[kPeelWays], int64_t enough);
const int kMostDiveTics = 140;
// [Doruk-Aksoy] How long a dive takes to come to a target so far off at this pace a tic.
int ComputeDiveTics(int64_t distance, int64_t pace);

// [Doruk-Aksoy] How fast a banking flyer turns a tic in a step of so many, angle_t's units: it gathers its turn over sixteen tics up to most, and eases out of it as it comes round.
int32_t ComputeSpin(int32_t spin, int32_t apart, int32_t most, int tics);

// [Doruk-Aksoy] Which way a banking flyer turns to: along the narrow gap it goes through (8 for none), as the point that lines it up there may lie to its side, else to its point.
uint32_t ComputeFlyFacing(int gap, uint32_t to);

// [Doruk-Aksoy] A lean kept from tic to tic: which way it was last drawn facing, how fast it has turned of late and how far it leans, angle_t's units.
struct Bank
{
	uint32_t facing = 0;
	int32_t rate = 0, lean = 0, before = 0;
	int tic = -1;
};
// [Doruk-Aksoy] The most tics it may go undrawn and lean on, its turn meanwhile taken as an even one.
const int kMostUndrawnTics = 8;
// [Doruk-Aksoy] The lean on a tic it is drawn facing this way, into its turn since it was last drawn and never past most: all of it at six degrees a tic, and changed by a tenth of it a tic at most.
Bank ComputeBank(Bank bank, uint32_t facing, int32_t most, int tic);

}} // namespace zx::finechase

#endif // ZX_FINECHASE_FLY_COMPUTE_H
