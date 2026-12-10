// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "displayplayer_compute.h"

namespace zx { namespace netclient {

void DisplayPlayerRepeat::Sent(int player)
{
	if (player != sent)
	{
		sent = player;
		copies = Copies - 1;
	}
	since = 0;
}

bool DisplayPlayerRepeat::Due(int viewing)
{
	if (viewing != sent) return true;
	if (copies > 0)
	{
		copies--;
		return true;
	}
	return ++since >= Refresh;
}

}} // namespace zx::netclient
