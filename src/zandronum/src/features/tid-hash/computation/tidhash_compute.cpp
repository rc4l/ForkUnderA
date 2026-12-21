// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] The TID hash's size check; ComputeTidBucket itself is inline in the header.
#include "features/tid-hash/computation/tidhash_compute.h"

static_assert((kZxTidHashSize & (kZxTidHashSize - 1)) == 0, "the TID hash's size must be a power of two");
