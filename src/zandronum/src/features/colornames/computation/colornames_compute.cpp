// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/colornames/computation/colornames_compute.h"

#include <cstdio>
#include <cstdlib>

namespace {

std::string Lower(std::string s)
{
	for (char &c : s) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
	return s;
}

} // namespace

namespace zx {

bool ComputeColorNames(const std::string &text, ColorNames &out)
{
	out.clear();
	const char *at = text.c_str();
	const char *const end = at + text.size();
	unsigned channels[3] = { 0, 0, 0 };
	int step = 0;
	while (at < end)
	{
		if (*at <= ' ') at++;
		else if (step == 0 && *at == '!')
		{
			while (at < end && *at != '\n') at++;
		}
		else if (step < 3)
		{
			char *after;
			channels[step++] = (unsigned)strtoul(at, &after, 10);
			if (after == at) return false;
			at = after;
		}
		else
		{
			// [Doruk-Aksoy] The name is the rest of the line without the blanks at its end.
			const char *stop = at;
			while (stop < end && *stop != '\n') stop++;
			const char *const line = stop;
			while (stop[-1] <= ' ') stop--;
			char color[32];
			snprintf(color, sizeof(color), "#%02x%02x%02x", channels[0], channels[1], channels[2]);
			out.emplace(Lower(std::string(at, stop)), color);
			at = line;
			step = 0;
		}
	}
	return true;
}

std::string ComputeColorByName(const ColorNames &names, const char *name)
{
	const ColorNames::const_iterator at = names.find(Lower(name));
	return at != names.end() ? at->second : std::string();
}

} // namespace zx
