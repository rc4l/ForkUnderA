// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: idcensus_compute.h
//
// Description: The id census: which actors the capture takes with a NetID
// against those legacy's spawn senders would have sent, by class. Each id
// keeps flags for its life; each class a tally for the report's window. Pure:
// capture.cpp keeps the flags and tallies, and report.cpp prints them.
//
//-----------------------------------------------------------------------------

#ifndef __SNAP_IDCENSUS_COMPUTE_H__
#define __SNAP_IDCENSUS_COMPUTE_H__

// [Kaori-Chani] An id's flags for the life of the actor holding it.
enum
{
	SNAPIDC_CAPTURED	= 0x01,		// the capture took it
	SNAPIDC_ASKED		= 0x02,		// a spawn sender asked about it, legacy's send
	SNAPIDC_JOINER		= 0x04,		// a spawn sender asked about it for a joiner
	SNAPIDC_CAPWIN		= 0x08,		// first captured in the report's current window
};

// [Kaori-Chani] One class's ids over a window: first captured, asked by a spawn sender (those the
// snapshot suppressed, and those for a joiner), and captured with no ask, which legacy never sent.
struct SnapIdTally
{
	unsigned int	captured;
	unsigned int	asked;
	unsigned int	suppressed;
	unsigned int	joiner;
	unsigned int	never;
};

namespace zx { namespace netsnapshot {

// [Kaori-Chani] A spawn sender asked about an id: its new flags, its first ask and its first for a
// joiner tallied, and an id captured this window with no ask until now taken out of never.
unsigned char ComputeIdAsked( unsigned char flags, bool suppressed, bool joiner, SnapIdTally & t );

// [Kaori-Chani] The capture took an id: its new flags, its first capture tallied, and never when no
// sender has asked about it yet.
unsigned char ComputeIdCaptured( unsigned char flags, SnapIdTally & t );

// [Kaori-Chani] An id's flags past the report's window, no longer first captured in it.
unsigned char ComputeIdWindowEnd( unsigned char flags );

// [Kaori-Chani] The classes with anything tallied, most never first, then most captured, then the
// lower class id: at most outMax ids, outCount what it wrote.
void ComputeIdCensusTop( const SnapIdTally * byClass, unsigned int count, unsigned int * out,
	unsigned int outMax, unsigned int & outCount );

}} // namespace zx::netsnapshot

#endif // __SNAP_IDCENSUS_COMPUTE_H__
