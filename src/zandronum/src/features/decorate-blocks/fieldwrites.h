// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] A { } block's writes of native members, as UZDoom stores them, and what a server sends of them once the block is done.
#ifndef ZX_DECORATE_BLOCKS_FIELDWRITES_H
#define ZX_DECORATE_BLOCKS_FIELDWRITES_H

#include "features/decorate-blocks/computation/blocks_compute.h"

class AActor;
struct PSymbolVariable;

namespace zx { namespace decorateblocks {

// [Doruk-Aksoy] Whether a member lives in the block every actor of a class shares, which a block may not write.
bool IsClassShared(const PSymbolVariable *var);

// [Doruk-Aksoy] Whether index is inside member var, always for a member that is no array.
bool MemberIndexInBounds(const PSymbolVariable *var, int index);

// [Doruk-Aksoy] The value of actor's member var (element index of an array, in bounds), a fixed one in map units.
double ReadMember(AActor *actor, const PSymbolVariable *var, int index);

// [Doruk-Aksoy] Stores value in actor's member var (element index of an array, in bounds), a client leaving an actor the server owns to the server's command.
void WriteMember(AActor *actor, const PSymbolVariable *var, int index, double value, FieldSend send);

// [Doruk-Aksoy] Sends each member the blocks run since the last call changed, once, as ZxRunBlock's outermost run ends.
void SendMemberChanges();

}} // namespace zx::decorateblocks

#endif // ZX_DECORATE_BLOCKS_FIELDWRITES_H
