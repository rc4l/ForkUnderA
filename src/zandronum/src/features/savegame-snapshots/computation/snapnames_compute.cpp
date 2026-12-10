// [Doruk-Aksoy] How a savegame's level snapshots name their maps.
// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
#include "snapnames_compute.h"

namespace zx {

bool ComputeSnapshotNamesAreStrings(int saveVersion)
{
	return saveVersion >= kSnapshotNameStringVersion;
}

} // namespace zx
