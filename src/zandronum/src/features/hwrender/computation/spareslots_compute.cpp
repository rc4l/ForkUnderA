// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/hwrender/computation/spareslots_compute.h"

#include <functional>

namespace zx { namespace hwrender {

size_t SpareSlotHash::operator()(const SpareSlotKey &k) const
{
	const std::hash<const void *> of;
	return ((of(k.material) * 31 + of(k.baseTex)) * 31 + (size_t)k.blend) * 31 + k.capacity;
}

}} // namespace zx::hwrender
