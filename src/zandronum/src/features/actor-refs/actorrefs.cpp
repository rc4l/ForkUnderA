// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/actor-refs/actorrefs.h"

#include <cstddef>
#include <cstdint>

#include "c_console.h"
#include "features/acs-handles/acshandles.h"

namespace zx { namespace actorrefs {

namespace {

// [Doruk-Aksoy] The refusal kinds warned this map; past the capacity each refusal warns.
constexpr size_t kWarnKinds = 16;
const char *g_warned[kWarnKinds];
size_t g_warnedCount = 0;

} // namespace

int32_t ActivatorRefOf(AActor *activator)
{
	return zx::acshandles::RefFor(activator);
}

int GivenTid(int tid, const char *kind)
{
	const int given = ComputeGivenTid(tid);
	if (given != tid && ComputeWarnOnce(kind, g_warned, g_warnedCount, kWarnKinds))
		Printf("%s: a TID at or below %d is an actor reference in FUA, so it was not given.\n", kind, zx::acshandles::kRefMax);
	return given;
}

void NewLevel()
{
	g_warnedCount = 0;
}

}} // namespace zx::actorrefs
