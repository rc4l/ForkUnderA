// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [Doruk-Aksoy] A loaded level readied for the renderer, moved from GL's gl_PreprocessLevel and gl_CleanLevelData.

#ifndef ZX_LEVELPREP_H
#define ZX_LEVELPREP_H

namespace zx { namespace leveledit { struct LevelPatch; } }

namespace zx { namespace levelprep {

// [rc4l] Map sections, each sector's subsectors and vertices, transparent doors, the vertices' sectors and height lists, side segs in order, the stacked portals and MAPINFO's gl_renderer options.
void PrepareLevel();

// [rc4l] Free what PrepareLevel made, and the level's light actors, before the level goes.
void CleanLevel();
// [Doruk-Aksoy] features/level-edit: what PrepareLevel made of the nodes, lines and vertices, freed so it can be made again.
void ForgetGeometry();
// [Doruk-Aksoy] Or only what a change touched, listing the sides whose segs changed; false when the level has something a patch can't follow.
bool PatchLevel(leveledit::LevelPatch &patch);

}} // namespace zx::levelprep

#endif // ZX_LEVELPREP_H
