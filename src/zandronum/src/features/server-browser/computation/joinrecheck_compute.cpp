// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/server-browser/computation/joinrecheck_compute.h"

namespace zx
{

JoinRecheckStep ComputeJoinRecheckStep(bool stillAsking, bool rowActive, int msWaited, int timeoutMs)
{
	if (stillAsking && (msWaited < timeoutMs))
		return JoinRecheckStep::Wait;
	if (!rowActive)
		return JoinRecheckStep::Gone;
	return JoinRecheckStep::Join;
}

} // namespace zx
