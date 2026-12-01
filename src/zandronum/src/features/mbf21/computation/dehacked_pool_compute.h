// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 rc4l

// [rc4l] Pure DEHEXTRA/DSDHacked numbering rules, kept off-engine so d_dehacked.cpp's thing names and frame sprites are unit-testable.
#ifndef ZX_MBF21_DEHACKED_POOL_COMPUTE_H
#define ZX_MBF21_DEHACKED_POOL_COMPUTE_H

#include <functional>

namespace zx { namespace mbf21 {

// [rc4l] The N in Thing N's Deh_Actor_N class: its 0-based mobj index, which is how UZDoom names them and GZDoom-era DECORATE replaces them.
int ComputeDehActorClassNumber(int thingnum);

// [rc4l] How a frame's DEH sprite number resolved.
enum EDehSpriteLookup
{
	DEHSPRITE_Found,
	DEHSPRITE_Undefined,
	DEHSPRITE_OutOfRange,
};

// [rc4l] Gives the 4-character name at an index.
typedef std::function<const char *(unsigned)> DehNameAt;

// [rc4l] Finds the engine sprite a frame's DEH sprite number names among the patch's sprite names, setting *sprite only when found.
EDehSpriteLookup ComputeDehSpriteLookup(int dehSprite, unsigned patchCount, const DehNameAt &patchName,
	unsigned spriteCount, const DehNameAt &spriteName, int *sprite);

}} // namespace zx::mbf21

#endif // ZX_MBF21_DEHACKED_POOL_COMPUTE_H
