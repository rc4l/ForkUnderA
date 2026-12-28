// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/level-edit/computation/bodywire_compute.h"

#include <algorithm>
#include <cstdlib>

namespace zx { namespace leveledit {

namespace {

const int kOne = 30;            // [Doruk-Aksoy] a sine's fraction bits
const int kCoarsePlace = 8;     // [Doruk-Aksoy] the bits a moving body's record leaves out of a place
const int kCoarseTurn = 16;     // [Doruk-Aksoy] and of a turn, which ACS has none of

int64_t Rounded(int64_t value, int bits)
{
	return (value + (int64_t(1) << (bits - 1))) >> bits;
}

// [Doruk-Aksoy] A turn of any size as the one within half a turn that ends alike.
int32_t Wrapped(int64_t turn)
{
	return int32_t(uint32_t(uint64_t(turn)));
}

int64_t Share(int64_t value, int parts)
{
	return (value >= 0 ? value + parts / 2 : value - parts / 2) / parts;
}

// [Doruk-Aksoy] A turn in radians with 30 fraction bits, by pi / 2 with as many.
int64_t Radians(int32_t turn)
{
	return Rounded(int64_t(turn) * 1686629713, kOne);
}

// [Doruk-Aksoy] The sine and cosine of a turn of up to an eighth, by their series in whole numbers.
void SmallTurn(int32_t turn, int64_t &sine, int64_t &cosine)
{
	const int64_t radians = Radians(turn);
	const int64_t square = Rounded(radians * radians, kOne);
	const int64_t one = int64_t(1) << kOne;
	sine = Rounded(radians * (one - Rounded(square * (one - Rounded(square * (one - square / 42), kOne) / 20), kOne) / 6), kOne);
	cosine = one - Rounded(square * (one - Rounded(square * (one - Rounded(square * (one - square / 56), kOne) / 30), kOne) / 12), kOne) / 2;
}

void Turn(int64_t &x, int64_t &y, int32_t turn)
{
	const int32_t most = int32_t(1) << 29;
	while (turn != 0)
	{
		const int32_t part = std::max(-most, std::min(most, turn));
		int64_t sine, cosine;
		SmallTurn(part, sine, cosine);
		const int64_t to = Rounded(x * cosine - y * sine, kOne);
		y = Rounded(x * sine + y * cosine, kOne);
		x = to;
		turn -= part;
	}
}

// [Doruk-Aksoy] Two bits for how many bytes a number takes: none, one, two or four.
int SizeOf(int32_t value)
{
	return value == 0 ? 0 : value >= -128 && value < 128 ? 1 : value >= -32768 && value < 32768 ? 2 : 3;
}

int BytesOf(int size)
{
	return size == 3 ? 4 : size;
}

} // namespace

BodyPlace ComputeBodyAhead(const BodyTrack &from, int tic)
{
	BodyPlace at = from.at;
	BodyStep step = from.step;
	const int most = std::min(tic - from.tic, kBodyCoast);
	for (int i = 0; i < most; i++)
	{
		if (i < kBodyGain)
		{
			step.x += from.gain.x;
			step.y += from.gain.y;
			step.turn = Wrapped(int64_t(step.turn) + from.gain.turn);
		}
		at.turn += uint32_t(step.turn);
		int64_t x = step.x, y = step.y;
		Turn(x, y, int32_t(at.turn));
		at.x += x;
		at.y += y;
	}
	return at;
}

BodyTrack ComputeBodyTrack(const BodyTrack &from, const BodyPlace &at, int tic)
{
	const int tics = std::max(1, tic - from.tic);
	BodyTrack track;
	track.tic = tic;
	track.at = at;
	track.tics = tics;
	BodyStep &mean = track.mean;
	mean.turn = int32_t(Share(int32_t(at.turn - from.at.turn), tics));
	const int64_t most = int64_t(1) << 31;
	mean.x = std::max(-most, std::min(most, Share(at.x - from.at.x, tics)));
	mean.y = std::max(-most, std::min(most, Share(at.y - from.at.y, tics)));
	// [Doruk-Aksoy] The mean step cuts across a bend, so it's shorter than those it is made of, and points as the body did halfway.
	const int64_t radians = std::min(int64_t(1) << 29, std::abs(Radians(mean.turn)) * std::min(tics, 256));
	const int64_t longer = (int64_t(1) << kOne) + Rounded(radians * radians, kOne) / 24 * (int64_t(tics) * tics - 1) / (int64_t(tics) * tics);
	mean.x = Rounded(mean.x * (longer >> 4), kOne - 4);
	mean.y = Rounded(mean.y * (longer >> 4), kOne - 4);
	Turn(mean.x, mean.y, Wrapped(-(int64_t(from.at.turn) + int64_t(mean.turn) * (tics + 1) / 2)));
	// [Doruk-Aksoy] Two mean steps lie half their tics each apart, and the last step half its own past the middle one.
	const int apart = tics + from.tics;
	track.gain.x = Share(2 * (mean.x - from.mean.x), apart);
	track.gain.y = Share(2 * (mean.y - from.mean.y), apart);
	track.gain.turn = Wrapped(Share(2 * (int64_t(mean.turn) - from.mean.turn), apart));
	track.step.x = mean.x + track.gain.x * (tics - 1) / 2;
	track.step.y = mean.y + track.gain.y * (tics - 1) / 2;
	track.step.turn = Wrapped(mean.turn + int64_t(track.gain.turn) * (tics - 1) / 2);
	return track;
}

bool ComputeBodyLed(const BodyTrack &from, const BodyPlace &at, int tic, bool stands)
{
	const BodyPlace led = ComputeBodyAhead(from, tic);
	if (stands)
		return led == at && ComputeBodyAhead(from, from.tic + kBodyCoast) == at;
	const int32_t turn = int32_t(at.turn - led.turn);
	return std::abs(at.x - led.x) <= kBodyNear && std::abs(at.y - led.y) <= kBodyNear && turn >= -kBodyNearTurn && turn <= kBodyNearTurn;
}

BodyRecord ComputeBodyRecord(const BodyTrack &from, const BodyPlace &at, int tic, bool stands)
{
	const BodyPlace led = ComputeBodyAhead(from, tic);
	const int64_t x = at.x - led.x, y = at.y - led.y;
	const int32_t turn = int32_t(at.turn - led.turn);
	const int64_t most = (int64_t(1) << 31) - 1;
	BodyRecord record;
	record.exact = stands && x >= -most && x <= most && y >= -most && y <= most;
	record.x = int32_t(record.exact ? x : Rounded(x, kCoarsePlace));
	record.y = int32_t(record.exact ? y : Rounded(y, kCoarsePlace));
	record.turn = int32_t(record.exact ? turn : Rounded(turn, kCoarseTurn));
	return record;
}

BodyTrack ComputeBodyTaken(const BodyTrack &from, const BodyRecord &record, int tic)
{
	BodyPlace at = ComputeBodyAhead(from, tic);
	at.x += int64_t(record.x) * (record.exact ? 1 : 1 << kCoarsePlace);
	at.y += int64_t(record.y) * (record.exact ? 1 : 1 << kCoarsePlace);
	at.turn += uint32_t(record.turn) << (record.exact ? 0 : kCoarseTurn);
	if (!record.exact)
		return ComputeBodyTrack(from, at, tic);
	BodyTrack still;
	still.tic = tic;
	still.at = at;
	return still;
}

size_t ComputeBodyBytes(const BodyRecord &record, uint8_t *out)
{
	const int32_t values[3] = { record.x, record.y, record.turn };
	uint8_t head = record.exact ? 0x40 : 0;
	size_t at = 2;
	for (int i = 0; i < 3; i++)
	{
		const int size = SizeOf(values[i]);
		head |= uint8_t(size << (2 * i));
		for (int b = 0; b < BytesOf(size); b++)
			out[at++] = uint8_t(uint32_t(values[i]) >> (8 * b));
	}
	out[0] = head;
	out[1] = record.base;
	return at;
}

size_t ComputeBodyRead(const uint8_t *in, size_t size, BodyRecord &record)
{
	if (size < 2 || (in[0] & 0x80) != 0)
		return 0;
	int32_t values[3] = {};
	size_t at = 2;
	for (int i = 0; i < 3; i++)
	{
		const int bytes = BytesOf((in[0] >> (2 * i)) & 3);
		if (at + bytes > size)
			return 0;
		uint32_t value = 0;
		for (int b = 0; b < bytes; b++)
			value |= uint32_t(in[at++]) << (8 * b);
		values[i] = bytes == 1 ? int8_t(value) : bytes == 2 ? int16_t(value) : int32_t(value);
	}
	record.exact = (in[0] & 0x40) != 0;
	record.base = in[1];
	record.x = values[0];
	record.y = values[1];
	record.turn = values[2];
	return at;
}

}} // namespace zx::leveledit
