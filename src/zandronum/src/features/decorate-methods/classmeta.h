// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_DECORATE_CLASSMETA_H
#define ZX_DECORATE_CLASSMETA_H

#include <climits>

#include "actor.h"
#include "m_fixed.h"

namespace zx { namespace decoratemethods {

// [Doruk-Aksoy] Its class's camera height, INT_MIN (UZDoom's none) when it sets none, told by two defaults since INT_MIN fits no fixed default.
inline double CameraHeightOf(const PClass *cls)
{
	const fixed_t set = cls->Meta.GetMetaFixed(AMETA_CameraHeight, 0);
	return set == cls->Meta.GetMetaFixed(AMETA_CameraHeight, FRACUNIT) ? FIXED2DBL(set) : double(INT_MIN);
}

}} // namespace zx::decoratemethods

#endif // ZX_DECORATE_CLASSMETA_H
