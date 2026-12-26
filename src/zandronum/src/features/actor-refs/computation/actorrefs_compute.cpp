// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/actor-refs/computation/actorrefs_compute.h"

#include <cstring>

namespace zx { namespace actorrefs {

int ComputeGivenTid(int tid)
{
	return ComputeIsRef(tid) ? 0 : tid;
}

bool ComputeGivenTidWarns(int tid)
{
	return ComputeIsRef(tid) && !ComputeAsksForRef(tid);
}

int ComputeNewRefArg(int special)
{
	return (special == 135 || special == 137 || special == 139) ? 3 : -1;
}

int32_t ComputeSpawnResult(int32_t count, int32_t newtid, int32_t lastRef)
{
	return (ComputeAsksForRef(newtid) && count != 0) ? lastRef : count;
}

PointerChange ComputePointerChange(int pointer, bool hasActor, bool hasTarget, bool isSelf, bool isMonster, bool targetIsPlayer)
{
	const bool runs = hasActor && (pointer == kPointerTarget || pointer == kPointerMaster || pointer == kPointerTracer);
	const bool names = runs && hasTarget && !isSelf;
	return PointerChange{ runs, runs && !names, names && pointer == kPointerMaster && isMonster && targetIsPlayer };
}

int ComputeLastSpawnedSlot(int count, int i)
{
	if (i < 0)
		return count - 1;
	return i < count ? i : -1;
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
