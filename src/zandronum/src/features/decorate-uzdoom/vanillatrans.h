// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_VANILLATRANS_H
#define ZX_VANILLATRANS_H

#include "features/decorate-uzdoom/computation/vanillatrans_compute.h"

struct PClass;

namespace zx { namespace decorateuzdoom {

// [Doruk-Aksoy] Forgets the last load's classes and detections, at the start of LoadActors.
void VanillaTransReset();

// [Doruk-Aksoy] After a DECORATE lump is parsed: its new ZDOOMTRANS classes are the engine's when its file is one of the engine's own.
void VanillaTransClaimLump(int lump);

// [Doruk-Aksoy] After every DECORATE lump: whether a mod's own class relies on ZDoom's translucency.
void VanillaTransFinishActors();

// [Doruk-Aksoy] After DEHACKED patches a thing: a patch giving it translucency takes it out of the engine's set, and one keeping ZDOOMTRANS counts for mode 2.
void VanillaTransPatchedThing(const PClass *type, bool zdoomTrans, bool hadTranslucency);

// [Doruk-Aksoy] Whether a sprite of this class with or without ZDOOMTRANS draws opaque under r_vanillatrans.
bool VanillaTransSolid(const PClass *type, bool zdoomTrans);

}} // namespace zx::decorateuzdoom

#endif
