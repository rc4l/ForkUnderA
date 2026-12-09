// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "actorext_compute.h"

namespace zx { namespace actorlayout {

bool ComputeIsExtMember(intptr_t offset)
{
	return offset >= kExtMemberBase && offset < kClassMemberBase;
}

size_t ComputeExtMemberOffset(intptr_t offset)
{
	return (size_t)(offset - kExtMemberBase);
}

bool ComputeIsClassMember(intptr_t offset)
{
	return offset >= kClassMemberBase;
}

size_t ComputeClassMemberOffset(intptr_t offset)
{
	return (size_t)(offset - kClassMemberBase);
}

} } // namespace zx::actorlayout
