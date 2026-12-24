// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] The level's buffers, held by each binding rather than by its pipeline, so a pipeline outlives the level and a replaced buffer only means new bindings.

#ifndef ZX_HWRENDER_LEVELBINDINGS_COMPUTE_H
#define ZX_HWRENDER_LEVELBINDINGS_COMPUTE_H

namespace zx { namespace hwrender {

// [Doruk-Aksoy] Each buffer sized by the level or replaced as it grows, by the name the shaders declare it under.
enum LevelBuffer { kLevelPieces, kLevelStackVis, kLevelDynData, kLevelModelGeo, kLevelSectorLight, kLevelFlatHeights, kLevelBuffers };

// [Doruk-Aksoy] The name buffer `buffer` is declared under, or null for none.
const char *ComputeLevelBufferName(int buffer);

// [Doruk-Aksoy] How many of a binding's `n` level buffers are not the current ones: holding another (an old level's or one since replaced), or none where one exists.
int ComputeStaleLevelBuffers(const void *const *held, const void *const *current, int n);

// [rc4l] The entries to make a level table (the sector light table, the flat heights) hold for `entries`: a quarter more, at least 1024, so a level loaded after a smaller one rarely makes it again with the pipelines that bind it.
unsigned ComputeLevelTableCapacity(int entries);

}} // namespace zx::hwrender

#endif // ZX_HWRENDER_LEVELBINDINGS_COMPUTE_H
