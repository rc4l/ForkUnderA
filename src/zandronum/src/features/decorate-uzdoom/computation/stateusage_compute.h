// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_STATEUSAGE_COMPUTE_H
#define ZX_STATEUSAGE_COMPUTE_H

namespace zx { namespace decorateuzdoom {

// [Doruk-Aksoy] Who a state's actions may run for, as UZDoom's SUF_ flags.
enum StateUse
{
	kStateUseActor = 1,
	kStateUseOverlay = 2,
	kStateUseWeapon = 4,
	kStateUseItem = 8,
};

// [Doruk-Aksoy] A class's state use when its States block names none, as UZDoom's DefaultStateUsage: a weapon's states run for the weapon, a CustomInventory's for the item.
int ComputeDefaultStateUse(bool isWeapon, bool isItem);

// [Doruk-Aksoy] The use one States(...) qualifier names, case ignored, or 0 for a name UZDoom refuses.
int ComputeStateQualifier(const char *name);

// [Doruk-Aksoy] Whether self in a state of this use may be another actor than the class, as the player is in a weapon's or an item's state.
bool ComputeSelfAmbiguous(int use);

// [Doruk-Aksoy] Where a read of an owning class's variable in such a state reads from.
enum AmbiguousRead
{
	kReadDeclared,
	kReadSelfsOwn,
	kReadZero,
};

// [Doruk-Aksoy] The declared slot when self is of the owning class, else self's own variable of that name and shape, else zeros, so a weapon's variable never reads the player's memory at the weapon's offset.
AmbiguousRead ComputeAmbiguousRead(bool selfIsOwner, bool selfHasSameVariable);

// [Doruk-Aksoy] Whether two variables have one shape: one type, one element type and one array size.
bool ComputeSameVariableShape(int type, int baseType, int size, int otherType, int otherBaseType, int otherSize);

}} // namespace zx::decorateuzdoom

#endif
