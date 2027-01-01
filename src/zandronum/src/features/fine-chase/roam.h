// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Monsters of A_fua_Chase that track imperfectly (fua_TrackingError) or spread out as a group (+FUA_FLANKS): the detours they take while their target is out of sight.
#ifndef ZX_FINECHASE_ROAM_H
#define ZX_FINECHASE_ROAM_H

#include <cstdint>

class AActor;

namespace zx { namespace smartchase { struct Look; } }

namespace zx { namespace finechase {

// [Doruk-Aksoy] Where a detour leads now: a point in sixteenths, or with dir under 8 the narrow gap out of its cell that way.
struct Led
{
	int64_t x, y;
	int dir;
	const int *ahead = nullptr;	// the cells still to come, until the next call
	int count = 0;
};
// [Doruk-Aksoy] Whether the monster is on a detour or sets out on one now, in place of the shortest way.
bool Lead(AActor *actor, const zx::smartchase::Look &look, Led &led);
// [Doruk-Aksoy] Whether it stands and looks round, turning by at most this much.
bool Pauses(AActor *actor, uint32_t most);
// [Doruk-Aksoy] It must not go on as it does, so its detour is over.
void EndDetour(AActor *actor);

void ForgetRoam(AActor *actor);
void ForgetRoams();

}} // namespace zx::finechase

#endif // ZX_FINECHASE_ROAM_H
