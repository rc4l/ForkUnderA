// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/gamecopy/computation/framepose_compute.h"

#include <sstream>

namespace zx { namespace gamecopy {

bool ComputeParsePoseSpec(const char *text, std::string &className, double &x, double &y)
{
	className.clear();
	x = y = 0;
	if (text == nullptr) return false;
	std::istringstream in(text);
	std::string name, rest;
	double px = 0, py = 0;
	// [Doruk-Aksoy] Exactly a name and two numbers, nothing after them.
	if (!(in >> name >> px >> py) || (in >> rest)) return false;
	className = name;
	x = px;
	y = py;
	return true;
}

}} // namespace zx::gamecopy
