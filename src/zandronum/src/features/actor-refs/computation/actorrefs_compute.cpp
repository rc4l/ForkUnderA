// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/actor-refs/computation/actorrefs_compute.h"

#include <cstring>

namespace zx { namespace actorrefs {

int ComputeGivenTid(int tid)
{
	return ComputeIsRef(tid) ? 0 : tid;
}

bool ComputeTidMatches(int tid, int actorTid, bool isNamedActor)
{
	return ComputeIsRef(tid) ? isNamedActor : actorTid == tid;
}

bool ComputeWarnOnce(const char *kind, const char **warned, size_t &count, size_t capacity)
{
	for (size_t i = 0; i < count; ++i)
		if (strcmp(warned[i], kind) == 0)
			return false;
	if (count < capacity)
		warned[count++] = kind;
	return true;
}

}} // namespace zx::actorrefs
