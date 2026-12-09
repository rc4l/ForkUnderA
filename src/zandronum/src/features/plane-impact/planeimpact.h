// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 MGOOOOOO

// [MGOOOOOO] The engine side of plane impacts: a missile whose flight ends on a floor or ceiling it struck mid-step ends where it first touched it (see README.md).
#ifndef ZX_PLANEIMPACT_H
#define ZX_PLANEIMPACT_H

#include "actor.h"

namespace zx { namespace planeimpact {

// [MGOOOOOO] A floor (ceiling false) or ceiling a missile struck during a step of stepX, stepY that took its z from fromZ to toZ.
struct Strike
{
	AActor *mo;
	bool ceiling, placed;
	fixed_t fromZ, toZ, stepX, stepY;
};

// [MGOOOOOO] Holds a strike while the mover handles its outcome, a null actor holding none, and gives back the one it found when it closes.
class StrikeScope
{
public:
	StrikeScope(AActor *mo, bool ceiling, fixed_t fromZ, fixed_t toZ, fixed_t stepX, fixed_t stepY);
	~StrikeScope();
	StrikeScope(const StrikeScope &) = delete;
	StrikeScope &operator=(const StrikeScope &) = delete;

private:
	Strike outer;
};

// [MGOOOOOO] Moves a missile whose flight ends on the strike being held to where its box first touched the plane, once, when that spot rests on the same plane: false when it stays.
bool Place(AActor *mo);

// [MGOOOOOO] Tries a burrow from where the missile first touched the plane, put back where the step left it when refused unless its flight ends on the plane anyway.
bool TryBurrow(AActor *mo, bool endsHere);

}} // namespace zx::planeimpact

#endif // ZX_PLANEIMPACT_H
