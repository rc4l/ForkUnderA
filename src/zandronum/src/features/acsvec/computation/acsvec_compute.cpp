// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/acsvec/computation/acsvec_compute.h"

#include <cmath>
#include <cstdint>
#if defined(_MSC_VER) && defined(_M_X64) && !defined(__SIZEOF_INT128__)
#include <intrin.h>
#endif

namespace zx { namespace acsvec {

namespace {

// [Doruk-Aksoy] The full 128-bit product of two 64-bit values, as high and low halves.
struct Wide
{
	uint64_t hi;
	uint64_t lo;
};

// [Doruk-Aksoy] One wide multiply where the compiler offers it, four 32-bit ones elsewhere; the randomized tests hold each platform's form to the reference.
Wide Multiply(uint64_t a, uint64_t b)
{
#if defined(__SIZEOF_INT128__)
	__extension__ typedef unsigned __int128 Product;
	const Product p = static_cast<Product>(a) * b;
	return Wide { static_cast<uint64_t>(p >> 64), static_cast<uint64_t>(p) };
#elif defined(_MSC_VER) && defined(_M_X64)
	uint64_t hi;
	const uint64_t lo = _umul128(a, b, &hi);
	return Wide { hi, lo };
#else
	const uint64_t a0 = a & 0xFFFFFFFFu, a1 = a >> 32;
	const uint64_t b0 = b & 0xFFFFFFFFu, b1 = b >> 32;
	const uint64_t p00 = a0 * b0, p01 = a0 * b1, p10 = a1 * b0, p11 = a1 * b1;
	const uint64_t mid = (p00 >> 32) + (p01 & 0xFFFFFFFFu) + (p10 & 0xFFFFFFFFu);
	return Wide { p11 + (p01 >> 32) + (p10 >> 32) + (mid >> 32), (p00 & 0xFFFFFFFFu) | (mid << 32) };
#endif
}

bool NotAbove(Wide a, Wide b)
{
	return a.hi < b.hi || (a.hi == b.hi && a.lo <= b.lo);
}

int32_t Saturate(int64_t v)
{
	return v > kVecMax ? kVecMax : v < -kVecMax ? -kVecMax : static_cast<int32_t>(v);
}

uint64_t SumOfSquares(const int32_t* v, int count)
{
	uint64_t s = 0;
	for (int i = 0; i < count; ++i)
		s += static_cast<uint64_t>(static_cast<int64_t>(v[i]) * v[i]);
	return s;
}

uint64_t Magnitude(int32_t v)
{
	return v < 0 ? static_cast<uint64_t>(-static_cast<int64_t>(v)) : static_cast<uint64_t>(v);
}

// [Doruk-Aksoy] Whether n >= 1 is at most round(q / sqrt(s)): (2n - 1)^2 * s <= (2q)^2, so a tie rounds up.
bool RoundsTo(int32_t n, uint64_t s, Wide target)
{
	const uint64_t odd = 2 * static_cast<uint64_t>(n) - 1;
	return NotAbove(Multiply(odd * odd, s), target);
}

} // namespace

int ComputeVecOperandCount(int op)
{
	switch (op)
	{
	case kOpAbiVersion: return 0;
	case kOpLength2: case kOpUnit2: return 2;
	case kOpLength3: case kOpUnit3: return 3;
	case kOpDot2: return 4;
	case kOpDot3: case kOpCross3: return 6;
	default: return -1;
	}
}

uint64_t ComputeVecRoundSqrt(uint64_t s)
{
	// [Doruk-Aksoy] A floating-point guess is only a starting point, so the CPU's rounding never reaches a result.
	return ComputeVecRoundSqrtFrom(s, static_cast<uint64_t>(std::sqrt(static_cast<double>(s))));
}

uint64_t ComputeVecRoundSqrtFrom(uint64_t s, uint64_t guess)
{
	// [Doruk-Aksoy] The guess moves onto floor(sqrt(s)); root < 2^32, so root^2 fits, and (root + 1)^2 is only formed below 2^32 - 1.
	uint64_t root = guess > 4294967295u ? 4294967295u : guess;
	while (root * root > s)
		--root;
	while (root < 4294967295u && (root + 1) * (root + 1) <= s)
		++root;
	// [Doruk-Aksoy] s is an integer, so it never sits exactly halfway between two squares' roots.
	return s - root * root > root ? root + 1 : root;
}

int32_t ComputeVecRoundQuotient(uint64_t q, uint64_t s, int32_t guess)
{
	// [Doruk-Aksoy] The exact test moves the guess onto the largest n that passes it.
	const Wide target = Multiply(2 * q, 2 * q);
	int32_t n = guess < 0 ? 0 : guess > 65536 ? 65536 : guess;
	while (n < 65536 && RoundsTo(n + 1, s, target))
		++n;
	while (n > 0 && !RoundsTo(n, s, target))
		--n;
	return n;
}

int32_t ComputeVecLength(const int32_t* v, int count)
{
	const uint64_t r = ComputeVecRoundSqrt(SumOfSquares(v, count));
	return r > static_cast<uint64_t>(kVecMax) ? kVecMax : static_cast<int32_t>(r);
}

void ComputeVecUnit(const int32_t* v, int count, int32_t* out)
{
	const uint64_t s = SumOfSquares(v, count);
	// [Doruk-Aksoy] One floating-point scale guesses every component; the exact test in ComputeVecRoundQuotient decides each.
	const double scale = s == 0 ? 0.0 : 65536.0 / std::sqrt(static_cast<double>(s));
	for (int i = 0; i < count; ++i)
	{
		const uint64_t q = Magnitude(v[i]);
		const int32_t n = s == 0 ? 0 : ComputeVecRoundQuotient(q << 16, s, static_cast<int32_t>(static_cast<double>(q) * scale + 0.5));
		out[i] = v[i] < 0 ? -n : n;
	}
}

int32_t ComputeVecSumProducts(const int32_t* a, const int32_t* b, const int* sign, int count)
{
	// [Doruk-Aksoy] Each product splits into whole and fractional 1/65536ths, so three of them never overflow.
	int64_t whole = 0, frac = 0;
	for (int i = 0; i < count; ++i)
	{
		const int64_t p = static_cast<int64_t>(a[i]) * b[i] * sign[i];
		const int64_t w = p >> 16;
		whole += w;
		frac += p - w * 65536;
	}
	whole += frac >> 16;
	frac &= 0xFFFF;
	return Saturate(whole + (whole >= 0 ? frac >= 32768 : frac > 32768));
}

int32_t ComputeVecDot(const int32_t* a, const int32_t* b, int count)
{
	static const int plus[3] = { 1, 1, 1 };
	return ComputeVecSumProducts(a, b, plus, count);
}

void ComputeVecCross(const int32_t* a, const int32_t* b, int32_t* out)
{
	static const int sign[2] = { 1, -1 };
	for (int axis = 0; axis < 3; ++axis)
	{
		const int j = (axis + 1) % 3, k = (axis + 2) % 3;
		const int32_t left[2] = { a[j], a[k] };
		const int32_t right[2] = { b[k], b[j] };
		out[axis] = ComputeVecSumProducts(left, right, sign, 2);
	}
}

VecCall ComputeVecCall(const int32_t* args, int argCount)
{
	VecCall call = { 0, 0, { 0, 0, 0 } };
	if (argCount < 1)
		return call;
	const int op = args[argCount - 1];
	if (op == kOpAbiVersion)
	{
		call.count = 1;
		call.value[0] = kAbiVersion;
		return call;
	}
	const int operands = ComputeVecOperandCount(op);
	if (operands < 0 || argCount != operands + 2)
		return call;
	call.channel = args[argCount - 2];
	switch (op)
	{
	case kOpLength2:
	case kOpLength3:
		call.count = 1;
		call.value[0] = ComputeVecLength(args, operands);
		break;
	case kOpUnit2:
	case kOpUnit3:
		call.count = operands;
		ComputeVecUnit(args, operands, call.value);
		break;
	case kOpDot2:
	case kOpDot3:
		call.count = 1;
		call.value[0] = ComputeVecDot(args, args + operands / 2, operands / 2);
		break;
	default:
		call.count = 3;
		ComputeVecCross(args, args + 3, call.value);
		break;
	}
	return call;
}

}} // namespace zx::acsvec
