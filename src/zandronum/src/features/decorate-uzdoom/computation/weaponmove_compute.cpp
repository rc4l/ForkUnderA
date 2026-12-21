// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-uzdoom/computation/weaponmove_compute.h"

namespace zx { namespace decorateuzdoom {

namespace {
const int64_t kUnit = int64_t(1) << 16;
}

int64_t ComputeLoweredWeaponY(int64_t y, int speed, bool instant, int64_t bottom)
{
	return instant ? bottom : y + int64_t(speed) * kUnit;
}

int64_t ComputeRaisedWeaponY(int64_t y, int speed, int64_t top)
{
	const int64_t raised = y - int64_t(speed) * kUnit;
	return raised > top ? raised : top;
}

}} // namespace zx::decorateuzdoom
