// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/zscript/computation/shadowstorage_compute.h"

namespace zs {

ShadowStorage ComputeShadowStorage(unsigned size, unsigned align)
{
	if (size == ~0u) return { sizeof(void *), alignof(void *), true };
	return { size > 0 ? size : 1, align > 0 ? align : 1, false };
}

} // namespace zs
