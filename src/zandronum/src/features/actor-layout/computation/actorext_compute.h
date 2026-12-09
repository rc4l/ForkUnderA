// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] How a DECORATE native member names a field of the actor's rare-field block, or of its class's values, rather than of the actor: its offset carries a base no actor reaches.
#ifndef ZX_ACTOREXT_COMPUTE_H
#define ZX_ACTOREXT_COMPUTE_H

#include <cstddef>
#include <cstdint>

namespace zx { namespace actorlayout {

// [Doruk-Aksoy] Far past any actor's size, so an offset at or above it can only be one of the block's.
constexpr intptr_t kExtMemberBase = 0x40000000;
// [Doruk-Aksoy] Far past the block's size, where the class values' codes start (features/actor-layout/classfields.h).
constexpr intptr_t kClassMemberBase = 0x50000000;

// [Doruk-Aksoy] The member offset that names the block field offsetInBlock bytes in.
constexpr intptr_t ComputeExtMemberCode(size_t offsetInBlock)
{
	return kExtMemberBase + (intptr_t)offsetInBlock;
}

// [Doruk-Aksoy] The member offset that names the class value offsetInFields bytes into ZxClassFields.
constexpr intptr_t ComputeClassMemberCode(size_t offsetInFields)
{
	return kClassMemberBase + (intptr_t)offsetInFields;
}

// [Doruk-Aksoy] Whether a member offset names a field of the block.
bool ComputeIsExtMember(intptr_t offset);

// [Doruk-Aksoy] The block field's offset in the block, for an offset ComputeIsExtMember accepts.
size_t ComputeExtMemberOffset(intptr_t offset);

// [Doruk-Aksoy] Whether a member offset names one of the class's values.
bool ComputeIsClassMember(intptr_t offset);

// [Doruk-Aksoy] The class value's offset in ZxClassFields, for an offset ComputeIsClassMember accepts.
size_t ComputeClassMemberOffset(intptr_t offset);

} } // namespace zx::actorlayout

#endif
