// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l
#include "features/mbf21/computation/dehacked_pool_compute.h"

#include <cstring>

namespace zx { namespace mbf21 {

int ComputeDehActorClassNumber(int thingnum)
{
	return thingnum - 1;
}

EDehSpriteLookup ComputeDehSpriteLookup(int dehSprite, unsigned patchCount, const DehNameAt &patchName,
	unsigned spriteCount, const DehNameAt &spriteName, int *sprite)
{
	if (dehSprite < 0 || (unsigned)dehSprite >= patchCount)
		return DEHSPRITE_OutOfRange;

	const char *name = patchName((unsigned)dehSprite);
	for (unsigned i = 0; i < spriteCount; ++i)
	{
		if (memcmp(name, spriteName(i), 4) == 0)
		{
			*sprite = (int)i;
			return DEHSPRITE_Found;
		}
	}
	return DEHSPRITE_Undefined;
}

}} // namespace zx::mbf21
