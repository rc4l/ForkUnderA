// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] Where each part of one allocation goes when every part needs its own alignment, such as a script function's code and constants.
#pragma once
#include <cstddef>

namespace zs {

struct BlockPart
{
	size_t Count, Size, Align;
};

// [rc4l] Writes each part's offset, in order, rounded up to its alignment (a power of two), and gives the block's size after the last.
size_t ComputeBlockLayout(const BlockPart *parts, size_t count, size_t *offsets);

} // namespace zs
