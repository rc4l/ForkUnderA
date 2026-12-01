// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] How the specials past 255 choose a mover's crushing, UZDoom's crush modes and stair flags.

#ifndef ZX_LINESPECIALS_MOVERS_COMPUTE_H
#define ZX_LINESPECIALS_MOVERS_COMPUTE_H

namespace zx { namespace linespecials {

// [Doruk-Aksoy] UZDoom's crush modes: Doom's moves on, Hexen's stops, and slowdown crawls at an eighth of a unit a tic once it crushes.
enum CrushMode { kCrushDoom = 0, kCrushHexen = 1, kCrushSlowdown = 2 };

// [Doruk-Aksoy] A ceiling special's crushmode argument, UZDoom's CRUSHTYPE: 1 to 3 pick a mode, anything else Hexen's in Hexen, else slowdown where the special asks.
CrushMode ComputeCrushMode(int arg, bool hexenGame, bool withSlowdown);

// [Doruk-Aksoy] Whether a crusher slows when it crushes: slowdown mode, or Zandronum's rule of both speeds one unit a tic.
bool ComputeCrushSlowdown(int crushmode, bool bothSpeedsOneUnit);

// [Doruk-Aksoy] Generic_Crusher's and Generic_CrusherDist's choice in UZDoom: slowdown when both speed arguments are 24 or under.
bool ComputeCrusherSpeedsSlow(int dnspeed, int upspeed);

// [Doruk-Aksoy] uzdoom@4f02fc2837: whether a floor rising or a ceiling lowering goes back when blocked, its linked sectors and 3D midtextures with it: always without crushing or crushing Hexen's way, and a Doom crusher only on a last step that falls short of its destination.
bool ComputeCrushStopsMove(int crush, bool hexencrush, bool lastStep, bool landsOnDest);

// [Doruk-Aksoy] EV_BuildStairs' flags, UZDoom's: steps found by sector special, kept in sync, and a crushing first step.
enum { kStairUseSpecials = 1, kStairSync = 2, kStairCrush = 4 };

struct StairCrush
{
	int crush;
	bool hexen;
};

// [Doruk-Aksoy] How a step crushes: a crush flag's first step as UZDoom (Hexen's way), else Doom's turbo stairs (speed 4, no specials) as Zandronum.
StairCrush ComputeStairCrush(int flags, bool firstStep, bool speedFourUnits);

}} // namespace zx::linespecials

#endif
