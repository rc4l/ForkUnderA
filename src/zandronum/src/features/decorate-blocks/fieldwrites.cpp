// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-blocks/fieldwrites.h"
#include "features/actor-layout/computation/actorext_compute.h"
#include "features/decorate-uzdoom/computation/decorateexpr_compute.h"
#include "features/decorate-uzdoom/computation/uservar_compute.h"
#include "features/net-replication/actorstate.h"
#include "features/net-session/netrole.h"

#include "actor.h"
#include "dobjtype.h"
#include "network.h"
#include "thingdef/thingdef_type.h"

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace zx { namespace decorateblocks {

namespace {

// [Doruk-Aksoy] The members blocks wrote on a server since the last SendMemberChanges.
std::vector<PendingWrite> g_pending;

// [Doruk-Aksoy] A member's address as FxClassMember reads it, in the rare-field block for one kept there.
char *MemberAddress(AActor *actor, intptr_t offset)
{
	if (zx::actorlayout::ComputeIsExtMember(offset))
		return reinterpret_cast<char *>(&actor->ExtW()) + zx::actorlayout::ComputeExtMemberOffset(offset);
	return reinterpret_cast<char *>(actor) + offset;
}

int64_t LoadBits(const void *address, bool isFixed)
{
	return isFixed ? static_cast<const fixed_t *>(address)->Raw() : *static_cast<const int *>(address);
}

// [Doruk-Aksoy] Whether a member is fixed point, an array's elements included.
bool IsFixedMember(const PSymbolVariable *var)
{
	const FExpressionType &type = var->ValueType;
	return (type.Type == VAL_Array ? type.BaseType : type.Type) == VAL_Fixed;
}

// [Doruk-Aksoy] Element index's address of a member, the member itself when it is no array.
char *ElementAddress(AActor *actor, const PSymbolVariable *var, int index)
{
	const size_t element = IsFixedMember(var) ? sizeof(fixed_t) : sizeof(int);
	return MemberAddress(actor, var->offset) + (var->ValueType.Type == VAL_Array ? index * element : 0);
}

} // namespace

bool IsClassShared(const PSymbolVariable *var)
{
	return zx::actorlayout::ComputeIsClassMember(var->offset);
}

bool MemberIndexInBounds(const PSymbolVariable *var, int index)
{
	return var->ValueType.Type != VAL_Array || zx::decorateuzdoom::ComputeArrayIndexInBounds(index, var->ValueType.size);
}

double ReadMember(AActor *actor, const PSymbolVariable *var, int index)
{
	const bool isFixed = IsFixedMember(var);
	const int64_t bits = LoadBits(ElementAddress(actor, var, index), isFixed);
	return isFixed ? bits / 65536.0 : double(bits);
}

void WriteMember(AActor *actor, const PSymbolVariable *var, int index, double value, FieldSend send)
{
	// [Doruk-Aksoy] The server's value reaches a client by its command, as A_SetSize's and the alpha a block writes do.
	if (NETWORK_InClientModeAndActorNotClientHandled(actor))
		return;
	const bool isFixed = IsFixedMember(var);
	char *const address = ElementAddress(actor, var, index);
	const int64_t before = LoadBits(address, isFixed);
	if (isFixed)
		*reinterpret_cast<fixed_t *>(address) = FLOAT2FIXED(value);
	else
		*reinterpret_cast<int *>(address) = zx::decorateuzdoom::ComputeUserVarIntFromDouble(value);
	if (zx::net::IsServer() && send != kSendNone)
		ComputeNotePendingWrite(g_pending, actor, address, isFixed, send, before);
}

void SendMemberChanges()
{
	if (g_pending.empty())
		return;
	for (PendingWrite &w : g_pending)
	{
		const AActor *actor = static_cast<const AActor *>(w.actor);
		w.gone = (actor->ObjectFlags & OF_EuthanizeMe) != 0;
		if (!w.gone)
			w.after = LoadBits(w.address, w.isFixed);
	}
	const std::vector<std::pair<const void *, FieldSend>> sends = ComputeChangedSends(g_pending);
	g_pending.clear();
	for (const auto &send : sends)
		zx::netreplication::SendActorField(const_cast<AActor *>(static_cast<const AActor *>(send.first)), send.second);
}

}} // namespace zx::decorateblocks
