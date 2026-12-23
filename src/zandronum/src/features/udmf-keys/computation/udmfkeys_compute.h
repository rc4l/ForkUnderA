// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] What UZDoom's UDMF keys do to a spawned thing, a sector and a line crossing, kept apart from the engine.

#ifndef ZX_UDMFKEYS_COMPUTE_H
#define ZX_UDMFKEYS_COMPUTE_H

namespace zx { namespace udmfkeys {

// [Doruk-Aksoy] A map thing's health once its UDMF factor is applied, whether it dies at spawn, and whether it keeps a start health of its own.
struct MapThingHealth
{
	int health;
	bool dies;
	bool ownStart;
};

// [Doruk-Aksoy] uzdoom@p_mobj.cpp: a positive factor scales the class's health (0.5 halves it), a negative one is the health itself, and 0 is a corpse.
MapThingHealth ComputeMapThingHealth(int classHealth, double factor);

// [Doruk-Aksoy] How a thing's UDMF gravity applies: a negative value is the gravity itself, a positive one scales the class's, and 0 floats it.
enum class GravityMode
{
	Absolute,
	Scale,
	Float,
};

GravityMode ComputeMapThingGravityMode(double gravity);

// [Doruk-Aksoy] A sector's frictionfactor, held to 0..1 as UZDoom holds it.
double ComputeUdmfFriction(double factor);

// [Doruk-Aksoy] A sector's movefactor, no less than 1/2048 so a thing can always move.
double ComputeUdmfMoveFactor(double factor);

// [Doruk-Aksoy] A line marked walking refuses a cross by anything off the ground, unless it stands on another thing.
bool ComputeWalkingCrossRefused(bool crossActivation, bool walkingLine, bool aboveFloor, bool onThing);

// [Doruk-Aksoy] A sidedef's light for one wall part once its UDMF light_<part> applies, and whether that light is absolute.
struct SidePartLight
{
	int light;
	bool absolute;
};

// [Doruk-Aksoy] uzdoom@p_sectors.cpp side_t::GetLightLevel: an absolute part's light stands alone, any other adds to the side's, and either one absolute makes the sum absolute.
SidePartLight ComputeSidePartLight(int sideLight, bool sideAbsolute, int partLight, bool partAbsolute);

}} // namespace zx::udmfkeys

#endif
