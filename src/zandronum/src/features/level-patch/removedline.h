// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_LEVELPATCH_REMOVEDLINE_H
#define ZX_LEVELPATCH_REMOVEDLINE_H

#include "r_defs.h"

namespace zx { namespace leveledit {

// [Doruk-Aksoy] Whether a line was removed: it keeps its slot with no length, which no line of a map has once that has loaded.
inline bool IsRemoved(const line_t &line)
{
	return line.v1 == line.v2;
}

}} // namespace zx::leveledit

#endif
