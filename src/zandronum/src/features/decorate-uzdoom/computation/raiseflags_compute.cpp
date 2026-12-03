// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/decorate-uzdoom/computation/raiseflags_compute.h"

namespace zx { namespace decorateuzdoom {

RaiseRules ComputeRaiseRules(int flags, bool byClient, bool hasRaiser)
{
	RaiseRules r;
	r.checkPosition = !byClient && !(flags & kRfNoCheckPosition);
	r.copyFriendliness = hasRaiser && (flags & kRfTransferFriendliness) != 0;
	return r;
}

}} // namespace zx::decorateuzdoom
