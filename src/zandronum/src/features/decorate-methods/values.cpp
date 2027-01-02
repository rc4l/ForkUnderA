// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] uzdoom@a8e7a7c9c9 actor.zs: the methods that give an actor, an item or a state.

#include "actor.h"
#include "actorptrselect.h"
#include "a_pickups.h"
#include "info.h"
#include "p_local.h"
#include "p_pspr.h"
#include "features/decorate-methods/methodtable.h"

namespace zx { namespace decoratemethods {

namespace {

ExpVal GetPointer(AActor *self, const MethodArgs &a)
{
	return ObjectResult(COPY_AAPTR(self, a.Int(0)));
}

ExpVal FindInventory(AActor *self, const MethodArgs &a)
{
	const PClass *type = a.Class(0);
	return ObjectResult(type != NULL ? self->FindInventory(type, a.Bool(1)) : NULL);
}

ExpVal FirstInv(AActor *self, const MethodArgs &)
{
	return ObjectResult(self->FirstInv());
}

ExpVal AimTarget(AActor *self, const MethodArgs &)
{
	FTranslatedLineTarget target;
	P_BulletSlope(self, &target, ALF_PORTALRESTRICT);
	return ObjectResult(target.linetarget);
}

ExpVal RoughMonsterSearch(AActor *self, const MethodArgs &a)
{
	return ObjectResult(P_RoughMonsterSearch(self, a.Int(0), a.Bool(1), a.Bool(2), a.Float(3)));
}

ExpVal FindState(AActor *self, const MethodArgs &a)
{
	return StateResult(a.State(self, 0, a.Bool(1)));
}

ExpVal FindStateByString(AActor *self, const MethodArgs &a)
{
	const FString label = a.String(0);
	return StateResult(label.IsEmpty() ? NULL : self->GetClass()->ActorInfo->FindStateByString(label.GetChars(), a.Bool(1)));
}

const MethodEntry kEntries[] = {
	{ "Actor GetPointer(int aaptr)", GetPointer },
	{ "Inventory FindInventory(class<Inventory> itemtype, bool subclass = false)", FindInventory },
	{ "Inventory FirstInv()", FirstInv },
	{ "Actor AimTarget()", AimTarget },
	{ "Actor RoughMonsterSearch(int distance, bool onlyseekable = false, bool frontonly = false, double fov = 0)", RoughMonsterSearch },
	{ "state FindState(statelabel st, bool exact = false)", FindState },
	{ "state FindStateByString(string st, bool exact = false)", FindStateByString },
};

} // namespace

const MethodTable kValueMethods = { kEntries, sizeof(kEntries) / sizeof(kEntries[0]) };

}} // namespace zx::decoratemethods
