// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/materials/computation/hirestex_compute.h"

#include <cstring>
#include <string>

namespace zx { namespace materials {

std::string ComputeHiresFolder(const char *pattern)
{
	if (strncmp(pattern, "%s", 2) == 0) pattern += 2;
	const char *slash = strrchr(pattern, '/');
	return slash != NULL ? std::string(pattern, slash) : std::string();
}

}} // namespace zx::materials
