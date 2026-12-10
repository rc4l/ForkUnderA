// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

#include "features/models/computation/md2glcommands_compute.h"

#include <cstdint>
#include <cstring>

namespace zx { namespace models {

namespace {

// [MGOOOOOO] The little-endian 32-bit word at byte `at`.
uint32_t Word(const unsigned char *bytes, size_t at)
{
	return (uint32_t)bytes[at] | ((uint32_t)bytes[at + 1] << 8) | ((uint32_t)bytes[at + 2] << 16) | ((uint32_t)bytes[at + 3] << 24);
}

// [MGOOOOOO] The little-endian float at byte `at`.
float Float(const unsigned char *bytes, size_t at)
{
	const uint32_t w = Word(bytes, at);
	float f;
	memcpy(&f, &w, sizeof f);
	return f;
}

} // namespace

std::vector<GlCommandCorner> ComputeGlCommandTriangles(const unsigned char *bytes, size_t size, int numVertices)
{
	std::vector<GlCommandCorner> out, corners;
	size_t at = 0;
	while (at + 4 <= size)
	{
		const int32_t count = (int32_t)Word(bytes, at);
		at += 4;
		if (count == 0) break;
		const uint64_t n = count < 0 ? (uint64_t)(-(int64_t)count) : (uint64_t)count;
		if (n * 12 > size - at) return std::vector<GlCommandCorner>();
		corners.resize((size_t)n);
		for (GlCommandCorner &c : corners)
		{
			c.s = Float(bytes, at);
			c.t = Float(bytes, at + 4);
			c.vertex = (int32_t)Word(bytes, at + 8);
			at += 12;
			if (c.vertex < 0 || c.vertex >= numVertices) return std::vector<GlCommandCorner>();
		}
		for (size_t k = 0; k + 2 < corners.size(); k++)
		{
			// [MGOOOOOO] A fan turns about its first corner, and a strip swaps every second triangle's first two corners so they all face one way.
			const bool fan = count < 0, odd = (k & 1) != 0;
			out.push_back(corners[fan ? 0 : odd ? k + 1 : k]);
			out.push_back(corners[fan ? k + 1 : odd ? k : k + 1]);
			out.push_back(corners[k + 2]);
		}
	}
	return out;
}

}} // namespace zx::models
