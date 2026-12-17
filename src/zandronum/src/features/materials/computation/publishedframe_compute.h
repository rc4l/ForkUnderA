// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Where a texture's sprite frame is published for the lanes, two slots a texture, one for each expansion.

#ifndef ZX_PUBLISHEDFRAME_COMPUTE_H
#define ZX_PUBLISHEDFRAME_COMPUTE_H

namespace zx { namespace materials {

// [Doruk-Aksoy] The slot of texture `index` drawn expanded or not, among `slots`, -1 when it has none.
int ComputePublishedSlot(int index, bool expand, int slots);

// [Doruk-Aksoy] The slots `textures` textures need.
int ComputePublishedSlots(int textures);

}} // namespace zx::materials

#endif // ZX_PUBLISHEDFRAME_COMPUTE_H
