// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/net-client/computation/parseclock_compute.h"

namespace zx { namespace netclient {

unsigned int ComputeParseClockMS(bool fromSocket, unsigned int arrivalMS, unsigned int nowMS)
{
	return fromSocket ? arrivalMS : nowMS;
}

}} // namespace zx::netclient
