// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-uzdoom/computation/stateusage_compute.h"
#include "features/decorate-uzdoom/computation/decorateexpr_compute.h"

namespace zx { namespace decorateuzdoom {

int ComputeDefaultStateUse(bool isWeapon, bool isItem)
{
	const int use = kStateUseActor | kStateUseOverlay;
	if (isWeapon)
		return use | kStateUseWeapon;
	return isItem ? use | kStateUseItem : use;
}

int ComputeStateQualifier(const char *name)
{
	static const struct { const char *name; int use; } kQualifiers[] =
	{
		{ "actor", kStateUseActor }, { "overlay", kStateUseOverlay }, { "weapon", kStateUseWeapon }, { "item", kStateUseItem },
	};
	for (const auto &q : kQualifiers)
	{
		if (ComputeNameTextEquals(name, q.name))
			return q.use;
	}
	return 0;
}

bool ComputeSelfAmbiguous(int use)
{
	return (use & (kStateUseWeapon | kStateUseItem)) != 0;
}

AmbiguousRead ComputeAmbiguousRead(bool selfIsOwner, bool selfHasSameVariable)
{
	if (selfIsOwner)
		return kReadDeclared;
	return selfHasSameVariable ? kReadSelfsOwn : kReadZero;
}

bool ComputeSameVariableShape(int type, int baseType, int size, int otherType, int otherBaseType, int otherSize)
{
	return type == otherType && baseType == otherBaseType && size == otherSize;
}

}} // namespace zx::decorateuzdoom
