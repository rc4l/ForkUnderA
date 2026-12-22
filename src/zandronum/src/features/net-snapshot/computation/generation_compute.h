// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: generation_compute.h
//
// Description: An id's generation, which the server's id list moves on each
// time a dynamic id is freed: whether a capture's occupant is a new one, and
// how a reference's generation stands to the one its id holds on a client.
// Pure: capture.cpp, entities.cpp and ghostactor.cpp decide by it.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_GENERATION_COMPUTE_H__
#define __SNAP_GENERATION_COMPUTE_H__

namespace zx { namespace netsnapshot {

// [Kaori-Chani] How a reference's generation stands to its id's holder's.
enum ESnapGeneration
{
	SNAPGEN_SAME = 0,	// the holder is the occupant the reference meant
	SNAPGEN_GONE,		// the reference's occupant left before the holder took the id
	SNAPGEN_PENDING,	// the holder's enter for the reference's occupant has not landed
};

// [Kaori-Chani] How a reference's generation stands to the one its holder has, by a signed 8-bit
// difference so it holds across the wrap, any holder never seen being the reference's.
ESnapGeneration ComputeGenerationOf(unsigned int refGen, unsigned int heldGen, bool bHeldSeen);

// [Kaori-Chani] Whether an id present at the last capture holds a new occupant now: its generation
// moved on, its actor perhaps at the old one's address.
bool ComputeOccupantChanged(bool bWasPresent, unsigned int wasGen, unsigned int nowGen);

}} // namespace zx::netsnapshot

#endif // __SNAP_GENERATION_COMPUTE_H__
