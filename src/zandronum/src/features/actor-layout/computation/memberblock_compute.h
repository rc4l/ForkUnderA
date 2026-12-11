// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] Where a DECORATE native member's bytes are for one object: in the object, or in a block a locator finds from it.
#ifndef ZX_MEMBERBLOCK_COMPUTE_H
#define ZX_MEMBERBLOCK_COMPUTE_H

namespace zx { namespace actorlayout {

// [Doruk-Aksoy] The block holding a member for one object, the one it reads or, when write is set, its own to write.
typedef char *(*MemberBlock)(void *object, bool write);

// [Doruk-Aksoy] The start of what a member's offset counts from: the block block finds, or the object itself for a member without one.
char *ComputeMemberBase(void *object, MemberBlock block, bool write);

} } // namespace zx::actorlayout

#endif
