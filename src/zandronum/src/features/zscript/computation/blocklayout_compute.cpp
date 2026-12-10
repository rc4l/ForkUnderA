// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
#include "features/zscript/computation/blocklayout_compute.h"

namespace zs {

size_t ComputeBlockLayout(const BlockPart *parts, size_t count, size_t *offsets)
{
	size_t at = 0;
	for (size_t i = 0; i < count; i++)
	{
		at = (at + parts[i].Align - 1) & ~(parts[i].Align - 1);
		offsets[i] = at;
		at += parts[i].Count * parts[i].Size;
	}
	return at;
}

} // namespace zs
