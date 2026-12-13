// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/mbf21/computation/complvl_compute.h"

#include <cstddef>
#include <cstdint>
#include <cctype>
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

bool IsSpace(char c)
{
	return (signed char)c >= 0 && isspace((unsigned char)c) != 0;
}

} // namespace

Complevel ComputeComplevel(const char *data, size_t length)
{
	// [Doruk-Aksoy] uzdoom@a241ab97f8: whitespace around the name is stripped, and the name ends at a NUL as a C string compare does.
	while (length > 0 && IsSpace(data[0])) { data++; length--; }
	while (length > 0 && IsSpace(data[length - 1])) length--;
	const void *nul = memchr(data, 0, length);
	if (nul != NULL) length = size_t(static_cast<const char *>(nul) - data);
	if (IsName(data, length, "vanilla")) return Complevel::Vanilla;
	if (IsName(data, length, "boom")) return Complevel::Boom;
	if (IsName(data, length, "mbf")) return Complevel::Mbf;
	if (IsName(data, length, "mbf21")) return Complevel::Mbf21;
	return Complevel::None;
}

bool ComputeGameconfMbf21(const char *data, size_t length)
{
	static const char key[] = "\"executable\"";
	const size_t keyLength = sizeof(key) - 1;
	for (size_t at = 0; at + keyLength <= length; at++)
	{
		if (memcmp(data + at, key, keyLength) != 0) continue;
		size_t i = at + keyLength;
		while (i < length && IsSpace(data[i])) i++;
		if (i >= length || data[i] != ':') return false;
		i++;
		while (i < length && IsSpace(data[i])) i++;
		if (i >= length || data[i] != '"') return false;
		const size_t start = ++i;
		while (i < length && data[i] != '"') i++;
		if (i >= length) return false;
		const char *name = data + start;
		const size_t nameLength = i - start;
		return IsName(name, nameLength, "mbf21") || IsName(name, nameLength, "mbf21ex") || IsName(name, nameLength, "id24");
	}
	return false;
}

uint32_t ComputeReservedLineFlags(uint32_t flags, bool compReservedLineFlag)
{
	if (compReservedLineFlag && (flags & kReservedLineFlag)) return flags & kVanillaLineFlags;
	return flags & ~kReservedLineFlag;
}

}} // namespace zx::mbf21
