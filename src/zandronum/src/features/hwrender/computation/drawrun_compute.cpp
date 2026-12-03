// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/hwrender/computation/drawrun_compute.h"

namespace zx { namespace hwrender {

bool ComputeDrawRunAppend(DrawRun &run, unsigned first, unsigned count, DrawRun &out)
{
	if (run.count > 0 && run.first + run.count == first)
	{
		run.count += count;
		return false;
	}
	const bool flushed = ComputeDrawRunFlush(run, out);
	run = { first, count };
	return flushed;
}

bool ComputeDrawRunFlush(DrawRun &run, DrawRun &out)
{
	if (run.count == 0) return false;
	out = run;
	run = { 0, 0 };
	return true;
}

}} // namespace zx::hwrender
