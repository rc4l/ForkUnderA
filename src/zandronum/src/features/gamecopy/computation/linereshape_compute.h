// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Whether a line's change reaches the walls the level mesh baked from it, which only its sides' own changes rebaked.

#ifndef ZX_GAMECOPY_LINERESHAPE_COMPUTE_H
#define ZX_GAMECOPY_LINERESHAPE_COMPUTE_H

namespace zx { namespace gamecopy {

// [Doruk-Aksoy] What of a line the wall bake reads: its alpha (raw fixed), its special (a mirror or horizon) and its flags masked to those the bake reads.
struct LineWallLook
{
	long long alpha;
	int special;
	unsigned drawFlags;
};

// [Doruk-Aksoy] True when the line's walls must be baked again: TranslucentLine's alpha, a peg or blend flag, or a special that makes or unmakes a mirror changed.
bool ComputeLineReshapesWalls(const LineWallLook &was, const LineWallLook &now);

}} // namespace zx::gamecopy

#endif // ZX_GAMECOPY_LINERESHAPE_COMPUTE_H
