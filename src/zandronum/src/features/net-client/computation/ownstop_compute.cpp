// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

#include "features/net-client/computation/ownstop_compute.h"

namespace zx { namespace netclient {

static void ForgetOld(OwnStops &stops, int now)
{
	if (now < stops.tic || now - stops.tic > kOwnStopTics)
		stops.owed = 0;
}

void ComputeNoteOwnStop(OwnStops &stops, int now)
{
	ForgetOld(stops, now);
	stops.tic = now;
	++stops.owed;
}

bool ComputeTakeOwnStop(OwnStops &stops, int now)
{
	ForgetOld(stops, now);
	if (stops.owed == 0)
		return false;
	--stops.owed;
	return true;
}

}} // namespace zx::netclient
