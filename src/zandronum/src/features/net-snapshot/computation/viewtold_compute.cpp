// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

#include "viewtold_compute.h"

namespace zx { namespace netsnapshot {

bool ComputeViewTold(bool told, int ticsSince, double movedSquared, unsigned int angle,
	unsigned int toldAngle)
{
	// [MGOOOOOO] A count that ran backwards is a new game's, whose first view this is.
	if ((told == false) || (ticsSince < 0) || (ticsSince >= kSnapViewResendTics))
		return true;
	if (ticsSince < kSnapViewGapTics)
		return false;
	const unsigned int left = angle - toldAngle, right = toldAngle - angle;
	return (movedSquared >= kSnapViewMove * kSnapViewMove)
		|| (((left < right) ? left : right) >= kSnapViewTurn);
}

bool ComputeViewKept(bool valid, int ticsSince)
{
	return valid && (ticsSince >= 0) && (ticsSince <= kSnapViewKeepTics);
}

SnapEyes ComputeEyes(bool toldAway, bool spectating, bool dead, bool mayWatch)
{
	if (toldAway == false)
		return SNAPEYES_OWN;
	if (spectating || dead)
		return SNAPEYES_TOLD;
	return mayWatch ? SNAPEYES_WATCHED : SNAPEYES_OWN;
}

}} // namespace zx::netsnapshot
