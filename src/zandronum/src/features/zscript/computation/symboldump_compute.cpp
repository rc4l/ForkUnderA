// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/zscript/computation/symboldump_compute.h"
#include <cstdint>
#include <cstdio>

namespace zs {

namespace {

bool IsSpace(char c)
{
	return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

} // namespace

std::string ComputeSymbolHash(const std::string &printed)
{
	uint64_t hash = 14695981039346656037ull;
	bool space = false, started = false;
	for (char c : printed)
	{
		// [rc4l] A run of whitespace between words hashes as one space, so the printer's line breaks never move a hash.
		if (IsSpace(c))
		{
			space = started;
			continue;
		}
		if (space) hash = (hash ^ uint8_t(' ')) * 1099511628211ull;
		space = false;
		started = true;
		const char lower = (c >= 'A' && c <= 'Z') ? char(c - 'A' + 'a') : c;
		hash = (hash ^ uint8_t(lower)) * 1099511628211ull;
	}
	char text[17];
	snprintf(text, sizeof(text), "%016llx", (unsigned long long)hash);
	return std::string(text, 10);
}

std::string ComputeVersionText(int major, int minor, int revision)
{
	if (major == 0 && minor == 0 && revision == 0) return "";
	std::string text = std::to_string(major) + "." + std::to_string(minor);
	if (revision != 0) text += "." + std::to_string(revision);
	return text;
}

std::string ComputeTsvLine(const std::vector<std::string> &cells)
{
	std::string line;
	for (size_t i = 0; i < cells.size(); i++)
	{
		if (i > 0) line += '\t';
		for (char c : cells[i]) line += (c == '\t' || c == '\n' || c == '\r') ? ' ' : c;
	}
	return line + "\n";
}

} // namespace zs
