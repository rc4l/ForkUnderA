// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
//
// [rc4l] The storage a native global FUA lacks gets in its place, which the script reads and the engine never does.
#pragma once

#include <cstddef>

namespace zs {

// [rc4l] How a stand-in global is stored: its bytes and alignment, and whether it is a pointer that must point at an empty array.
struct ShadowStorage
{
	size_t Size;
	size_t Align;
	bool EmptyArrayView;
};

// [rc4l] A type's size and alignment as stand-in storage; a native array view, whose size is unknown (~0), becomes one pointer.
ShadowStorage ComputeShadowStorage(unsigned size, unsigned align);

} // namespace zs
