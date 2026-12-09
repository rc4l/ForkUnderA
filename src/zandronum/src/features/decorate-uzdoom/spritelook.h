// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_DECORATEUZDOOM_SPRITELOOK_H
#define ZX_DECORATEUZDOOM_SPRITELOOK_H

class AActor;

namespace zx { namespace decorateuzdoom {

// [Doruk-Aksoy] UZDoom's ClearInterpolation at a tic's start for the pitch, scale and alpha, kept only for an actor whose flags interpolate them.
void SaveShownStart(AActor &actor);

// [Doruk-Aksoy] Whether the pitch, scale and alpha SaveShownStart kept are this tic's, read after the ticker has moved the map's time on.
bool ShownStartFresh(const AActor &actor);

}} // namespace zx::decorateuzdoom

#endif // ZX_DECORATEUZDOOM_SPRITELOOK_H
