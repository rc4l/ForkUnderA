// SPDX-License-Identifier: GPL-3.0-or-later
//-----------------------------------------------------------------------------
//
// Copyright (C) 2026 Kaori Ishida
//
// Filename: unwalk_compute.cpp
//
// Description: The unwalkable census's pure helpers (see unwalk_compute.h).
//
//-----------------------------------------------------------------------------

#include "features/net-snapshot/computation/unwalk_compute.h"

int zx::netsnapshot::ComputeUnwalkWalkReason( bool bLanded, bool bRng, bool bScaled, bool bHeld,
	bool bCapped )
{
	if ( bHeld )
		return SNAPUW_HELD;
	if ( bCapped )
		return SNAPUW_CAPPED;
	if ( bLanded == false )
		return SNAPUW_END;
	if ( bRng )
		return bScaled ? SNAPUW_RNGSCALED : SNAPUW_RNG;
	return bScaled ? SNAPUW_SCALED : SNAPUW_NONE;
}

int zx::netsnapshot::ComputeUnwalkSubTicReason( int walkReason, bool bSubTic )
{
	if ( ( bSubTic == false ) || ( walkReason == SNAPUW_HELD ) || ( walkReason == SNAPUW_CAPPED ) || ( walkReason == SNAPUW_END ) )
		return walkReason;
	return SNAPUW_SUBTIC;
}

const char * zx::netsnapshot::ComputeUnwalkReasonName( int reason )
{
	static const char * const s_names[SNAPUW_REASONS] = { "unknown state", "phase 255",
		"no base", "past the limit", "chain end", "random", "random+Fast/Slow", "Fast/Slow",
		"held", "step cap", "diverged", "sub-tic" };
	return ( ( reason < 0 ) || ( reason >= SNAPUW_REASONS ) ) ? "?" : s_names[reason];
}

void zx::netsnapshot::ComputeUnwalkNote( SnapUnwalkTally & t, int reason )
{
	++t.decisions;
	if ( ( reason >= 0 ) && ( reason < SNAPUW_REASONS ) )
		++t.byReason[reason];
}

unsigned int zx::netsnapshot::ComputeUnwalkCount( const SnapUnwalkTally & t )
{
	unsigned int n = 0;
	for ( int r = 0; r < SNAPUW_REASONS; ++r )
		n += t.byReason[r];
	return n;
}

void zx::netsnapshot::ComputeUnwalkTop( const SnapUnwalkTally * byClass, unsigned int count,
	unsigned int * out, unsigned int outMax, unsigned int & outCount )
{
	outCount = 0;
	if ( ( byClass == nullptr ) || ( out == nullptr ) || ( outMax == 0 ) )
		return;

	// [Kaori-Chani] By insertion into a list held at outMax, most
	// underivable first and the lower id on a tie.
	for ( unsigned int c = 0; c < count; ++c )
	{
		const unsigned int n = ComputeUnwalkCount( byClass[c] );
		if ( n == 0 )
			continue;
		unsigned int at = outCount;
		while ( ( at > 0 ) && ( n > ComputeUnwalkCount( byClass[out[at - 1]] ) ) )
			--at;
		if ( at == outMax )
			continue;
		const unsigned int last = ( outCount < outMax ) ? outCount++ : outMax - 1;
		for ( unsigned int k = last; k > at; --k )
			out[k] = out[k - 1];
		out[at] = c;
	}
}
