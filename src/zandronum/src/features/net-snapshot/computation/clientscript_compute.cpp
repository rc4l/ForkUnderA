// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/net-snapshot/computation/clientscript_compute.h"

namespace zx { namespace netsnapshot {

int ComputeCosScriptCall(bool bHasMap, bool bMapIsZero, bool bNameConstant, bool bClientSide)
{
	if (bHasMap && (bMapIsZero == false))
		return SNAPSCRIPT_OTHERMAP;
	if (bNameConstant == false)
		return SNAPSCRIPT_COMPUTED;
	return bClientSide ? SNAPSCRIPT_OK : SNAPSCRIPT_SERVER;
}

}} // namespace zx::netsnapshot
