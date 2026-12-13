// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Whether a name may stand for a DECORATE integer property's value, as `Stamina DMG_FIRE | DMG_MAGIC` writes it.
#ifndef ZX_PROPERTYCONSTANTS_COMPUTE_H
#define ZX_PROPERTYCONSTANTS_COMPUTE_H

namespace zx
{

// [Doruk-Aksoy] What a name in an integer property's value turned out to be.
enum class PropertyConstantKind
{
	Missing,
	NotConstant,
	Float,
	Int,
};

// [Doruk-Aksoy] Why that name cannot give the value, worded to follow it in a script message, or NULL when it can.
const char *ComputePropertyConstantProblem(PropertyConstantKind kind);

} // namespace zx

#endif // ZX_PROPERTYCONSTANTS_COMPUTE_H
