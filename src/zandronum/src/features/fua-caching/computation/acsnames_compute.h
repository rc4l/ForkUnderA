// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Which strings of a level's ACS modules the precache looks up as class and sound names, since scripts give, spawn and play those by name.

#ifndef ZX_ACSNAMES_COMPUTE_H
#define ZX_ACSNAMES_COMPUTE_H

#include <cstddef>

namespace zx { namespace caching {

// [Doruk-Aksoy] The longest string looked up as a name; longer ones are messages.
const size_t kAcsNameMaxLength = 96;

// [Doruk-Aksoy] Whether an ACS string could name a class or a sound: 1 to kAcsNameMaxLength bytes with no control character, so message texts with their line breaks and colour escapes are not looked up.
bool ComputeAcsNameCandidate(const char *s);

}} // namespace zx::caching

#endif // ZX_ACSNAMES_COMPUTE_H
