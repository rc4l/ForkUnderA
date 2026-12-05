// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_EXACTVALUES_H
#define ZX_EXACTVALUES_H

#include "features/decorate-blocks/computation/blocks_compute.h"
#include "features/decorate-uzdoom/computation/exactvalue_compute.h"

class AActor;
class FArchive;

namespace zx { namespace decorateuzdoom {

// [Doruk-Aksoy] Keeps value as what DECORATE wrote to field once the write is in the actor, unless the engine clamped it.
void KeepExactWrite(AActor *actor, zx::decorateblocks::NativeField field, double value);

// [Doruk-Aksoy] What DECORATE reads of field, engineValue being the engine's own value in degrees or units.
double ReadExact(const AActor *actor, zx::decorateblocks::NativeField field, double engineValue);

// [Doruk-Aksoy] Saves or loads the values kept.
void SerializeExact(FArchive &arc, AActor *actor);

}} // namespace zx::decorateuzdoom

#endif // ZX_EXACTVALUES_H
