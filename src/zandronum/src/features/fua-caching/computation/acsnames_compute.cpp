// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/fua-caching/computation/acsnames_compute.h"

namespace zx { namespace caching {

bool ComputeAcsNameCandidate(const char *s)
{
	if (s == NULL || *s == '\0') return false;
	size_t n = 0;
	for (; s[n] != '\0'; n++)
	{
		if (n >= kAcsNameMaxLength || (unsigned char)s[n] < 0x20 || s[n] == 0x7f) return false;
	}
	return true;
}

}} // namespace zx::caching
