// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/global-header/computation/menuresume_compute.h"

namespace zx
{

MenuSection ComputeMenuToOpen(const MenuResumeIn &in)
{
	// A finished join outranks everything else: it is the one case where the player has already been
	// told, in as many words, where opening the menu will take them.
	if (in.joinReady)
		return MenuSection::Browser;

	return in.lastShown;
}

LeaveStep ComputeLeaveStep(bool leaving, bool actionPending, bool onServer, bool atConsole)
{
	if (!leaving || actionPending)
		return LeaveStep::Wait;
	if (onServer)
		return LeaveStep::Forget;
	return atConsole ? LeaveStep::Open : LeaveStep::Wait;
}

} // namespace zx
