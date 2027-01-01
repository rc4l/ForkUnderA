// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The render copy of the map: filled from the live game between tics, blended between two tics once per view, and checked against the live game by fua_copy_check while tics run inline.

#ifndef ZX_GAMECOPY_H
#define ZX_GAMECOPY_H

#include "features/gamecopy/computation/blend_compute.h"

#include <vector>

namespace zx { namespace leveledit { struct LevelPatch; } }

namespace zx { namespace gamecopy {

// [rc4l] Copies every sector, side, line, polyobject vertex and actor the renderer reads, bumping each one's change counters where its copy changed, and gathers the interpolations' blends; between tics only, and once a tic (ComputeFillDue).
void FillMap();
// [rc4l] FillMap whether or not a tic ran since, for a view asked for before the level's first fill.
void FillNow();
// [Doruk-Aksoy] The frame's pose of the records (SetFramePoseSource), once per drawn frame after any fill and before the views.
void PoseFrame();
// [Kaori-Chani] Hands features/net-snapshot where this frame draws each player, `frac` of the way
// through the tic, for the next move command's report.
void NoteShownPlayers(zx::Fixed frac);
// [Doruk-Aksoy] Called in each fill after the mirrors are placed (features/frame installs fua_debug_fill_us's stall).
void SetFillStall(void (*stall)());
// [Doruk-Aksoy] The sectors fills took since the last call, for the one table kept of them (the backend's sector light table); false, with none, when every sector must be read, as after a level's start.
bool DrainTakenSectors(std::vector<int> &out);
// [rc4l] The map's changes since the copy last took it, found as a tic's playsim ends on the thread that ran it, so the next fill takes only those.
void ScanAtTicEnd();
// [Doruk-Aksoy] Whether a client's tics run on the game thread, its packets read only as one starts, so its tic's end scan holds until the fill.
void SetClientTicsThreaded(bool on);
// [rc4l] A new level: every copy taken whole and its counters started over.
void InitLevel();
// [rc4l] The level's data is about to be freed: no list keeps an index into it, and nothing is filled until the next InitLevel.
void ForgetLevel();
// [Doruk-Aksoy] features/level-edit: only what a change of the level's geometry touched taken again, its new sectors, sides and lines among it.
void PatchLevel(const leveledit::LevelPatch &patch);
// [Doruk-Aksoy] A save, hub return or map reset rewrote the map without the setters noting it, so the next scan compares every sector, side and line and finds every decal.
void NoteMapLoaded();
// [rc4l] Moves the copy's moving planes, scrolls and polyobjects to smoothratio of the way through the last tic, as the interpolations move the live game for one view.
void BlendMap(zx::Fixed smoothratio);
// [rc4l] Where each interpolation adds its values at the start and end of the tic while FillMap gathers them.
Blends &GatheringBlends();

// [rc4l] Whether fua_copy_check is on, which has a view GL does not draw move the live game too.
bool CopyCheckOn();

// [rc4l] fua_copy_check, before a frame's views: what no blend moves still matches the live game, which only something changing the game outside a tic breaks.
void CheckBeforeViews();
// [rc4l] fua_copy_check, after a view's interpolations moved the live game: the copy's blends landed where they did.
void CheckAfterInterpolation();

}} // namespace zx::gamecopy

#endif // ZX_GAMECOPY_H
