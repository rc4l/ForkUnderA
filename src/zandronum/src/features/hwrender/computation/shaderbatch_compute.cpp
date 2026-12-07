// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/hwrender/computation/shaderbatch_compute.h"

namespace zx { namespace hwrender {

int ComputeTranslateWorkers(int hardwareThreads, int shaders)
{
	// [Doruk-Aksoy] The thread making the shaders keeps one hardware thread and the pool's caller takes a share of the work itself.
	const int spare = hardwareThreads - 2;
	const int wanted = shaders - 1;
	const int workers = spare < wanted ? spare : wanted;
	return workers > 0 ? workers : 0;
}

std::vector<bool> ComputeUserShadersSettled(int shaders, const std::vector<int> &owner, const std::vector<bool> &settled)
{
	std::vector<bool> in(shaders > 0 ? (size_t)shaders : 0, true);
	for (size_t i = 0; i < owner.size(); i++)
	{
		if (i >= settled.size() || settled[i]) continue;
		if (owner[i] < 0) return std::vector<bool>(in.size(), false);
		if (owner[i] < shaders) in[(size_t)owner[i]] = false;
	}
	return in;
}

}} // namespace zx::hwrender
