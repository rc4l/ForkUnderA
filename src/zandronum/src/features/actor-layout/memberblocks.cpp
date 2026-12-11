// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/actor-layout/memberblocks.h"

#include "actor.h"

namespace zx { namespace actorlayout {

char *ExtBlock(void *actor, bool write)
{
	AActor *a = static_cast<AActor *>(actor);
	return write ? reinterpret_cast<char *>(&a->ExtW()) : const_cast<char *>(reinterpret_cast<const char *>(&a->Ext()));
}

char *ClassBlock(void *actor, bool)
{
	return const_cast<char *>(reinterpret_cast<const char *>(&static_cast<AActor *>(actor)->Cls()));
}

} } // namespace zx::actorlayout
