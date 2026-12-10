// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] The blocks off the actor that DECORATE's and ACS's native members are found in (computation/memberblock_compute.h).
#ifndef ZX_MEMBERBLOCKS_H
#define ZX_MEMBERBLOCKS_H

namespace zx { namespace actorlayout {

// [Doruk-Aksoy] An actor's rare-field block: the one it reads, or its own when writing (AActor::Ext, AActor::ExtW).
char *ExtBlock(void *actor, bool write);

// [Doruk-Aksoy] The values the actor's class holds for every actor of it (AActor::Cls), which a member only reads.
char *ClassBlock(void *actor, bool write);

} } // namespace zx::actorlayout

#endif
