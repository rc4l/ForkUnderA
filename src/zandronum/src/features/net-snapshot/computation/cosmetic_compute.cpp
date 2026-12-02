// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "cosmetic_compute.h"

namespace zx { namespace netsnapshot {

bool ComputeCosClientMakes(bool bFixedAction, bool bSpawnerNetworked)
{
	return bFixedAction && bSpawnerNetworked;
}

}} // namespace zx::netsnapshot
