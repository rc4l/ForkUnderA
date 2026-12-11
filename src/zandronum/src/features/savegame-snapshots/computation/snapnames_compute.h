// [Doruk-Aksoy] How a savegame's level snapshots name their maps, kept engine-free so it is unit-tested.
// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
#ifndef ZX_SNAPNAMES_COMPUTE_H
#define ZX_SNAPNAMES_COMPUTE_H

namespace zx {

// [Doruk-Aksoy] The save version (ours, version.h) from which level snapshots, visited levels and ACS defereds name their map as a full string instead of a byte-length prefix and up to 255 bytes.
const int kSnapshotNameStringVersion = 4513;

// [Doruk-Aksoy] Whether a save of this version names its snapshots' maps as full strings.
bool ComputeSnapshotNamesAreStrings(int saveVersion);

} // namespace zx

#endif
