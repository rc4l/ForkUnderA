// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: mover_compute.h
//
// Description: The movers' decisions over plain values: the join's sector
// write order over the link graph, a mover class's report name, the flags
// that narrow a GONE, which polyobject actions turn, and the part of a
// polyobject's capture its dirty compare reads, and the absolute write a
// GONE meets. Pure: movers.cpp,
// polyobj.cpp and capture.cpp read the level and the thinkers and
// act on what these return.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_MOVER_COMPUTE_H__
#define __SNAP_MOVER_COMPUTE_H__

#include "features/net-snapshot/format.h"		// BYTE, SnapMoverPoly, SNAPMV_, SNAPPO_

//*****************************************************************************
//	LINK ORDER

struct SnapLinkEdge
{
	int from;			// control sector
	int to;				// sector it drives
	int type;			// LINK_* movement type
};

// [Kaori-Chani] An absolute plane write a record owner refused, kept for that owner's GONE to meet:
// an animated door's open landing before its predecessor's GONE (design.md 7.1).
struct SnapHeldWrite
{
	bool		bHave;
	fixed_t		d;				// the plane's d the write carried
};

namespace zx { namespace netsnapshot {

// The join's plane order into order[numSectors], each sector after every
// control driving it, in rounds by index, with drivenPlanes[numSectors] the
// planes a link moves (1 floor, 2 ceiling, by floorBits and ceilingBits);
// returns how many sectors on or behind a link cycle never free, appended last
// in index order.
int ComputeLinkWriteOrder(int numSectors, const SnapLinkEdge* edges, unsigned int nEdges,
	int floorBits, int ceilingBits, int* order, BYTE* drivenPlanes);

//*****************************************************************************
//	WAITS

// [MGOOOOOO] The longest wait a lift's record can say, in tics.
#define SNAPMV_WAIT_LONGEST	32767

// [MGOOOOOO] A lift's wait or its count as the record says it, a longer one the longest rather than cut to its low bits.
SWORD ComputeToldWait(int tics);
// [MGOOOOOO] Whether a told count may stand for a longer one, whose end only the server knows.
bool ComputeWaitUntold(int count);

//*****************************************************************************
//	MOVER RECORDS

// A mover class's name for the report, "?" for a class without one; the
// tests require a name for every class below SNAPMV_COUNT.
const char* ComputeMoverClassName(BYTE cls);

// The flags that narrow a GONE off these planes.
BYTE ComputeMoverNoFlags(BYTE planes);

// Whether a polyobject action of this type turns rather than translates.
bool ComputePolyTurns(BYTE type);

// Clears the phases a polyobject's dirty compare leaves out: its position and
// angle, and each entry's speeds and countdowns (movers.md).
void ComputePolyCompareKey(SnapMoverPoly& s);

//*****************************************************************************
//	HELD WRITES

// [Kaori-Chani] Keeps an absolute write a record owner refused on its plane, the newest of several.
void ComputeHoldWrite(SnapHeldWrite& held, fixed_t d);

// [Kaori-Chani] Whether a GONE meets a held write, giving its d and letting it go.
bool ComputeTakeHeldWrite(SnapHeldWrite& held, fixed_t& d);

//*****************************************************************************
//	GONE FOLDS

// [Kaori-Chani] Whether a broadcast absolute write of d to sector index's `written` plane folds
// into a slot: a GONE pending on that sector's plane at another height (B.43).
bool ComputeWriteFoldsGone(bool bPending, unsigned int slotIndex, BYTE slotPlanes,
	unsigned int index, BYTE written, fixed_t goneD, fixed_t d);

}} // namespace zx::netsnapshot

#endif // __SNAP_MOVER_COMPUTE_H__
