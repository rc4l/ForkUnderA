// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_LEVELPATCH_SPARESLOTS_H
#define ZX_LEVELPATCH_SPARESLOTS_H

namespace zx { namespace leveledit {

// [Doruk-Aksoy] Slots every map's arrays keep free past their counts, so a line or sector added in play moves none that something points at.
const int kSpareSectors = 128;
const int kSpareLines = 1024;
const int kSpareSides = 2 * kSpareLines;

}} // namespace zx::leveledit

#endif
