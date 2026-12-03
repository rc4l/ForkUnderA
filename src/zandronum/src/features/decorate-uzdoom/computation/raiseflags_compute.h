// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_RAISEFLAGS_COMPUTE_H
#define ZX_RAISEFLAGS_COMPUTE_H

namespace zx { namespace decorateuzdoom {

// [Doruk-Aksoy] The RF_ flags the A_Raise functions and Thing_Raise take, as UZDoom's constants.zs numbers them.
enum RaiseFlagBits
{
	kRfTransferFriendliness = 1,
	kRfNoCheckPosition = 2,
};

// [Doruk-Aksoy] What P_Thing_Raise does for a set of RF_ flags.
struct RaiseRules
{
	bool checkPosition;		// a corpse with no room stays dead
	bool copyFriendliness;	// the raised thing takes the raiser's side
};

// [Doruk-Aksoy] A client told to raise by the server never checks, since the server already did.
RaiseRules ComputeRaiseRules(int flags, bool byClient, bool hasRaiser);

}} // namespace zx::decorateuzdoom

#endif // ZX_RAISEFLAGS_COMPUTE_H
