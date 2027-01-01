// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] What a group of sectors that moves as one costs a netgame: its whole way from home, sent as the little it is off from where its last step led.

#ifndef ZX_BODYWIRE_COMPUTE_H
#define ZX_BODYWIRE_COMPUTE_H

#include <cstddef>
#include <cstdint>

namespace zx { namespace leveledit {

// [Doruk-Aksoy] How far a body's home point went, in a fixed_t's units, and how far the body turned round it, a whole turn being 2^32.
struct BodyPlace
{
	int64_t x = 0, y = 0;
	uint32_t turn = 0;
	bool operator==(const BodyPlace &other) const { return x == other.x && y == other.y && turn == other.turn; }
};

// [Doruk-Aksoy] A move and a turn a tic, the move in the body's own directions, so that a bend at one speed is one step over and over.
struct BodyStep
{
	int64_t x = 0, y = 0;
	int32_t turn = 0;
};

// [Doruk-Aksoy] Where a body is at a tic, how it moves then and how that changes a tic, all in whole numbers so that a server and every client reckon alike.
struct BodyTrack
{
	int tic = 0;
	BodyPlace at;
	BodyStep step, gain;
	BodyStep mean;    // [Doruk-Aksoy] the mean step since the track before
	int tics = 1;     // [Doruk-Aksoy] and how many it is the mean of
};

// [Doruk-Aksoy] How long a body goes on with nothing heard of it, and how long its step goes on changing.
const int kBodyCoast = 35, kBodyGain = 16;

// [Doruk-Aksoy] Where a body is some tics on when it goes on as it does.
BodyPlace ComputeBodyAhead(const BodyTrack &from, int tic);

// [Doruk-Aksoy] A track that goes on from a place, its step and gain worked out from an earlier track.
BodyTrack ComputeBodyTrack(const BodyTrack &from, const BodyPlace &at, int tic);

// [Doruk-Aksoy] What one record says: a place as it differs from what an earlier track of the same body leads to.
struct BodyRecord
{
	uint8_t base = 0;          // [Doruk-Aksoy] which of the tracks the client is known to hold that is, by its number
	bool exact = false;        // [Doruk-Aksoy] to the last digit, as a body that stands is told
	int32_t x = 0, y = 0;      // [Doruk-Aksoy] in 1/65536 of a unit when exact, else in 1/256
	int32_t turn = 0;          // [Doruk-Aksoy] in 1/65536 of a turn, or 2^-32 when exact
};

// [Doruk-Aksoy] How far a body may be from its place while it moves with nothing sent: 1/32 of a unit, and 2 steps of 1/65536 of a turn.
const int64_t kBodyNear = 2048;
const int32_t kBodyNearTurn = 2 << 16;

// [Doruk-Aksoy] Whether whoever holds a track needs no record: it leads near enough to the place, or right there and no further for a body that stands.
bool ComputeBodyLed(const BodyTrack &from, const BodyPlace &at, int tic, bool stands);

// [Doruk-Aksoy] The record that brings whoever holds a track to a place, exactly for a body that stands.
BodyRecord ComputeBodyRecord(const BodyTrack &from, const BodyPlace &at, int tic, bool stands);

// [Doruk-Aksoy] The track whoever holds `from` has after a record of a tic, which the server keeps too as what that client holds.
BodyTrack ComputeBodyTaken(const BodyTrack &from, const BodyRecord &record, int tic);

// [Doruk-Aksoy] A record's bytes: one for the sizes, one for the base, then what isn't zero in one, two or four bytes each.
const size_t kBodyRecordMost = 14;
size_t ComputeBodyBytes(const BodyRecord &record, uint8_t *out);
// [Doruk-Aksoy] How many bytes a record took, 0 when there are too few or they say nonsense.
size_t ComputeBodyRead(const uint8_t *in, size_t size, BodyRecord &record);

}} // namespace zx::leveledit

#endif
