// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

#include "features/server-browser/computation/joinlink_compute.h"

namespace zx
{

bool ComputeAsksToPlay(bool fromLink, bool spectating)
{
	return fromLink && spectating;
}

} // namespace zx
