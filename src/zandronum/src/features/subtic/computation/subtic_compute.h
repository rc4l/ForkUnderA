// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Sub-tic frame durations: frames lasting a fraction of a tic, and speed factors that stretch them, all in integer 16.16 so every machine agrees.

#ifndef ZX_SUBTIC_COMPUTE_H
#define ZX_SUBTIC_COMPUTE_H

#include <cstdint>

namespace zx { namespace subtic {

// [Doruk-Aksoy] One tic in the 16.16 units durations, fractions, carries and factors are kept in.
const int32_t kOne = 65536;
// [Doruk-Aksoy] The shortest a frame with a positive authored duration lasts after scaling, so a loop of tiny frames runs at most 64 times a tic.
const int32_t kMinScaled = kOne / 64;
// [Doruk-Aksoy] The range a speed factor is clamped to, 0.05 to 20.
const int32_t kMinFactor = 3277;
const int32_t kMaxFactor = 20 * kOne;
// [Doruk-Aksoy] The longest a duration can be authored, as FState keeps whole tics in a SWORD.
const int kMaxWholeTics = 32767;

// [Doruk-Aksoy] How many tics a frame rests, and how far into the next frame's time it ran.
struct FrameTics
{
	int tics;
	int carry;
};

// [Doruk-Aksoy] A frame of duration (16.16 tics, negative for forever) under factor, entered carry into its time; a result of 0 tics passes it through.
FrameTics ComputeFrameTics(int64_t duration, int32_t factor, int carry);

// [Doruk-Aksoy] A 16.16 duration under factor, never shorter than kMinScaled; none and forever stay as they are.
int64_t ComputeScaledDuration(int64_t duration, int32_t factor);

// [Doruk-Aksoy] Whole tics and a fraction as one 16.16 duration, -1 staying negative.
int64_t ComputeRawDuration(int wholeTics, int frac);

// [Doruk-Aksoy] Whether entering a frame needs ComputeFrameTics, or today's whole tics are exact.
bool ComputeNeedsSubTic(int frac, int32_t factor, int carry);

// [Doruk-Aksoy] Whether a frame lasts any time as authored (FState::IsTimed), a fraction of a tic counting, a forever frame too.
inline bool ComputeFrameTimed(int tics, int ticRange, int ticFrac)
{
	return (tics != 0) || (ticRange != 0) || (ticFrac != 0);
}

// [Doruk-Aksoy] A frame's longest whole stay as authored: its tics and range, and a tic more for a fraction; -1 for one that never ends.
inline int ComputeLongestStay(int tics, int ticRange, int ticFrac)
{
	return (tics < 0) ? -1 : tics + ticRange + ((ticFrac != 0) ? 1 : 0);
}

// [Doruk-Aksoy] The fewest whole tics between two entries of a loop lasting lapRaw (16.16), as its laps' whole tics alternate around it.
inline int ComputeShortestLap(int64_t lapRaw)
{
	return (int)(lapRaw >> 16);
}

// [Doruk-Aksoy] Whether one SetState passes a frame it enters carry into its time, and the carry it hands the next.
struct WalkStep
{
	bool passes;
	int carry;
};

// [Doruk-Aksoy] The largest carry an entry can have, which passes the most one tic can, for a walk whose carry is not known.
const int kMostCarry = kOne - 1;

// [Doruk-Aksoy] A walk's step over a frame of duration (16.16) under factor: it passes where its scaled time fits in carry; a random stay holds.
WalkStep ComputeWalkStep(int64_t duration, int32_t factor, int carry, bool ranged);

// [Doruk-Aksoy] The tics a chain's frames were entered on, back from endTic where the last one ended: each starts its 16.16 duration before the next (none for a held one) and is entered on the first tic at or past that.
void ComputeEntryTicsBack(const int64_t *durations, int count, int endTic, int *outTics);

// [Doruk-Aksoy] The most frames one SetState's report holds, the snapshot mirror's ring being shorter.
const int kPassedMax = 64;

// [Doruk-Aksoy] The frames one SetState entered on one actor, in order, each with its carry before entry as its place in the tic.
struct PassedList
{
	const void *states[kPassedMax];
	int32_t positions[kPassedMax];
	int count;
	bool overflow;
	bool subTic;	// [Doruk-Aksoy] some frame was entered on the sub-tic path, so whole tics alone do not say what was passed
};

// [Doruk-Aksoy] Adds a frame to the report, or marks it overflowed once full; subTic marks one timed by its carry or a speed.
void ComputePassedAppend(PassedList &list, const void *state, int32_t position, bool subTic);

// [Doruk-Aksoy] Whether the report holds a frame, an overflowed one holding every frame it may have dropped.
bool ComputePassedHas(const PassedList &list, const void *state);

// [Doruk-Aksoy] A frame's whole stay with no carry known: a fraction under a tic stays one, as its first entry does.
inline int ComputeTimedStay(int tics, int ticFrac)
{
	return ((tics == 0) && (ticFrac != 0)) ? 1 : tics;
}

// [Doruk-Aksoy] ComputeTimedStay of a frame's time under factor, as a frame scaled as SetState scales it.
int ComputeScaledStay(int tics, int ticFrac, int32_t factor);

// [Doruk-Aksoy] An authored duration: whole tics and a fraction, or refused.
struct Duration
{
	int tics;
	int frac;
	bool ok;
};

// [Doruk-Aksoy] A decimal duration in tics, rounded to 1/65536 tic and clamped to kMaxWholeTics; -1 is forever, other negatives are refused.
Duration ComputeDurationFromTics(double tics);

// [Doruk-Aksoy] A duration in seconds at 35 tics a second, as ComputeDurationFromTics.
Duration ComputeDurationFromSeconds(double seconds);

// [Doruk-Aksoy] A frame's duration in 16.16 after Fast and Slow: a whole frame halves as today (rounding up), a fractional one halves or doubles exactly.
int64_t ComputeFastSlowDuration(int wholeTics, int frac, bool fast, bool slow);

// [Doruk-Aksoy] A factor clamped to kMinFactor..kMaxFactor.
int32_t ComputeClampFactor(int64_t factor);

// [Doruk-Aksoy] The duration factor of an animation speed: 2 halves every frame's time, 0.5 doubles it.
int32_t ComputeFactorFromSpeed(double speed);

// [Doruk-Aksoy] Whether a weapon frame's ready flags count for this tic only: it was authored to rest but its fraction or factor passed it through.
bool ComputeFeedsReadyWindow(int authoredTics, int authoredFrac, int computedTics);

// [Doruk-Aksoy] The ready flags left once the tic's checks ran: those only the passed-through frames set are taken off, unless the checks entered a new frame.
unsigned ComputeRestingBits(unsigned afterChecks, unsigned tickBits, unsigned ownBits, bool weaponSetDuringChecks);

// [Doruk-Aksoy] fua_SetAnimSpeed, fua_GetAnimSpeed, fua_SetMinAnimTics and fua_GetMinAnimTics's numbers.
enum { kSetAnimSpeed = 24120, kGetAnimSpeed = 24121, kSetMinAnimTics = 24122, kGetMinAnimTics = 24123 };

// [Doruk-Aksoy] The actor an ACS animation-speed call names: its id (a tid or an actor reference, 0 the activator) at args[idArg], then a weapon class's string to name that weapon in its inventory.
struct AnimTarget
{
	int id;
	bool hasWeapon;
	int weapon;
};
AnimTarget ComputeAnimTarget(const int *args, int argCount, int idArg);

// [Doruk-Aksoy] Whether a client's script is refused a speed or minimum set: refused on anything the server sends or holds, a client's own actors excepted.
bool ComputeAnimSetRefused(bool isClient, bool serverSent, bool ownerServerSent);

// [Doruk-Aksoy] A factor as the 16.16 speed it plays at, rounded.
int32_t ComputeFixedSpeed(int32_t factor);

}} // namespace zx::subtic

#endif
