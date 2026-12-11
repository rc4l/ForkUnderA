// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>

#include "features/acsvec/computation/acsvec_compute.h"
#include "features/actormaterials/computation/actormaterial_compute.h"

using namespace zx::acsvec;

namespace {

struct Golden
{
	int argCount;
	int32_t args[8];
	int count;
	int32_t value[3];
};

const Golden kGolden[] = {
#include "features/acsvec/computation/acsvec_golden.inc"
};

// [Doruk-Aksoy] The first implementation, bit by bit and by binary search, kept as the reference the faster one must match.
namespace reference {

bool ProductNotAbove(uint64_t a, uint64_t b, uint64_t c, uint64_t d)
{
	const auto wide = [](uint64_t x, uint64_t y, uint64_t& hi, uint64_t& lo) {
		const uint64_t x0 = x & 0xFFFFFFFFu, x1 = x >> 32, y0 = y & 0xFFFFFFFFu, y1 = y >> 32;
		const uint64_t p00 = x0 * y0, p01 = x0 * y1, p10 = x1 * y0, p11 = x1 * y1;
		const uint64_t mid = (p00 >> 32) + (p01 & 0xFFFFFFFFu) + (p10 & 0xFFFFFFFFu);
		hi = p11 + (p01 >> 32) + (p10 >> 32) + (mid >> 32);
		lo = (p00 & 0xFFFFFFFFu) | (mid << 32);
	};
	uint64_t h1, l1, h2, l2;
	wide(a, b, h1, l1);
	wide(c, d, h2, l2);
	return h1 < h2 || (h1 == h2 && l1 <= l2);
}

uint64_t RoundSqrt(uint64_t s)
{
	uint64_t rest = s, root = 0, bit = uint64_t(1) << 62;
	while (bit > rest)
		bit >>= 2;
	while (bit != 0)
	{
		if (rest >= root + bit)
		{
			rest -= root + bit;
			root = (root >> 1) + bit;
		}
		else
			root >>= 1;
		bit >>= 2;
	}
	return rest > root ? root + 1 : root;
}

int32_t RoundQuotient(uint64_t q, uint64_t s)
{
	int32_t lo = 0, hi = 65536;
	while (lo < hi)
	{
		const int32_t mid = (lo + hi + 1) / 2;
		const uint64_t odd = 2 * static_cast<uint64_t>(mid) - 1;
		if (ProductNotAbove(odd * odd, s, 2 * q, 2 * q))
			lo = mid;
		else
			hi = mid - 1;
	}
	return lo;
}

uint64_t SumOfSquares(const int32_t* v, int count)
{
	uint64_t s = 0;
	for (int i = 0; i < count; ++i)
		s += static_cast<uint64_t>(static_cast<int64_t>(v[i]) * v[i]);
	return s;
}

int32_t Length(const int32_t* v, int count)
{
	const uint64_t r = RoundSqrt(SumOfSquares(v, count));
	return r > static_cast<uint64_t>(kVecMax) ? kVecMax : static_cast<int32_t>(r);
}

void Unit(const int32_t* v, int count, int32_t* out)
{
	const uint64_t s = SumOfSquares(v, count);
	for (int i = 0; i < count; ++i)
	{
		const uint64_t q = v[i] < 0 ? static_cast<uint64_t>(-static_cast<int64_t>(v[i])) : static_cast<uint64_t>(v[i]);
		const int32_t n = s == 0 ? 0 : RoundQuotient(q << 16, s);
		out[i] = v[i] < 0 ? -n : n;
	}
}

} // namespace reference

// [Doruk-Aksoy] splitmix64, so every run and every machine draws the same cases.
struct Draw
{
	uint64_t state;
	uint64_t Next()
	{
		uint64_t z = (state += 0x9E3779B97F4A7C15u);
		z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9u;
		z = (z ^ (z >> 27)) * 0x94D049BB133111EBu;
		return z ^ (z >> 31);
	}
	// [Doruk-Aksoy] A value within `spread` of `centre`, given a random sign and clamped to 32 bits.
	int32_t Near(int64_t centre, int64_t spread)
	{
		int64_t v = centre + static_cast<int64_t>(Next() % static_cast<uint64_t>(2 * spread + 1)) - spread;
		if (Next() & 1)
			v = -v;
		return static_cast<int32_t>(v > INT32_MAX ? INT32_MAX : v < INT32_MIN ? INT32_MIN : v);
	}
};

} // namespace

// [Doruk-Aksoy] Compiled mods hold these numbers, and zt-bcc's src/fua_vec.h pins the same ones.
TEST(AcsVec, TheNumbersNeverMove)
{
	EXPECT_EQ(zx::actormaterials::kSetActorUniform1i + 1, kVecFunction);
	EXPECT_EQ(24012, kVecFunction);
	EXPECT_EQ(0, kOpAbiVersion);
	EXPECT_EQ(1, kOpLength2);
	EXPECT_EQ(2, kOpLength3);
	EXPECT_EQ(3, kOpUnit2);
	EXPECT_EQ(4, kOpUnit3);
	EXPECT_EQ(5, kOpDot2);
	EXPECT_EQ(6, kOpDot3);
	EXPECT_EQ(7, kOpCross3);
	EXPECT_EQ(8, kOpCount);
	EXPECT_EQ(1, kAbiVersion);
}

// [Doruk-Aksoy] Every generated call gives the exactly rounded results tools/gen_acsvec_golden.py worked out apart from this code.
TEST(AcsVec, EveryCallMatchesTheExactResults)
{
	ASSERT_GT(sizeof(kGolden) / sizeof(kGolden[0]), size_t(800));
	for (const Golden& g : kGolden)
	{
		const VecCall call = ComputeVecCall(g.args, g.argCount);
		ASSERT_EQ(g.count, call.count) << "op " << g.args[g.argCount - 1];
		EXPECT_EQ(5, call.channel);
		for (int i = 0; i < g.count; ++i)
			EXPECT_EQ(g.value[i], call.value[i]) << "op " << g.args[g.argCount - 1] << " result " << i << " of " << g.args[0] << ", " << g.args[1];
	}
}

// [Doruk-Aksoy] The probe answers with the version whatever comes before it, and needs no channel.
TEST(AcsVec, TheProbeReturnsTheVersion)
{
	const int32_t alone[] = { kOpAbiVersion };
	VecCall call = ComputeVecCall(alone, 1);
	EXPECT_EQ(1, call.count);
	EXPECT_EQ(kAbiVersion, call.value[0]);
	const int32_t withChannel[] = { 9, kOpAbiVersion };
	EXPECT_EQ(kAbiVersion, ComputeVecCall(withChannel, 2).value[0]);
}

// [Doruk-Aksoy] No arguments, an unknown operation and the wrong number of operands are refused with no results.
TEST(AcsVec, MalformedCallsAreRefused)
{
	EXPECT_EQ(0, ComputeVecCall(nullptr, 0).count);
	const int32_t unknown[] = { 3, 4, 5, kOpCount };
	EXPECT_EQ(0, ComputeVecCall(unknown, 4).count);
	const int32_t negative[] = { 3, 4, 5, -1 };
	EXPECT_EQ(0, ComputeVecCall(negative, 4).count);
	const int32_t short3[] = { 3, 4, 5, kOpLength3 };
	EXPECT_EQ(0, ComputeVecCall(short3, 4).count);
	const int32_t long2[] = { 3, 4, 0, 5, kOpLength2 };
	EXPECT_EQ(0, ComputeVecCall(long2, 5).count);
}

// [Doruk-Aksoy] Each operation names how many operands it reads.
TEST(AcsVec, OperandCounts)
{
	EXPECT_EQ(0, ComputeVecOperandCount(kOpAbiVersion));
	EXPECT_EQ(2, ComputeVecOperandCount(kOpLength2));
	EXPECT_EQ(3, ComputeVecOperandCount(kOpLength3));
	EXPECT_EQ(2, ComputeVecOperandCount(kOpUnit2));
	EXPECT_EQ(3, ComputeVecOperandCount(kOpUnit3));
	EXPECT_EQ(4, ComputeVecOperandCount(kOpDot2));
	EXPECT_EQ(6, ComputeVecOperandCount(kOpDot3));
	EXPECT_EQ(6, ComputeVecOperandCount(kOpCross3));
	EXPECT_EQ(-1, ComputeVecOperandCount(kOpCount));
}

// [Doruk-Aksoy] The square root rounds to nearest, up to the largest 64-bit value.
TEST(AcsVec, SquareRootRoundsToNearest)
{
	EXPECT_EQ(0u, ComputeVecRoundSqrt(0));
	EXPECT_EQ(1u, ComputeVecRoundSqrt(1));
	EXPECT_EQ(1u, ComputeVecRoundSqrt(2));
	EXPECT_EQ(2u, ComputeVecRoundSqrt(3));
	EXPECT_EQ(2u, ComputeVecRoundSqrt(6));
	EXPECT_EQ(3u, ComputeVecRoundSqrt(7));
	EXPECT_EQ(3u, ComputeVecRoundSqrt(9));
	EXPECT_EQ(uint64_t(1) << 32, ComputeVecRoundSqrt(~uint64_t(0)));
}

// [Doruk-Aksoy] The familiar cases read as they should: a 3-4-5 triangle, axis unit vectors and the right-handed cross product.
TEST(AcsVec, FamiliarCases)
{
	const int32_t v[] = { 3 << 16, 4 << 16 };
	EXPECT_EQ(5 << 16, ComputeVecLength(v, 2));
	int32_t u[2];
	ComputeVecUnit(v, 2, u);
	EXPECT_EQ(39322, u[0]);
	EXPECT_EQ(52429, u[1]);
	const int32_t x[] = { 1 << 16, 0, 0 }, y[] = { 0, 1 << 16, 0 };
	int32_t z[3];
	ComputeVecCross(x, y, z);
	EXPECT_EQ(0, z[0]);
	EXPECT_EQ(0, z[1]);
	EXPECT_EQ(1 << 16, z[2]);
	const int32_t big[] = { 300 << 16, 300 << 16, 0 };
	EXPECT_EQ(kVecMax, ComputeVecDot(big, big, 3));
}

// [Doruk-Aksoy] The square root from a floating-point guess matches the bit-by-bit one on squares, their neighbours, halfway points and every width.
TEST(AcsVec, SquareRootMatchesTheReference)
{
	Draw draw = { 1 };
	int differences = 0;
	for (int i = 0; i < 200000; ++i)
	{
		const uint64_t k = draw.Next() >> (32 + draw.Next() % 32);
		const uint64_t cases[] = { draw.Next() >> (draw.Next() % 64), k * k, k * k - 1, k * k + 1, k * k + k, k * k + k + 1, ~uint64_t(0) - (draw.Next() & 0xFFFFF) };
		for (uint64_t s : cases)
			differences += ComputeVecRoundSqrt(s) != reference::RoundSqrt(s);
	}
	EXPECT_EQ(0, differences);
}

// [Doruk-Aksoy] A guess a few too low or too high ends on the same root, and so does one past 32 bits at the top.
TEST(AcsVec, SquareRootFromAnyGuess)
{
	const uint64_t cases[] = { 0, 1, 2, 3, 99, uint64_t(1) << 40, (uint64_t(1) << 60) - 1, 18446744065119617025u, ~uint64_t(0) };
	for (uint64_t s : cases)
	{
		const uint64_t want = reference::RoundSqrt(s);
		EXPECT_EQ(want, ComputeVecRoundSqrtFrom(s, want < 3 ? 0 : want - 3)) << s;
		EXPECT_EQ(want, ComputeVecRoundSqrtFrom(s, want + 3)) << s;
	}
	EXPECT_EQ(uint64_t(1) << 32, ComputeVecRoundSqrtFrom(~uint64_t(0), ~uint64_t(0)));
	EXPECT_EQ(4294967295u, ComputeVecRoundSqrtFrom(18446744065119617025u, uint64_t(1) << 40));
}

// [Doruk-Aksoy] Any guess, negative, too low, too high or past 65536, ends on the same quotient.
TEST(AcsVec, QuotientFromAnyGuess)
{
	const int32_t vectors[][3] = { { 0, 1, 0 }, { 1, 0, 0 }, { 3 << 16, 4 << 16, 0 }, { 1, 1, 1 }, { INT32_MIN, 7, -9 }, { 1239810048, -1239810048, 1239810048 }, { 5, INT32_MAX, INT32_MIN } };
	const int32_t guesses[] = { -5, 0, 1, 32768, 65535, 65536, 70000, INT32_MAX };
	for (const auto& v : vectors)
	{
		const uint64_t s = reference::SumOfSquares(v, 3);
		for (int i = 0; i < 3; ++i)
		{
			const uint64_t q = (v[i] < 0 ? static_cast<uint64_t>(-static_cast<int64_t>(v[i])) : static_cast<uint64_t>(v[i])) << 16;
			const int32_t want = reference::RoundQuotient(q, s);
			for (int32_t guess : guesses)
				EXPECT_EQ(want, ComputeVecRoundQuotient(q, s, guess)) << v[0] << ", " << v[1] << ", " << v[2] << " component " << i << " guess " << guess;
		}
	}
}

// [Doruk-Aksoy] Length and unit match the first implementation over every sign mix, near zero, near the 18918 overflow edge, near saturation and with sums of squares near 2^62, 2^63 and the 3 * 2^62 top.
TEST(AcsVec, LengthAndUnitMatchTheReference)
{
	const int64_t top = int64_t(1) << 31;
	const int64_t ranges[][2] = {
		{ 0, 4 }, { 0, 1 << 16 }, { 1239810048, 1 << 16 }, { top, 256 }, { top - (1 << 20), 1 << 20 },
		{ 1518500250, 4096 }, { 1239850262, 4096 }, { 1753413056, 4096 }, { 0, 0 }, { 1 << 16, 300 },
	};
	const int kinds = static_cast<int>(sizeof(ranges) / sizeof(ranges[0]));
	Draw draw = { 2 };
	int differences = 0;
	for (int i = 0; i < 300000; ++i)
	{
		int32_t v[3];
		for (int32_t& c : v)
		{
			const int kind = static_cast<int>(draw.Next() % (kinds + 1));
			c = kind == kinds ? static_cast<int32_t>(static_cast<uint32_t>(draw.Next())) : draw.Near(ranges[kind][0], ranges[kind][1]);
		}
		for (int count = 2; count <= 3; ++count)
		{
			differences += ComputeVecLength(v, count) != reference::Length(v, count);
			int32_t got[3], want[3];
			ComputeVecUnit(v, count, got);
			reference::Unit(v, count, want);
			for (int j = 0; j < count; ++j)
				differences += got[j] != want[j];
		}
	}
	EXPECT_EQ(0, differences);
}
