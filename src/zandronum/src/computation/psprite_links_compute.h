// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] features/zscript: how a player's layers, kept sorted by id, are linked for script and copied over each other.
#pragma once

#include <cstddef>

// [rc4l] Each layer's next active layer after it, or -1, and the first active one in *head, as UZDoom's PlayerInfo.psprites and PSprite.Next walk the layers that exist.
void ComputePSpriteLinks(const bool *active, size_t count, int *next, int *head);

// [rc4l] For each id a copy brings, the index of the held layer of that id it lands in, or -1 for a new one; a held layer no id brings is marked in removes.
void ComputeLayerReuse(const int *held, size_t heldCount, const int *brought, size_t broughtCount, int *reuse, bool *removes);
