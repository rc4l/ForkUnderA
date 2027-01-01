// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

#ifndef ZX_ACSOLDER_COMPUTE_H
#define ZX_ACSOLDER_COMPUTE_H

#include <cmath>
#include <cstdint>

namespace zx { namespace acsparity {

// [Doruk-Aksoy] UZDoom's answer for GetPolyobjX/Y on a polyobject that is not there (32-bit FIXED_MAX).
const int32_t kAcsNoPolyobj = 0x7FFFFFFF;

// [Doruk-Aksoy] The special numbers UZDoom's LSPEC5EX is written for: those past the byte the older line-special p-codes carry.
const int32_t kFirstWideSpecial = 256;
const int32_t kLastWideSpecial = 511;

// [Doruk-Aksoy] Whether p-code 381 is UZDoom's LSPEC5EX, five arguments stacked and a special past 255 as the next word, and not Zandronum's GetTeamPlayerCount, which another p-code follows.
bool ComputeIsWideSpecial(int32_t nextWord, int stacked);

// [Doruk-Aksoy] PCD_FIXEDDIV as UZDoom: a quotient past 32 bits (or a zero divisor) clamps to FIXED_MIN/FIXED_MAX by sign.
int32_t ComputeAcsFixedDiv(int32_t a, int32_t b);

// [Doruk-Aksoy] PCD_SIN as UZDoom: the ACS angle (a turn is 65536) in exact double maths, rounded half-even to fixed point.
int32_t ComputeAcsSin(int32_t angle);

// [Doruk-Aksoy] PCD_COS as UZDoom, as ComputeAcsSin.
int32_t ComputeAcsCos(int32_t angle);

// [Doruk-Aksoy] PCD_VECTORANGLE as UZDoom: atan2 normalised to [0, 360) through a BAM, then the ACS angle truncated.
int32_t ComputeAcsVectorAngle(int32_t x, int32_t y);

// [Doruk-Aksoy] A 48.16 fixed value's whole units truncated toward zero, as UZDoom's int() of a double offset.
int32_t ComputeAcsWholeUnits(int64_t fixedRaw);

// [Doruk-Aksoy] SetLineActivation's optional third argument: above 0 sets the repeat bit, 0 clears it, below 0 leaves it.
uint32_t ComputeLineRepeatFlags(uint32_t flags, int repeat, uint32_t repeatBit);

// [Doruk-Aksoy] Whether an ACS spawn goes ahead as UZDoom: only an actor class, and no monster (after replacement) while the game or level has none.
bool ComputeAcsSpawnAllowed(bool isActor, bool isMonster, bool noMonsters);

// [Doruk-Aksoy] An ACS byte angle (256 a turn) as a full angle, wrapping as UZDoom's degrees do.
uint32_t ComputeAcsByteAngle(int angle);

// [Doruk-Aksoy] Whether ClearInventory touches an item: none of the keep flags (undroppable, unclearable) set.
bool ComputeClearsItem(uint32_t itemFlags, uint32_t keepMask);

// [Doruk-Aksoy] UZDoom's DepleteBy: whether taking `by` runs the item out (taking none, an item already out, or all it has) rather than subtracting.
bool ComputeDepletes(int amount, int by);

// [Doruk-Aksoy] The console colour letter a logged HUD message takes, as UZDoom: any text colour but untranslated, else the normal one.
char ComputeHudLogColour(int color, int colorCount, int untranslated);

// [Doruk-Aksoy] A SpawnDecal offset or distance as raw 48.16: fixed point when its SDF_FIXED_ flag is set, else whole units, as UZDoom.
int64_t ComputeDecalUnitsRaw(int32_t value, bool isFixed);

// [Doruk-Aksoy] The light layer of a 3D-floor light list an actor at `actorZ` is in, as UZDoom: the one above the first layer whose plane is at or below it, else the last.
template <class PlaneZ> unsigned ComputeLightLayer(unsigned count, PlaneZ planeZ, int64_t actorZ)
{
	for (unsigned i = 1; i < count; i++)
	{
		if (planeZ(i) <= actorZ)
			return i - 1;
	}
	return count - 1;
}

// [Doruk-Aksoy] One 3D floor's planes at a point, in map units, and whether it is a solid one that exists.
struct FloorSpan
{
	bool solid;
	double top;
	double bottom;
};

// [Doruk-Aksoy] UZDoom's NextLowestFloorAt without portals: the first solid 3D floor (top to bottom) above the sector's floor that the feet stand on or are within a step of, -1 for the sector's own floor.
template <class Span> int ComputeFloorUnder(unsigned count, Span span, double realFloor, double z, double stepHeight)
{
	for (unsigned i = 0; i < count; i++)
	{
		const FloorSpan f = span(i);
		if (f.solid && f.top > realFloor && (z >= f.top || (f.bottom < z && f.top < z + stepHeight)))
			return static_cast<int>(i);
	}
	return -1;
}

// [Doruk-Aksoy] UZDoom's NextHighestCeilingAt without portals: the first solid 3D floor (bottom to top) under the sector's ceiling whose middle is nearer the head than the feet, -1 for the sector's own ceiling.
template <class Span> int ComputeCeilingOver(unsigned count, Span span, double realCeiling, double bottomZ, double topZ)
{
	for (unsigned i = count; i-- > 0;)
	{
		const FloorSpan f = span(i);
		const double middle = f.bottom + (f.top - f.bottom) / 2;
		if (f.solid && f.bottom < realCeiling && std::fabs(bottomZ - middle) > std::fabs(topZ - middle))
			return static_cast<int>(i);
	}
	return -1;
}

}} // namespace zx::acsparity

#endif // ZX_ACSOLDER_COMPUTE_H
