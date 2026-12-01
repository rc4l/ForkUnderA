// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#include "features/mbf21/computation/smartmove_compute.h"

namespace zx { namespace mbf21 {

bool ComputeSmartMoveEnabled(bool actorFlag, bool compatBit)
{
	return actorFlag || compatBit;
}

int ComputeUnderDamage(const HazardSector *sectors, int count)
{
	int dir = 0;
	for (int i = 0; i < count; i++)
	{
		const HazardSector &s = sectors[i];
		// [Doruk-Aksoy] uzdoom@d15f450fe: unlike MBF, a non-crushing ceiling mover counts too.
		if (s.crushingCeiling)
			dir |= s.ceilingDirection;
		// [Doruk-Aksoy] uzdoom@34dc20451: a hurting floor the actor is exposed to decides alone.
		if (s.damaging && s.reachesActor)
			return s.hurtsActor ? -1 : 0;
	}
	return dir;
}

bool ComputeMarksLift(int special, int typeArg, bool repeatable)
{
	switch (special)
	{
	case kGenericLift:
		if (typeArg != 1)
			return false;
		return repeatable;
	case kPlatDownWaitUpStay:
	case kPlatDownWaitUpStayLip:
	case kPlatUpWaitDownStay:
	case kPlatUpNearestWaitDownStay:
		return repeatable;
	default:
		return false;
	}
}

bool ComputeSameLiftTag(bool firstHasTags, bool secondHasTags, bool sameSector, int firstTag, int secondTag)
{
	if (!firstHasTags || !secondHasTags)
		return sameSector;
	return firstTag == secondTag;
}

bool ComputeStaysOnLift(bool enabled, bool targetAlive, bool onLift, bool sameTag)
{
	return enabled && targetAlive && onLift && sameTag;
}

}} // namespace zx::mbf21
