// [rc4l] The stacked sectors' portals (a plane that shows another sector, displaced) and the subsectors each covers, which the backend's walks read.

#ifndef ZX_STACKPORTALS_H
#define ZX_STACKPORTALS_H

#include "r_defs.h"
#include "tarray.h"

struct FPortal
{
	fixed_t xDisplacement;
	fixed_t yDisplacement;
	int plane;
};

extern TArray<FPortal *> portals;

void gl_InitPortals();
void gl_BuildPortalCoverage(FPortalCoverage *coverage, subsector_t *subsector, FPortal *portal);

// [rc4l] The portals some sector's floor or ceiling looks through, which is how many stacked views the level can show at once; gl_InitPortals also makes ones no sector takes.
int StackPortalsInUse();
// [Doruk-Aksoy] As many stacked views as the level has portals and mirrors to show them in, so a view never waits for a slot (SetStackViewCapacity).
void SizeStackViews();

#endif // ZX_STACKPORTALS_H
