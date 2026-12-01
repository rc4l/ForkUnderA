// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/mbf21/computation/complvl_compute.h"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace zx { namespace mbf21 {

namespace {

bool IsName(const char *data, size_t length, const char *name)
{
	if (length != strlen(name)) return false;
	for (size_t i = 0; i < length; i++)
	{
		char c = data[i];
		if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
		if (c != name[i]) return false;
	}
	return true;
}

} // namespace

Complevel ComputeComplevel(const char *data, size_t length)
{
	if (IsName(data, length, "vanilla")) return Complevel::Vanilla;
	if (IsName(data, length, "boom")) return Complevel::Boom;
	if (IsName(data, length, "mbf")) return Complevel::Mbf;
	if (IsName(data, length, "mbf21")) return Complevel::Mbf21;
	return Complevel::None;
}

uint32_t ComputeReservedLineFlags(uint32_t flags, bool compReservedLineFlag)
{
	if (compReservedLineFlag && (flags & kReservedLineFlag)) return flags & kVanillaLineFlags;
	return flags & ~kReservedLineFlag;
}

}} // namespace zx::mbf21
