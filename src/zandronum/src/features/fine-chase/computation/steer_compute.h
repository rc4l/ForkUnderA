// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] How a walker of A_fua_Chase steers: how far it turns and strides in a step, how its heading sways and which side it goes round something by.
#ifndef ZX_FINECHASE_STEER_COMPUTE_H
#define ZX_FINECHASE_STEER_COMPUTE_H

#include <cstdint>

namespace zx { namespace finechase {

// [Doruk-Aksoy] Angles are whole turns of 2^32, as the engine's angle_t.
const uint32_t kDegree = 11930465;

// [Doruk-Aksoy] The facing after turning towards wanted by at most this much, the short way round.
uint32_t ComputeTurned(uint32_t facing, uint32_t wanted, uint32_t most);
// [Doruk-Aksoy] How far apart two facings are.
uint32_t ComputeApart(uint32_t a, uint32_t b);
// [Doruk-Aksoy] How far off a point is, where P_AproxDistance is up to an eighth over and so would keep a walker nearer than asked.
int64_t ComputeAway(int64_t dx, int64_t dy);

// [Doruk-Aksoy] How much of its speed a walker still this far from facing its way strides with, 256 for all of it: all within an eighth of a turn and none past a third, where it turns on the spot, unless it keeps at least so much of it, as one that banks does (kBankStride).
const int kBankStride = 160;
int ComputeStride(uint32_t apart, int least = 0);
// [Doruk-Aksoy] The same near its point, so one that turns too slowly for its speed does not circle it: distance and stride in the same units, turn what it turns in a step.
int ComputeStrideNear(uint32_t apart, uint32_t turn, int64_t distance, int64_t stride, int least = 0);

// [Doruk-Aksoy] A smooth sway of a heading, two slow waves of the walker's own length and start added, never past most either way.
int32_t ComputeSway(uint32_t seed, int tic, int32_t most);
// [Doruk-Aksoy] How far it may sway with this far to go, in map units: less and less within reach.
int32_t ComputeSwayMost(int32_t most, int64_t distance, int64_t reach);

// [Doruk-Aksoy] The headings to try in turn round something, as offsets from the wanted one: wider and wider on the side it goes round by, then the other side.
const int kDetours = 8;
int32_t ComputeDetour(int side, int k);
// [Doruk-Aksoy] The two steps along one axis alone that take a walker along a wall towards an offset, the longer first and none longer than the stride; one under a map unit is no step.
struct Slides
{
	int64_t x[2], y[2];
	int count;
};
Slides ComputeSlides(int64_t dx, int64_t dy, int64_t stride);
// [Doruk-Aksoy] Whether a walker refused every heading this many calls in a row looks round again: at first always, then one call in four by the roll, since by the clock one whose steps keep to a beat could miss its turn for good.
bool ComputeLooksRound(int stuck, int roll);
// [Doruk-Aksoy] Whether it tries this detour: among others in its way it steps back from where it wants to go once in eight rolls, and else waits.
bool ComputeTries(int32_t detour, bool amongOthers, int roll);
// [Doruk-Aksoy] How many calls a walker refused every heading this many calls in a row gives to settling the jam, 0 while it still waits for the others to walk on.
int ComputeJamCalls(int stuck, bool amongOthers, int roll);
// [Doruk-Aksoy] Whether it picks a side anew, having none or having walked freely for so many calls since the last thing in its way.
bool ComputePicksSide(int side, int freeCalls);
// [Doruk-Aksoy] The offset it keeps once a detour has served its time, straighter by half each step and none once small.
int32_t ComputeEased(int32_t detour);

// [Doruk-Aksoy] Where a walker is headed, kept between its chase calls: the point in sixteenths unless it goes for its target itself, and the detour round something it is on.
struct Course
{
	int32_t x, y;
	int32_t detour;
	uint8_t calls;		// left until it looks at the map again
	uint8_t hold;		// left before the detour eases
	int8_t side;		// it goes round by, 0 for none yet
	uint8_t stuck;		// calls in a row that every heading was refused
	uint8_t free;		// calls in a row it walked where it wanted
	uint8_t jam;		// calls left that it settles a jam by the smart chase's right of way
	bool direct, tight;
	bool through;		// its point is the middle of a mouth, which its way leads through
	int8_t gap;			// the direction of the narrow gap its point leads through, 8 for none
	bool awake;			// it chased already, so its first frame is picked
	bool backing;		// away from a target nearer than it keeps
	int8_t legSide;		// it sidesteps to, 0 for none
	uint8_t aim;		// calls left to line its shot up, 0 while it does not
	int32_t legUntil, backUntil;	// level times
	uint16_t roam, dodger;	// its places among those that roam (roam.h) and dodge (dodge.h), 0 for none
	bool leans;			// off the straight line to its target there is room to its own side
	bool diving;		// a flyer comes down on its target
	int32_t height, heightUntil;	// it flies at, in sixteenths, and the level time that holds until
	int32_t aheadFloor, aheadCeiling;	// the highest and the lowest on the mapped way it follows, both 0 without one
	// [Doruk-Aksoy] The way a diver flies off by after its dive, while it does.
	uint32_t peel = 0;
	bool peels = false;
	int32_t climb;		// a tic, raw 16.16
	int32_t due;		// the level time it should be at its height
	int32_t spin, spinTic;	// how fast one that banks turns a tic, and the level time of that turn
	int32_t diveUntil;	// the level time its dive ends, or the next may begin
};

}} // namespace zx::finechase

#endif // ZX_FINECHASE_STEER_COMPUTE_H
