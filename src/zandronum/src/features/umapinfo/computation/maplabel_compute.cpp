// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/umapinfo/computation/maplabel_compute.h"

#include <string>

namespace zx { namespace umapinfo {

std::string ComputeMapNamePrefix(const std::string &label, const std::string &mapName, int showMapLabel, bool isHub)
{
	if (!label.empty()) return label == "*" ? std::string() : label + ": ";
	if (showMapLabel == 1 || (showMapLabel == 2 && !isHub)) return mapName + ": ";
	return std::string();
}

}} // namespace zx::umapinfo
