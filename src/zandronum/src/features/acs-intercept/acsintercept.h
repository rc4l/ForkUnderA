// [Doruk-Aksoy] fua_InterceptTime and fua_SpawnIntercept (24013-24014): leading a moving target with a projectile.

#ifndef ZX_ACSINTERCEPT_H
#define ZX_ACSINTERCEPT_H

#include "features/acs-intercept/computation/acsintercept_compute.h"

class AActor;

namespace zx { namespace acsintercept {

// [Doruk-Aksoy] The time in tics (16.16) a shot from `shooter` meets `target`, 0 when it cannot or either is missing.
int InterceptTime(AActor *shooter, AActor *target, const ShotArgs &a);

// [Doruk-Aksoy] Spawns `type` (none for an empty name) on its way to meet `target`; the time aimed for (16.16), 0 when either actor is missing.
int SpawnIntercept(AActor *shooter, AActor *target, const char *type, const ShotArgs &a);

}} // namespace zx::acsintercept

#endif // ZX_ACSINTERCEPT_H
