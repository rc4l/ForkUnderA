// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_ACSPOSITION_COMPUTE_H
#define ZX_ACSPOSITION_COMPUTE_H

namespace zx { namespace acsposition {

// [Doruk-Aksoy] The fua_ function numbers compiled scripts hold (zt-bcc's zcommon.bcs).
enum Function
{
	kSetActorOrigin = 24036,
	kSetActorSize = 24037,
};

// [Doruk-Aksoy] fua_SetActorOrigin's flags (FUA_ORIGIN_ in zcommon.bcs).
enum OriginFlag
{
	kOriginTestFit = 1 << 0,	// [Doruk-Aksoy] Answer whether the actor fits where it was put; it is put there either way.
	kOriginNoInterp = 1 << 1,	// [Doruk-Aksoy] Snap: drawn at the new place at once, not slid there over the tic.
};

// [Doruk-Aksoy] What fua_SetActorOrigin does for its flags.
struct OriginPlan
{
	bool testFit;
	bool snap;
};

OriginPlan ComputeOriginPlan(int flags);

// [Doruk-Aksoy] What fua_SetActorOrigin returns: 0 for no actor, else 1, but 0 when it was asked to test the fit and the actor doesn't fit.
int ComputeOriginResult(bool hasActor, bool testFit, bool fits);

}} // namespace zx::acsposition

#endif
