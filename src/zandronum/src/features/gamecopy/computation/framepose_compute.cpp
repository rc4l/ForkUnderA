// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/gamecopy/computation/framepose_compute.h"

#include <cstdio>

namespace zx { namespace gamecopy {

bool ComputeParsePoseSpec(const char *text, std::string &className, double &x, double &y)
{
	className.clear();
	x = y = 0;
	char name[64];
	char rest = 0;
	if (text == nullptr || std::sscanf(text, " %63s %lf %lf %c", name, &x, &y, &rest) != 3)
	{
		x = y = 0;
		return false;
	}
	className = name;
	return true;
}

}} // namespace zx::gamecopy
