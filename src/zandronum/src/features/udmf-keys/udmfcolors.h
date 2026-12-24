// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] features/udmf-keys' colour keys as the level holds them: a table each for the few sectors and sidedefs that set any, read-only once the map is loaded.

#ifndef ZX_UDMFCOLORS_H
#define ZX_UDMFCOLORS_H

#include "features/udmf-keys/computation/udmfkeys_compute.h"

struct sector_t;

namespace zx { namespace udmfkeys {

extern SparseTable<SectorColorKeys> g_sectorColors;
extern SparseTable<SideColorKeys> g_sideColors;

// [Doruk-Aksoy] A sector's colour keys by number, made the first time the map sets one; on the main thread while loading.
inline SectorColorKeys &SectorColorKeysFor(int sectornum) { return ComputeSparseAdd(g_sectorColors, sectornum); }

// [Doruk-Aksoy] A sidedef's colour keys by side_t::Index, the map's own sidedef number, which every side_t copied from it shares.
inline SideColorKeys &SideColorKeysFor(int sideIndex) { return ComputeSparseAdd(g_sideColors, sideIndex); }
inline const SideColorKeys *SideColorKeysOf(int sideIndex) { return ComputeSparseFind(g_sideColors, sideIndex); }

// [Doruk-Aksoy] Whether the level set any sector colour key, so a level without them asks nothing more.
inline bool AnySectorColors() { return !g_sectorColors.keys.empty(); }

// [Doruk-Aksoy] Both tables emptied for the next level.
void ClearColorKeys();

// [Doruk-Aksoy] The slot a sector holds (0 unset), a FakeFlat copy's material colours being its control sector's as CopyColors marks it.
unsigned HeldSpecialColor(const sector_t *sec, int slot);
unsigned HeldAdditiveColor(const sector_t *sec, int slot);

inline unsigned SectorSpecialColor(const sector_t *sec, int slot) { return AnySectorColors() ? HeldSpecialColor(sec, slot) : 0u; }
inline unsigned SectorAdditiveColor(const sector_t *sec, int slot) { return AnySectorColors() ? HeldAdditiveColor(sec, slot) : 0u; }

}} // namespace zx::udmfkeys

#endif
