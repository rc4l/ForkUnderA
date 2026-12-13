// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef __SNAP_CLIENTSCRIPT_COMPUTE_H__
#define __SNAP_CLIENTSCRIPT_COMPUTE_H__

// [Doruk-Aksoy] What the cosmetic classifier makes of a frame that starts a script, by the first test it fails.
enum
{
	SNAPSCRIPT_OK = 0,			// a CLIENTSIDE script on this map, named by a constant
	SNAPSCRIPT_OTHERMAP,		// a map number that is not a constant 0
	SNAPSCRIPT_COMPUTED,		// a script name worked out as the frame runs
	SNAPSCRIPT_SERVER,			// a script that is not CLIENTSIDE, or none by that name
};

namespace zx { namespace netsnapshot {

// [Doruk-Aksoy] ACS_NamedExecute(Always) has a map to test and A_ClientsideACSExecute has none; both need a constant CLIENTSIDE script name.
int ComputeCosScriptCall(bool bHasMap, bool bMapIsZero, bool bNameConstant, bool bClientSide);

}} // namespace zx::netsnapshot

#endif // __SNAP_CLIENTSCRIPT_COMPUTE_H__
