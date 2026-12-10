// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "memberblock_compute.h"

namespace zx { namespace actorlayout {

char *ComputeMemberBase(void *object, MemberBlock block, bool write)
{
	return block != nullptr ? block(object, write) : static_cast<char *>(object);
}

} } // namespace zx::actorlayout
