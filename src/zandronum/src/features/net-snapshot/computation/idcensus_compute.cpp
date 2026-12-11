// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: idcensus_compute.cpp
//
// Description: idcensus_compute.h's flags and tallies for the id census.
//
//-----------------------------------------------------------------------------

#include "features/net-snapshot/computation/idcensus_compute.h"

unsigned char zx::netsnapshot::ComputeIdAsked( unsigned char flags, bool suppressed, bool joiner,
	SnapIdTally & t )
{
	if ( ( flags & SNAPIDC_ASKED ) == 0 )
	{
		++t.asked;
		if ( suppressed )
			++t.suppressed;
		if ( ( flags & SNAPIDC_CAPWIN ) != 0 )
			--t.never;
		flags |= SNAPIDC_ASKED;
	}
	if ( joiner && ( ( flags & SNAPIDC_JOINER ) == 0 ) )
	{
		++t.joiner;
		flags |= SNAPIDC_JOINER;
	}
	return flags;
}

unsigned char zx::netsnapshot::ComputeIdCaptured( unsigned char flags, SnapIdTally & t )
{
	if ( ( flags & SNAPIDC_CAPTURED ) != 0 )
		return flags;
	++t.captured;
	if ( ( flags & SNAPIDC_ASKED ) == 0 )
		++t.never;
	return (unsigned char)( flags | SNAPIDC_CAPTURED | SNAPIDC_CAPWIN );
}

unsigned char zx::netsnapshot::ComputeIdWindowEnd( unsigned char flags )
{
	return (unsigned char)( flags & ~SNAPIDC_CAPWIN );
}

// [Kaori-Chani] Whether class a sorts before class b: most never, most captured, then lower id.
static bool IdTallyBefore( const SnapIdTally & a, unsigned int aId, const SnapIdTally & b,
	unsigned int bId )
{
	if ( a.never != b.never )
		return a.never > b.never;
	if ( a.captured != b.captured )
		return a.captured > b.captured;
	return aId < bId;
}

void zx::netsnapshot::ComputeIdCensusTop( const SnapIdTally * byClass, unsigned int count,
	unsigned int * out, unsigned int outMax, unsigned int & outCount )
{
	outCount = 0;
	if ( ( byClass == nullptr ) || ( out == nullptr ) || ( outMax == 0 ) )
		return;

	// [Kaori-Chani] By insertion into a list held at outMax, which drops whatever sorts last: the
	// list is short and this runs once a report.
	for ( unsigned int c = 0; c < count; ++c )
	{
		const SnapIdTally & t = byClass[c];
		if ( ( t.captured == 0 ) && ( t.asked == 0 ) )
			continue;
		unsigned int at = outCount;
		while ( ( at > 0 ) && IdTallyBefore( t, c, byClass[out[at - 1]], out[at - 1] ) )
			--at;
		if ( at == outMax )
			continue;
		const unsigned int last = ( outCount < outMax ) ? outCount++ : outMax - 1;
		for ( unsigned int k = last; k > at; --k )
			out[k] = out[k - 1];
		out[at] = c;
	}
}
