// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: propcensus_compute.h
//
// Description: Which classes hold the entity property slots: one entry a live
// slot in, the classes most slots first out, each with the count of slots whose
// property bits are set. And which classes send from the table over a window:
// slots taken, sets re-sent and the bits each re-send moved. Pure: capture.cpp
// reads the table, names the classes and prints what this returns.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_PROPCENSUS_COMPUTE_H__
#define __SNAP_PROPCENSUS_COMPUTE_H__

// [Kaori-Chani] The property bits counted apart, the caller's 24, whose meaning it decides.
#define SNAPPROPCENSUS_BITS		24

// One live slot, as the table holds it.
struct SnapPropSlotSeen
{
	unsigned short	classId;	// 0 for a slot whose entity could not be named
	unsigned int	flags;		// [Kaori-Chani] its property bits, of every flags byte
};

// One class and what its slots carry.
struct SnapPropClassCount
{
	unsigned short	classId;
	unsigned int	slots;
	unsigned int	byBit[SNAPPROPCENSUS_BITS];
};

// [Kaori-Chani] One class's sends from the table over a window: slots taken, sets re-sent, the
// bytes those bodies came to, and how many re-sends moved each property bit.
struct SnapPropClassSends
{
	unsigned short		classId;
	unsigned int		taken;
	unsigned int		resent;
	unsigned long long	bytes;
	unsigned int		byBit[SNAPPROPCENSUS_BITS];
};

namespace zx { namespace netsnapshot {

// The classes holding slots, most first with the lower class id breaking a tie: at most outMax of
// them, outCount what it wrote, so room for one class a slot keeps every class.
void ComputePropClassCensus( const SnapPropSlotSeen * seen, unsigned int count,
	SnapPropClassCount * out, unsigned int outMax, unsigned int & outCount );

// [Kaori-Chani] One send noted on its class: a slot taken, or a set re-sent with the bits it moved.
void ComputePropSendNote( SnapPropClassSends & c, bool taken, unsigned int moved,
	unsigned int bytes );

// [Kaori-Chani] The classes that sent anything, most re-sends first, then most taken, then the
// lower class id: at most outMax of them, outCount what it wrote, the rest dropped from the end.
void ComputePropSendCensus( const SnapPropClassSends * byClass, unsigned int count,
	SnapPropClassSends * out, unsigned int outMax, unsigned int & outCount );

}} // namespace zx::netsnapshot

#endif // __SNAP_PROPCENSUS_COMPUTE_H__
