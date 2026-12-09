// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-uzdoom/computation/fieldreads_compute.h"

namespace zx { namespace decorateuzdoom {

const char *ComputeFlagFieldName(const char *name)
{
	if (name == nullptr || (name[0] != 'b' && name[0] != 'B') || name[1] == 0)
		return nullptr;
	return name + 1;
}

std::uint32_t ComputeBloodColorRead(std::uint32_t stored)
{
	return stored == 0 ? 0 : (stored & 0xFFFFFFu) | 0xFF000000u;
}

}} // namespace zx::decorateuzdoom
