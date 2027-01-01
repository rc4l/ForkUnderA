// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The render copy's polyobjects: which subsectors hold one, split from the copy's own vertices, so a tic's links are neither made nor read.
// [Doruk-Aksoy] A subsector's polyobject BSP is built when a walk first asks for it and kept while the parts in it stay, so a polyobject turning out of sight costs its split alone.

#ifndef ZX_GAMECOPY_POLYOBJS_H
#define ZX_GAMECOPY_POLYOBJS_H

#include "r_defs.h"

#include <vector>

namespace zx { namespace gamecopy {

// [Doruk-Aksoy] The cell of a subsector a polyobject is in, a small index it keeps for the level, or -1 for one no polyobject is in; every cell is under PolyCells().
int PolyCellOf(int subsector);
int PolyCells();
// [Doruk-Aksoy] The polyobject BSP of a cell PolyCellOf gave, built here if its parts changed since it was last asked for; any lane may ask.
const FMiniBSP &PolyBSPIn(int cell);

// [Doruk-Aksoy] Finds the polyobjects that moved, for BlendPolyBSPs to split; part of the fill, after the polyobjects' vertices.
void FillPolyBSPs();
// [Doruk-Aksoy] A polyobject a frame draws away from where the tic left it, and its center there.
struct PolyAway { int poly; fixed_t cx, cy; };
// [Doruk-Aksoy] Splits the polyobjects away from the tic's end, and those that moved and are not, from the copy's vertices, as UZDoom links an interpolated polyobject anew; every frame, after its blend.
void BlendPolyBSPs(const std::vector<PolyAway> &away);
// [rc4l] Forgets the last level's copies.
void InitPolyBSPs();

}} // namespace zx::gamecopy

#endif // ZX_GAMECOPY_POLYOBJS_H
