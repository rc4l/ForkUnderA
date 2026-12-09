// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
#include "savemapwad_compute.h"

#include <cctype>

bool ComputeSaveMapWadMatches(const char *savedMapWad, const char *mapWadNow)
{
	if (savedMapWad == nullptr || mapWadNow == nullptr) return savedMapWad == mapWadNow;
	for (; *savedMapWad != 0 && *mapWadNow != 0; ++savedMapWad, ++mapWadNow)
	{
		if (std::tolower((unsigned char)*savedMapWad) != std::tolower((unsigned char)*mapWadNow)) return false;
	}
	return *savedMapWad == *mapWadNow;
}
