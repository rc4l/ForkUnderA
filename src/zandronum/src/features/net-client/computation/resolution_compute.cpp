// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/net-client/computation/resolution_compute.h"

namespace zx { namespace netclient {

void ComputeNoteResolutionSent(ResolutionReport &report, int width, int height)
{
	report.sentWidth = report.seenWidth = width;
	report.sentHeight = report.seenHeight = height;
	report.heldTics = 0;
}

bool ComputeResolutionSettled(ResolutionReport &report, int width, int height, int settleTics)
{
	if (width != report.seenWidth || height != report.seenHeight)
	{
		report.seenWidth = width;
		report.seenHeight = height;
		report.heldTics = 0;
		return false;
	}
	if (width == report.sentWidth && height == report.sentHeight)
		return false;
	return ++report.heldTics >= settleTics;
}

}} // namespace zx::netclient
