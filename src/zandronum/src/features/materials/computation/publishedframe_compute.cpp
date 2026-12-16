// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/materials/computation/publishedframe_compute.h"

namespace zx { namespace materials {

int ComputePublishedSlot(int index, bool expand, int slots)
{
	if (index < 0) return -1;
	const int slot = index * 2 + (expand ? 1 : 0);
	return slot < slots ? slot : -1;
}

int ComputePublishedSlots(int textures)
{
	return textures > 0 ? textures * 2 : 0;
}

}} // namespace zx::materials
