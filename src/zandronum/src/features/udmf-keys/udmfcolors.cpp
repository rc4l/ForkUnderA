// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/udmf-keys/udmfcolors.h"

#include "r_defs.h"
#include "r_state.h"

namespace zx { namespace udmfkeys {

SparseTable<SectorColorKeys> g_sectorColors;
SparseTable<SideColorKeys> g_sideColors;

void ClearColorKeys()
{
	ComputeSparseClear(g_sectorColors);
	ComputeSparseClear(g_sideColors);
}

// [Doruk-Aksoy] Only a copy outside the level's sectors carries CopyColors' mark, in whichever view FakeFlat wrote, so a level sector's flags, which the game thread writes, are never read here.
static const SectorColorKeys *KeysOf(const sector_t *sec, bool special)
{
	if (sec == NULL) return NULL;
	const bool copy = sec < sectors || sec >= sectors + numsectors;
	if (special && copy && ((sec->MoreFlags | sec->rc.MoreFlags) & SECF_TRANSFERCOLORS) != 0 && sec->heightsec != NULL) sec = sec->heightsec;
	return ComputeSparseFind(g_sectorColors, sec->sectornum);
}

unsigned HeldSpecialColor(const sector_t *sec, int slot)
{
	const SectorColorKeys *k = KeysOf(sec, true);
	return k != NULL ? k->special[slot] : 0u;
}

unsigned HeldAdditiveColor(const sector_t *sec, int slot)
{
	const SectorColorKeys *k = KeysOf(sec, false);
	return k != NULL ? k->additive[slot] : 0u;
}

}} // namespace zx::udmfkeys
