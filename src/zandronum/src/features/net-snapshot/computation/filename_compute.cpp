// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Kaori Ishida

#include "features/net-snapshot/computation/filename_compute.h"
#include "features/wad-download/computation/downloadplan_compute.h"	// ComputeReservedDeviceName

namespace zx { namespace netsnapshot {

bool ComputeSnapFileNameBad(const std::string &name)
{
	return name.empty() || (name.find_first_of("/\\:") != std::string::npos)
		|| ComputeReservedDeviceName(name);
}

}} // namespace zx::netsnapshot
