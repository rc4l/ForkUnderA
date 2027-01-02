// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 rc4l

#include "features/iwad-startup/computation/gamefile_compute.h"

#include <cstring>

namespace zx
{

namespace
{

const size_t kLumpEntryBytes = 16, kLumpNameAt = 8, kLumpNameBytes = 8;
const unsigned kMostLumps = 1u << 20;

unsigned LittleLong(const std::string &bytes, size_t at)
{
	unsigned value = 0;
	for (size_t i = 0; i < 4; ++i)
		value |= static_cast<unsigned>(static_cast<unsigned char>(bytes[at + i])) << (8 * i);
	return value;
}

} // namespace

bool ComputeIwadDirectory(const std::string &head, long long &offset, size_t &bytes)
{
	if (head.size() < kWadHeadBytes || head.compare(0, 4, "IWAD") != 0)
		return false;
	const unsigned lumps = LittleLong(head, 4);
	if (lumps > kMostLumps)
		return false;
	offset = LittleLong(head, 8);
	bytes = lumps * kLumpEntryBytes;
	return true;
}

bool ComputeHasPalette(const std::string &directory)
{
	for (size_t at = 0; at + kLumpEntryBytes <= directory.size(); at += kLumpEntryBytes)
	{
		if (std::strncmp(directory.data() + at + kLumpNameAt, "PLAYPAL", kLumpNameBytes) == 0)
			return true;
	}
	return false;
}

} // namespace zx
