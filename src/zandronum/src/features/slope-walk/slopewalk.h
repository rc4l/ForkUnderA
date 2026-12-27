// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_SLOPEWALK_H
#define ZX_SLOPEWALK_H

class AActor;

namespace zx { namespace slopewalk {

// [Doruk-Aksoy] Whether a walker off its floor only drifted off a slope, so it may still take its step.
bool OnSlope(const AActor *actor);

}} // namespace zx::slopewalk

#endif // ZX_SLOPEWALK_H
